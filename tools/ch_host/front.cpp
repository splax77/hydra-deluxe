// ch_mcp.exe, the small front process Claude Code talks to; the real server,
// ch_host.exe, is its child.
//
// The front starts the worker command given after `--`, copies the worker's
// tool list and instructions, and forwards every tool call to it. So a worker
// can be replaced without Claude Code's connection dropping. The design is
// docs/superpowers/plans/2026-11-06-ch-server-reload.md (removed; git show
// 6804353f:docs/superpowers/plans/2026-11-06-ch-server-reload.md); its design
// points 1 to 6 and 9 say why the front is shaped this way.
//
// Run it as:  ch_mcp.exe -- <path>\ch_host.exe
//
// The front adds two tools of its own. ch_reload swaps the worker for a fresh
// one when nothing is open, and ch_call reaches a worker tool by name.
//
// The front holds no game state and no worker tool text, and it never cuts a
// reply: the worker owns all three. It links no Frida. hydra_mcp_protocol
// fixes a server's tool list when it starts serving (mcp_server.h), so the
// list Claude Code sees is the first worker's; a tool a later worker adds is
// reached with ch_call. Every wait goes through wait_capped (waits.h), and
// every cap is read by name from run_limits.json.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "json.hpp"
#include "mcp_server.h"
#include "waits.h"

namespace {

using nlohmann::json;
using ch_host::Cap;
using ch_host::Waker;
using ch_host::wait_capped;

// The caps, each read once by name from run_limits.json.
struct Caps {
    Cap worker_start = ch_host::cap("WORKER_START_CAP_S");
    Cap worker_exit = ch_host::cap("WORKER_EXIT_CAP_S");
    Cap front_exit = ch_host::cap("FRONT_EXIT_CAP_S");
    Cap front_poll = ch_host::cap("FRONT_POLL_S");
};

const Caps& caps() {
    static const Caps c;
    return c;
}

// The sentence the front adds to the worker's instructions (design point 1).
constexpr const char* kFrontInstructions =
    "ch_reload swaps in a fresh worker so merged code goes live, and "
    "ch_call(tool, args) reaches a worker tool this session does not list yet.";

constexpr const char* kReloadTool = "ch_reload";
constexpr const char* kCallTool = "ch_call";
// The worker's tool that lists what it holds open, and its words for
// "nothing". Any other reply counts as something open, so a changed word
// refuses a reload.
constexpr const char* kOpenItemsTool = "ch_open_items";
constexpr const char* kNothingOpen = "nothing open";

std::string seconds_text(double s, int decimals = 1) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, s);
    return buf;
}

// One line for Claude Code's MCP log.
void log_line(const std::string& line) {
    const std::string text = "ch front: " + line + "\n";
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fflush(stderr);
}

std::string joined(const std::vector<std::string>& names, const char* sep = ", ") {
    std::string out;
    for (const std::string& n : names) out += (out.empty() ? "" : sep) + n;
    return out;
}

// The worker did not start; the text names the command and what ended it.
struct WorkerStartFailed : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The worker process ended, or closed its output, before it replied.
struct WorkerExited : std::runtime_error {
    WorkerExited(const void* worker_id, std::optional<DWORD> exit_code)
        : std::runtime_error(exit_code ? "exit code " + std::to_string(*exit_code) : "output closed"),
          worker(worker_id), code(exit_code) {}
    const void* worker;
    std::optional<DWORD> code;  // nothing when the process still runs
};

// A wait with a cap ended at the cap; the text is the cap's line.
struct CapEnded : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What ended a wait, for a reply's text: an exit code, or a closed output.
std::string ended_words(const WorkerExited& gone) {
    if (!gone.code) return "closed its output while it still ran";
    return "exited with code " + std::to_string(*gone.code);
}

// A worker's waiting requests by id. `closed` is set once its reader has
// stopped, so a request made after that fails instead of waiting for a reply
// nobody reads.
struct Pending {
    std::mutex lock;
    std::map<long long, std::optional<json>> replies;
    bool closed = false;
    Waker waker;
};

// One worker process and its pipes.
struct Worker {
    HANDLE process = nullptr;
    HANDLE in = nullptr;  // the write end of its stdin; null once closed
    DWORD pid = 0;
    std::shared_ptr<Pending> pending = std::make_shared<Pending>();
    std::mutex write_lock;

    ~Worker() {
        if (process) CloseHandle(process);
    }

