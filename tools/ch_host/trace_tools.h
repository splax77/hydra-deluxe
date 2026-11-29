// The clock run's summary and the note trace's core, ported from
// tools/ch_mcp/frida_attach.py (summarize_clock) and tools/ch_mcp/trace_hits.py
// (TraceSession, line_up and the counts beside it).
//
// TraceRun runs one args-mode trace agent through run_agent on its own
// thread, so a caller reads the calls while the song plays and may stop the
// trace before its cap (session.h's RunStop). The tools ch_trace_start,
// ch_notes and ch_trace_stop are built on it.

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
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

// The counts against the note window (how many calls have a note within it,
// how many notes have no call within it) are hydra_replay ch-note-counts';
// ch_notes runs it on the trace's log.

// How the run ended, plus the agent's own reason when it sent a `done`.
std::string ended_line(const RunResult& result);

// ---- the miss and hit trace files (kit_tools.py and game_tools.py) ----------
// ch_run_chart's play asks the kit agent for these traces; these turn the
// agent's stop replies into misses-<n>.csv and hits-<n>.csv.

// The fields of each row of a miss_trace_stop reply, in order; kit.ts's
// MISS_ROW_FIELDS must match.
const std::vector<std::string>& miss_row_fields();
// The miss trace CSV's columns.
const std::vector<std::string>& miss_csv_columns();
// The CSV cells of a miss_trace_stop reply, one row per call in the order
// the agent saw them, worked out with `block` (miss_trace.json's words).
// Throws std::invalid_argument when the reply's columns are not
// miss_row_fields() or a row is not that long.
std::vector<std::vector<std::string>> miss_csv_rows(const nlohmann::json& reply, const nlohmann::json& block);

// The hit trace's row kinds and each kind's fields, in order; hittrace.ts's
// row field lists must match.
const std::vector<std::pair<std::string, std::vector<std::string>>>& hit_trace_fields();
// The hit trace CSV's columns: `kind`, then each kind's fields once, in the
// order the kinds first name them.
std::vector<std::string> hit_csv_columns();
// The CSV cells of a hit_trace_stop reply: each kind's rows in the order the
// agent saw them, the kinds in hit_trace_fields()'s order, a field a kind
// lacks left empty. Throws std::invalid_argument when the reply's kinds or a
// kind's columns differ from hit_trace_fields(), or a row is not that long.
std::vector<std::vector<std::string>> hit_csv_rows(const nlohmann::json& reply);

// Writes `columns` and then `rows` to `path` as CSV. Throws
// std::runtime_error naming the path when it cannot be written.
void write_csv(const std::string& path, const std::vector<std::string>& columns,
               const std::vector<std::vector<std::string>>& rows);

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
        // Sees each payload as it comes, on Frida's thread, after it is
        // kept (the method watch writes its calls log with it). May be empty.
        std::function<void(const nlohmann::json&)> observe;
        // Woken once the run has ended, beside the run's own waker, for a
        // caller that waits on more than the end. May be empty.
        std::shared_ptr<Waker> also_wake;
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
