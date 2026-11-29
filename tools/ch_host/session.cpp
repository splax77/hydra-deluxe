// The Frida session. See session.h for what it does; the Python it replaces
// is tools/ch_mcp/frida_attach.py (removed; git show b205e16ed:tools/ch_mcp/frida_attach.py).

// frida-core.h goes first and windows.h is trimmed, as tools/frida_probe
// says, so a winsock2.h GLib's headers bring in never meets winsock.h.
#include <frida-core.h>

#include "session.h"

#include <atomic>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>

#include "agent_stamp.h"
#include "core/count_words.h"
#include "core/winstr.h"

namespace ch_host {

namespace {

// The reason gone_reason holds after the caller's own detach.
constexpr const char* kDetachedByCaller = "detached by the caller";

void init_frida_once() {
    static std::once_flag once;
    std::call_once(once, [] { frida_init(); });
}

// The line for a session Frida dropped; run_agent and LiveSession both give it.
std::string detached_text(const std::string& reason) { return "session detached: " + reason; }

// Frida's own word for why a session went, such as "process-terminated".
std::string detach_reason_word(FridaSessionDetachReason reason) {
    auto* klass = static_cast<GEnumClass*>(g_type_class_ref(FRIDA_TYPE_SESSION_DETACH_REASON));
    const GEnumValue* value = g_enum_get_value(klass, static_cast<gint>(reason));
    std::string word = value != nullptr ? value->value_nick : std::to_string(static_cast<int>(reason));
    g_type_class_unref(klass);
    return word;
}

std::string take_error(GError*& error) {
    std::string text = error != nullptr && error->message != nullptr ? error->message : "no error text";
    g_clear_error(&error);
    return text;
}

// A payload's error text: the text itself when it is text, else its JSON.
std::string error_text(const nlohmann::json& value) {
    return value.is_string() ? value.get<std::string>() : value.dump();
}

// What a Frida message's error description says.
std::string description_of(const nlohmann::json& message) {
    const auto it = message.find("description");
    if (it == message.end()) return "None";
    return error_text(*it);
}

// The local device, its manager and one session on it.
struct Link {
    FridaDeviceManager* manager = nullptr;
    FridaDevice* device = nullptr;
    FridaSession* session = nullptr;
};

enum class AttachOutcome { attached, not_running, failed };

// Attaches to `target`. On not_running or failed nothing stays attached and
// `why` says what Frida said.
AttachOutcome attach(const AttachTarget& target, Link& link, std::string& why) {
    init_frida_once();
    GError* error = nullptr;
    link.manager = frida_device_manager_new();
    FridaDeviceList* devices = frida_device_manager_enumerate_devices_sync(link.manager, nullptr, &error);
    if (error != nullptr) {
        why = "enumerating Frida's devices failed: " + take_error(error);
    } else {
        const gint count = frida_device_list_size(devices);
        for (gint i = 0; i != count; ++i) {
            FridaDevice* device = frida_device_list_get(devices, i);
            if (link.device == nullptr && frida_device_get_dtype(device) == FRIDA_DEVICE_TYPE_LOCAL) {
                link.device = device;  // keeps the reference frida_device_list_get gave
            } else {
                g_object_unref(device);
            }
        }
        if (link.device == nullptr) why = "Frida listed no local device";
    }
    if (devices != nullptr) frida_unref(devices);

    AttachOutcome outcome = AttachOutcome::failed;
    if (link.device != nullptr) {
        guint pid = 0;
        bool have_pid = false;
        if (target.pid) {
            pid = *target.pid;
            have_pid = true;
        } else {
            FridaProcess* process = frida_device_get_process_by_name_sync(
                link.device, target.process_name.c_str(), nullptr, nullptr, &error);
            if (error != nullptr) {
                const bool missing = error->domain == FRIDA_ERROR && error->code == FRIDA_ERROR_PROCESS_NOT_FOUND;
                why = take_error(error);
                if (missing) outcome = AttachOutcome::not_running;
            } else {
                pid = frida_process_get_pid(process);
                have_pid = true;
                frida_unref(process);
            }
        }
        if (have_pid) {
            link.session = frida_device_attach_sync(link.device, pid, nullptr, nullptr, &error);
            if (error != nullptr) {
                const bool missing = error->domain == FRIDA_ERROR && error->code == FRIDA_ERROR_PROCESS_NOT_FOUND;
                why = take_error(error);
                link.session = nullptr;
                if (missing) outcome = AttachOutcome::not_running;
            } else {
                outcome = AttachOutcome::attached;
            }
        }
    }
    return outcome;
}

// Detaches the session; the text Frida gave when the detach failed, else
// nullopt.
std::optional<std::string> detach_session(Link& link) {
    if (link.session == nullptr) return std::nullopt;
    GError* error = nullptr;
    frida_session_detach_sync(link.session, nullptr, &error);
    if (error != nullptr) return take_error(error);
    return std::nullopt;
}

// Drops every reference the link holds.
void release(Link& link) {
    if (link.session != nullptr) frida_unref(link.session);
    if (link.device != nullptr) frida_unref(link.device);
    if (link.manager != nullptr) {
        frida_device_manager_close_sync(link.manager, nullptr, nullptr);
        frida_unref(link.manager);
    }
    link = Link{};
}

// Creates and loads a script; on failure throws std::runtime_error with
// Frida's text and leaves `script` null.
FridaScript* create_and_load(FridaSession* session, const std::string& source, const std::string& name,
                             GCallback on_message, gpointer user_data, gulong& handler) {
    GError* error = nullptr;
    FridaScriptOptions* options = frida_script_options_new();
    frida_script_options_set_name(options, name.c_str());
    FridaScript* script = frida_session_create_script_sync(session, source.c_str(), options, nullptr, &error);
    g_object_unref(options);
    if (error != nullptr) throw std::runtime_error(take_error(error));
    handler = g_signal_connect(script, "message", on_message, user_data);
    frida_script_load_sync(script, nullptr, &error);
    if (error != nullptr) {
        g_signal_handler_disconnect(script, handler);
        handler = 0;
        frida_unref(script);
        throw std::runtime_error(take_error(error));
    }
    return script;
}

std::string script_name(const std::string& agent_path) {
    return hydra::wide_to_utf8(hydra::os_path(agent_path).stem().wstring());
}

std::vector<std::uint8_t> bytes_of(GBytes* data) {
    gsize size = 0;
    const auto* p = static_cast<const std::uint8_t*>(g_bytes_get_data(data, &size));
    return std::vector<std::uint8_t>(p, p + size);
}

}  // namespace

std::string end_reason_text(EndReason reason) {
    switch (reason) {
        case EndReason::done: return "done";
        case EndReason::agent_error: return "error";
        case EndReason::script_error: return "script error";
        case EndReason::cap: return "cap";
        case EndReason::detached: return "detached";
        case EndReason::not_running: return "not running";
        case EndReason::refused_agent: return "refused agent";
        case EndReason::stopped: return "stopped";
    }
    return "unknown";
}

std::optional<EndReason> ends_run(const nlohmann::json& payload) {
    if (payload.is_object()) {
        if (payload.contains("error")) return EndReason::agent_error;
        if (payload.contains("done")) return EndReason::done;
    }
    return std::nullopt;
}

SessionError::SessionError(EndReason reason, const std::string& message, std::optional<nlohmann::json> reply)
    : std::runtime_error(message), reason_(reason), reply_(std::move(reply)) {}

// ---- run_agent ---------------------------------------------------------------

void RunStop::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopped_ = true;
    }
    waker_.wake();
}

