// Tests of the Frida session (session.h) and the agent build stamp
// (agent_stamp.h), the cases "Where each Python case goes" in the CH1 plan
// gives H0. Each case runs through the real frida-core on a child copy of
// this test exe, with a small agent the test writes and loads into it. The
// agents send messages kept from real runs under testdata/ch_runs; a script
// the test loads is input for the real code, never a stand-in for Frida.

#include <frida-core.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "agent_stamp.h"
#include "app/launch_program.h"
#include "core/winstr.h"
#include "doctest.h"
#include "json.hpp"
#include "session.h"
#include "waits.h"

namespace fs = std::filesystem;
using nlohmann::json;
using namespace ch_host;

namespace {

// The environment variable that turns this exe into the child the cases
// attach to, and the test case the child runs.
constexpr const wchar_t* kChildEnv = L"CH_HOST_SESSION_CHILD";
constexpr const char* kChildCase = "ch_host session child";
constexpr const char* kReadyLine = "ch_host session child ready\n";
// The child copy's own file name, so attaching by name finds the child and
// never this exe.
constexpr const wchar_t* kChildExeName = L"ch_host_session_child.exe";

// The cap in frida_attach.py's usage line (`--cap 93`): a run that is meant
// to end on its own gets this long, and no case waits on it.
const Cap kRunCap{"RUN_CAP_S", 93.0};
// A cap short enough that the real wait reaches it at once; frida_attach's
// command line takes any cap above 0.
const Cap kShortCap{"SHORT_CAP_S", 0.05};

// Paths are UTF-8 text here; hydra::os_path turns one into a path every
// std::filesystem call and file stream accepts.
using hydra::join_folder;
using hydra::os_path;

// The repo the test was built from: three folders up from its
// tools/ch_host/run_limits.json.
std::string source_repo() {
    return hydra::parent_folder(hydra::parent_folder(hydra::parent_folder(CH_RUN_LIMITS_JSON)));
}

std::string real_agent_file(const char* name) {
    return join_folder(join_folder(join_folder(source_repo(), "tools"), "ch_mcp"), join_folder("agent", name));
}

Cap limit(const char* name) { return read_cap(CH_RUN_LIMITS_JSON, name); }

std::string utf8(const fs::path& p) { return hydra::wide_to_utf8(p.wstring()); }

// The messages in testdata/ch_runs/<run>/<name>, one JSON line each, as the
// agent's log kept them.
std::vector<json> recorded(const char* run, const char* name) {
    const std::string text = hydra::read_file_text(
        join_folder(join_folder(join_folder(join_folder(source_repo(), "testdata"), "ch_runs"), run), name));
    std::vector<json> out;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        if (line.find_first_not_of(" \r\t") != std::string::npos) out.push_back(json::parse(line));
        at = end + 1;
    }
    return out;
}

std::vector<json> read_log(const std::string& path) {
    std::vector<json> out;
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    for (std::string line; std::getline(f, line);)
        if (!line.empty()) out.push_back(json::parse(line));
    return out;
}

std::vector<json> payloads_of(const std::vector<json>& messages) {
    std::vector<json> out;
    for (const json& m : messages)
        if (m.value("type", "") == "send") out.push_back(m["payload"]);
    return out;
}

// A fresh folder for one case's agent and log.
std::string case_folder(const std::string& name) {
    const std::string dir =
        join_folder(join_folder(utf8(fs::temp_directory_path()), "ch_host_session_tests"), name);
    std::error_code ec;
    fs::remove_all(os_path(dir), ec);
    fs::create_directories(os_path(dir));
    return dir;
}

void write_session_text(const std::string& path, const std::string& text) {
    std::ofstream f(os_path(path), std::ios::binary | std::ios::trunc);
    f << text;
}

bool session_file_there(const std::string& path) { return hydra::file_exists_utf8(path); }