    // The exit code, or nothing while it runs.
    std::optional<DWORD> exit_code() const {
        DWORD code = 0;
        if (WaitForSingleObject(process, 0) != WAIT_OBJECT_0) return std::nullopt;
        if (!GetExitCodeProcess(process, &code)) return std::nullopt;
        return code;
    }
};

// How one worker ended.
struct WorkerStop {
    DWORD pid = 0;
    double seconds = 0;
    std::optional<DWORD> code;
    bool cap_ended = false;
    std::string cap_line;
};

// One JSON object on one line. A broken pipe is not raised: the caller's wait
// ends at the worker's exit, which is the one place that is reported.
void send(Worker& w, const json& message) {
    const std::string line = message.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
    std::lock_guard<std::mutex> hold(w.write_lock);
    if (!w.in) return;
    size_t done = 0;
    while (done < line.size()) {
        DWORD wrote = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(line.size() - done, 1u << 20));
        if (!WriteFile(w.in, line.data() + done, chunk, &wrote, nullptr) || wrote == 0) return;
        done += wrote;
    }
}

// The one reader of a worker's stdout; it hands each reply to its request.
// The worker's notifications are dropped: no tool it serves sends one the
// client needs.
void read_replies(HANDLE out, DWORD pid, std::shared_ptr<Pending> pending) {
    std::string buf;
    char chunk[65536];
    const auto handle = [&](std::string line) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) return;
        const json message = json::parse(line, nullptr, false);
        if (message.is_discarded() || !message.is_object()) {
            log_line("worker pid " + std::to_string(pid) + " wrote a line that is not JSON-RPC: " +
                     line.substr(0, 200));
            return;
        }
        const auto id = message.find("id");
        if (id != message.end() && id->is_number_integer()) {
            if (message.contains("method")) {
                log_line("worker pid " + std::to_string(pid) + " asked " +
                         message["method"].dump() + "; the front answers no requests");
                return;
            }
            {
                std::lock_guard<std::mutex> hold(pending->lock);
                auto it = pending->replies.find(id->get<long long>());
                if (it == pending->replies.end()) return;
                it->second = message;
            }
            pending->waker.wake();
        }
    };
    for (;;) {
        DWORD got = 0;
        if (!ReadFile(out, chunk, static_cast<DWORD>(sizeof chunk), &got, nullptr) || got == 0) break;
        buf.append(chunk, got);
        size_t start = 0;
        for (size_t end = buf.find('\n'); end != std::string::npos; end = buf.find('\n', start)) {
            handle(buf.substr(start, end - start));
            start = end + 1;
        }
        buf.erase(0, start);
    }
    if (!buf.empty()) handle(std::move(buf));
    CloseHandle(out);
    // Output ended: every waiting request now sees `closed`.
    {
        std::lock_guard<std::mutex> hold(pending->lock);
        pending->closed = true;
    }
    pending->waker.wake();
}

// Close a worker's stdin. On its own thread, because a close can wait behind
// a write a hung worker never reads.
void close_stdin(const std::shared_ptr<Worker>& w) {
    std::thread([w] {
        std::lock_guard<std::mutex> hold(w->write_lock);
        if (w->in) {
            CloseHandle(w->in);
            w->in = nullptr;
        }
    }).detach();
}

// One worker process at a time, and the JSON-RPC lines to it. start and stop
// swap the process under swap_lock; request asks whichever worker is current.
class WorkerLink {
public:
    explicit WorkerLink(std::vector<std::string> command) : command_(std::move(command)) {}

    std::recursive_mutex swap_lock;

    // The worker's program and its arguments as Windows takes them. The
    // command after `--` is the worker's path and its arguments, which are
    // paths too (.mcp.json gives ch_host.exe's), so each goes through
    // win32_path, which leaves a short one as it is.
    std::wstring program_wide() const { return hydra::win32_path(command_[0]); }
    std::vector<std::wstring> args_wide() const {
        std::vector<std::wstring> args;
        for (size_t i = 1; i < command_.size(); ++i) args.push_back(hydra::win32_path(command_[i]));
        return args;
    }

    std::string shown_command() const {
        return hydra::wide_to_utf8(hydra::app::command_line(program_wide(), args_wide()));
    }
    const std::string& program() const { return command_[0]; }

    std::optional<DWORD> pid() {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        if (!worker_) return std::nullopt;
        return worker_->pid;
    }
    std::string instructions() {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        return instructions_;
    }
    json tools() {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        return tools_;
    }

