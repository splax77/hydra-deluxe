// End-to-end tests for hydra_mcp.exe, the GUI helper of
// docs/adr/0030-hydra-owns-every-live-command-rule.md. Each test starts the
// built helper as Claude Code does, speaks MCP to it over its stdin and
// stdout, and lets it drive the real hydra_uitest --live on the checked-in
// corpus. No stand-in Hydra and no canned reply: where a test needs to know
// what Hydra says, it runs its own hydra_uitest --live and reads the reply
// line straight off that pipe. The exe paths come from CMakeLists.txt, which
// builds both exes before the tests.

#include "doctest.h"

#include "hydra_mcp/win_process.h"

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "json.hpp"
#include "temp_util.h"

#if !defined(HYDRA_MCP_EXE) || !defined(HYDRA_UITEST_EXE)
#error "the hydra_mcp and hydra_uitest exe paths must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

// The corpus song the live tests open (kSong in tests/ui/uitest_live.cpp).
constexpr const char* kSong = "Burnout";

// The longest a test waits for one MCP reply. Plumbing, not behaviour: it
// only keeps a broken helper from hanging the suite, and it is longer than
// any wait the helper itself makes in these tests.
constexpr auto kReplyCap = std::chrono::seconds(180);

// hydra_mcp.exe as Claude Code runs it: a child with its stdin and stdout on
// pipes, one JSON-RPC message per line.
class McpClient {
public:
    McpClient() {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE in_r = nullptr, out_w = nullptr;
        REQUIRE(CreatePipe(&in_r, &in_w_, &sa, 0));
        REQUIRE(CreatePipe(&out_r_, &out_w, &sa, 0));
        SetHandleInformation(in_w_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_r_, HANDLE_FLAG_INHERIT, 0);
        HANDLE err = CreateFileW(hydra::win32_path(std::wstring(L"NUL")).c_str(), GENERIC_WRITE,
                                 FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        const std::wstring exe = fs::path(HYDRA_MCP_EXE).wstring();
        const hydra::app::ChildStdio stdio{in_r, out_w, err};
        std::string start_error;
        try {
            process_ = static_cast<HANDLE>(hydra::app::start_child_process(exe, {}, &stdio));
        } catch (const std::runtime_error& e) {
            start_error = e.what();
        }
        CloseHandle(in_r);
        CloseHandle(out_w);
        CloseHandle(err);
        REQUIRE_MESSAGE(process_ != nullptr, "could not start " << HYDRA_MCP_EXE << ": " << start_error);
        reader_ = std::thread([this] { read_loop(); });
        const json init = request("initialize", {{"protocolVersion", "2025-06-18"},
                                                 {"capabilities", json::object()},
                                                 {"clientInfo", {{"name", "test_hydra_mcp"}, {"version", "1"}}}});
        REQUIRE(init.contains("result"));
        write(json{{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}});
    }

    ~McpClient() {
        // Closing stdin ends the helper, which stops any session it still holds.
        if (in_w_) CloseHandle(in_w_);
        if (WaitForSingleObject(process_, 60'000) != WAIT_OBJECT_0) TerminateProcess(process_, 1);
        reader_.join();
        CloseHandle(out_r_);
        CloseHandle(process_);
    }

    json request(const std::string& method, const json& params) {
        const int id = ++next_id_;
        write(json{{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}});
        std::unique_lock lock(mu_);
        const auto deadline = std::chrono::steady_clock::now() + kReplyCap;
        while (true) {
            for (auto it = replies_.begin(); it != replies_.end(); ++it) {
                if (it->contains("id") && (*it)["id"] == id) {
                    json r = *it;
                    replies_.erase(it);
                    return r;
                }
            }
            if (closed_) FAIL("hydra_mcp closed its stdout before answering " << method);
            if (cv_.wait_until(lock, deadline) == std::cv_status::timeout)
                FAIL("hydra_mcp did not answer " << method << " in time");
        }
    }

    // One tool call's text. A failed call fails the test.
    std::string call(const std::string& tool, const json& args = json::object()) {
        const json r = request("tools/call", {{"name", tool}, {"arguments", args}});
        REQUIRE_MESSAGE(r.contains("result"), r.dump());
        const json& result = r["result"];
        REQUIRE_MESSAGE(!result.value("isError", false), result.dump());
        return result["content"][0]["text"].get<std::string>();
    }

private:
    void write(const json& msg) {
        const std::string line = msg.dump() + "\n";
        DWORD n = 0;
        REQUIRE(WriteFile(in_w_, line.data(), static_cast<DWORD>(line.size()), &n, nullptr));
    }

    void read_loop() {
        std::string buf;
        char chunk[4096];
        DWORD n = 0;
        while (ReadFile(out_r_, chunk, sizeof(chunk), &n, nullptr) && n > 0) {
            buf.append(chunk, n);
            std::size_t nl;
            while ((nl = buf.find('\n')) != std::string::npos) {
                json msg = json::parse(buf.substr(0, nl), nullptr, false);
                buf.erase(0, nl + 1);
                std::lock_guard lock(mu_);
                replies_.push_back(std::move(msg));
                cv_.notify_all();
            }
        }
        std::lock_guard lock(mu_);
        closed_ = true;
        cv_.notify_all();
    }

    HANDLE in_w_ = nullptr;
    HANDLE out_r_ = nullptr;
    HANDLE process_ = nullptr;
    std::thread reader_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::deque<json> replies_;
    bool closed_ = false;
    int next_id_ = 0;
};

// The test's own hydra_uitest --live, read straight off its pipe: what Hydra
// says, with no helper in between.
class RawLive {
public:
    explicit RawLive(const std::string& tag) : scratch_(testtemp::temp_dir("hydra_mcp_raw_" + tag)) {
        const std::wstring pipe = L"\\\\.\\pipe\\hydra-mcp-test-" + std::to_wstring(GetCurrentProcessId()) +
                                  L"-" + hydra_mcp::widen(tag);
        const fs::path dir = hydra_mcp::utf8_path(scratch_);
        const auto err = proc_.start({fs::path(HYDRA_UITEST_EXE).wstring(), L"--live", L"--pipe", pipe,
                                      L"--shots", dir.wstring()},
                                     dir / "stdout.log");
        REQUIRE_MESSAGE(!err, *err);
        const auto deadline = std::chrono::steady_clock::now() + kReplyCap;
        while (!pipe_.open(pipe)) {
            REQUIRE_MESSAGE(!proc_.poll(), "hydra_uitest exited before opening its pipe");
            REQUIRE_MESSAGE(std::chrono::steady_clock::now() < deadline, "hydra_uitest never opened its pipe");
            Sleep(50);
        }
        hello = next_line();
        REQUIRE(hello.contains("hello"));
    }

    ~RawLive() {
        pipe_.write("quit\n", 10'000);
        pipe_.close();
        if (!proc_.wait(30'000)) proc_.kill();
        testtemp::remove_dir(scratch_);
    }

    // Hydra's reply line to `line`, parsed.
    json send(const std::string& line) {
        REQUIRE(pipe_.write(line + "\n", 60'000));
        return next_line();
    }

    json hello;

private:
    json next_line() {
        std::string line;
        REQUIRE(pipe_.read_line(line, static_cast<DWORD>(kReplyCap.count() * 1000)) ==
                hydra_mcp::PipeClient::Read::line);
        json msg = json::parse(line, nullptr, false);
        REQUIRE_MESSAGE(msg.is_object(), line);
        return msg;
    }

    std::string scratch_;
    hydra_mcp::Child proc_;
    hydra_mcp::PipeClient pipe_;
};

// The pid line of hydra_start's reply: the process the helper started.
DWORD started_pid(const std::string& start_reply) {
    const std::string key = "  pid: ";
    const auto at = start_reply.find(key);
    REQUIRE_MESSAGE(at != std::string::npos, start_reply);
    return static_cast<DWORD>(std::strtoul(start_reply.c_str() + at + key.size(), nullptr, 10));
}

// Freeze every thread of `pid`, so Hydra goes silent without exiting.
void suspend_process(DWORD pid) {
    using NtSuspendProcess = LONG(NTAPI*)(HANDLE);
    const auto suspend = reinterpret_cast<NtSuspendProcess>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess"));
    REQUIRE(suspend != nullptr);
    HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, pid);
    REQUIRE(h != nullptr);
    CHECK(suspend(h) == 0);
    CloseHandle(h);
}

}  // namespace

TEST_CASE("hydra_mcp returns Hydra's text for open, text and stop as Hydra sent it") {
    McpClient mcp;
    RawLive raw("text");
    const std::string started = mcp.call("hydra_start", {{"mode", "headless"}});
    REQUIRE_MESSAGE(started.rfind("started a ", 0) == 0, started);

    // A headless session starts on an empty database, and an empty library
    // draws no search box for open to type into, so both sessions scan the
    // corpus first, the way docs/agents/ui-testing.md's command file does.
    // Every step must succeed: a failed line's text carries the test
    // engine's log, whose frame numbers differ from one session to another.
    const auto raw_ok = [&](const std::string& line) {
        const json r = raw.send(line);
        REQUIRE_MESSAGE(r["ok"].get<bool>(), r.dump());
        return r;
    };
    raw_ok("click Scan library");
    raw_ok("wait-idle");
    raw_ok("click //Scanning charts/Continue");
    mcp.call("hydra_click", {{"ref", "Scan library"}});
    mcp.call("hydra_wait_idle");
    mcp.call("hydra_click", {{"ref", "//Scanning charts/Continue"}});

    const json raw_open = raw_ok(std::string("open ") + kSong);
    CHECK(mcp.call("hydra_open_song", {{"title", kSong}}) == raw_open["text"].get<std::string>());

    // Both screens settle before they are read.
    raw_ok("wait-idle");
    mcp.call("hydra_wait_idle");
    const json raw_text = raw_ok("text");
    CHECK(mcp.call("hydra_text") == raw_text["text"].get<std::string>());

    const json raw_filtered = raw_ok(std::string("text | ") + kSong);
    CHECK(mcp.call("hydra_text", {{"contains", kSong}}) == raw_filtered["text"].get<std::string>());

    // A plain stop of a headless session is a clean exit.
    const std::string stopped = mcp.call("hydra_stop");
    CHECK_MESSAGE(stopped.find("exited with code 0") != std::string::npos, stopped);
}

TEST_CASE("hydra_mcp caps its wait at the timeout Hydra last reported") {
    McpClient mcp;
    RawLive raw("cap");
    const std::string started = mcp.call("hydra_start", {{"mode", "headless"}});
    const DWORD pid = started_pid(started);

    // A new timeout, a tenth of the one Hydra starts with, set in both
    // sessions; the value Hydra reports back is read from the raw reply.
    const double first = raw.hello["hello"]["timeout"].get<double>();
    const std::string set = "timeout " + std::to_string(first / 10);
    const json raw_set = raw.send(set);
    REQUIRE_MESSAGE(raw_set["ok"].get<bool>(), raw_set.dump());
    const double reported = raw_set["timeout"].get<double>();
    mcp.call("hydra_run", {{"script", set}});

    // Hydra goes silent; the helper waits the timeout in force plus its
    // margin, then says so and names the timeout it used.
    suspend_process(pid);
    const auto t0 = std::chrono::steady_clock::now();
    const std::string reply = mcp.call("hydra_state");
    const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const std::string key = "the timeout in force (";
    const auto at = reply.find(key);
    REQUIRE_MESSAGE(at != std::string::npos, reply);
    const double used = std::strtod(reply.c_str() + at + key.size(), nullptr);
    CHECK(used == doctest::Approx(reported).epsilon(1e-5));
    CHECK(waited >= reported);
    CHECK_MESSAGE(reply.find("call hydra_start") != std::string::npos, reply);
}

TEST_CASE("hydra_mcp says so when Hydra is killed mid-command") {
    McpClient mcp;
    const std::string started = mcp.call("hydra_start", {{"mode", "headless"}});
    const DWORD pid = started_pid(started);
    // The exit code the test kills Hydra with, so the reply can be told
    // from any code Hydra would exit with itself.
    const UINT kill_code = 0xBADC0DEu;

    std::string reply;
    // doctest's checks may not fail on another thread, so the waiter only
    // stores what came back; the checks below read it.
    std::thread waiter([&] {
        try {
            reply = mcp.call("hydra_wait_text",
                             {{"text", "hydra_mcp test: text no screen holds " + std::to_string(pid)}});
        } catch (...) {
            reply = "the hydra_wait_text call failed";
        }
    });
    Sleep(2'000);
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    REQUIRE(h != nullptr);
    TerminateProcess(h, kill_code);
    CloseHandle(h);
    waiter.join();
    CHECK_MESSAGE(reply.find("exited with code " + std::to_string(kill_code)) != std::string::npos, reply);
    CHECK_MESSAGE(reply.find("call hydra_start") != std::string::npos, reply);
}

TEST_CASE("hydra_mcp says so when Hydra closes its pipe") {
    McpClient mcp;
    mcp.call("hydra_start", {{"mode", "headless"}});
    // quit is Hydra's: the live channel answers it, then closes the pipe and
    // the process exits. The helper passes it on without reading it.
    mcp.call("hydra_run", {{"script", "quit"}});
    const std::string reply = mcp.call("hydra_state");
    CHECK_MESSAGE(reply.find("exited with code 0") != std::string::npos, reply);
    CHECK_MESSAGE(reply.find("call hydra_start") != std::string::npos, reply);
    // The session is gone: the next call starts nothing and says how to get
    // a new one.
    const std::string after = mcp.call("hydra_state");
    CHECK_MESSAGE(after.find("call hydra_start") != std::string::npos, after);
    CHECK_MESSAGE(after.find("started a ") == std::string::npos, after);
}