// A built agent `name` in `folder`, as frida-compile lays one out: the real
// package.json beside it, a `<name>.ts` source, and a bundle holding
// `module_text` and a source map naming that source and one package file.
// Its stamp is written by the real write_stamp. Returns the `.js` path.
std::string built_agent(const std::string& folder, const std::string& name, const std::string& module_text) {
    write_session_text(join_folder(folder, "package.json"), hydra::read_file_text(real_agent_file("package.json")));
    write_session_text(join_folder(folder, name + ".ts"), "// " + name + "\n");
    const std::string map =
        json{{"version", 3}, {"sources", {"node_modules/frida-il2cpp-bridge/dist/index.ts", name + ".ts"}},
             {"names", json::array()}, {"mappings", ""}}
            .dump();
    const std::string js_name = "/" + name + ".js";
    const std::string bundle = "\xF0\x9F\x93\xA6\n" + std::to_string(module_text.size()) + " " + js_name + "\n" +
                               std::to_string(map.size()) + " " + js_name + ".map\n" + "\xE2\x9C\x84\n" +
                               module_text + "\n\xE2\x9C\x84\n" + map;
    const std::string js = join_folder(folder, name + ".js");
    write_session_text(js, bundle);
    write_stamp(js);
    return js;
}

// The run agent: on its start message it sends `kept` in order (a `send`
// as its payload, an `error` by throwing the kept error's text, which Frida
// reports as a script error) and then `after`, as the same kinds.
std::string replay_module(const std::vector<json>& kept, bool echo_start = false) {
    return "const kept = " + json(kept).dump() + ";\n"
           "const echoStart = " + (echo_start ? "true" : "false") + ";\n"
           "recv('start', (m) => {\n"
           "  if (echoStart) { send({ done: true, start: m }); return; }\n"
           "  for (const k of kept) {\n"
           "    if (k.type === 'send') send(k.payload);\n"
           "    else throw new Error(String(k.description).replace(/^Error: /, ''));\n"
           "  }\n"
           "});\n";
}

// The live agent: answers each request with the next entry of `replies`. An
// object goes back carrying the request's id; null sends nothing; a list is
// sent entry by entry as written ({"throw": text} throws, {"payload": p,
// "data": [bytes]} sends p with those bytes). Past the list's end it sends
// nothing. {"pid": true} answers with the process id.
std::string reply_module(const std::vector<json>& replies) {
    return "const replies = " + json(replies).dump() + ";\n"
           "let next = 0;\n"
           "function onMessage(m) {\n"
           "  recv(onMessage);\n"
           "  const r = next < replies.length ? replies[next++] : null;\n"
           "  if (r === null) return;\n"
           "  if (Array.isArray(r)) {\n"
           "    for (const x of r) {\n"
           "      if (x.throw !== undefined) throw new Error(x.throw);\n"
           "      if (x.data !== undefined) send(x.payload, new Uint8Array(x.data).buffer);\n"
           "      else send(x);\n"
           "    }\n"
           "    return;\n"
           "  }\n"
           "  const reply = r.pid === true ? { pid: Process.id } : Object.assign({}, r);\n"
           "  reply.id = m.id;\n"
           "  send(reply);\n"
           "}\n"
           "recv(onMessage);\n";
}

// A child copy of this exe, started with kChildEnv set, attached to by pid
// or by kChildExeName. It ends when its stdin closes.
class Child {
public:
    Child() {
        const std::string self = hydra::exe_path_utf8();
        exe_ = join_folder(hydra::parent_folder(self), hydra::wide_to_utf8(kChildExeName));
        std::error_code ec;
        fs::copy_file(os_path(self), os_path(exe_), fs::copy_options::overwrite_existing, ec);
        REQUIRE_MESSAGE(session_file_there(exe_), (std::string("copying the test exe to ") + exe_ + " failed"));

        SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE in_read = nullptr, out_write = nullptr;
        REQUIRE(CreatePipe(&in_read, &in_write_, &inherit, 0));
        REQUIRE(CreatePipe(&out_read_, &out_write, &inherit, 0));
        SetHandleInformation(in_write_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_read_, HANDLE_FLAG_INHERIT, 0);
        hydra::app::ChildStdio stdio{in_read, out_write, out_write};
        SetEnvironmentVariableW(kChildEnv, L"1");
        try {
            process_ = static_cast<HANDLE>(hydra::app::start_child_process(
                hydra::win32_path(exe_), {L"--test-case=" + hydra::utf8_to_wide(kChildCase)}, &stdio));
        } catch (...) {
            process_ = nullptr;
        }
        SetEnvironmentVariableW(kChildEnv, nullptr);
        CloseHandle(in_read);
        CloseHandle(out_write);
        REQUIRE_MESSAGE(process_ != nullptr, "the child copy did not start");
        pid_ = GetProcessId(process_);
        reader_ = std::thread([this] { read_output(); });
        // How long a new child gets to say it is ready: the cap a new worker
        // gets to answer, the nearest process start run_limits.json holds.
        const WaitResult ready = wait_capped(limit("WORKER_START_CAP_S"), [this] { return said_ready(); }, &woken_);
        REQUIRE_MESSAGE(!ready.capped(), (std::string("the child never said it was ready: ") + ready.cap_line()));
    }

