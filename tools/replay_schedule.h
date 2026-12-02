// hydra_replay schedule: the press schedule the auto-player sends.
//
// The player reads one file and works no Star Power rule out itself. This
// module writes that file from the engine's own answers and decides nothing:
// each gem's one band (window_band, end_band and late_gem_band,
// core/squeeze_split.h), each squeeze's split and judge times
// (squeeze_judge_times), the end a lead moves (end_shift_ms) and which
// windows paid each chord (ReplayChord::paid_by, core/replay.h). It places
// no press for another: when a gem goes down inside its band is the player's. A case with no
// engine owner stops the schedule: schedule_json throws std::runtime_error
// naming the chord, and no file is written.
// The game's per-note hit window is core/note_window.h's. Every time in the
// file is played time at the song speed the file records as "speed_percent"
// (TM-43 and TM-56 on docs/clone-hero/03-timing.md). Every press time in the
// file is the time the press should be judged, with the band it may be judged
// in; when to send it so the game judges it then is the player's, from the
// frame step it measures. The schedule keeps one millisecond constant of its
// own, the default squeeze margin (kDefaultMarginMs below), whose value is the
// user's ruling; the margin a schedule applies is its caller's argument, and
// every other time is an engine answer.
//
// Only hydra_replay and its tests read this. Nothing under src/ includes it,
// so no Hydra screen reads the player's constants.

#ifndef HYDRA_TOOLS_REPLAY_SCHEDULE_H
#define HYDRA_TOOLS_REPLAY_SCHEDULE_H

#include <cstdint>
#include <map>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

#include "core/model.h"
#include "core/note_window.h"  // the per-note window, ChordTimes
#include "core/pad_order.h"    // RangedPress, the solver's input
#include "core/replay.h"
#include "core/rules.h"
#include "store/record_store.h"  // ChartTimingMeta
#include "core/squeeze_rating.h"  // SteadySpans
#include "core/squeeze_split.h"   // the even split, SqueezeGeometry, Band
#include "parse/song.h"
#include "search/pather.h"