bool RunStop::stopped() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stopped_;
}

namespace {

struct RunState {
    std::mutex mutex;
    Waker own_waker;
    // The waker the run waits on: the caller's RunStop's when it gave one,
    // so a stop() and an agent message wake the same wait.
    Waker* waker = &own_waker;
    bool ended = false;
    RunResult result;
    std::FILE* log = nullptr;  // null once closed
    const OnPayload* on_payload = nullptr;

    // Called with `mutex` held.
    void finish(EndReason reason, std::optional<std::string> error = std::nullopt) {
        if (ended) return;
        result.reason = reason;
        if (error) result.error = std::move(error);
        ended = true;
    }
};

void run_on_message(FridaScript*, const gchar* text, GBytes*, gpointer user_data) {
    auto* run = static_cast<RunState*>(user_data);
    const nlohmann::json message = nlohmann::json::parse(text, nullptr, false);
    {
        std::lock_guard<std::mutex> lock(run->mutex);
        // A late message, after the log closed, is not written.
        if (run->log == nullptr) return;
        std::fputs(text, run->log);
        std::fputc('\n', run->log);
        std::fflush(run->log);
        if (message.is_object()) {
            const std::string kind = message.value("type", "");
            if (kind == "send") {
                const nlohmann::json payload = message.value("payload", nlohmann::json());
                run->result.payloads.push_back(payload);
                const std::optional<EndReason> reason = (*run->on_payload)(payload);
                if (reason) {
                    std::optional<std::string> error;
                    if (payload.is_object() && payload.contains("error")) error = error_text(payload["error"]);
                    run->finish(*reason, error);
                }
            } else if (kind == "error") {
                run->finish(EndReason::script_error, description_of(message));
            }
        }
    }
    run->waker->wake();
}

void run_on_detached(FridaSession*, FridaSessionDetachReason reason, FridaCrash*, gpointer user_data) {
    auto* run = static_cast<RunState*>(user_data);
    {
        std::lock_guard<std::mutex> lock(run->mutex);
        run->finish(EndReason::detached, detached_text(detach_reason_word(reason)));
    }
    run->waker->wake();
}

}  // namespace

