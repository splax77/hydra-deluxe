// End-to-end tests for hydra_mcp.exe, the GUI helper of
// docs/adr/0030-hydra-owns-every-live-command-rule.md. Each test starts the
// built helper as Claude Code does, speaks MCP to it over its stdin and
// stdout, and lets it drive the real hydra_uitest --live on the checked-in
// corpus. No stand-in Hydra and no canned reply: where a test needs to know
// what Hydra says, it runs its own hydra_uitest --live and reads the reply
// line straight off that pipe. The hydra_audio_level tests start the server
// and no Hydra: they check what it says before any session. The tool's
// measured replies need a window and a sound device, so the main session's
// live step checks those. The --realapp-record tests start no server:
// they run the helper once on a small git repo and read what it wrote. The
// exe paths come from CMakeLists.txt, which builds both exes before the tests.

#include "doctest.h"

#include "hydra_mcp/win_process.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "json.hpp"
#include "precheck_fixture.h"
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
// pipes, one JSON-RPC message per line. `exe` is the built helper unless a
// test runs a copy of it, and `args` are what follows the exe's path.
class McpClient {
public:
    explicit McpClient(const fs::path& exe_path = fs::path(HYDRA_MCP_EXE),
                       const std::vector<std::wstring>& args = {}) {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE in_r = nullptr, out_w = nullptr;
        REQUIRE(CreatePipe(&in_r, &in_w_, &sa, 0));
        REQUIRE(CreatePipe(&out_r_, &out_w, &sa, 0));
        SetHandleInformation(in_w_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_r_, HANDLE_FLAG_INHERIT, 0);
        HANDLE err = CreateFileW(hydra::win32_path(std::wstring(L"NUL")).c_str(), GENERIC_WRITE,
                                 FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        const std::wstring exe = exe_path.wstring();
        const hydra::app::ChildStdio stdio{in_r, out_w, err};
        std::string start_error;
        try {
            process_ = static_cast<HANDLE>(hydra::app::start_child_process(exe, args, &stdio));
        } catch (const std::runtime_error& e) {
            start_error = e.what();
        }
        CloseHandle(in_r);
        CloseHandle(out_w);
        CloseHandle(err);
        REQUIRE_MESSAGE(process_ != nullptr,
                        "could not start " << hydra_mcp::path_utf8(exe_path) << ": " << start_error);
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
        const json result = raw_call(tool, args);
        REQUIRE_MESSAGE(!result.value("isError", false), result.dump());
        REQUIRE_MESSAGE(result.contains("structuredContent"), result.dump());
        return result["content"][0]["text"].get<std::string>();
    }

    // One tool call's text, for a step that did not happen: the call must
    // come back as an MCP error, with no structured result.
    std::string call_failed(const std::string& tool, const json& args = json::object()) {
        const json result = raw_call(tool, args);
        REQUIRE_MESSAGE(result.value("isError", false), result.dump());
        CHECK_MESSAGE(!result.contains("structuredContent"), result.dump());
        return result["content"][0]["text"].get<std::string>();
    }

    // One tool call's result object, whatever it says.
    json raw_call(const std::string& tool, const json& args = json::object()) {
        const json r = request("tools/call", {{"name", tool}, {"arguments", args}});
        REQUIRE_MESSAGE(r.contains("result"), r.dump());
        return r["result"];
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
            const bool exited = proc_.poll().has_value();
            CHECK_MESSAGE(!exited, "hydra_uitest exited before opening its pipe");
            if (exited) break;
            const bool in_time = std::chrono::steady_clock::now() < deadline;
            CHECK_MESSAGE(in_time, "hydra_uitest never opened its pipe");
            if (!in_time) break;
            Sleep(50);
        }
        REQUIRE(pipe_.is_open());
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

// One --realapp-record run of the built helper.
hydra::app::ProgramOutput run_record(const std::string& repo, const std::wstring& commands,
                                     const std::wstring& shots) {
    return hydra::app::run_program(fs::path(HYDRA_MCP_EXE).wstring(),
                                   {L"--realapp-record", hydra_mcp::widen(repo), commands, shots});
}

// The last line of the real-app record file in `repo`'s git common dir,
// parsed, and how many lines the file holds. The file's name is the one the
// hooks' review_rules.py reads (kRealappFile in tools/hydra_mcp/main.cpp).
std::pair<json, std::size_t> last_record(const std::string& repo) {
    const std::string common =
        precheck::run_git(repo, {"rev-parse", "--path-format=absolute", "--git-common-dir"}).at(0);
    std::ifstream f(hydra::os_path(hydra::join_folder(common, "realapp.jsonl")), std::ios::binary);
    REQUIRE_MESSAGE(f.good(), "no realapp.jsonl in " << common);
    std::string line, last;
    std::size_t lines = 0;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        last = line;
        ++lines;
    }
    json rec = json::parse(last, nullptr, false);
    REQUIRE_MESSAGE(rec.is_object(), last);
    return {rec, lines};
}

// Hydra's reply to `line` in the test's own session, which must succeed. A
// failed line's text carries the test engine's log, whose frame numbers
// differ from one session to another, so it could not be compared.
json raw_ok(RawLive& raw, const std::string& line) {
    const json r = raw.send(line);
    REQUIRE_MESSAGE(r["ok"].get<bool>(), r.dump());
    return r;
}

// Start the helper's headless session, then scan the corpus in it and in
// `raw`. A headless session starts on an empty database, and an empty library
// draws no search box and no rows, so both sessions scan first, the way
// docs/agents/ui-testing.md's command file does. The first wait is for the
// scan the open itself asks for, which greys the button. A refused start or
// step fails the test (McpClient::call).
void start_and_scan(McpClient& mcp, RawLive& raw) {
    mcp.call("hydra_start", {{"mode", "headless"}});
    raw_ok(raw, "wait-idle");
    raw_ok(raw, "click Scan library");
    raw_ok(raw, "wait-idle");
    mcp.call("hydra_wait_idle");
    mcp.call("hydra_click", {{"ref", "Scan library"}});
    mcp.call("hydra_wait_idle");
}

// A failed step's reason: the first line of its text. The live channel puts
// the reason on a line of its own and the engine's log after it
// (live::fail_line, tests/ui/live_protocol.h); the log's frame numbers differ
// from one session to another, so two sessions' failures compare by this.
std::string reason_line(const std::string& text) { return text.substr(0, text.find('\n')); }

}  // namespace