    ~Child() {
        CloseHandle(in_write_);  // the child's cue to exit
        wait_capped(limit("WORKER_EXIT_CAP_S"), [this] { return output_ended(); }, &woken_);
        if (WaitForSingleObject(process_, 0) != WAIT_OBJECT_0) TerminateProcess(process_, 1);
        reader_.join();
        CloseHandle(out_read_);
        CloseHandle(process_);
    }

    std::uint32_t pid() const { return pid_; }
    std::string name() const { return hydra::wide_to_utf8(kChildExeName); }
    HANDLE process() const { return process_; }

private:
    void read_output() {
        char buf[256];
        DWORD got = 0;
        while (ReadFile(out_read_, buf, sizeof buf, &got, nullptr) && got != 0) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                output_.append(buf, got);
            }
            woken_.wake();
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ended_ = true;
        }
        woken_.wake();
    }
    bool said_ready() {
        std::lock_guard<std::mutex> lock(mutex_);
        return output_.find(kReadyLine) != std::string::npos || ended_;
    }
    bool output_ended() {
        std::lock_guard<std::mutex> lock(mutex_);
        return ended_;
    }

    std::string exe_;
    HANDLE process_ = nullptr;
    HANDLE in_write_ = nullptr;
    HANDLE out_read_ = nullptr;
    std::uint32_t pid_ = 0;
    std::thread reader_;
    std::mutex mutex_;
    std::string output_;
    bool ended_ = false;
    Waker woken_;
};

struct Lines {
    std::mutex mutex;
    std::vector<std::string> lines;
    OutLine sink() {
        return [this](const std::string& line) {
            std::lock_guard<std::mutex> lock(mutex);
            lines.push_back(line);
        };
    }
};

bool line_holds(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

LiveSessionOptions live_options(const std::string& agent, const std::string& log, const Child& child, Lines& out) {
    LiveSessionOptions o;
    o.agent_path = agent;
    o.log_path = log;
    o.target.pid = child.pid();
    o.log_writer_cap = limit("LOG_WRITER_CAP_S");
    o.out = out.sink();
    return o;
}

}  // namespace

// The child's side: say ready, then wait until the parent closes stdin. In
// an ordinary run, with no kChildEnv, it does nothing.
TEST_CASE("ch_host session child") {
    if (GetEnvironmentVariableW(kChildEnv, nullptr, 0) == 0) return;
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), kReadyLine, static_cast<DWORD>(std::strlen(kReadyLine)), &written,
              nullptr);
    char ch = 0;
    DWORD got = 0;
    while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), &ch, 1, &got, nullptr) && got != 0) {
    }
}

// ---- DetachTest ------------------------------------------------------------