RunResult run_agent(const std::string& agent_path, const AttachTarget& target, const Cap& cap,
                    const OnPayload& on_payload, const std::string& log_path, const nlohmann::json& start,
                    const OutLine& out, RunStop* stop) {
    if (const std::optional<std::string> refusal = check_agent(agent_path)) {
        out(*refusal);
        RunResult refused;
        refused.reason = EndReason::refused_agent;
        refused.cap = cap;
        refused.error = *refusal;
        return refused;
    }
    const std::string source = hydra::read_file_text(agent_path);

    Link link;
    std::string why;
    const AttachOutcome outcome = attach(target, link, why);
    if (outcome != AttachOutcome::attached) {
        release(link);
        if (outcome == AttachOutcome::not_running) {
            const std::string what =
                target.pid ? "process " + std::to_string(*target.pid) : target.process_name;
            out(what + " is not running; nothing attached");
            RunResult none;
            none.reason = EndReason::not_running;
            none.cap = cap;
            return none;
        }
        throw std::runtime_error("attaching failed: " + why);
    }

    RunState run;
    run.result.reason = EndReason::cap;
    run.result.cap = cap;
    run.on_payload = &on_payload;
    if (stop != nullptr) run.waker = &stop->waker();
    gulong detached_handler = 0;
    gulong message_handler = 0;
    FridaScript* script = nullptr;
    std::string failure;
    try {
        run.log = hydra::fopen_utf8(log_path, L"wb");
        if (run.log == nullptr) throw std::runtime_error("cannot open " + log_path + " for writing");
        detached_handler = g_signal_connect(link.session, "detached", G_CALLBACK(run_on_detached), &run);
        script = create_and_load(link.session, source, script_name(agent_path), G_CALLBACK(run_on_message), &run,
                                 message_handler);
        nlohmann::json message = start.is_object() ? start : nlohmann::json::object();
        message["type"] = "start";
        message["cap_s"] = cap.seconds;
        frida_script_post(script, message.dump().c_str(), nullptr);
        const WaitResult waited = wait_capped(
            cap,
            [&run, stop] {
                if (stop != nullptr && stop->stopped()) return true;
                std::lock_guard<std::mutex> lock(run.mutex);
                return run.ended;
            },
            run.waker);
        if (!waited.capped() && stop != nullptr && stop->stopped()) {
            // Only a run nothing else ended is stopped; finish keeps an
            // earlier end. It ends before the detach below, as the cap does.
            std::lock_guard<std::mutex> lock(run.mutex);
            run.finish(EndReason::stopped);
        }
        if (waited.capped()) {
            std::size_t seen = 0;
            bool was_cap = false;
            {
                // The run ends here, before the detach below: Frida answers
                // that detach through the detached signal, which must not
                // replace the cap end.
                std::lock_guard<std::mutex> lock(run.mutex);
                was_cap = !run.ended;
                run.finish(EndReason::cap);
                seen = run.result.payloads.size();
            }
            if (was_cap) {
                out(waited.cap_line() + " before the agent finished; " +
                    hydra::counted(static_cast<int64_t>(seen), "message", "messages") + " seen");
            }
        }
    } catch (const std::exception& e) {
        failure = e.what();
    }
    {
        // A run that failed before it ended ends here, so the detached
        // signal our own detach brings cannot name it.
        std::lock_guard<std::mutex> lock(run.mutex);
        run.finish(EndReason::cap);
    }
    if (const std::optional<std::string> refused = detach_session(link)) out("detach reported: " + *refused);
    if (script != nullptr) {
        g_signal_handler_disconnect(script, message_handler);
        frida_unref(script);
    }
    if (detached_handler != 0) g_signal_handler_disconnect(link.session, detached_handler);
    release(link);
    {
        std::lock_guard<std::mutex> lock(run.mutex);
        if (run.log != nullptr) std::fclose(run.log);
        run.log = nullptr;
    }
    if (!failure.empty()) throw std::runtime_error(failure);
    return run.result;
}

