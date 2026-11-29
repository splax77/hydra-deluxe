// The clock run's summary and the note trace's core, ported from
// tools/ch_mcp/frida_attach.py (removed; git show b205e16ed:tools/ch_mcp/frida_attach.py) (summarize_clock) and tools/ch_mcp/trace_hits.py (removed; git show b205e16ed:tools/ch_mcp/trace_hits.py)
// (TraceSession, line_up and the counts beside it).
//
// TraceRun runs one args-mode trace agent through run_agent on its own
// thread, so a caller reads the calls while the song plays and may stop the
// trace before its cap (session.h's RunStop). The tools ch_trace_start,
// ch_notes and ch_trace_stop are built on it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "facts.h"
#include "json.hpp"
#include "session.h"

namespace ch_host::trace {

// The clock run's summary lines (frida_attach.py's (removed; git show b205e16ed:tools/ch_mcp/frida_attach.py) summarize_clock).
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

// A `hydra_replay score` file's chords as notes, one per chord: each chord's
// `index` and `ms` (tools/replay.cpp writes the file). Throws
// std::runtime_error naming the path when it is missing or not that shape.
std::vector<Note> score_notes(const std::string& score_json);

// The notes a trace lines its calls up with and the file they came from.
struct SongNotes {
    std::string path;
    bool from_manifest = true;  // false: from a score file
    std::vector<Note> notes;
};

// The song folder's manifest.json when it has one, else the score file
// `score_json` (trace_hits.py's (removed; git show b205e16ed:tools/ch_mcp/trace_hits.py) song_notes). Throws std::runtime_error naming
// both when neither is there, and naming the file read when it is not the
// right shape.
SongNotes song_notes(const std::string& song_folder, const std::optional<std::string>& score_json);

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

// ---- the miss and hit trace files (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) and game_tools.py (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)) ----------
// ch_run_chart's play asks the kit agent for these traces; these turn the
// agent's stop replies into misses-<n>.csv and hits-<n>.csv.

// The fields of each row of a miss_trace_stop reply, in order; kit.ts's
// MISS_ROW_FIELDS must match.
const std::vector<std::string>& miss_row_fields();
// The miss trace CSV's columns.
const std::vector<std::string>& miss_csv_columns();
// The words of a miss trace row's `outcome` column, in the order the miss
// trace's reply line counts them (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) MISS_OUTCOME_*). Neither bit
// set once the handler returned is the drum hit's early return (IN-104), or a
// state that could not be read.
const std::vector<std::string>& miss_outcomes();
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

// ---- ch_trace_start, ch_notes and ch_trace_stop (frida_tools.py (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py)) -------------
// The tools themselves are registered in trace_tools.cpp; these are the parts
// they are built from.

// One method row of the facts table (docs/clone-hero/code/facts-<build>.tsv):
// the type index of the class that holds it and its RVA.
struct CitedMethod {
    std::int64_t typedef_index = 0;
    std::int64_t rva = 0;
};

// The method row of `table_path` that `build` cites under `name` (the
// table's `cited` column), read through ch_facts::read_table. Throws
// std::runtime_error naming the table and the name when it cannot be read,
// holds no such row, or holds more than one.
CitedMethod cited_method(const std::string& table_path, const std::string& build, const std::string& name);

// The facts table names of the methods a note trace hooks: the Python's
// PER_NOTE_DEFAULT_RVAS (tools/ch_probe/constants.py (removed; git show b205e16ed:tools/ch_probe/constants.py)), then RVA_NOTE_DYNAMICS
// when `with_dynamics` is set.
std::vector<std::string> hooked_method_facts(bool with_dynamics);

// A note trace's two caps for Hydra's song end `end_ms`, from
// run_state::cap_for_end and the limits file at `run_limits`: the song cap
// the agent counts in song time played, and the wall cap run_agent detaches
// on. Throws std::runtime_error when the file lacks a margin.
struct TraceCaps {
    double song_cap_s = 0;
    double wall_cap_s = 0;
};
TraceCaps trace_caps(double end_ms, const std::string& run_limits);

// The dump's name for each method of `engine` at `rvas`, in order. Throws
// std::runtime_error when an address matches anything but one method.
std::vector<std::string> method_names_by_rva(const ch_facts::Class& engine, const std::vector<std::int64_t>& rvas);

// The engine lines of a trace's payloads (trace_hits.py's (removed; git show b205e16ed:tools/ch_mcp/trace_hits.py) engine_lines): the
// class, image and base the agent's `engine` payload names, then its shape
// checks.
std::vector<std::string> engine_lines(const std::vector<nlohmann::json>& payloads);

// One line per lined-up call, numbered from `since` (ch_notes' call lines).
std::vector<std::string> lined_up_lines(const std::vector<LinedUp>& lined, std::size_t since);

// hydra_replay ch-note-counts' lines for the trace log `trace_log` against
// the file `notes` came from (--manifest or --score, by its kind), counting
// the calls from index `since` on, through game_files::run_program under
// REPLAY_CAP_S. Throws std::runtime_error when the program cannot run or
// passes its cap.
std::string note_counts(const std::string& replay_exe, const std::string& trace_log, const SongNotes& notes,
                        std::size_t since);

}  // namespace ch_host::trace