    // Start a worker and read its instructions and tools, or throw
    // WorkerStartFailed.
    void start() {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        if (closed_) throw WorkerStartFailed("the front is exiting, so it starts no worker");
        const auto began = std::chrono::steady_clock::now();
        std::shared_ptr<Worker> w = spawn();
        const Cap& cap = caps().worker_start;
        const auto deadline = began + cap.duration();
        try {
            handshake(w, deadline);
        } catch (const WorkerExited& gone) {
            end(w, std::nullopt);
            throw WorkerStartFailed("the worker command " + shown_command() + " " + ended_words(gone) +
                                    " before it answered; its stderr is in the MCP log");
        } catch (const CapEnded&) {
            end(w, std::nullopt);
            throw WorkerStartFailed("the worker command " + shown_command() + " gave no reply within " +
                                    cap.name + " (" + seconds_text(cap.seconds, 0) +
                                    " s), so the front terminated it; its stderr is in the MCP log");
        } catch (const json::exception& refused) {
            end(w, std::nullopt);
            throw WorkerStartFailed("the worker command " + shown_command() + " sent a malformed handshake (" +
                                    refused.what() + "); its stderr is in the MCP log");
        } catch (const std::invalid_argument& refused) {
            end(w, std::nullopt);
            throw WorkerStartFailed("the worker command " + shown_command() + " sent a malformed handshake (" +
                                    refused.what() + "); its stderr is in the MCP log");
        }
        worker_ = w;
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        log_line("worker pid " + std::to_string(w->pid) + " started in " + seconds_text(took) + " s");
    }

    // Close the worker's stdin and wait up to `cap`; nothing when no worker runs.
    std::optional<WorkerStop> stop(const Cap& cap) {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        std::shared_ptr<Worker> w = std::move(worker_);
        worker_.reset();
        if (!w) return std::nullopt;
        return end(w, cap);
    }

    // The front's own exit: no more workers, and the current one gets
    // FRONT_EXIT_CAP_S.
    void close() {
        std::optional<WorkerStop> stopped;
        {
            std::lock_guard<std::recursive_mutex> hold(swap_lock);
            closed_ = true;
            stopped = stop(caps().front_exit);
        }
        if (!stopped) return;
        if (stopped->cap_ended)
            log_line(stopped->cap_line + " for worker pid " + std::to_string(stopped->pid) +
                     "; the front terminated it (exit code " + code_text(stopped->code) + ")");
        else
            log_line("worker exited in " + seconds_text(stopped->seconds) + " s");
    }

    // Start a new worker after the one `gone` names exited, once however many
    // calls saw it. Returns the words for the failed call's reply.
    std::string replace(const WorkerExited& gone) {
        std::lock_guard<std::recursive_mutex> hold(swap_lock);
        if (closed_) return "the front is exiting, so it started no new worker";
        if (worker_ && worker_.get() == gone.worker) {
            std::shared_ptr<Worker> w = std::move(worker_);
            worker_.reset();
            end(w, std::nullopt);
            try {
                start();
            } catch (const WorkerStartFailed& failure) {
                log_line(failure.what());
                return std::string("the front could not start a new worker: ") + failure.what();
            }
        }
        if (!worker_) return "no worker is running; the next call tries to start one";
        return "the front has started a new worker (pid " + std::to_string(worker_->pid) + ")";
    }

    // Ask the current worker, starting one if none runs. With no cap the wait
    // ends at the reply or the worker's exit (WorkerExited): a forwarded call
    // passes no cap, because the worker's own caps follow the song's length
    // (the reload plan's question 4). With a cap, its end throws CapEnded.
    json request(const std::string& method, const json& params, const Cap* cap = nullptr) {
        std::shared_ptr<Worker> w;
        {
            std::lock_guard<std::recursive_mutex> hold(swap_lock);
            if (!worker_) start();
            w = worker_;
        }
        std::optional<std::chrono::steady_clock::time_point> deadline;
        if (cap) deadline = std::chrono::steady_clock::now() + cap->duration();
        return ask(w, method, params, deadline, cap);
    }

private:
    static std::string code_text(const std::optional<DWORD>& code) {
        return code ? std::to_string(*code) : "none";
    }