// ---- LiveSession -------------------------------------------------------------

namespace {

// The one request waiting for its reply.
struct Pending {
    long long id = 0;
    bool settled = false;
    std::optional<nlohmann::json> reply;
    std::optional<ReadFailed> failure;
};

}  // namespace

struct LiveSession::State {
    // Frida calls the handlers on its own thread; `mutex` guards every field
    // below except the log file, which belongs to the writer thread.
    mutable std::mutex mutex;
    Waker replies;  // woken when a pending request settles or the session goes

    Link link;
    FridaScript* script = nullptr;
    gulong message_handler = 0;
    gulong detached_handler = 0;

    // The lines waiting for the writer. `log_open` is false until the log
    // opens and false again once detach has ended it, after which a message
    // is not logged.
    std::deque<std::string> lines;
    bool log_open = false;
    bool log_end = false;       // detach asked the writer to finish
    bool writer_done = false;   // the writer closed the file
    Waker writer_wake;          // woken when a line is queued or the log ends
    Waker writer_finished;      // woken when the writer closes the file
    std::thread writer;

    long long next_id = 0;
    std::shared_ptr<Pending> pending;
    Listener listener;
    bool attached_once = false;
    bool detach_called = false;
    bool alive = false;
    std::optional<std::string> gone_reason;

    std::string log_path;
    Cap log_writer_cap;
    OutLine out;

    // Gives `message` to the waiting request when it is that request's reply
    // or a script error. Called with `mutex` held.
    void hand_over(const nlohmann::json& message) {
        if (pending == nullptr || pending->settled || !message.is_object()) return;
        const std::string kind = message.value("type", "");
        if (kind == "send") {
            const auto payload = message.find("payload");
            if (payload != message.end() && payload->is_object()) {
                const auto id = payload->find("id");
                if (id != payload->end() && id->is_number_integer() && id->get<long long>() == pending->id) {
                    pending->reply = *payload;
                    pending->settled = true;
                }
            }
        } else if (kind == "error") {
            pending->failure.emplace(EndReason::script_error,
                                     end_reason_text(EndReason::script_error) + ": " + description_of(message));
            pending->settled = true;
        }
    }
};

namespace {

void live_on_message(FridaScript*, const gchar* text, GBytes* data, gpointer user_data) {
    auto* state = static_cast<LiveSession::State*>(user_data);
    const nlohmann::json message = nlohmann::json::parse(text, nullptr, false);
    Listener listener;
    {
        // The reply is handed over first and the line only queued, so no
        // file call stands between a reply and its request. Queuing under
        // the lock keeps the lines in arrival order.
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->log_open) return;
        state->hand_over(message);
        state->lines.push_back(std::string(text) + "\n");
        listener = state->listener;
    }
    state->writer_wake.wake();
    state->replies.wake();
    if (!listener || !message.is_object() || message.value("type", "") != "send") return;
    const auto payload = message.find("payload");
    if (payload == message.end() || !payload->is_object() || payload->contains("id")) return;
    if (data != nullptr) {
        const std::vector<std::uint8_t> bytes = bytes_of(data);
        listener(*payload, &bytes);
    } else {
        listener(*payload, nullptr);
    }
}