TEST_CASE("run_agent detaches after a normal end") {
    // A real trace agent run: one status message, then its done message.
    const std::vector<json> msgs = recorded("2026-10-28-l3", "trace-ew-count.jsonl");
    REQUIRE(msgs.size() == 2);
    CHECK_FALSE(ends_run(msgs[0]["payload"]).has_value());
    CHECK(ends_run(msgs[1]["payload"]) == EndReason::done);
    Child child;
    const std::string dir = case_folder("normal_end");
    const std::string agent = built_agent(dir, "trace", replay_module(msgs));
    const std::string log = join_folder(dir, "out.jsonl");
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run, log, json::object(), out.sink());
    CHECK(r.reason == EndReason::done);
    CHECK_FALSE(r.error.has_value());
    CHECK(r.payloads == payloads_of(msgs));
    // The log keeps every message the agent sent, in order.
    CHECK(read_log(log) == msgs);
    CHECK(out.lines.empty());
    // Detached: the child is still running, and a new attach to it works.
    CHECK(WaitForSingleObject(child.process(), 0) == WAIT_TIMEOUT);
}

TEST_CASE("run_agent posts the start message with the cap and the agent's own settings") {
    Child child;
    const std::string dir = case_folder("start_message");
    const std::string agent = built_agent(dir, "clock", replay_module({}, true));
    Lines out;
    const json settings = {{"every_ms", 250}, {"type", "not this"}, {"cap_s", -1}};
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run, join_folder(dir, "out.jsonl"),
                                  settings, out.sink());
    REQUIRE(r.reason == EndReason::done);
    REQUIRE(r.payloads.size() == 1);
    // The agent's own setting rides along; type and cap_s are the runner's.
    const json start = r.payloads[0]["start"];
    CHECK(start["every_ms"] == 250);
    CHECK(start["type"] == "start");
    CHECK(start["cap_s"] == kRunCap.seconds);
}

TEST_CASE("run_agent detaches after the cap") {
    // One real clock sample; a sample ends no run, so the wait runs to the cap.
    const std::vector<json> first = {recorded("2026-10-28-l2", "clock.jsonl").at(0)};
    Child child;
    const std::string dir = case_folder("cap");
    const std::string agent = built_agent(dir, "clock", replay_module(first));
    const std::string log = join_folder(dir, "out.jsonl");
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kShortCap, ends_run, log, json::object(), out.sink());
    CHECK(r.reason == EndReason::cap);
    CHECK_FALSE(r.error.has_value());
    // The sample may come before or after so short a cap; whatever came is
    // both counted and logged.
    CHECK(payloads_of(read_log(log)) == r.payloads);
    // One line, naming the cap that passed and how many messages came.
    REQUIRE(out.lines.size() == 1);
    CHECK(line_holds(out.lines[0], kShortCap.name));
    CHECK(line_holds(out.lines[0], "; " + std::to_string(r.payloads.size()) + " message"));
}

TEST_CASE("run_agent attaches by process name") {
    Child child;
    const std::string dir = case_folder("by_name");
    const std::string agent = built_agent(dir, "state", reply_module({}) + "send({ done: true, pid: Process.id });\n");
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{child.name(), std::nullopt}, kRunCap, ends_run,
                                  join_folder(dir, "out.jsonl"), json::object(), out.sink());
    REQUIRE(r.reason == EndReason::done);
    REQUIRE(r.payloads.size() == 1);
    CHECK(r.payloads[0]["pid"] == child.pid());
}

// ---- EndTest -----------------------------------------------------------------

TEST_CASE("an agent error ends the run and is kept") {
    // A real kit agent's error reply, then a real clock sample after it.
    const std::vector<json> error_msgs = recorded("2026-10-31-ls-d1a-run2", "kit-1.jsonl");
    std::vector<json> kept = error_msgs;
    kept.push_back(recorded("2026-10-28-l2", "clock.jsonl").at(0));
    Child child;
    const std::string dir = case_folder("agent_error");
    const std::string agent = built_agent(dir, "kit", replay_module(kept));
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run, join_folder(dir, "out.jsonl"),
                                  json::object(), out.sink());
    CHECK(r.reason == EndReason::agent_error);
    // The agent's own error text is kept, and the later sample does not
    // replace it.
    REQUIRE(r.error.has_value());
    CHECK(*r.error == error_msgs[0]["payload"]["error"].get<std::string>());
}

