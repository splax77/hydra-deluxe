// The clock run's summary and the note trace's core. See trace_tools.h; the
// Python it replaces is summarize_clock in tools/ch_mcp/frida_attach.py and
// tools/ch_mcp/trace_hits.py.
//
// run_agent (session.h) collects a run's payloads. A clock sample is a
// payload carrying `songTime`; agent/clock.ts owns its shape. A trace call is
// a payload carrying `call`; agent/trace.ts owns its shape.

#include "trace_tools.h"

#include <cmath>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "read_tools.h"
#include "waits.h"

namespace ch_host::trace {

using nlohmann::json;

namespace {

bool is_sample(const json& payload) { return payload.is_object() && payload.contains("songTime"); }

// A song time as the summary prints it: the number as the agent sent it.
std::string time_text(const json& value) { return value.dump(); }

// Whether a later sample's songTime is before an earlier one's. A value that
// is not a number compares as Python's would not; the agent always sends a
// number.
bool before(const json& later, const json& earlier) {
    return later.is_number() && earlier.is_number() && later.get<double>() < earlier.get<double>();
}

}  // namespace

// The clock run's summary lines: how many samples, the first and last
// `songTime`, how many times `songTime` went backwards (a song restart that
// keeps the same GameManager shows up as one), whether `isSongOver` went true,
// and the error if one came.
std::vector<std::string> summarize_clock(const RunResult& result) {
    std::vector<const json*> samples;
    for (const json& payload : result.payloads) {
        if (is_sample(payload)) samples.push_back(&payload);
    }
    std::vector<std::string> lines;
    lines.push_back("ended: " + end_reason_text(result.reason));
    lines.push_back("samples: " + std::to_string(samples.size()));
    if (!samples.empty()) {
        lines.push_back("songTime: first " + time_text(samples.front()->at("songTime")) + ", last " +
                        time_text(samples.back()->at("songTime")));
    } else {
        lines.push_back("songTime: no samples");
    }
    int backwards = 0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        if (before(samples[i]->at("songTime"), samples[i - 1]->at("songTime"))) ++backwards;
    }
    lines.push_back("songTime went backwards: " + std::to_string(backwards) + " times");
    bool went_over = false;
    for (const json* sample : samples) {
        auto over = sample->find("isSongOver");
        if (over != sample->end() && over->is_boolean() && over->get<bool>()) went_over = true;
    }
    lines.push_back(std::string("isSongOver went true: ") + (went_over ? "yes" : "no"));
    if (result.error) lines.push_back("error: " + *result.error);
    return lines;
}

// ---- the note trace ------------------------------------------------------------

namespace {

// The agent sends songTime in seconds, the game's unit; the notes are in ms.
constexpr double kMsPerS = 1000.0;

double call_ms_of(const json& call) { return call.at("songTime").get<double>() * kMsPerS; }

}  // namespace

std::vector<Note> manifest_notes(const std::string& song_folder) {
    const std::string path = hydra::join_folder(song_folder, "manifest.json");
    std::string text;
    try {
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        throw std::runtime_error("cannot read " + path + ": " + e.what());
    }
    const json manifest = json::parse(text, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("notes") || !manifest["notes"].is_array())
        throw std::runtime_error(path + " holds no `notes` list");
    std::vector<Note> notes;
    for (const json& n : manifest["notes"]) {
        if (!n.is_object() || !n.contains("index") || !n.contains("time_ms") || !n["index"].is_number_integer() ||
            !n["time_ms"].is_number())
            throw std::runtime_error(path + " has a note without a whole `index` and a numeric `time_ms`: " + n.dump());
        notes.push_back(Note{n["index"].get<long long>(), n["time_ms"].get<double>()});
    }
    return notes;
}

std::vector<json> with_key(const std::vector<json>& payloads, const std::string& key) {
    std::vector<json> found;
    for (const json& p : payloads) {
        if (p.is_object() && p.contains(key)) found.push_back(p);
    }
    return found;
}