namespace hydra::schedule {

// ---- a declined chord ------------------------------------------------------

// The gems of a declined chord (a skipped fill) the player sends, by their
// place in `notes` (`chord`'s Chord::note_list(true) order, as
// ReplayChord::notes): every gem but the one Chord::activation_note names.
// That is the one rule (D318 item 3).
struct KeptGems {
    std::vector<size_t> places;
};
KeptGems kept_gems(const Chord& chord, const std::vector<ReplayNote>& notes);

// ---- the aims ----------------------------------------------------------------
// The even split of a squeeze's two presses, its bands and the window's edges
// are core's (core/squeeze_split.h and core/note_window.h); the declarations
// below make them schedule names too, so the schedule's callers and tests
// reach them as schedule::... schedule_json reads the engine's records into
// them and writes the results.

using hydra::Band;
using hydra::end_band;
using hydra::equal_room_lead_ms;
using hydra::first_judge_ms;
using hydra::last_judge_ms;
using hydra::late_gem_band;
using hydra::moving_ratio;
using hydra::moving_side;
using hydra::press_room_ms;
using hydra::split_at_lead;
using hydra::split_squeeze;
using hydra::squeeze_end_at_lead_ms;
using hydra::squeeze_judge_times;
using hydra::SqueezeGeometry;
using hydra::SqueezeJudgeTimes;
using hydra::SqueezeSplit;
using hydra::window_band;

// ---- the margin --------------------------------------------------------------
// The margin every press but an anchor keeps by one rule, applied before the
// solver runs (replay_schedule.cpp, "the margin: one rule"). schedule_json
// takes it as an argument and writes it as "margin_ms"; `hydra_replay
// schedule --margin` sets it (margin_from_flag).
//
// The default is the user's ruling, filed in docs/agents/rulings/clone-hero.md:
// "for the squeeze window, i will allow one arbitrary number - aim for a 5ms
// safety margin" and "i asked for a safety margin of 5ms. that means 5ms on top
// of whatever the squeeze already calls for." The user then asked for it as a
// setting, 5 ms when not given.
inline constexpr double kDefaultMarginMs = 5.0;

// The stop schedule_json throws when some press has no time left to be judged
// once the solver (solve_press_ranges, core/pad_order.h) has cut every range:
// a std::runtime_error whose one line names every such press, its range and
// the press that binds it, and which also lists each such press's chord
// (ReplayChord::index), in press order, so a caller tells this stop from the
// others by its type, not by reading the line.
struct NoFitStop : std::runtime_error {
    NoFitStop(const std::string& line, std::vector<int> chord_indices)
        : std::runtime_error(line), chord_indices(std::move(chord_indices)) {}
    std::vector<int> chord_indices;
};

// A band as the file writes it: "from_ms", "to_ms", "from_strict".
nlohmann::json band_json(const Band& band);

// ---- the file --------------------------------------------------------------

// One gem as the schedule and `hydra_replay score` both write it.
nlohmann::json replay_note_json(const ReplayNote& note);

// The build of the code that writes these files: the compile date and time of
// replay_schedule.cpp. CMake stamps no git hash today, so there is none to add.
// A build that changed only replay.cpp or replay_json.cpp keeps the older
// stamp: it tells builds apart by that file, not by every source.
// schedule_json and `hydra_replay dump` write it as "hydra_replay_build".
const char* replay_build();

// "song_length_ms" for a chart whose metadata is `meta`: Hydra's one song end,
// app::song_length_ms (D255), or null when it gives none.
nlohmann::json song_length_json(const store::ChartTimingMeta& meta, const Song& song);

// One activation's geometry: its chord, its two ends, each under its own key
// and read from its own accessor ("deact_tick", the deactivation node the
// offsets and press timing measure from, Activation::deact_tick; and
// "window_end_tick", where Star Power is over as played,
// Activation::window_end_tick), the point the meter reached the activation
// level (Activation::sp_ready_tick), every SP-end step with its anchor
// (Activation::end_anchor_tick) and every squeeze with its own end, anchor,
// stored ratios and steady spans, "skipped_fills": each fill it passed over,
// with its figure (Activation::skipped_fill_e_offsets) and "left_out", true
// for every one, since the search records only fills that appeared; and
// "early_fill": the tightest figure of the fills the ready note must make
// appear, each passed-over fill and the fill it lands on ("e_offset_ms", the
// smallest of those engine figures), whether it needs the ready note hit
// early ("needs_early_hit", early_fill_needs_timing), whether it is an early
// fill, so the ready chord gets the early-fill press ("e_critical", is_e0
// with no skips at Activation::e_window_ms), and the chord on the ready tick,
// or null. Throws std::runtime_error with a plain line
// when the record lacks a fact the schedule needs; nothing is worked out
// again. `chords` names each chord in the file by its place (chord_times).
nlohmann::json activation_json(const Activation& act, const ChordTimes& chords, const SongTiming& timing);

// The whole schedule for one path: "constants", "activations", "chords",
// "squeezes" inside each activation (each with its split and "feasible"), and
// "presses" in chart order, and "margin_ms", the `margin_ms` it applied.
// Each press's range is its engine band with the margin rule applied
// (replay_schedule.cpp, "the margin: one rule"); one call to
// solve_press_ranges (core/pad_order.h) cuts each range by the pad order, a
// chord's group order and the activations each chord follows
// ("the activations a press follows" in replay_schedule.cpp), and the
// press's row writes those activations' "index" as "after_activations"
// (empty when none) and that solved range as
// "band" (band_json), but for an anchor's, whose band also holds the late
// room "the aims" in replay_schedule.cpp gives it; its two ends as
// "earliest_ms" and "latest_ms", and the
// solver's step counts at those ends as "earliest_steps" and "latest_steps"
// (RangePoint::steps; null for a press the solver does not place). When
// any press has no time left, it throws one std::runtime_error naming every
// such press, its range and the press that binds it, and writes no file.
// "presses_at_one_point" names each press placed at the same song time as the
// press it follows on a pad or the group it follows, which the kit plays
// just after it; a press is placed at its aim, or at its range's first point
// when it has none ("the presses that share one song time" in
// replay_schedule.cpp places an anchor). Each activation carries "clamp_tick",
// Activation::clamp_tick, or null. Each chord's gems carry "pad", the gem's
// lane_bit (core/model.h), the one answer to which pad it is. A press timed
// from an end names the activation ("timed_from_end"). Every press row's
// "aim_ms" is its aim off its chord's time, or null for no aim: the
// replay_schedule.cpp step "the aims" decides it (an anchor's is its
// "anchor_judge_ms" below). "room_ms" is null with
// no aim. "window_from_ms" and "window_to_ms" are its chord's window edges,
// "rule" which engine answer banded it, "group" its place among its chord's
// groups and "follows" the group it goes down the frame after, or null. Each squeeze
// carries "safe_ms", Hydra's safe sum, and "feasible" from it; a squeeze that
// is not feasible throws, naming its chord, its anchor and the sum. A declined
// chord whose "kept_gems" is empty has nothing of its own to send, so it gets
// no press of its own (D354 item 1). The ready chord of an activation whose
// "early_fill" is "e_critical" gets rule "early_fill" on every gem: end_band
// at the ready chord's time plus "e_offset_ms".
// A squeeze that needs no timing
// (SPSqueeze::needs_no_timing) is not led for. A squeeze-out's gems paid
// inside get rule "needs_no_timing": their whole window, aimed on time. A
// squeeze-in's press gets rule "needs_no_timing" too, banded by its own end
// as its anchor's aim moves it (a timed squeeze may lead that anchor):
// end_band at that end. A squeeze-out's late gems get rule
// "needs_no_timing_late": late_gem_band after that end (the whole window
// when that end comes before the window opens), starting no earlier than
// the end its anchor gives landing the margin late, since a press, an
// anchor's too, only lands at or after its aim.
// It throws naming the chord when no chord is on the
// ready tick, or when another rule times that chord too. Every declined chord
// gets one more press after its own, rule "skip_fill": no gems, aim and band from its chord's
// window_band, and one pad, written as "pad" (lane_bit), "color" and "cymbal",
// on no gem of a chord whose window is open at the chord's time. A declined
// chord with no such pad, or whose window overlaps another activation gem's
// window, throws naming the chords. Throws std::runtime_error naming the
// chord on every case with no engine owner. `replay` is replay_path over the same path's
// windows. `rules` are the rules the path was priced under: a squeeze-out's
// late press holds the gems they pay outside (sqout_late_notes).
//
// A chord Hydra pays outside every window (ReplayChord::paid_by empty) whose
// window reaches an activation's final end, as that end's anchor moves it,
// gets rule "plain" banded after that end (late_gem_band), as a late gem is.
// Each timed squeeze's anchor is judged anywhere in its own window that
// leaves every press its ends band time to be judged ("the anchor's span" in
// replay_schedule.cpp): the squeeze row writes that span as "anchor_span"
// ("from_ms", "to_ms") and the time chosen as "anchor_judge_ms",
// squeeze_judge_times' time when the span holds it, else the span's nearest
// point. An anchor whose span is empty is named in the NoFitStop, after the
// presses. `fixed` judges each anchor it names (by its chord's place in the
// chord list, as the squeeze row's "anchor_chord") at the song time it gives,
// with no span searched; the row then writes "anchor_span" null.
// `progress`, when set, gets one line once every chord's presses are first
// built, then one line per anchor whose span is searched, naming its chord
// and the span found or that it has none; the file is the same with or
// without it. `full_rebuild` builds every press at each time the span search
// tries, rather than only what that time can change ("the anchor's span" in
// replay_schedule.cpp), works the stretch's cuts out afresh, works every end
// out afresh rather than reading a kept one, and visits every activation for
// a chord paid outside; the file is the same either way, and only the test
// that checks so sets it. `solve_input`, when set, gets the input of the one
// solve_press_ranges call whose answer the press rows write (SolveInput); the
// file is the same with or without it.
//
// `fill_rule` is the fill rule the path's search ran under (search_graph
// reads fill_rule_for(SearchSettings::legacy_fills)); it has no default, as
// the chart loaders' has none (D115). Each fill's deadline is read under it
// (activation_fill_deadline_ms). For each activation, every fill the search
// refused for its ready time (fill_refuses over fill_e_offset, at the
// activation's own e_window_ms) whose deadline is inside the ready chord's
// window (inside_band) gives every press of the ready chord a band front no
// earlier than that deadline, before the margin rule; the activation row
// writes the latest such deadline as "ready_not_before_ms", or null when
// there is none or no chord sits on the ready tick ("the ready press's
// front" in replay_schedule.cpp).
using AnchorTimes = std::map<int, double>;
struct SolveInput;
nlohmann::json schedule_json(const Song& song, const std::vector<const Activation*>& acts,
                             const ReplayResult& replay, const core::Rules& rules, FillDeadlineRule fill_rule,
                             double margin_ms,
                             const AnchorTimes& fixed = {}, std::ostream* progress = nullptr,
                             bool full_rebuild = false, SolveInput* solve_input = nullptr);

// The input schedule_json's solver step reads, as that step built it: the one
// builder ("the solver's input" in replay_schedule.cpp) makes it for the
// schedule, and schedule_json hands out a copy of what it solved, so a caller that
// calls solve_press_ranges on it again gets the answer the file wrote. Each
// press the solver places has its RangedPress in `presses` and, at the same
// place in `rows`, its press row's "chord" and "group", which name the row.
struct SolveInput {
    ChordTimes chords;
    std::vector<RangedPress> presses;
    std::vector<std::pair<int, size_t>> rows;
};

// ---- the command's refusals ------------------------------------------------

// The line `hydra_replay schedule` refuses with when it was given no --path,
// or unset when it was.
std::optional<std::string> path_flag_refusal(const std::string& path_file);

// The margin `hydra_replay schedule --margin` names, in played ms: no flag
// (`flag` unset) gives kDefaultMarginMs, and a number of 0 or more, a fraction
// such as 0.35 included, read by parse_finite_number (core/strutil.h), gives
// that number. Anything else throws
// std::runtime_error with a line naming --margin.
double margin_from_flag(const std::optional<std::string>& flag);

// The line `hydra_replay schedule --rooms` refuses with when --margin is given
// beside it (`margin_flag` set), or unset otherwise: the rooms report is the
// schedule at margin 0.
std::optional<std::string> rooms_margin_refusal(bool rooms, const std::optional<std::string>& margin_flag);

// The rooms report of a schedule_json file written at margin 0: one row per
// press with its chord, group, rule and the solver's "earliest_ms" and
// "latest_ms", the press with the least time between them first, and the
// file's "margin_ms".
nlohmann::json rooms_json(const nlohmann::json& schedule);

// The line it refuses with when the dump `doc` (read from `path_file`) holds
// no path to plan, or unset when it holds one.
std::optional<std::string> no_path_refusal(const nlohmann::json& doc, const std::string& path_file);

// The schedule of the path `windows` names (read off a dump, as `score --path`
// reads it): the windows are pinned through search_target so the engine's
// own Activation records come back, then replayed. Throws std::runtime_error
// with a plain line when the engine cannot realize the windows, or when
// schedule_json stops. The rules are `settings.rules`, the ones the search
// and the replay price under. The file adds "speed_percent", the speed `song`
// is timed at (Song::speed_percent), and "safe_paths", `settings.safe_paths`.
// The fill rule is fill_rule_for(`settings.legacy_fills`), the one the search
// ran under. `margin_ms` goes to schedule_json unchanged, and schedule_json's
// `progress` lines go to stderr.
nlohmann::json schedule_for_windows(const Song& song, const SearchSettings& settings,
                                    const std::vector<ReplayWindow>& windows, double margin_ms);

}  // namespace hydra::schedule

#endif  // HYDRA_TOOLS_REPLAY_SCHEDULE_H