TEST_CASE("a script exception ends the run") {
    // A real script error: the kit agent's JavaScript threw inside the game.
    const std::vector<json> thrown = recorded("2026-10-31-ls-d1a-run1", "kit-1.jsonl");
    Child child;
    const std::string dir = case_folder("script_error");
    const std::string agent = built_agent(dir, "kit", replay_module(thrown));
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run, join_folder(dir, "out.jsonl"),
                                  json::object(), out.sink());
    CHECK(r.reason == EndReason::script_error);
    REQUIRE(r.error.has_value());
    CHECK(*r.error == thrown[0]["description"].get<std::string>());
    CHECK(r.payloads.empty());
}

TEST_CASE("no message is written after the run ends") {
    // A real trace run that ends on its done message.
    const std::vector<json> msgs = recorded("2026-10-28-l3", "trace-ew-count.jsonl");
    Child child;
    const std::string dir = case_folder("after_end");
    const std::string agent = built_agent(dir, "trace", replay_module(msgs));
    const std::string log = join_folder(dir, "out.jsonl");
    Lines out;
    const RunResult r = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run, log, json::object(), out.sink());
    REQUIRE(r.reason == EndReason::done);
    const auto size = hydra::file_size_bytes(log);
    // The run is over and detached: a second run on the same child writes
    // its own log, and the first log has not grown.
    const RunResult again = run_agent(agent, AttachTarget{"", child.pid()}, kRunCap, ends_run,
                                      join_folder(dir, "out2.jsonl"), json::object(), out.sink());
    CHECK(again.reason == EndReason::done);
    CHECK(hydra::file_size_bytes(log) == size);
    CHECK(read_log(log) == msgs);
}

// ---- DefaultWaitTest's session side ------------------------------------------

TEST_CASE("a live read returns as soon as the reply comes, far inside its cap") {
    Child child;
    const std::string dir = case_folder("wakes");
    const json state = {{"found", true}, {"songTime", 3.5}};
    const std::string agent = built_agent(dir, "state", reply_module({state}));
    Lines out;
    LiveSession s(live_options(agent, join_folder(dir, "out.jsonl"), child, out));
    const auto began = std::chrono::steady_clock::now();
    CHECK(s.start(kRunCap) == state);
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    CHECK(took < kRunCap.seconds);
}

// ---- AgentRefusalTest ----------------------------------------------------------

TEST_CASE("a stale or missing agent is refused before attaching") {
    // A copy of a real agent source, built, stamped, then edited.
    const std::string dir = case_folder("refusal");
    const std::string agent = built_agent(dir, "clock", replay_module({}, true));
    write_session_text(join_folder(dir, "clock.ts"), hydra::read_file_text(real_agent_file("clock.ts")));
    write_stamp(agent);
    CHECK_FALSE(check_agent(agent).has_value());
    {
        std::ofstream f(os_path(join_folder(dir, "clock.ts")), std::ios::binary | std::ios::app);
        f << "// an edit after the build\n";
    }
    const std::optional<std::string> stale = check_agent(agent);
    REQUIRE(stale.has_value());
    CHECK(line_holds(*stale, "clock.ts"));
    CHECK(line_holds(*stale, "npm run"));

    // The refusal comes before any attach: no pid is given and no process
    // runs by that name, so a run that tried to attach would end not running.
    const std::string log = join_folder(dir, "out.jsonl");
    const AttachTarget nowhere{"no process has this name.exe", std::nullopt};
    Lines out;
    const RunResult r = run_agent(agent, nowhere, kRunCap, ends_run, log, json::object(), out.sink());
    CHECK(r.reason == EndReason::refused_agent);
    CHECK(out.lines == std::vector<std::string>{*stale});
    CHECK_FALSE(fs::exists(hydra::os_path(log)));

    LiveSessionOptions o;
    o.agent_path = agent;
    o.log_path = log;
    o.target = nowhere;
    o.log_writer_cap = limit("LOG_WRITER_CAP_S");
    LiveSession live(o);
    try {
        live.start(kRunCap);
        FAIL("a stale agent started");
    } catch (const AttachFailed& e) {
        CHECK(e.reason() == EndReason::refused_agent);
        CHECK(std::string(e.what()) == *stale);
    }
    CHECK_FALSE(fs::exists(hydra::os_path(log)));

    fs::remove(os_path(agent));
    const std::optional<std::string> missing = check_agent(agent);
    REQUIRE(missing.has_value());
    CHECK(*missing != *stale);
    CHECK(line_holds(*missing, agent));
    Lines out2;
    CHECK(run_agent(agent, nowhere, kRunCap, ends_run, log, json::object(), out2.sink()).reason ==
          EndReason::refused_agent);
    CHECK(out2.lines == std::vector<std::string>{*missing});
    CHECK_FALSE(fs::exists(hydra::os_path(log)));
}