void live_on_detached(FridaSession*, FridaSessionDetachReason reason, FridaCrash*, gpointer user_data) {
    auto* state = static_cast<LiveSession::State*>(user_data);
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->gone_reason) state->gone_reason = detached_text(detach_reason_word(reason));
        state->alive = false;
        if (state->pending != nullptr && !state->pending->settled) {
            state->pending->failure.emplace(EndReason::detached, *state->gone_reason);
            state->pending->settled = true;
        }
    }
    state->replies.wake();
}

// The writer thread: writes each queued line and flushes it before the next,
// so a crash keeps every line written so far, then closes the file once
// detach ends the log. A write that fails stops the log there and says so;
// the requests go on, and later lines are dropped. It waits for lines through
// wait_capped, one log_writer_cap at a time, for as long as the session
// lives: a cap that passes with no line only means none came.
void write_log(std::shared_ptr<LiveSession::State> state, std::FILE* log) {
    bool failed = false;
    for (;;) {
        wait_capped(
            state->log_writer_cap,
            [&state] {
                std::lock_guard<std::mutex> lock(state->mutex);
                return !state->lines.empty() || state->log_end;
            },
            &state->writer_wake);
        std::deque<std::string> batch;
        bool end = false;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            batch.swap(state->lines);
            end = state->log_end;
        }
        for (const std::string& line : batch) {
            if (failed) break;
            if (std::fputs(line.c_str(), log) < 0 || std::fflush(log) != 0) {
                failed = true;
                if (state->out)
                    state->out("writing " + state->log_path +
                               " failed; the log stops here and the requests go on");
            }
        }
        if (end) break;
    }
    if (std::fclose(log) != 0 && !failed && state->out) state->out("closing " + state->log_path + " failed");
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->writer_done = true;
    }
    state->writer_finished.wake();
}

}  // namespace

LiveSession::LiveSession(LiveSessionOptions options)
    : options_(std::move(options)), state_(std::make_shared<State>()) {
    state_->log_path = options_.log_path;
    state_->log_writer_cap = options_.log_writer_cap;
    state_->out = options_.out;
}

LiveSession::~LiveSession() {
    detach();
    // A writer still busy past its cap finishes on its own; it holds the
    // state it needs.
    if (state_->writer.joinable()) state_->writer.detach();
}

nlohmann::json LiveSession::start(const Cap& cap) {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->attached_once) throw std::logic_error("this LiveSession has already attached once");
        state_->attached_once = true;
    }
    if (const std::optional<std::string> refusal = check_agent(options_.agent_path))
        throw AttachFailed(EndReason::refused_agent, *refusal);
    const std::string source = hydra::read_file_text(options_.agent_path);
    Link link;
    std::string why;
    const AttachOutcome outcome = attach(options_.target, link, why);
    if (outcome != AttachOutcome::attached) {
        release(link);
        if (outcome == AttachOutcome::not_running) {
            const std::string what = options_.target.pid ? "process " + std::to_string(*options_.target.pid)
                                                         : options_.target.process_name;
            throw AttachFailed(EndReason::not_running, what + " is not running; nothing attached");
        }
        throw std::runtime_error("attaching failed: " + why);
    }
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->link = link;
    }
    bool started = false;
    try {
        std::FILE* log = hydra::fopen_utf8(options_.log_path, L"wb");
        if (log == nullptr) throw std::runtime_error("cannot open " + options_.log_path + " for writing");
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->log_open = true;
        }
        state_->writer = std::thread(write_log, state_, log);
        state_->detached_handler =
            g_signal_connect(link.session, "detached", G_CALLBACK(live_on_detached), state_.get());
        FridaScript* script = nullptr;
        gulong handler = 0;
        try {
            script = create_and_load(link.session, source, script_name(options_.agent_path),
                                     G_CALLBACK(live_on_message), state_.get(), handler);
        } catch (const std::exception& e) {
            throw AttachFailed(EndReason::script_error,
                               end_reason_text(EndReason::script_error) + ": loading the agent failed: " + e.what());
        }
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->script = script;
            state_->message_handler = handler;
            if (!state_->gone_reason) state_->alive = true;
        }
        nlohmann::json first;
        try {
            first = do_request({{"type", "read"}}, cap, "the first read");
        } catch (const ReadFailed& e) {
            throw AttachFailed(e.reason(), std::string(e.what()) + "; detached");
        }
        started = true;
        return first;
    } catch (...) {
        if (!started) detach();
        throw;
    }
}