    std::shared_ptr<Worker> spawn() {
        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE in_read = nullptr, in_write = nullptr, out_read = nullptr, out_write = nullptr;
        if (!CreatePipe(&in_read, &in_write, &sa, 0) || !CreatePipe(&out_read, &out_write, &sa, 0))
            throw WorkerStartFailed("the worker command " + shown_command() +
                                    " did not run: its pipes could not be made (Windows error " +
                                    std::to_string(GetLastError()) + ")");
        // The front's own ends are not inherited.
        SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
        HANDLE err = nullptr;
        const HANDLE self = GetCurrentProcess();
        DuplicateHandle(self, GetStdHandle(STD_ERROR_HANDLE), self, &err, 0, TRUE, DUPLICATE_SAME_ACCESS);
        hydra::app::ChildStdio stdio{in_read, out_write, err};
        void* process = nullptr;
        try {
            process = hydra::app::start_child_process(program_wide(), args_wide(), &stdio);
        } catch (const std::exception& e) {
            CloseHandle(in_read);
            CloseHandle(in_write);
            CloseHandle(out_read);
            CloseHandle(out_write);
            if (err) CloseHandle(err);
            throw WorkerStartFailed("the worker command " + shown_command() + " did not run: " + e.what());
        }
        CloseHandle(in_read);
        CloseHandle(out_write);
        if (err) CloseHandle(err);
        auto w = std::make_shared<Worker>();
        w->process = static_cast<HANDLE>(process);
        w->in = in_write;
        w->pid = GetProcessId(w->process);
        std::thread(read_replies, out_read, w->pid, w->pending).detach();
        return w;
    }

    // The worker's instructions and tools, read over its first three messages.
    void handshake(const std::shared_ptr<Worker>& w, std::chrono::steady_clock::time_point deadline) {
        const Cap& cap = caps().worker_start;
        const json hello = ask(w, "initialize",
                               {{"protocolVersion", std::string(mcp::kHandshakeVersions.back())},
                                {"capabilities", json::object()},
                                {"clientInfo", {{"name", "ch-front"}, {"version", "1"}}}},
                               deadline, &cap);
        if (!hello.contains("result"))
            throw std::invalid_argument("refused initialize: " + hello.value("error", json()).dump());
        send(*w, {{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}});
        const json listed = ask(w, "tools/list", json::object(), deadline, &cap);
        if (!listed.contains("result"))
            throw std::invalid_argument("refused tools/list: " + listed.value("error", json()).dump());
        const json& result = listed.at("result");
        if (result.contains("nextCursor") && !result["nextCursor"].is_null() &&
            !(result["nextCursor"].is_string() && result["nextCursor"].get<std::string>().empty()))
            throw std::invalid_argument("listed its tools in pages, which the front does not read");
        json tools = result.at("tools");
        if (!tools.is_array()) throw std::invalid_argument("its tools are not a list");
        for (const json& t : tools)
            if (!t.is_object() || !t.at("name").is_string())
                throw std::invalid_argument("a tool in its list has no name");
        const json& info = hello.at("result");
        instructions_ = info.contains("instructions") && info["instructions"].is_string()
                            ? info["instructions"].get<std::string>()
                            : std::string();
        tools_ = std::move(tools);
    }

    // End one process: its stdin closes, then `cap` (none: at once), then
    // terminate.
    WorkerStop end(const std::shared_ptr<Worker>& w, const std::optional<Cap>& cap) {
        const auto began = std::chrono::steady_clock::now();
        close_stdin(w);
        WorkerStop out;
        out.pid = w->pid;
        const auto exited = [&] { return w->exit_code().has_value(); };
        bool ended = exited();
        if (!ended && cap) {
            const ch_host::WaitResult r = wait_capped(*cap, exited, nullptr, &caps().front_poll);
            ended = !r.capped();
            if (r.capped()) {
                out.cap_ended = true;
                out.cap_line = r.cap_line();
            }
        }
        if (!ended) {
            TerminateProcess(w->process, 1);
            const ch_host::WaitResult r = wait_capped(caps().worker_exit, exited, nullptr, &caps().front_poll);
            if (r.capped())
                log_line("worker pid " + std::to_string(w->pid) + " still runs: " + r.cap_line() +
                         " after terminate");
        }
        out.code = w->exit_code();
        out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        return out;
    }