// ---- LiveAgentTest -------------------------------------------------------------

namespace {

// What state.ts sends, by the field names it reads.
const json kState = {{"found", true},         {"instances", 1},      {"destroyed", 0},
                     {"songTime", 3.5},       {"isPaused", false},   {"isSongOver", false},
                     {"isSongPlaying", true}, {"songLoaded", true}};
const json kMenu = {{"found", false}, {"reason", "no live GameManager"}, {"destroyed", 0}};

struct Live {
    Child child;
    std::string dir;
    std::string agent;
    std::string log;
    Lines out;
    std::unique_ptr<LiveSession> session;

    Live(const std::string& name, const std::vector<json>& replies) {
        dir = case_folder(name);
        agent = built_agent(dir, "state", reply_module(replies));
        log = join_folder(dir, "out.jsonl");
        session = std::make_unique<LiveSession>(live_options(agent, log, child, out));
    }
    // The log, read after detach (which waits for the writer).
    std::vector<json> logged() {
        session->detach();
        return read_log(log);
    }
};

json with_id(json payload, int id) {
    payload["id"] = id;
    return payload;
}

json sent(const json& payload) { return {{"type", "send"}, {"payload", payload}}; }

}  // namespace

TEST_CASE("start posts a read and returns its reply") {
    Live t("start", {kState});
    CHECK(t.session->start(kRunCap) == kState);
    CHECK(t.session->alive());
    CHECK(t.logged() == std::vector<json>{sent(with_id(kState, 1))});
}

TEST_CASE("a payload with no id goes to the listener and the log") {
    const json event = {{"event", "press"}, {"pad", 1}};
    // The event comes before the reply to read 2, so it has arrived by the
    // time that read returns.
    Live t("listener", {kState, json::array({event, with_id(kMenu, 2)})});
    std::mutex m;
    std::vector<json> heard;
    t.session->listen([&](const json& p, const std::vector<std::uint8_t>*) {
        std::lock_guard<std::mutex> lock(m);
        heard.push_back(p);
    });
    t.session->start(kRunCap);
    CHECK(t.session->read(kRunCap) == kMenu);
    const std::vector<json> log = t.logged();
    {
        std::lock_guard<std::mutex> lock(m);
        CHECK(heard == std::vector<json>{event});
    }
    CHECK(log == std::vector<json>{sent(with_id(kState, 1)), sent(event), sent(with_id(kMenu, 2))});
}

TEST_CASE("binary data reaches the listener beside its payload but not the log") {
    const json event = {{"event", "frame"}};
    Live t("binary", {kState, json::array({json{{"payload", event}, {"data", {1, 2, 255}}}, with_id(kMenu, 2)})});
    std::mutex m;
    std::vector<std::uint8_t> bytes;
    t.session->listen([&](const json&, const std::vector<std::uint8_t>* data) {
        std::lock_guard<std::mutex> lock(m);
        if (data) bytes = *data;
    });
    t.session->start(kRunCap);
    CHECK(t.session->read(kRunCap) == kMenu);
    const std::vector<json> log = t.logged();
    {
        std::lock_guard<std::mutex> lock(m);
        CHECK(bytes == std::vector<std::uint8_t>{1, 2, 255});
    }
    REQUIRE(log.size() == 3);
    CHECK_FALSE(log[1].contains("data"));
    CHECK(log[1]["payload"] == event);
}

