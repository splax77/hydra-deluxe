// The Frida session: attach to one process, load one compiled agent, pass
// messages to it and keep every message it sends, one JSON line each.
//
// Two forms, ported from tools/ch_mcp/frida_attach.py (removed; git show b205e16ed:tools/ch_mcp/frida_attach.py):
//
//   run_agent    attaches, loads the agent, posts its start message with the
//                cap, writes each message to a log, and detaches on every
//                way out (a normal end, the cap, an exception).
//   LiveSession  stays attached with one request/response agent loaded and
//                posts each request until it is detached. Each request goes
//                out with the next id and takes only the reply that carries
//                the same id, so a late reply is logged and dropped.
//
// Every wait goes through wait_capped (waits.h). Every cap is the caller's,
// read by name from run_limits.json; this file holds none. The Safety rules
// the session keeps are on docs/agents/clone-hero-mcp.md, "Safety rules".
//
// The session calls frida_init() itself, once per process. Frida delivers
// messages on its own thread, so a listener must return quickly and must not
// call back into the session.

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"
#include "waits.h"

namespace ch_host {

// How a run or a read ended. end_reason_text gives the words the replies
// and the logs use.
enum class EndReason {
    done,           // the agent said it was finished
    agent_error,    // the agent sent an error and stopped
    script_error,   // the agent's JavaScript threw, or would not load
    cap,            // the cap passed before the agent finished
    detached,       // the process closed or Frida dropped the session
    not_running,    // nothing to attach to
    refused_agent,  // the agent's build stamp is stale or missing (agent_stamp.h)
    stopped,        // the caller's RunStop ended the run before the agent did
};

std::string end_reason_text(EndReason reason);

// Which process to attach to: by process id when `pid` is set, otherwise by
// `process_name` (such as the game's exe name, which the caller supplies).
struct AttachTarget {
    std::string process_name;
    std::optional<std::uint32_t> pid;
};

// Prints one line of the session's own report (a cap reached, a detach that
// reported an error). The tool that owns the session decides where it goes.
// It may be called from the log writer's thread.
using OutLine = std::function<void(const std::string&)>;

// ---- run_agent ---------------------------------------------------------------

struct RunResult {
    EndReason reason = EndReason::cap;
    Cap cap;                               // the cap the run had
    std::vector<nlohmann::json> payloads;  // every `send` payload, in order
    std::optional<std::string> error;      // the agent's or script's error text
};

// The agents' shared end signal: a payload with an `error` key or a `done`
// key ends the run. nullopt keeps it going.
std::optional<EndReason> ends_run(const nlohmann::json& payload);

// Sees each payload on Frida's thread; returns an end reason to end the run.
using OnPayload = std::function<std::optional<EndReason>(const nlohmann::json& payload)>;

// Ends a run_agent run before its cap, from any thread, as the Python's
// TraceSession.stop() did for ch_trace_stop and ch_method_watch_stop. The run
// waits on this stop's waker, so stop() ends its wait at once. One RunStop
// serves one run, and must outlive it. A stop asked before the run starts
// ends it as soon as its agent is loaded and its start message posted.
class RunStop {
public:
    void stop();
    bool stopped() const;
    Waker& waker() { return waker_; }

private:
    mutable std::mutex mutex_;
    bool stopped_ = false;
    Waker waker_;
};

// Runs the compiled agent at `agent_path` inside `target` for at most `cap`
// and writes every message to `log_path`, one JSON line each. `on_payload`
// sees each payload; when it returns an end reason the run ends. `start`
// holds the agent's own settings: they ride in the start message beside its
// `type` and `cap_s` (the cap's seconds), which they cannot replace. An agent
// check_agent refuses returns EndReason::refused_agent with the refusal as
// its error, and says it through `out`, before anything attaches or any log
// opens. A target that is not running returns EndReason::not_running and
// says so through `out`; any other Frida failure throws std::runtime_error
// after detaching. With `stop` given, a stop() before the agent ends or the
// cap passes ends the run with EndReason::stopped; a run the agent, a detach
// or the cap ended first keeps that reason.
RunResult run_agent(const std::string& agent_path, const AttachTarget& target, const Cap& cap,
                    const OnPayload& on_payload, const std::string& log_path,
                    const nlohmann::json& start, const OutLine& out, RunStop* stop = nullptr);

// ---- LiveSession -------------------------------------------------------------

// An attach or read that failed. `reply` is the agent's whole error reply,
// when there was one, so a caller can read its other keys.
class SessionError : public std::runtime_error {
public:
    SessionError(EndReason reason, const std::string& message,
                 std::optional<nlohmann::json> reply = std::nullopt);
    EndReason reason() const { return reason_; }
    const std::optional<nlohmann::json>& reply() const { return reply_; }

private:
    EndReason reason_;
    std::optional<nlohmann::json> reply_;
};

// start() found nothing to attach to, could not load the agent, or got no
// first reply. Nothing stays attached.
class AttachFailed : public SessionError {
public:
    using SessionError::SessionError;
};

// read() or request() got no reply: the cap passed, the session dropped, or
// the agent reported an error.
class ReadFailed : public SessionError {
public:
    using SessionError::SessionError;
};

// Gets each payload the agent sends with no `id`, on Frida's thread, in the
// order sent. `data` is the binary data the agent sent beside the payload
// (send(message, data) in the agent), or null; the log keeps the payload only.
using Listener = std::function<void(const nlohmann::json& payload,
                                    const std::vector<std::uint8_t>* data)>;

struct LiveSessionOptions {
    std::string agent_path;  // the compiled agent .js
    std::string log_path;    // the JSON-lines message log, written fresh
    AttachTarget target;
    // How long detach() waits for the log writer to finish before it says
    // the log may lack its last lines. The caller reads it by name from
    // run_limits.json (LOG_WRITER_CAP_S).
    Cap log_writer_cap;
    OutLine out;
};

class LiveSession {
public:
    explicit LiveSession(LiveSessionOptions options);
    ~LiveSession();  // detaches, as detach() does, when still attached
    LiveSession(const LiveSession&) = delete;
    LiveSession& operator=(const LiveSession&) = delete;

    // Attaches, loads the agent and returns its reply to the first read,
    // waiting at most `cap`. Throws AttachFailed; an agent check_agent
    // refuses throws it with EndReason::refused_agent and the refusal line
    // as its text, before anything attaches or the log opens. One LiveSession attaches
    // once; a second start() throws std::logic_error. A Frida failure that
    // is not a missing process or a bad agent throws std::runtime_error.
    nlohmann::json start(const Cap& cap);

    // Posts {"type": "read"} with the next id and returns the reply, id
    // removed. A `found: false` reply is data, not a failure. Throws
    // ReadFailed naming the cap, the detach reason or the agent's error.
    nlohmann::json read(const Cap& cap);

    // Posts `message` with the next id. The message names its own text
    // `type` and carries no `id`; anything else throws std::invalid_argument.
    // Fails as read() does, naming the message's type.
    nlohmann::json request(const nlohmann::json& message, const Cap& cap);

    // Detaches once and says what happened. A second call detaches nothing
    // and says the session was already detached.
    std::string detach();

    // Hands every payload with no `id` to `listener`; an empty one stops it.
    void listen(Listener listener);

    bool alive() const;
    // Why the session is gone, once it is; nullopt while it is alive or
    // before start().
    std::optional<std::string> gone_reason() const;

    struct State;  // the fields Frida's thread shares with the caller

private:
    nlohmann::json do_request(const nlohmann::json& message, const Cap& cap, const std::string& what);

    LiveSessionOptions options_;
    std::shared_ptr<State> state_;
};

}  // namespace ch_host