    // Send one request and wait; throws CapEnded only when given a deadline.
    json ask(const std::shared_ptr<Worker>& w, const std::string& method, const json& params,
             std::optional<std::chrono::steady_clock::time_point> deadline, const Cap* cap) {
        const long long number = next_id_++;
        Pending& p = *w->pending;
        {
            std::lock_guard<std::mutex> hold(p.lock);
            p.replies[number] = std::nullopt;
        }
        struct Forget {
            Pending& p;
            long long n;
            ~Forget() {
                std::lock_guard<std::mutex> hold(p.lock);
                p.replies.erase(n);
            }
        } forget{p, number};
        send(*w, {{"jsonrpc", "2.0"}, {"id", number}, {"method", method}, {"params", params}});
        const auto arrived = [&] {
            std::lock_guard<std::mutex> hold(p.lock);
            return p.replies[number].has_value();
        };
        const auto take = [&] {
            std::lock_guard<std::mutex> hold(p.lock);
            return *p.replies[number];
        };
        const auto gone = [&] {
            std::lock_guard<std::mutex> hold(p.lock);
            return p.closed;
        };
        const Cap& poll = caps().front_poll;
        for (;;) {
            Cap step = poll;
            if (deadline) {
                const double left =
                    std::chrono::duration<double>(*deadline - std::chrono::steady_clock::now()).count();
                if (left < step.seconds) step.seconds = std::max(0.0, left);
            }
            wait_capped(step, [&] { return arrived() || gone(); }, &p.waker);
            if (arrived()) return take();
            if (gone() || w->exit_code()) {
                // A reply written just before the exit may still be on its
                // way, and a worker mid-exit gets a moment so the reply can
                // name an exit code.
                wait_capped(poll, [&] { return arrived() || w->exit_code().has_value(); }, &p.waker,
                            &poll);
                if (arrived()) return take();
                throw WorkerExited(w.get(), w->exit_code());
            }
            if (deadline && std::chrono::steady_clock::now() >= *deadline)
                throw CapEnded(cap ? cap->name + " (" + seconds_text(cap->seconds, 0) + " s) ended the wait for " +
                                         method
                                   : method);
        }
    }

    std::vector<std::string> command_;
    std::shared_ptr<Worker> worker_;
    std::string instructions_;
    json tools_ = json::array();
    bool closed_ = false;
    std::atomic<long long> next_id_{1};
};

// The tool calls in flight, by name, so a reload can name what stopped it. A
// call enters before it reaches WorkerLink::request, so one that enters after
// a reload's check waits on swap_lock and goes to the new worker.
class OpenCalls {
public:
    class Held {
    public:
        Held(OpenCalls& calls, std::string name) : calls_(calls) {
            std::lock_guard<std::mutex> hold(calls_.lock_);
            token_ = calls_.next_++;
            calls_.names_[token_] = std::move(name);
        }
        ~Held() {
            std::lock_guard<std::mutex> hold(calls_.lock_);
            calls_.names_.erase(token_);
        }
        long long token() const { return token_; }

    private:
        OpenCalls& calls_;
        long long token_ = 0;
    };

    std::vector<std::string> others(long long token) {
        std::lock_guard<std::mutex> hold(lock_);
        std::vector<std::string> out;
        for (const auto& [held, name] : names_)
            if (held != token) out.push_back(name);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    std::mutex lock_;
    std::map<long long, std::string> names_;
    long long next_ = 1;
};

// ch_open_items answered, but not with a list of what is open.
struct OpenItemsUnread : std::runtime_error {
    using std::runtime_error::runtime_error;
};

mcp::ToolResult failed(std::string text) { return mcp::ToolResult::error(std::move(text)); }

// The text of a tool result, its text blocks one after another.
std::string result_text(const json& result) {
    std::string text;
    if (result.contains("content") && result["content"].is_array())
        for (const json& block : result["content"]) {
            if (!block.is_object() || block.value("type", std::string()) != "text") continue;
            if (!text.empty()) text += "\n";
            text += block.value("text", std::string());
        }
    return text;
}

std::vector<std::string> nonblank_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") != std::string::npos) out.push_back(line);
        start = end + 1;
    }
    return out;
}