std::vector<LinedUp> line_up(const std::vector<json>& calls, const std::vector<Note>& notes) {
    std::vector<LinedUp> out;
    if (notes.empty()) return out;
    for (const json& call : calls) {
        const double call_ms = call_ms_of(call);
        // The first nearest note in the notes' order, as Python's min() picks.
        const Note* best = &notes.front();
        for (const Note& n : notes) {
            if (std::fabs(call_ms - n.time_ms) < std::fabs(call_ms - best->time_ms)) best = &n;
        }
        out.push_back(LinedUp{call, call_ms, best->index, best->time_ms, call_ms - best->time_ms});
    }
    return out;
}

int count_within(const std::vector<LinedUp>& lined, double limit_ms) {
    int count = 0;
    for (const LinedUp& x : lined) {
        if (std::fabs(x.diff_ms) <= limit_ms) ++count;
    }
    return count;
}

int notes_without_call(const std::vector<json>& calls, const std::vector<Note>& notes, double limit_ms) {
    std::vector<double> call_ms;
    for (const json& call : calls) call_ms.push_back(call_ms_of(call));
    int count = 0;
    for (const Note& n : notes) {
        bool close_by = false;
        for (double t : call_ms) {
            if (std::fabs(t - n.time_ms) <= limit_ms) {
                close_by = true;
                break;
            }
        }
        if (!close_by) ++count;
    }
    return count;
}

std::string ended_line(const RunResult& result) {
    const std::vector<json> done = with_key(result.payloads, "done");
    const std::string said = done.empty() ? "" : " (agent: " + value_text(done.back()["done"]) + ")";
    return "ended: " + end_reason_text(result.reason) + said;
}

// ---- TraceRun --------------------------------------------------------------------

struct TraceRun::State {
    Options options;
    RunStop stop;
    mutable std::mutex mutex;
    std::vector<json> payloads;
    std::vector<std::string> lines;
    std::optional<RunResult> result;
    std::optional<std::string> failure;
    bool done = false;
    Waker finished;  // woken when the thread has set `done`
    std::thread thread;
};

TraceRun::TraceRun(Options options) : state_(std::make_shared<State>()) { state_->options = std::move(options); }

TraceRun::~TraceRun() {
    // A thread still running finishes on its own: it holds the state, and
    // the stop below ends its wait at once.
    state_->stop.stop();
    if (state_->thread.joinable()) state_->thread.detach();
}

void TraceRun::start() {
    if (state_->thread.joinable()) throw std::logic_error("this TraceRun has already started");
    std::shared_ptr<State> s = state_;
    s->thread = std::thread([s] {
        const OnPayload on_payload = [s](const json& payload) {
            {
                std::lock_guard<std::mutex> lock(s->mutex);
                s->payloads.push_back(payload);
            }
            return ends_run(payload);
        };
        const OutLine out = [s](const std::string& line) {
            std::lock_guard<std::mutex> lock(s->mutex);
            s->lines.push_back(line);
        };
        std::optional<RunResult> result;
        std::optional<std::string> failure;
        try {
            result = run_agent(s->options.agent_path, s->options.target, s->options.cap, on_payload,
                               s->options.log_path, s->options.settings, out, &s->stop);
        } catch (const std::exception& e) {
            failure = e.what();
        }
        {
            std::lock_guard<std::mutex> lock(s->mutex);
            s->result = std::move(result);
            s->failure = std::move(failure);
            s->done = true;
        }
        s->finished.wake();
    });
}

bool TraceRun::stop(const Cap& cap) {
    state_->stop.stop();
    wait_capped(cap, [this] { return ended(); }, &state_->finished);
    if (ended() && state_->thread.joinable()) state_->thread.join();
    return ended();
}

bool TraceRun::ended() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->done;
}

std::vector<json> TraceRun::payloads() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->payloads;
}

std::vector<json> TraceRun::calls() const { return with_key(payloads(), "call"); }

std::optional<RunResult> TraceRun::result() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->result;
}

std::optional<std::string> TraceRun::failure() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->failure;
}

std::string TraceRun::ended_text() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!state_->done) return "ended: not yet; the trace is still running";
    if (state_->failure) return "ended: failed (" + *state_->failure + ")";
    return ended_line(*state_->result);
}

std::vector<std::string> TraceRun::lines() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->lines;
}

}  // namespace ch_host::trace
