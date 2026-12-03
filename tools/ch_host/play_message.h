// The schedule-to-press step: the kit agent's `play` message, built from a
// schedule file that `hydra_replay schedule` wrote.
//
// This is transport. Every band, aim, window and order link in the message is
// the schedule file's own value, carried; tools/replay_schedule.h says what
// each field means. Which kit element a pad is comes from the bindings the
// kit agent read back from the game at setup. The kit's fixed facts and the
// game's addresses come from kit_facts.json, and the run's limits from
// run_limits.json, each entry beside its source. The scheduler that reads the
// message is tools/ch_mcp/agent/press_schedule.ts; its contract block names
// every field.
//
// Ported from load_schedule and play_in_game in
// tools/ch_probe/experiments/play_chart.py (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py), play_entry, pad_axis and
// play_message in tools/ch_mcp/kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py), and path_index_refusal and
// song_speed_refusal in tools/ch_mcp/game_tools.py (removed; git show b205e16ed:tools/ch_mcp/game_tools.py).

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace ch_host {

// A schedule, a kit log or a data file no play can start from. The text says
// why, in the file's words where the file has them, and ends with what to do.
class PlayRefused : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// ---- the data files ----------------------------------------------------------

// The kit_facts.json beside the running exe (CMakeLists.txt copies it there).
std::string kit_facts_path();

// The file at `path`, parsed. Throws PlayRefused naming it.
nlohmann::json read_json(const std::string& path);

// The `value` of fact `name` in a parsed kit_facts.json. Throws PlayRefused
// naming the entry when the file has none, which is how a fact with no
// record stays out of the message.
const nlohmann::json& kit_fact(const nlohmann::json& facts, std::string_view name);

// ---- the kit agent's read-back -----------------------------------------------

// One binding the kit agent's setup reply read back from the game.
struct Binding {
    int element_id = 0;
    int action_id = 0;
};

// The bindings of a setup reply (kit.ts's setup: a `maps` list, each map
// with its `enabled` flag and its `bindings` list), from the enabled maps
// only, in the reply's order. Throws PlayRefused when no enabled map holds
// one.
std::vector<Binding> setup_bindings(const nlohmann::json& setup_reply);

// The setup reply in a kit log (the JSON lines a LiveSession writes): the
// first `send` payload whose `maps` list holds a map with bindings. Throws
// PlayRefused naming the log when it holds none.
nlohmann::json setup_reply_in_kit_log(const std::string& kit_log);

// The pad path the kit agent's play reply says it found (kit.ts answers a
// play with `playing` and `pad_path`): the first `send` payload of the log
// with `playing` true. Throws PlayRefused naming the log when it holds none.
std::string pad_path_in_kit_log(const std::string& kit_log);

// ---- refusals before anything starts -----------------------------------------

// Why a run asked for path `path_index` (counting from 0, as the file does)
// may not play `schedule`, read from `schedule_path`, or nullopt. A schedule
// with no path_source index is refused too (D318 item 4). The text names
// each path as the screens count it, from 1 (D354 item 5), with the file's
// index beside it.
std::optional<std::string> path_refusal(const nlohmann::json& schedule, const std::string& schedule_path,
                                        int path_index);

// Why a run in a game at song speed `game_speed` percent may not play
// `schedule`, or nullopt when the schedule's `speed_percent` is that speed.
// A schedule's times hold only at the speed it was made at.
std::optional<std::string> speed_refusal(const nlohmann::json& schedule, const std::string& schedule_path,
                                         int game_speed);

// ---- the presses, carried ----------------------------------------------------

// One entry of the schedule's `presses` list, as the message will carry it.
struct PlanPress {
    int seq = 0;                 // its place in firing order: the message's seq
    std::size_t file_place = 0;  // its place in the file's `presses` list
    int chord = 0;               // the file's `chord`, which the message calls `index`
    nlohmann::json chord_ms;     // that chord's `ms`
    nlohmann::json aim_ms;       // the file's `aim_ms`, a number or null
    nlohmann::json band;         // the file's `band`, whole
    nlohmann::json window_from_ms;
    nlohmann::json window_to_ms;
    int group = 0;
    nlohmann::json follows;      // the file's `follows`, a group or null
    std::string rule;
    std::vector<std::uint32_t> pads;    // each gem's `pad`, or a skip_fill press's own
    std::vector<std::string> dynamics;  // each gem's `dynamic`; empty for skip_fill
    std::optional<int> after_seq;       // the seq of the head press a later group follows
    nlohmann::json after_activations;   // the file's `after_activations`, activation indexes
    std::vector<int> after_act_seqs;    // the seq of each one's activating entry, in that order
};

// Every press of `schedule`, read from `schedule_path`, in the order they
// fire, each with its seq, its after_seq and its after_act_seqs (the
// activating entry, by activating_entries, of each activation its
// `after_activations` names). Refuses, in load_schedule's words, a file
// missing a key it reads (D318 item 2), with a squeeze it marks not
// feasible, with no chords (D323 item 2), with a null song_length_ms (D321
// item 2), with a chord of no gems (D321 item 3), with a press that names a
// chord or gem the file does not hold, with a skip_fill press that names a
// gem, and with a press that names an activation the file does not hold or
// one whose chord has no entry.
std::vector<PlanPress> press_plan(const nlohmann::json& schedule, const std::string& schedule_path);

// Which entry of `entries` (a play message's entries, or entry_fields of a
// plan) is each activation's activating gem, by the activation's `index` in
// `schedule`: the head entry of the activation's `chord`, the one entry of
// that chord with no after_seq (the last of them in `entries`' order, when
// the chord has more than one). An activation whose chord has no entry is
// left out. The one answer press_plan and dry-run's named lines both read.
std::map<int, int> activating_entries(const nlohmann::json& schedule, const nlohmann::json& entries);

// The `at_ms` the message gives a press: the chord's time plus its aim, the
// time the press should be judged at (D339 item 5), or null with no aim.
nlohmann::json at_ms(const PlanPress& press);

// The entry's carried fields: seq, index, at_ms, after_seq, after_act_seqs,
// and band and the window when the file gives them. Every one is a file value; elements are
// play_entries'.
nlohmann::json entry_fields(const PlanPress& press);

// The axis value a gem of `dynamic` is pressed at, from kit_facts.json and,
// for a ghost, `threshold`, the engine's dynamics threshold read raw from the
// game. Throws PlayRefused for a word hydra_replay does not write, for a
// ghost with no threshold or one no velocity can answer, and for a fact the
// file does not hold.
double pad_axis(const nlohmann::json& facts, const std::string& dynamic, std::optional<int> threshold);

// Whether any press of `plan` holds a ghost gem, so the play needs the
// engine's dynamics threshold; play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) with_axes read it only then.
bool holds_ghost(const std::vector<PlanPress>& plan);

// The kit element each pad presses: the element `bindings` binds to the
// pad's action in kit_facts.json. Throws PlayRefused naming a pad with no
// action, or an action bound to no element or to two.
int pad_element(const nlohmann::json& facts, const std::vector<Binding>& bindings, std::uint32_t pad);

// The message's `entries`: entry_fields of each press with its `elements`,
// each {id, value}. A skip_fill press has no gem and is pressed as a plain
// gem. Throws PlayRefused as pad_axis and pad_element do, and for one
// element twice in one press.
nlohmann::json play_entries(const std::vector<PlanPress>& plan, const nlohmann::json& facts,
                            const std::vector<Binding>& bindings, std::optional<int> threshold);

// ---- the whole message -------------------------------------------------------

// The run's numbers, in ms as the message carries them. Each is read by name
// from run_limits.json; read_play_limits throws PlayRefused naming each one
// the file does not hold.
struct PlayLimits {
    double score_delay_ms = 0;
    double start_lead_ms = 0;
    double cap_ms = 0;
    double stall_ms = 0;
    double jump_back_ms = 0;
};
PlayLimits read_play_limits(const std::string& run_limits, const nlohmann::json& schedule);

// The whole `play` message. The clock and score addresses are `engine_addr`
// plus the OFF_SONG_CLOCK and OFF_SCORE offsets in kit_facts.json; with no
// engine (a run with no game) both are 0, which the scheduler never reads.
// `actions` and `kick_elements` come from `bindings`, the kick's by the
// KICK_ACTIONS fact. The message has no pad_path: the kit agent adds the one
// its pad read found.
nlohmann::json play_message(const nlohmann::json& entries, const nlohmann::json& facts,
                            const std::vector<Binding>& bindings, std::optional<std::uint64_t> engine_addr,
                            const PlayLimits& limits);

// The message for a kept run, with no game, from the command-line flags
// --schedule, --kit-log, --path-index and --speed: the refusals first, then
// the presses, the bindings of the log's setup reply, and the pad path of
// its play reply, as a dry run hands it to the scheduler. Throws PlayRefused.
// No kept run's files hold the engine's dynamics threshold, so with
// KeptStrengths::from_dynamics a schedule with a ghost is refused by
// pad_axis. KeptStrengths::plain presses every gem at the plain strength, as
// frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) message did (its chords carried no strengths, so
// kit_tools.press_message pressed each one plain); the scheduler reads no
// strength, so a dry run's tally is the same either way.
enum class KeptStrengths { from_dynamics, plain };
nlohmann::json kept_run_message(const std::vector<std::string>& args,
                                KeptStrengths strengths = KeptStrengths::from_dynamics);

// ---- the plan lines a play's reply carries -----------------------------------

// What a play's reply says about the schedule before any press (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// chords_to_play): declined_line, then squeeze_lines, then order_lines. Every
// number in them is the file's, printed; none is worked out here. `plan` is
// press_plan's for the same `schedule`. Throws PlayRefused, saying the file
// could not be read, for a key the lines read that the file lacks.
std::vector<std::string> plan_lines(const nlohmann::json& schedule, const std::vector<PlanPress>& plan,
                                    const std::string& schedule_path);

// The words a reply names a gem's pad by, from its `color` and `cymbal`
// (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _LANE_WORDS through play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) _KEY_FOR_PAD), as
// "kick", "red", "yellow tom" or "blue cymbal". Throws PlayRefused for a pair
// neither table holds.
std::string pad_words(const nlohmann::json& gem);

// The pad words of each gem `press` sends, joined by ", ": the chord's gems
// its `gems` names, or a skip_fill press's own pad (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// _gem_words of Press.lanes).
std::string press_gem_words(const nlohmann::json& schedule, const PlanPress& press);

// The line a command prints for a refusal: the text, with "refused: " in
// front when it does not already start so.
std::string refusal_line(const std::string& text);

// ---- the logs a play writes --------------------------------------------------

// The columns of the press log and the frame clock log, in order. The miss
// and hit trace logs' columns are trace_tools.h's miss_csv_columns and
// hit_csv_columns.
const std::vector<std::string>& press_log_columns();
const std::vector<std::string>& frame_clock_columns();

// Writes `columns` as a CSV header line to a new file at `path`. Throws
// std::runtime_error naming the file when it cannot be written.
void write_csv_header(const std::string& path, const std::vector<std::string>& columns);

// ---- the commands ------------------------------------------------------------

// `ch_host play-message --schedule <json> --kit-log <jsonl> --path-index N
// --speed N --out <json>`: the message for a kept run, with no game. Returns
// the exit code; prints one line saying what it wrote or why it refused.
int play_message_command(const std::vector<std::string>& args);

// `ch_host dry-run --schedule <json> --kit-log <jsonl> --path-index N
// --speed N --out <folder>` with `--frames <csv>`, `--even-step-ms <ms>` or
// both: press_schedule.ts under Node on that message, frame by frame on each
// list given. Returns 1 when a list names a gem not pressed as the schedule
// asks, 2 on a refusal, else 0. dry_run.cpp.
int dry_run_command(const std::vector<std::string>& args);

}  // namespace ch_host