// What the worker holds open, one line each; empty when nothing is. Throws
// OpenItemsUnread, CapEnded or what WorkerLink::request throws.
std::vector<std::string> open_items(WorkerLink& link, const Cap& cap) {
    const json message = link.request("tools/call", {{"name", kOpenItemsTool}, {"arguments", json::object()}}, &cap);
    if (!message.contains("result"))
        throw OpenItemsUnread("the worker refused the call: " + message.value("error", json()).dump());
    const json& result = message["result"];
    const std::string text = result_text(result);
    const std::vector<std::string> lines = nonblank_lines(text);
    if (result.value("isError", false) || lines.empty())
        throw OpenItemsUnread(text.empty() ? "its reply held no text" : text);
    if (lines.size() == 1 && lines[0] == kNothingOpen) return {};
    return lines;
}

// What a worker that just started holds open, such as the backup a dead
// worker left, for the reply of the call that replaced it (design point 3). A
// failed ask becomes a line, so the caller's own text is never lost.
std::vector<std::string> new_worker_lines(WorkerLink& link) {
    if (!link.pid()) return {};
    std::string why;
    try {
        return open_items(link, caps().worker_start);
    } catch (const WorkerExited& gone) {
        why = "it " + ended_words(gone);
    } catch (const CapEnded& capped) {
        why = std::string("it gave no reply: ") + capped.what();
    } catch (const WorkerStartFailed& failure) {
        why = failure.what();
    } catch (const OpenItemsUnread& failure) {
        why = failure.what();
    }
    return {"the front could not read what the new worker holds open: " + why};
}

// The reply for a call whose worker ended: a new worker starts at once.
mcp::ToolResult worker_died(WorkerLink& link, const std::string& name, const WorkerExited& gone) {
    std::vector<std::string> lines = {name + ": the worker " + ended_words(gone) + " before it replied; " +
                                      link.replace(gone)};
    for (std::string& l : new_worker_lines(link)) lines.push_back(std::move(l));
    const std::string text = joined(lines, "\n");
    log_line(text);
    return failed(text);
}

// One tool call through the worker, its result returned whole.
mcp::ToolResult forward(WorkerLink& link, const std::string& name, const json& arguments) {
    json message;
    try {
        message = link.request("tools/call", {{"name", name}, {"arguments", arguments}});
    } catch (const WorkerStartFailed& failure) {
        log_line(failure.what());
        return failed(name + ": " + failure.what());
    } catch (const WorkerExited& gone) {
        return worker_died(link, name, gone);
    }
    if (!message.contains("result"))
        return failed(name + ": the worker refused the call: " + message.value("error", json()).dump());
    const json& result = message["result"];
    if (!result.is_object() || !result.contains("content") || !result["content"].is_array())
        return failed(name + ": the worker's reply is not a tool result: " + result.dump().substr(0, 200));
    mcp::ToolResult out;
    out.text = result_text(result);
    out.is_error = result.value("isError", false);
    if (result.contains("structuredContent")) out.structured = result["structuredContent"];
    return out;
}

// Why this ch_call never reaches a worker, whatever the worker lists. The
// key-lock hook (percall.py in the gates folder) reads the same two fields,
// so nothing is coerced here.
std::optional<std::string> call_shape_refusal(const json& arguments) {
    const json tool = arguments.value("tool", json());
    if (!tool.is_string())
        return std::string("refused: ") + kCallTool + "'s tool must be a string, and this one is " + tool.dump();
    const json args = arguments.value("args", json());
    if (!args.is_object())
        return std::string("refused: ") + kCallTool + "'s args must be an object, and this one is " +
               args.dump() + "; a call with no arguments passes {}";
    const std::string name = tool.get<std::string>();
    if (name == kCallTool || name == kReloadTool)
        return "refused: " + name + " does not go through " + kCallTool;
    return std::nullopt;
}

// One call other than ch_reload: forwarded, or ch_call's inner call forwarded.
mcp::ToolResult route_call(WorkerLink& link, OpenCalls& calls, std::string name, json arguments) {
    if (name == kCallTool) {
        if (!arguments.is_object()) arguments = json::object();
        if (const auto refusal = call_shape_refusal(arguments)) return failed(*refusal);
        name = arguments["tool"].get<std::string>();
        arguments = arguments["args"];
        std::vector<std::string> listed;
        try {
            // A front whose first start failed lists no worker tool until one runs.
            std::lock_guard<std::recursive_mutex> hold(link.swap_lock);
            if (!link.pid()) link.start();
            for (const json& t : link.tools()) listed.push_back(t["name"].get<std::string>());
        } catch (const WorkerStartFailed& failure) {
            log_line(failure.what());
            return failed(std::string(kCallTool) + ": " + failure.what());
        }
        if (std::find(listed.begin(), listed.end(), name) == listed.end())
            return failed("refused: the worker has no tool " + json(name).dump() + "; its tools: " + joined(listed));
    }
    OpenCalls::Held held(calls, name);
    return forward(link, name, arguments);
}

