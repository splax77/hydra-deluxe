// The real Frida child the host's tests attach to, shared by the test files
// of ch_host_tests. A case starts a child copy of the test exe, writes a small
// agent that sends messages kept from real runs under testdata/ch_runs, and
// loads it into the child through the real frida-core; a script the test
// loads is input for the real code, never a stand-in for Frida.
//
// The child's own side, the test case kChildCase names, is in
// test_session.cpp.

#pragma once

#include <frida-core.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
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

namespace ch_test {

namespace fs = std::filesystem;
using nlohmann::json;
using namespace ch_host;

// The environment variable that turns this exe into the child the cases
// attach to, and the test case the child runs.
inline constexpr const wchar_t* kChildEnv = L"CH_HOST_SESSION_CHILD";
inline constexpr const char* kChildCase = "ch_host session child";
inline constexpr const char* kReadyLine = "ch_host session child ready\n";
// The child copy's own file name, so attaching by name finds the child and
// never this exe.
inline constexpr const wchar_t* kChildExeName = L"ch_host_session_child.exe";

// The cap in frida_attach.py's (removed; git show b205e16ed:tools/ch_mcp/frida_attach.py) usage line (`--cap 93`): a run that is meant
// to end on its own gets this long, and no case waits on it.
inline const Cap kRunCap{"RUN_CAP_S", 93.0};
// A cap short enough that the real wait reaches it at once; frida_attach's
// command line takes any cap above 0.
inline const Cap kShortCap{"SHORT_CAP_S", 0.05};

// Paths are UTF-8 text here; hydra::os_path turns one into a path every
// std::filesystem call and file stream accepts.
using hydra::join_folder;
using hydra::os_path;

// The repo the test was built from: three folders up from its
// tools/ch_host/run_limits.json.
inline std::string source_repo() {
    return hydra::parent_folder(hydra::parent_folder(hydra::parent_folder(CH_RUN_LIMITS_JSON)));
}

inline std::string real_agent_file(const char* name) {
    return join_folder(join_folder(join_folder(source_repo(), "tools"), "ch_mcp"), join_folder("agent", name));
}

inline Cap limit(const char* name) { return read_cap(CH_RUN_LIMITS_JSON, name); }

inline std::string utf8(const fs::path& p) { return hydra::wide_to_utf8(p.wstring()); }

// The path of testdata/ch_runs/<run>/<name>.
inline std::string kept_file(const char* run, const char* name) {
    return join_folder(join_folder(join_folder(join_folder(source_repo(), "testdata"), "ch_runs"), run), name);
}

// The messages in testdata/ch_runs/<run>/<name>, one JSON line each, as the
// agent's log kept them.
inline std::vector<json> recorded(const char* run, const char* name) {
    const std::string text = hydra::read_file_text(kept_file(run, name));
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

inline std::vector<json> read_log(const std::string& path) {
    std::vector<json> out;
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    for (std::string line; std::getline(f, line);)
        if (!line.empty()) out.push_back(json::parse(line));
    return out;
}

inline std::vector<json> payloads_of(const std::vector<json>& messages) {
    std::vector<json> out;
    for (const json& m : messages)
        if (m.value("type", "") == "send") out.push_back(m["payload"]);
    return out;
}

// A fresh folder for one case's agent and log.
inline std::string case_folder(const std::string& name) {
    const std::string dir =
        join_folder(join_folder(utf8(fs::temp_directory_path()), "ch_host_session_tests"), name);
    std::error_code ec;
    fs::remove_all(os_path(dir), ec);
    fs::create_directories(os_path(dir));
    return dir;
}

inline void write_session_text(const std::string& path, const std::string& text) {
    std::ofstream f(os_path(path), std::ios::binary | std::ios::trunc);
    f << text;
}

inline bool session_file_there(const std::string& path) { return hydra::file_exists_utf8(path); }

// A built agent `name` in `folder`, as frida-compile lays one out: the real
// package.json beside it, a `<name>.ts` source, and a bundle holding
// `module_text` and a source map naming that source and one package file.
// Its stamp is written by the real write_stamp. Returns the `.js` path.
inline std::string built_agent(const std::string& folder, const std::string& name, const std::string& module_text) {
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
inline std::string replay_module(const std::vector<json>& kept, bool echo_start = false) {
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
inline std::string reply_module(const std::vector<json>& replies) {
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
                hydra::win32_path(exe_), {hydra::wide_argument(std::string("--test-case=") + kChildCase)}, &stdio));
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

// What a server program wrote back to an MCP exchange: its whole output, and
// each line of it read as one JSON message.
struct Exchange {
    std::string output;
    std::vector<json> replies;
};

// Starts `exe` with `args` as Claude Code starts an MCP server, on pipes,
// writes `requests` one JSON line each, then closes its input, so it answers
// every request it took and exits. Its output is read to its end on a thread,
// so a long reply never fills the pipe. REQUIREs it exits within `cap`.
inline Exchange mcp_exchange(const std::string& exe, const std::vector<std::wstring>& args,
                             const std::vector<json>& requests, const Cap& cap) {
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE in_read = nullptr, in_write = nullptr, out_read = nullptr, out_write = nullptr;
    REQUIRE(CreatePipe(&in_read, &in_write, &sa, 0));
    REQUIRE(CreatePipe(&out_read, &out_write, &sa, 0));
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    HANDLE err = nullptr;
    const HANDLE self = GetCurrentProcess();
    DuplicateHandle(self, GetStdHandle(STD_ERROR_HANDLE), self, &err, 0, TRUE, DUPLICATE_SAME_ACCESS);
    hydra::app::ChildStdio stdio{in_read, out_write, err};
    const HANDLE process = static_cast<HANDLE>(hydra::app::start_child_process(hydra::win32_path(exe), args, &stdio));
    CloseHandle(in_read);
    CloseHandle(out_write);
    if (err) CloseHandle(err);

    auto output = std::make_shared<std::string>();
    std::thread reader([out_read, output] {
        char chunk[65536];
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(out_read, chunk, static_cast<DWORD>(sizeof chunk), &got, nullptr) || got == 0) break;
            output->append(chunk, got);
        }
        CloseHandle(out_read);
    });
    for (const json& message : requests) {
        const std::string line = message.dump() + "\n";
        DWORD wrote = 0;
        CHECK(WriteFile(in_write, line.data(), static_cast<DWORD>(line.size()), &wrote, nullptr));
    }
    CloseHandle(in_write);

    const Cap poll = limit("FRONT_POLL_S");
    const auto exited = [process] { return WaitForSingleObject(process, 0) == WAIT_OBJECT_0; };
    const WaitResult r = wait_capped(cap, exited, nullptr, &poll);
    if (r.capped()) TerminateProcess(process, 1);
    reader.join();
    CloseHandle(process);
    REQUIRE_MESSAGE(!r.capped(), r.cap_line());

    Exchange ex;
    ex.output = *output;
    std::size_t start = 0;
    for (std::size_t end = ex.output.find('\n'); end != std::string::npos; end = ex.output.find('\n', start)) {
        std::string line = ex.output.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) ex.replies.push_back(json::parse(line));
    }
    return ex;
}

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

inline bool line_holds(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

inline LiveSessionOptions live_options(const std::string& agent, const std::string& log, const Child& child,
                                       Lines& out) {
    LiveSessionOptions o;
    o.agent_path = agent;
    o.log_path = log;
    o.target.pid = child.pid();
    o.log_writer_cap = limit("LOG_WRITER_CAP_S");
    o.out = out.sink();
    return o;
}

}  // namespace ch_test