TEST_CASE("start with no first reply fails on the cap and detaches") {
    Live t("no_first", {nullptr});
    try {
        t.session->start(kShortCap);
        FAIL("start returned");
    } catch (const AttachFailed& e) {
        CHECK(e.reason() == EndReason::cap);
        CHECK(line_holds(e.what(), kShortCap.name));
        CHECK(line_holds(e.what(), "detached"));
    }
    CHECK_FALSE(t.session->alive());
    CHECK(line_holds(t.session->detach(), "already detached"));
}

TEST_CASE("read returns the next reply and the log holds it") {
    Live t("read", {kMenu, kState});
    t.session->start(kRunCap);
    CHECK(t.session->read(kRunCap) == kState);
    CHECK(t.logged() == std::vector<json>{sent(with_id(kMenu, 1)), sent(with_id(kState, 2))});
}

TEST_CASE("a read with no reply names the cap") {
    Live t("read_cap", {kState, nullptr});
    t.session->start(kRunCap);
    try {
        t.session->read(kShortCap);
        FAIL("read returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::cap);
        CHECK(line_holds(e.what(), "the read"));
        CHECK(line_holds(e.what(), kShortCap.name));
        CHECK_FALSE(e.reply().has_value());
    }
    CHECK(t.session->alive());
}

TEST_CASE("a late reply is not taken by the next read") {
    // The second request's reply carries id 2 but arrives as the answer to
    // request 3 is awaited: the agent sends it only when request 3 comes.
    const json late = with_id(kMenu, 2);
    Live t("late", {kState, nullptr, json::array({late, with_id(kState, 3)})});
    t.session->start(kRunCap);
    CHECK_THROWS_AS(t.session->read(kShortCap), ReadFailed);
    CHECK(t.session->read(kRunCap) == kState);
    const std::vector<json> log = t.logged();
    CHECK(log.size() == 3);
}

TEST_CASE("request posts any message with an id") {
    const json ok = {{"ok", true}};
    Live t("request", {kState, ok});
    t.session->start(kRunCap);
    CHECK(t.session->request({{"type", "press"}, {"pad", 2}}, kRunCap) == ok);
}

TEST_CASE("a request with no reply names its type and the cap") {
    Live t("request_cap", {kState, nullptr});
    t.session->start(kRunCap);
    try {
        t.session->request({{"type", "press"}}, kShortCap);
        FAIL("request returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::cap);
        CHECK(line_holds(e.what(), "the press request"));
        CHECK(line_holds(e.what(), kShortCap.name));
    }
}

TEST_CASE("a request that brings its own id or no type is refused") {
    Live t("request_shape", {kState});
    t.session->start(kRunCap);
    CHECK_THROWS_AS(t.session->request({{"type", "press"}, {"id", 9}}, kRunCap), std::invalid_argument);
    CHECK_THROWS_AS(t.session->request({{"pad", 1}}, kRunCap), std::invalid_argument);
    CHECK_THROWS_AS(t.session->request(json::array(), kRunCap), std::invalid_argument);
}

TEST_CASE("an agent error fails the read and carries its whole reply") {
    // A real kit agent's error reply. Its kept `id` belongs to the recorded
    // run's request: the test agent stamps this request's id instead, and the
    // session removes it (see LiveSession::read), so the rest is what must
    // come back whole.
    json error_reply = recorded("2026-10-31-ls-d1a-run2", "kit-1.jsonl").at(0)["payload"];
    REQUIRE(error_reply.contains("id"));
    error_reply.erase("id");
    Live t("agent_error_read", {kState, error_reply});
    t.session->start(kRunCap);
    try {
        t.session->read(kRunCap);
        FAIL("read returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::agent_error);
        CHECK(line_holds(e.what(), error_reply["error"].get<std::string>()));
        REQUIRE(e.reply().has_value());
        CHECK(*e.reply() == error_reply);
    }
}

TEST_CASE("a script exception fails the read") {
    const json thrown = recorded("2026-10-31-ls-d1a-run1", "kit-1.jsonl").at(0);
    std::string text = thrown["description"].get<std::string>();
    text = text.substr(std::string("Error: ").size());
    Live t("script_error_read", {kState, json::array({json{{"throw", text}}})});
    t.session->start(kRunCap);
    try {
        t.session->read(kRunCap);
        FAIL("read returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::script_error);
        CHECK(line_holds(e.what(), thrown["description"].get<std::string>()));
        CHECK_FALSE(e.reply().has_value());
    }
}

TEST_CASE("detach twice detaches once and reports the second") {
    Live t("detach_twice", {kState});
    t.session->start(kRunCap);
    CHECK(t.session->detach() == "detached");
    CHECK(t.session->detach() == "already detached (detached by the caller)");
    CHECK_FALSE(t.session->alive());
    try {
        t.session->read(kRunCap);
        FAIL("read returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::detached);
        CHECK(line_holds(e.what(), "detached by the caller"));
    }
}

TEST_CASE("detach after the process closed says it was gone") {
    std::string log;
    std::unique_ptr<LiveSession> session;
    Lines out;
    {
        Child child;
        const std::string dir = case_folder("gone");
        const std::string agent = built_agent(dir, "state", reply_module({kState}));
        log = join_folder(dir, "out.jsonl");
        session = std::make_unique<LiveSession>(live_options(agent, log, child, out));
        session->start(kRunCap);
    }  // the child exits here
    // Frida says so on its own thread; the read that follows fails on it or
    // on its cap, and either way the session is gone after.
    CHECK_THROWS_AS(session->read(limit("WORKER_EXIT_CAP_S")), ReadFailed);
    CHECK_FALSE(session->alive());
    REQUIRE(session->gone_reason().has_value());
    CHECK(line_holds(*session->gone_reason(), "session detached: "));
    CHECK(line_holds(session->detach(), "already gone: session detached: "));
}

TEST_CASE("a pid attaches to that process") {
    Live t("pid", {json{{"pid", true}}});
    CHECK(t.session->start(kRunCap)["pid"] == t.child.pid());
}

TEST_CASE("a pid that is not running names the pid") {
    // A pid of a process that has ended: the child's own, once it is gone.
    std::uint32_t pid = 0;
    {
        Child child;
        pid = child.pid();
    }
    const std::string dir = case_folder("dead_pid");
    const std::string agent = built_agent(dir, "state", reply_module({kState}));
    LiveSessionOptions o;
    o.agent_path = agent;
    o.log_path = join_folder(dir, "out.jsonl");
    o.target.pid = pid;
    o.log_writer_cap = limit("LOG_WRITER_CAP_S");
    LiveSession s(o);
    try {
        s.start(kRunCap);
        FAIL("start returned");
    } catch (const AttachFailed& e) {
        CHECK(e.reason() == EndReason::not_running);
        CHECK(line_holds(e.what(), "process " + std::to_string(pid) + " is not running"));
    }
    CHECK(s.detach() == "nothing attached");
}

TEST_CASE("every message reaches the log in order once, and is on disk at detach") {
    std::vector<json> burst;
    for (int i = 0; i != 50; ++i) burst.push_back({{"n", i}});
    std::vector<json> then_reply = burst;
    then_reply.push_back(with_id(kMenu, 2));
    Live t("order", {kState, then_reply});
    t.session->start(kRunCap);
    CHECK(t.session->read(kRunCap) == kMenu);
    const std::vector<json> log = t.logged();
    REQUIRE(log.size() == burst.size() + 2);
    for (std::size_t i = 0; i != burst.size(); ++i) CHECK(log[i + 1]["payload"] == burst[i]);
}

TEST_CASE("read before start says nothing is attached") {
    Live t("before_start", {kState});
    try {
        t.session->read(kRunCap);
        FAIL("read returned");
    } catch (const ReadFailed& e) {
        CHECK(e.reason() == EndReason::detached);
        CHECK(line_holds(e.what(), "not attached"));
    }
    CHECK(t.session->detach() == "nothing attached");
}

TEST_CASE("one LiveSession attaches once") {
    Live t("once", {kState, kState});
    t.session->start(kRunCap);
    CHECK_THROWS_AS(t.session->start(kRunCap), std::logic_error);
}