// What the pid in a reload's reply is: the process the front started, which
// behind `py` is the launcher's.
std::string process_label(const WorkerLink& link) {
    const std::string stem =
        hydra::wide_to_utf8(std::filesystem::path(link.program_wide()).stem().wstring());
    return hydra::equals_ci(stem, "py") ? "worker process (py launcher)" : "worker process";
}

// Why this reload must leave the worker alone, or nothing when it may go on
// (design point 2). Anything but a clear "nothing open" refuses.
std::optional<mcp::ToolResult> reload_refusal(WorkerLink& link, OpenCalls& calls, long long token) {
    std::vector<std::string> items;
    try {
        items = open_items(link, caps().worker_exit);
    } catch (const WorkerExited& gone) {
        return worker_died(link, kReloadTool, gone);
    } catch (const WorkerStartFailed& failure) {
        log_line(failure.what());
        return failed(std::string(kReloadTool) + ": " + failure.what());
    } catch (const CapEnded& capped) {
        const std::vector<std::string> running = calls.others(token);
        return failed(std::string("refused: the worker gave no reply to ") + kOpenItemsTool + ": " + capped.what() +
                      ", so the front left it running; calls in flight: " +
                      (running.empty() ? "none" : joined(running)));
    } catch (const OpenItemsUnread& failure) {
        return failed(std::string("refused: ") + kOpenItemsTool + " failed, so the front left the worker running: " +
                      failure.what());
    }
    if (!items.empty())
        return failed("refused: " + joined(items, "; ") + "; call ch_stop first, then " + kReloadTool);
    const std::vector<std::string> running = calls.others(token);
    if (!running.empty())
        return failed("refused: a call is in flight: " + joined(running) + "; " + kReloadTool + " after it replies");
    return std::nullopt;
}

std::string stop_line(const WorkerStop& stopped) {
    if (stopped.cap_ended)
        return "stop: " + stopped.cap_line + " for pid " + std::to_string(stopped.pid) +
               "; the front terminated it (exit code " +
               (stopped.code ? std::to_string(*stopped.code) : std::string("none")) + ", " +
               seconds_text(stopped.seconds) + " s)";
    return "stop: " + seconds_text(stopped.seconds) + " s, exit code " +
           (stopped.code ? std::to_string(*stopped.code) : std::string("none"));
}

std::string names_line(const std::string& label, const std::vector<std::string>& names) {
    return label + ": " + (names.empty() ? std::string("none") : joined(names));
}

double since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

// Design point 2. The lock holds new calls back until the new worker runs.
mcp::ToolResult reload_worker(WorkerLink& link, OpenCalls& calls) {
    OpenCalls::Held held(calls, kReloadTool);
    std::vector<std::string> lines;
    bool lists_differ = false;
    {
        std::lock_guard<std::recursive_mutex> hold(link.swap_lock);
        const auto began = std::chrono::steady_clock::now();
        if (auto refusal = reload_refusal(link, calls, held.token())) return *refusal;
        const double checked = since(began);
        const json tools_before = link.tools();
        const std::string instructions_before = link.instructions();
        // The check above left a worker running, and the lock keeps it so.
        const WorkerStop stopped = *link.stop(caps().worker_exit);
        log_line(stop_line(stopped));
        const auto stopped_at = std::chrono::steady_clock::now();
        try {
            link.start();
        } catch (const WorkerStartFailed& failure) {
            log_line(failure.what());
            return failed(stop_line(stopped) + "\n" + kReloadTool + ": no new worker started: " + failure.what() +
                          "; the next call tries again");
        }
        std::map<std::string, json> before, after;
        for (const json& t : tools_before) before[t["name"].get<std::string>()] = t;
        for (const json& t : link.tools()) after[t["name"].get<std::string>()] = t;
        std::vector<std::string> added, removed, changed;
        for (const auto& [n, t] : after) {
            const auto it = before.find(n);
            if (it == before.end()) added.push_back(n);
            else if (it->second != t) changed.push_back(n);
        }
        for (const auto& [n, t] : before)
            if (!after.count(n)) removed.push_back(n);
        lines = {
            process_label(link) + ": pid " + std::to_string(stopped.pid) + " stopped, pid " +
                std::to_string(*link.pid()) +
                " started (the process the front started, not the pid in the open-run marker)",
            "open check: " + seconds_text(checked) + " s",
            stop_line(stopped),
            "start: " + seconds_text(since(stopped_at)) + " s",
            "worker tools: " + std::to_string(before.size()) + " before, " + std::to_string(after.size()) + " after",
            names_line("added", added),
            names_line("removed", removed),
            names_line("changed", changed),
        };
        if (link.instructions() != instructions_before)
            lines.push_back("instructions changed; live at the next reconnect");
        lists_differ = !added.empty() || !removed.empty() || !changed.empty();
    }
    for (std::string& l : new_worker_lines(link)) lines.push_back(std::move(l));
    // hydra_mcp_protocol declares tools.listChanged false (mcp_server.cpp,
    // initialize_result), so the front never sends tools/list_changed.
    lines.push_back("list_changed not declared; use ch_call for a new tool");
    if (!lists_differ) lines.push_back("list_changed: not sent, lists equal");
    return mcp::ToolResult::ok(joined(lines, "\n"));
}

