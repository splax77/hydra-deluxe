// Tests of ch_mcp.exe, the Clone Hero front, and of wait_capped (waits.h).
//
// The front cases start the real ch_mcp.exe with the real ch_host.exe as its
// worker, and speak MCP to it over pipes as Claude Code does. No case starts
// Clone Hero. Every cap a case waits on is read by name from
// tools/ch_host/run_limits.json.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "json.hpp"
#include "waits.h"

using nlohmann::json;
using ch_host::Cap;
using ch_host::read_cap;
using ch_host::Waker;
using ch_host::wait_capped;

namespace {

// The number `name` as run_limits.json writes it, read by the test itself, so
// a case checks read_cap and the reply against the file and not against
// read_cap's own answer.
double file_seconds(const char* name) {
    const json doc = json::parse(hydra::read_file_text(CH_RUN_LIMITS_JSON));
    return doc.at("limits").at(name).at("value").get<double>();
}

Cap limit(const char* name) { return read_cap(CH_RUN_LIMITS_JSON, name); }

// ch_mcp.exe as Claude Code runs it, with ch_host.exe as its worker, and a
// reader of its replies.
class Front {
public:
    Front() {
        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE in_read = nullptr, out_write = nullptr, out_read = nullptr;
        REQUIRE(CreatePipe(&in_read, &in_, &sa, 0));
        REQUIRE(CreatePipe(&out_read, &out_write, &sa, 0));
        SetHandleInformation(in_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
        HANDLE err = nullptr;
        const HANDLE self = GetCurrentProcess();
        DuplicateHandle(self, GetStdHandle(STD_ERROR_HANDLE), self, &err, 0, TRUE, DUPLICATE_SAME_ACCESS);
        hydra::app::ChildStdio stdio{in_read, out_write, err};
        process_ = static_cast<HANDLE>(hydra::app::start_child_process(
            hydra::win32_path(std::string(CH_MCP_EXE)), {L"--", hydra::win32_path(std::string(CH_HOST_EXE))},
            &stdio));
        CloseHandle(in_read);
        CloseHandle(out_write);
        if (err) CloseHandle(err);
        state_ = std::make_shared<State>();
        reader_ = std::thread([out_read, state = state_] {
            std::string buf;
            char chunk[65536];
            for (;;) {
                DWORD got = 0;
                if (!ReadFile(out_read, chunk, static_cast<DWORD>(sizeof chunk), &got, nullptr) || got == 0) break;
                buf.append(chunk, got);
                for (size_t end = buf.find('\n'); end != std::string::npos; end = buf.find('\n')) {
                    std::string line = buf.substr(0, end);
                    buf.erase(0, end + 1);
                    {
                        std::lock_guard<std::mutex> hold(state->lock);
                        state->lines.push_back(std::move(line));
                    }
                    state->waker.wake();
                }
            }
            CloseHandle(out_read);
            {
                std::lock_guard<std::mutex> hold(state->lock);
                state->closed = true;
            }
            state->waker.wake();
        });
    }

    ~Front() {
        if (in_) CloseHandle(in_);
        // The front's own exit gives its worker FRONT_EXIT_CAP_S.
        const Cap cap = limit("FRONT_EXIT_CAP_S");
        const auto exited = [this] { return WaitForSingleObject(process_, 0) == WAIT_OBJECT_0; };
        if (wait_capped(cap, exited, nullptr, &poll_).capped()) TerminateProcess(process_, 1);
        if (reader_.joinable()) reader_.join();
        CloseHandle(process_);
    }

    void send(const json& message) {
        const std::string line = message.dump() + "\n";
        DWORD wrote = 0;
        REQUIRE(WriteFile(in_, line.data(), static_cast<DWORD>(line.size()), &wrote, nullptr));
        REQUIRE(wrote == line.size());
    }

    // The reply to request `id`. A reload with nothing open waits at most
    // WORKER_EXIT_CAP_S for the open check and the stop, then
    // WORKER_START_CAP_S for the start and again for the new worker's open
    // check; FRONT_EXIT_CAP_S is the one cap in run_limits.json that holds
    // them all, so a reply wait uses it.
    json reply(long long id) {
        const Cap cap = limit("FRONT_EXIT_CAP_S");
        std::optional<json> found;
        const auto ready = [&] {
            std::lock_guard<std::mutex> hold(state_->lock);
            while (!state_->lines.empty()) {
                json m = json::parse(state_->lines.front(), nullptr, false);
                state_->lines.pop_front();
                if (m.is_object() && m.contains("id") && m["id"] == id) found = std::move(m);
            }
            return found.has_value() || state_->closed;
        };
        const ch_host::WaitResult r = wait_capped(cap, ready, &state_->waker);
        REQUIRE_MESSAGE(!r.capped(), r.cap_line());
        REQUIRE_MESSAGE(found.has_value(), "ch_mcp closed its output before it replied");
        return *found;
    }

    json request(const std::string& method, const json& params) {
        const long long id = next_id_++;
        send({{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}});
        return reply(id);
    }

    void initialize() {
        const json hello = request("initialize", {{"protocolVersion", "2025-06-18"},
                                                  {"capabilities", json::object()},
                                                  {"clientInfo", {{"name", "test_front"}, {"version", "1"}}}});
        REQUIRE(hello.contains("result"));
        send({{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}});
    }

    // A tool call's text and whether it failed.
    std::pair<std::string, bool> call(const std::string& tool, const json& arguments) {
        const json m = request("tools/call", {{"name", tool}, {"arguments", arguments}});
        REQUIRE(m.contains("result"));
        std::string text;
        for (const json& block : m["result"]["content"]) text += block.value("text", std::string());
        return {text, m["result"].value("isError", false)};
    }

private:
    struct State {
        std::mutex lock;
        std::deque<std::string> lines;
        bool closed = false;
        Waker waker;
    };
    HANDLE in_ = nullptr;
    HANDLE process_ = nullptr;
    std::shared_ptr<State> state_;
    std::thread reader_;
    long long next_id_ = 1;
    Cap poll_ = limit("FRONT_POLL_S");
};

// The two pids in a reload's reply, as its first line writes them.
std::pair<unsigned long, unsigned long> reload_pids(const std::string& text) {
    std::smatch m;
    const std::regex pids(R"(pid (\d+) stopped, pid (\d+) started)");
    REQUIRE_MESSAGE(std::regex_search(text, m, pids), text);
    return {std::stoul(m[1]), std::stoul(m[2])};
}

}  // namespace

TEST_CASE("wait_capped: a condition already true returns at once, with no wait") {
    const Cap cap = limit("WORKER_EXIT_CAP_S");
    int asked = 0;
    const ch_host::WaitResult r = wait_capped(cap, [&] { ++asked; return true; });
    CHECK_FALSE(r.capped());
    CHECK(asked == 1);
    CHECK_FALSE(r.woken);
    CHECK(r.cap_line().empty());
    CHECK(r.waited_s < cap.seconds);
}

TEST_CASE("wait_capped: a condition that never holds ends at the cap, and the reply names the cap") {
    const Cap cap = limit("FRONT_POLL_S");
    CHECK(cap.name == "FRONT_POLL_S");
    CHECK(cap.seconds == file_seconds("FRONT_POLL_S"));
    const ch_host::WaitResult r = wait_capped(cap, [] { return false; });
    CHECK(r.capped());
    CHECK(r.waited_s >= cap.seconds);
    CHECK(r.cap.seconds == file_seconds("FRONT_POLL_S"));
    CHECK(r.cap_line().find("FRONT_POLL_S") != std::string::npos);
    // The line names the value: the value's own text, as a reply prints a
    // number, sits inside it.
    char shown[32];
    std::snprintf(shown, sizeof shown, "%g", file_seconds("FRONT_POLL_S"));
    CHECK(r.cap_line().find(shown) != std::string::npos);
}

TEST_CASE("wait_capped: a wake ends the wait as soon as the condition holds") {
    const Cap cap = limit("WORKER_EXIT_CAP_S");
    Waker waker;
    std::atomic<bool> flag{false};
    std::thread setter([&] {
        flag = true;
        waker.wake();
    });
    const ch_host::WaitResult r = wait_capped(cap, [&] { return flag.load(); }, &waker);
    setter.join();
    CHECK_FALSE(r.capped());
    // Without a poll, only the wake or the cap can end it, and the cap did not.
    CHECK(r.waited_s < cap.seconds);
}

TEST_CASE("wait_capped: a name run_limits.json does not hold is refused, naming it") {
    CHECK_THROWS_WITH_AS(read_cap(CH_RUN_LIMITS_JSON, "NO_SUCH_CAP_S"),
                         doctest::Contains("NO_SUCH_CAP_S"), std::runtime_error);
}

TEST_CASE("ch_reload: swaps in a fresh worker, twice") {
    Front front;
    front.initialize();
    const auto [first_text, first_failed] = front.call("ch_reload", json::object());
    REQUIRE_MESSAGE(!first_failed, first_text);
    const auto [old_pid, new_pid] = reload_pids(first_text);
    CHECK(old_pid != new_pid);
    CHECK(first_text.find("removed: none") != std::string::npos);
    CHECK(first_text.find("added: none") != std::string::npos);

    // The fresh worker answers, and a second reload replaces it in turn.
    const auto [items, items_failed] = front.call("ch_call", {{"tool", "ch_open_items"}, {"args", json::object()}});
    CHECK_FALSE(items_failed);
    CHECK(items == "nothing open");
    const auto [second_text, second_failed] = front.call("ch_reload", json::object());
    REQUIRE_MESSAGE(!second_failed, second_text);
    const auto [again_old, again_new] = reload_pids(second_text);
    CHECK(again_old == new_pid);
    CHECK(again_new != new_pid);
    CHECK(again_new != old_pid);
}

TEST_CASE("ch_call: refuses a tool the worker does not hold, and its own two names") {
    Front front;
    front.initialize();
    const auto [missing, missing_failed] = front.call("ch_call", {{"tool", "ch_no_such_tool"}, {"args", json::object()}});
    CHECK(missing_failed);
    CHECK(missing.find("ch_no_such_tool") != std::string::npos);
    CHECK(missing.find("ch_open_items") != std::string::npos);
    const auto [self, self_failed] = front.call("ch_call", {{"tool", "ch_reload"}, {"args", json::object()}});
    CHECK(self_failed);
    const auto [shape, shape_failed] = front.call("ch_call", {{"tool", "ch_open_items"}});
    CHECK(shape_failed);
}
