// The clock run's summary and the note trace's core, ported from
// tools/ch_mcp/frida_attach.py (summarize_clock) and tools/ch_mcp/trace_hits.py
// (TraceSession, line_up and the counts beside it).
//
// TraceRun runs one args-mode trace agent through run_agent on its own
// thread, so a caller reads the calls while the song plays and may stop the
// trace before its cap (session.h's RunStop). The tools ch_trace_start,
// ch_notes and ch_trace_stop are built on it.

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "session.h"

namespace ch_host::trace {

// The clock run's summary lines (frida_attach.py's summarize_clock).
std::vector<std::string> summarize_clock(const RunResult& result);

// One note a trace lines its calls up with: the manifest's `index` and
// `time_ms` (probe_songs.manifest owns the shape).
struct Note {
    long long index = 0;
    double time_ms = 0;
};

// The notes of a probe song's manifest.json in `song_folder`. Throws
// std::runtime_error naming the path when it is missing or not that shape.
std::vector<Note> manifest_notes(const std::string& song_folder);

// One call next to the note nearest its songTime.
struct LinedUp {
    nlohmann::json call;
    double call_ms = 0;
    long long note_index = 0;
    double note_ms = 0;
    double diff_ms = 0;  // the call's time minus the note's
};

// The payloads that carry `key`, in order.
std::vector<nlohmann::json> with_key(const std::vector<nlohmann::json>& payloads, const std::string& key);

// Each call next to the note nearest its songTime; on a tie the earlier note
// wins. Empty when `notes` is.
std::vector<LinedUp> line_up(const std::vector<nlohmann::json>& calls, const std::vector<Note>& notes);

// How many calls sit within `limit_ms` of their nearest note, either side,
// the limit itself included.
int count_within(const std::vector<LinedUp>& lined, double limit_ms);

// How many notes have no call within `limit_ms`, either side, the limit
// itself included. count_within counts calls; this counts notes, so a note
// no call came near is not hidden by a call paired with it from afar.
int notes_without_call(const std::vector<nlohmann::json>& calls, const std::vector<Note>& notes, double limit_ms);

// How the run ended, plus the agent's own reason when it sent a `done`.
std::string ended_line(const RunResult& result);

// One trace on its own thread. Every field the thread shares lives in State,
// which the thread holds too, so a TraceRun dropped while its thread still
// runs leaves nothing dangling.
class TraceRun {
public:
    struct Options {
        std::string agent_path;
        AttachTarget target;
        Cap cap;  // the wall cap run_agent detaches on
        std::string log_path;
        nlohmann::json settings;  // the agent's start settings
    };

    explicit TraceRun(Options options);
    ~TraceRun();
    TraceRun(const TraceRun&) = delete;
    TraceRun& operator=(const TraceRun&) = delete;

    void start();
    // Asks the run to end and waits at most `cap` for it to detach. True when
    // the run has ended.
    bool stop(const Cap& cap);
    bool ended() const;
    // Every payload the agent has sent so far, in order (a copy).
    std::vector<nlohmann::json> payloads() const;
    // The `call` payloads so far.
    std::vector<nlohmann::json> calls() const;
    // The finished run, nullopt while it runs. A run_agent that threw gives
    // nullopt here and its text through failure().
    std::optional<RunResult> result() const;
    std::optional<std::string> failure() const;
    // ended_line for the finished run, or the line for one still running or
    // one that failed.
    std::string ended_text() const;
    // The runner's own lines (a cap, a refused detach, not running), kept
    // here because an MCP server's stdout is its protocol channel.
    std::vector<std::string> lines() const;

    struct State;

private:
    std::shared_ptr<State> state_;
};

}  // namespace ch_host::trace