// The front's two tools, with a description each.
mcp::Tool reload_tool(WorkerLink& link, OpenCalls& calls) {
    return {kReloadTool,
            "Stop the worker and start a fresh one, so code built since it started goes live with no "
            "reconnect. Refuses while anything is open or another call is running. The reply gives both "
            "process ids, each step's seconds, the tools added and removed, and whether Claude Code was "
            "told the list changed.",
            json{{"type", "object"}, {"properties", json::object()}},
            nullptr,
            [&link, &calls](const json&) { return reload_worker(link, calls); }};
}

mcp::Tool call_tool(WorkerLink& link, OpenCalls& calls) {
    return {kCallTool,
            "Call a worker tool by name, for a tool this session does not list yet or whose schema "
            "changed at a ch_reload. args is required; a call with no arguments passes {}. The reply is "
            "the tool's own.",
            json{{"type", "object"},
                 {"properties",
                  {{"tool", {{"type", "string"}, {"description", "The worker tool's name."}}},
                   {"args", {{"type", "object"}, {"description", "The tool's arguments."}}}}},
                 {"required", json::array({"tool", "args"})}},
            nullptr,
            [&link, &calls](const json& arguments) { return route_call(link, calls, kCallTool, arguments); }};
}

}  // namespace

int main() {
    std::vector<std::string> argv;
    try {
        argv = hydra::utf8_argv();
        (void)caps();
    } catch (const std::exception& e) {
        log_line(std::string("cannot start: ") + e.what());
        return 2;
    }
    std::vector<std::string> command;
    for (size_t i = 1; i < argv.size(); ++i)
        if (argv[i] == "--") {
            command.assign(argv.begin() + static_cast<std::ptrdiff_t>(i) + 1, argv.end());
            break;
        }
    if (command.empty()) {
        log_line("usage: ch_mcp.exe -- <worker command>");
        return 2;
    }
    WorkerLink link(command);
    OpenCalls calls;
    std::string start_failure;
    try {
        link.start();
    } catch (const WorkerStartFailed& failure) {
        start_failure = failure.what();
        log_line(start_failure);
    }
    std::string instructions = link.instructions();
    if (instructions.empty()) instructions = start_failure;
    instructions = instructions.empty() ? kFrontInstructions : instructions + " " + kFrontInstructions;
    mcp::Server server({"ch", "1", instructions});
    // The first worker's tools, each forwarded by name to whichever worker
    // runs when it is called.
    for (const json& t : link.tools()) {
        const std::string name = t["name"].get<std::string>();
        mcp::Tool tool;
        tool.name = name;
        tool.description = t.value("description", std::string());
        tool.input_schema = t.contains("inputSchema") ? t["inputSchema"] : json{{"type", "object"}};
        if (t.contains("outputSchema")) tool.output_schema = t["outputSchema"];
        tool.handler = [&link, &calls, name](const json& arguments) {
            return route_call(link, calls, name, arguments);
        };
        try {
            server.add_tool(std::move(tool));
        } catch (const std::exception& e) {
            log_line("the worker's tool " + name + " was not listed: " + e.what());
        }
    }
    server.add_tool(reload_tool(link, calls));
    server.add_tool(call_tool(link, calls));
    const int code = server.run_stdio();
    link.close();
    return code;
}