nlohmann::json LiveSession::read(const Cap& cap) { return do_request({{"type", "read"}}, cap, "the read"); }

nlohmann::json LiveSession::request(const nlohmann::json& message, const Cap& cap) {
    if (!message.is_object() || !message.contains("type") || !message["type"].is_string())
        throw std::invalid_argument("a request is an object with a text 'type': " + message.dump());
    if (message.contains("id")) throw std::invalid_argument("a request carries no 'id' of its own: " + message.dump());
    return do_request(message, cap, "the " + message["type"].get<std::string>() + " request");
}

nlohmann::json LiveSession::do_request(const nlohmann::json& message, const Cap& cap, const std::string& what) {
    std::shared_ptr<Pending> pending;
    FridaScript* script = nullptr;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (!state_->alive)
            throw ReadFailed(EndReason::detached,
                             "no session for " + what + ": " + state_->gone_reason.value_or("not attached"));
        pending = std::make_shared<Pending>();
        pending->id = ++state_->next_id;
        state_->pending = pending;
        script = state_->script;
        // Held so a detach on another thread cannot free the script before
        // the post below.
        g_object_ref(script);
    }
    nlohmann::json posted = message;
    posted["id"] = pending->id;
    // Outside the lock: the reply may arrive on Frida's thread before post
    // returns. A session the game dropped is caught by the detached signal,
    // which settles this request.
    frida_script_post(script, posted.dump().c_str(), nullptr);
    g_object_unref(script);
    const WaitResult waited = wait_capped(
        cap,
        [this, &pending] {
            std::lock_guard<std::mutex> lock(state_->mutex);
            return pending->settled;
        },
        &state_->replies);
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->pending == pending) state_->pending = nullptr;
        // Settled from here on, so a reply that comes now is only logged.
        if (!pending->settled) pending->settled = true;
    }
    if (pending->failure) throw *pending->failure;
    if (!pending->reply)
        throw ReadFailed(EndReason::cap, "no reply to " + what + " within the cap: " + waited.cap_line());
    nlohmann::json reply = *pending->reply;
    reply.erase("id");
    if (reply.contains("error"))
        throw ReadFailed(EndReason::agent_error, "the agent sent an error: " + error_text(reply["error"]), reply);
    return reply;
}

std::string LiveSession::detach() {
    Link link;
    std::optional<std::string> dropped;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->detach_called) return "already detached (" + state_->gone_reason.value_or("None") + ")";
        state_->detach_called = true;
        dropped = state_->gone_reason;
        if (!dropped) state_->gone_reason = kDetachedByCaller;
        state_->alive = false;
        link = state_->link;
    }
    if (link.session == nullptr) return "nothing attached";
    std::string line = dropped ? "already gone: " + *dropped : "detached";
    // Outside the lock: Frida answers a detach through the detached signal,
    // which takes the lock itself. A session the game already dropped may
    // refuse a second detach.
    if (const std::optional<std::string> refused = detach_session(link)) {
        if (options_.out) options_.out("detach reported: " + *refused);
    }
    FridaScript* script = nullptr;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        script = state_->script;
        state_->script = nullptr;
        state_->link = Link{};
        // Ends the log: a message from here on is not logged.
        state_->log_open = false;
        state_->log_end = true;
    }
    if (script != nullptr) {
        g_signal_handler_disconnect(script, state_->message_handler);
        frida_unref(script);
    }
    if (state_->detached_handler != 0) g_signal_handler_disconnect(link.session, state_->detached_handler);
    release(link);
    state_->writer_wake.wake();
    if (state_->writer.joinable()) {
        const WaitResult waited = wait_capped(
            state_->log_writer_cap,
            [this] {
                std::lock_guard<std::mutex> lock(state_->mutex);
                return state_->writer_done;
            },
            &state_->writer_finished);
        if (waited.capped()) {
            line += "; the log may lack its last lines: its writer was still busy when " + waited.cap_line() +
                    " after the detach";
            state_->writer.detach();
        } else {
            state_->writer.join();
        }
    }
    return line;
}

void LiveSession::listen(Listener listener) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->listener = std::move(listener);
}

bool LiveSession::alive() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->alive;
}

std::optional<std::string> LiveSession::gone_reason() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->gone_reason;
}

}  // namespace ch_host