TEST_CASE("hydra_mcp returns Hydra's text for open, text and stop as Hydra sent it") {
    McpClient mcp;
    RawLive raw("text");
    // Every step here succeeds, so each reply is compared whole.
    start_and_scan(mcp, raw);

    const json raw_open = raw_ok(raw, std::string("open ") + kSong);
    CHECK(mcp.call("hydra_open_song", {{"title", kSong}}) == raw_open["text"].get<std::string>());

    // Both screens settle before they are read.
    raw_ok(raw, "wait-idle");
    mcp.call("hydra_wait_idle");
    const json raw_text = raw_ok(raw, "text");
    CHECK(mcp.call("hydra_text") == raw_text["text"].get<std::string>());

    const json raw_filtered = raw_ok(raw, std::string("text | ") + kSong);
    CHECK(mcp.call("hydra_text", {{"contains", kSong}}) == raw_filtered["text"].get<std::string>());

    // A plain stop of a headless session is a clean exit.
    const std::string stopped = mcp.call("hydra_stop");
    CHECK_MESSAGE(stopped.find("exited with code 0") != std::string::npos, stopped);
}

// A step Hydra refused, or that ran out of time, comes back as an MCP error
// whose text is what Hydra sent; a hydra_run that stopped is an error too. A
// step that happened is still a success. A failure's text carries the
// engine's log after its reason, so two sessions' failures compare by their
// reasons (reason_line).
TEST_CASE("hydra_mcp marks a step that did not happen as an error, with Hydra's text") {
    McpClient mcp;
    RawLive raw("refused");
    // The library needs rows for the click guard to refuse.
    start_and_scan(mcp, raw);

    // A click Hydra refuses: a row's title with the search box empty.
    const json raw_click = raw.send(std::string("click ") + kSong);
    REQUIRE_MESSAGE(!raw_click["ok"].get<bool>(), raw_click.dump());
    const std::string click_reason = reason_line(raw_click["text"].get<std::string>());
    REQUIRE_FALSE(click_reason.empty());
    CHECK(reason_line(mcp.call_failed("hydra_click", {{"ref", kSong}})) == click_reason);

    // A click on a label nothing carries: the engine's own lookup fails it.
    // The raw session is not asked, so only the error mark is checked.
    CHECK_FALSE(mcp.call_failed("hydra_click", {{"ref", "hydra_mcp test: a label no widget carries"}}).empty());

    // A wait that runs out of its own timeout.
    const std::string never = "hydra_mcp test: text no screen holds";
    raw_ok(raw, "timeout 0.5");
    const json raw_wait = raw.send("wait-text " + never);
    REQUIRE_MESSAGE(!raw_wait["ok"].get<bool>(), raw_wait.dump());
    const std::string wait_reason = reason_line(raw_wait["text"].get<std::string>());
    REQUIRE_FALSE(wait_reason.empty());
    CHECK(reason_line(mcp.call_failed("hydra_wait_text", {{"text", never}, {"timeout", 0.5}})) ==
          wait_reason);

    // A run that stops at its second line never runs its third.
    const std::string ran =
        mcp.call_failed("hydra_run", {{"script", std::string("state\nclick ") + kSong + "\nstate"}});
    CHECK_MESSAGE(ran.find("stopped at line 2 of 3") != std::string::npos, ran);

    // Steps that happened are not errors.
    mcp.call("hydra_state");
    mcp.call("hydra_run", {{"script", "state"}});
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
    const std::string reply = mcp.call_failed("hydra_state");
    const double waited =std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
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

    json result;
    // doctest's checks may not fail on another thread, so the waiter only
    // stores what came back; the checks below read it.
    std::thread waiter([&] {
        try {
            result = mcp.raw_call("hydra_wait_text",
                                  {{"text", "hydra_mcp test: text no screen holds " + std::to_string(pid)}});
        } catch (...) {
            result = json{{"content", json::array({{{"text", "the hydra_wait_text call failed"}}})}};
        }
    });
    Sleep(2'000);
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    REQUIRE(h != nullptr);
    TerminateProcess(h, kill_code);
    CloseHandle(h);
    waiter.join();
    // The wait never ended: the step did not happen.
    CHECK_MESSAGE(result.value("isError", false), result.dump());
    const std::string reply = result["content"][0]["text"].get<std::string>();
    CHECK_MESSAGE(reply.find("exited with code " + std::to_string(kill_code)) != std::string::npos, reply);
    CHECK_MESSAGE(reply.find("call hydra_start") != std::string::npos, reply);
}

TEST_CASE("hydra_mcp says so when Hydra closes its pipe") {
    McpClient mcp;
    mcp.call("hydra_start", {{"mode", "headless"}});
    // quit is Hydra's: the live channel answers it, then closes the pipe and
    // the process exits. The helper passes it on without reading it.
    mcp.call("hydra_run", {{"script", "quit"}});
    const std::string reply = mcp.call_failed("hydra_state");
    CHECK_MESSAGE(reply.find("exited with code 0") != std::string::npos, reply);
    CHECK_MESSAGE(reply.find("call hydra_start") != std::string::npos, reply);
    // The session is gone: the next call starts nothing and says how to get
    // a new one.
    const std::string after = mcp.call_failed("hydra_state");
    CHECK_MESSAGE(after.find("call hydra_start") != std::string::npos, after);
}

// --realapp-record writes the record a window session writes when it stops,
// into the repo's git common dir, and prints the commit it names.
TEST_CASE("hydra_mcp --realapp-record writes a window session's record and prints its commit") {
    precheck_fixture::FixtureRepo repo("hydra_mcp_record", {{"a.txt", "one\n"}});
    const std::string head = precheck::run_git(repo.dir, {"rev-parse", "HEAD"}).at(0);
    const std::string tree = precheck::run_git(repo.dir, {"rev-parse", "HEAD^{tree}"}).at(0);

    const hydra::app::ProgramOutput clean = run_record(repo.dir, L"3", L"2");
    INFO("stderr: " << clean.err);
    CHECK(clean.exit_code == 0);
    // The commit is the only line on stdout.
    CHECK(clean.out == head + "\n");
    auto [rec, lines] = last_record(repo.dir);
    CHECK(lines == 1);
    // The record's fields, which the hooks' review_rules.py reads by name;
    // a window session's stop writes the same ones (write_realapp_record).
    std::vector<std::string> keys;
    for (auto it = rec.begin(); it != rec.end(); ++it) keys.push_back(it.key());
    std::vector<std::string> want{"commands", "commit", "dirty", "kind", "shots", "started", "stopped", "tree"};
    std::sort(keys.begin(), keys.end());
    CHECK(keys == want);
    CHECK(rec["kind"] == "realapp");
    CHECK(rec["commit"] == head);
    CHECK(rec["tree"] == tree);
    CHECK(rec["dirty"] == false);
    CHECK(rec["commands"] == 3);
    CHECK(rec["shots"] == 2);
    REQUIRE(rec["started"].is_string());
    REQUIRE(rec["stopped"].is_string());
    // Both stamps are the same local time format, so they sort as text.
    CHECK(rec["started"].get<std::string>() <= rec["stopped"].get<std::string>());

    // An untracked file makes the tree dirty, and the record says so; a
    // second record is appended, never written over the first.
    precheck_fixture::write_fixture_file(repo.dir, "untracked.txt", "two\n");
    const hydra::app::ProgramOutput dirty = run_record(repo.dir, L"0", L"0");
    INFO("stderr: " << dirty.err);
    CHECK(dirty.exit_code == 0);
    CHECK(dirty.out == head + "\n");
    auto [rec2, lines2] = last_record(repo.dir);
    CHECK(lines2 == 2);
    CHECK(rec2["dirty"] == true);
    CHECK(rec2["commit"] == head);
}

TEST_CASE("hydra_mcp --realapp-record fails with a message and prints no commit when it writes nothing") {
    // A folder outside any git repo has no git common dir to write into.
    const std::string plain = testtemp::temp_dir("hydra_mcp_record_no_git");
    fs::create_directories(hydra::os_path(plain));
    const hydra::app::ProgramOutput no_git = run_record(plain, L"1", L"1");
    CHECK(no_git.exit_code != 0);
    CHECK(no_git.out.empty());
    CHECK_FALSE(no_git.err.empty());
    testtemp::remove_dir(plain);

    // A count that is not a whole number is refused before anything is written.
    precheck_fixture::FixtureRepo repo("hydra_mcp_record_bad_count", {{"a.txt", "one\n"}});
    const hydra::app::ProgramOutput bad = run_record(repo.dir, L"three", L"0");
    CHECK(bad.exit_code != 0);
    CHECK(bad.out.empty());
    CHECK(bad.err.find("<commands>") != std::string::npos);
    const std::string common =
        precheck::run_git(repo.dir, {"rev-parse", "--path-format=absolute", "--git-common-dir"}).at(0);
    CHECK_FALSE(fs::exists(hydra::os_path(hydra::join_folder(common, "realapp.jsonl"))));
}

// One --snapshot run of the built helper.
hydra::app::ProgramOutput mcp_snapshot_run(const std::string& library, const std::string& dest) {
    return hydra::app::run_program(fs::path(HYDRA_MCP_EXE).wstring(),
                                   {L"--snapshot", hydra_mcp::widen(library), hydra_mcp::widen(dest)});
}

// The bytes of a file, or "" when it cannot be read.
std::string mcp_snapshot_bytes(const std::string& path) {
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

// A window session's snapshot copies Stage Tour's library and settings beside
// Clone Hero's, and names each copy to Hydra.exe with its seed flag, so the
// window reads copies of both libraries and never the user's files. Each file
// is written with its own bytes, so a copy of the wrong file shows. It fails if
// a Stage Tour file is left out of the snapshot, if its copy differs from the
// file, or if its flag is missing or names another path.
TEST_CASE("hydra_mcp --snapshot copies both libraries and names each copy with its seed flag") {
    const std::string lib = testtemp::temp_dir("hydra_mcp_snapshot_lib");
    const std::string dest = testtemp::temp_dir("hydra_mcp_snapshot_dest");
    fs::create_directories(hydra::os_path(lib));
    // No -wal beside a database, so each is copied as a plain file
    // (copy_database) and any bytes stand for it.
    const std::vector<std::pair<std::string, std::string>> files{
        {"hydra.db", "clone hero library"},
        {"hydra_settings.ini", "clone hero settings"},
        {"hydra_stagetour.db", "stage tour library"},
        {"hydra_stagetour_settings.ini", "stage tour settings"},
    };
    for (const auto& [name, bytes] : files) {
        std::ofstream f(hydra::os_path(hydra::join_folder(lib, name)), std::ios::binary);
        f << bytes;
    }

    const hydra::app::ProgramOutput out = mcp_snapshot_run(lib, dest);
    INFO("stderr: " << out.err);
    REQUIRE(out.exit_code == 0);
    std::vector<std::string> args;
    std::istringstream lines(out.out);
    for (std::string line; std::getline(lines, line);) args.push_back(line);
    // The flag Hydra.exe reads each file with (uitest::kSeedFlags).
    const std::vector<std::pair<std::string, std::string>> flags{
        {"--db", "hydra.db"},
        {"--ini", "hydra_settings.ini"},
        {"--stagetour-db", "hydra_stagetour.db"},
        {"--stagetour-ini", "hydra_stagetour_settings.ini"},
    };
    for (const auto& [flag, name] : flags) {
        CAPTURE(flag);
        const auto at = std::find(args.begin(), args.end(), flag);
        REQUIRE(at != args.end());
        REQUIRE(at + 1 != args.end());
        const std::string copy = *(at + 1);
        // The copy in dest, never the library's own file.
        std::error_code ec;
        CHECK(fs::equivalent(hydra::os_path(copy), hydra::os_path(hydra::join_folder(dest, name)), ec));
        CHECK(mcp_snapshot_bytes(copy) == mcp_snapshot_bytes(hydra::join_folder(lib, name)));
    }
    // No layout file in the library, so no --ui-ini.
    CHECK(std::find(args.begin(), args.end(), "--ui-ini") == args.end());
    testtemp::remove_dir(lib);
    testtemp::remove_dir(dest);
}

// A library with no Stage Tour files still takes a snapshot, and names no
// Stage Tour seed, so a machine with no Stage Tour library still starts a
// window session. It fails if a missing Stage Tour file refuses the snapshot
// or is named to Hydra.exe anyway.
TEST_CASE("hydra_mcp --snapshot of a library with no Stage Tour files names no Stage Tour seed") {
    const std::string lib = testtemp::temp_dir("hydra_mcp_snapshot_ch_only");
    const std::string dest = testtemp::temp_dir("hydra_mcp_snapshot_ch_only_dest");
    fs::create_directories(hydra::os_path(lib));
    {
        std::ofstream f(hydra::os_path(hydra::join_folder(lib, "hydra.db")), std::ios::binary);
        f << "clone hero library";
    }
    const hydra::app::ProgramOutput out = mcp_snapshot_run(lib, dest);
    INFO("stderr: " << out.err);
    REQUIRE(out.exit_code == 0);
    CHECK(out.out.find("--db\n") != std::string::npos);
    CHECK(out.out.find("--stagetour-") == std::string::npos);
    CHECK_FALSE(fs::exists(hydra::os_path(hydra::join_folder(dest, "hydra_stagetour.db"))));
    testtemp::remove_dir(lib);
    testtemp::remove_dir(dest);
}

TEST_CASE("hydra_audio_level with no session started measures nothing and says to start one") {
    McpClient mcp;
    // No hydra_start. The tool measures only a process a session started, so
    // it must neither start a session of its own (the command tools do) nor
    // answer with a level: either would change this reply.
    // It measured nothing, so the call is an error.
    CHECK(mcp.call_failed("hydra_audio_level", {{"seconds", 1}}) == "no session; call hydra_start");
}

TEST_CASE("hydra_audio_level refuses a call with no seconds: the time has no default") {
    McpClient mcp;
    const json r = mcp.request("tools/call", {{"name", "hydra_audio_level"}, {"arguments", json::object()}});
    REQUIRE_MESSAGE(r.contains("result"), r.dump());
    const json& result = r["result"];
    // A refused call, not an answer: a default time would give a reply here
    // (the no-session one, with no session started), and so would a level.
    CHECK_MESSAGE(result.value("isError", false), result.dump());
    CHECK(result["content"][0]["text"].get<std::string>() == "missing argument: seconds");

    // The schema Claude Code reads says the same: seconds is required and
    // carries no default.
    const json listed = mcp.request("tools/list", json::object());
    REQUIRE_MESSAGE(listed.contains("result"), listed.dump());
    const json* schema = nullptr;
    for (const json& tool : listed.at("result").at("tools"))
        if (tool.at("name") == "hydra_audio_level") schema = &tool.at("inputSchema");
    REQUIRE_MESSAGE(schema != nullptr, listed.dump());
    REQUIRE_MESSAGE(schema->contains("required"), schema->dump());
    const json& required = schema->at("required");
    CHECK(std::find(required.begin(), required.end(), "seconds") != required.end());
    CHECK_FALSE(schema->at("properties").at("seconds").contains("default"));
}
