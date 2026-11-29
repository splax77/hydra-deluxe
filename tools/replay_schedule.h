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
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

#include "core/model.h"
#include "core/note_window.h"  // the per-note window, ChordTimes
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
// The margin a squeeze press keeps past each real limit it depends on: its
// Star Power end, its own window's edges, and the opening of every earlier
// chord's window (first_judge_ms, TM-50's walk exit). It is added past those
// limits only, never trimmed off every band edge. schedule_json takes it as an
// argument and writes it as "margin_ms"; `hydra_replay schedule --margin`
// sets it (margin_from_flag).
//
// The default is the user's ruling, filed in docs/agents/rulings/clone-hero.md:
// "for the squeeze window, i will allow one arbitrary number - aim for a 5ms
// safety margin" and "i asked for a safety margin of 5ms. that means 5ms on top
// of whatever the squeeze already calls for." The user then asked for it as a
// setting, 5 ms when not given.
inline constexpr double kDefaultMarginMs = 5.0;

// The stop schedule_json throws when a press cannot be the margin clear of
// both of its limits (replay_schedule.cpp, "the margin"). It is a
// std::runtime_error with the same plain line as every other stop, and it
// also names the chord (ReplayChord::index) and the two limits the press
// falls between, so a caller tells this stop from the others by its type,
// not by reading the line.
struct MarginStop : std::runtime_error {
    MarginStop(const std::string& line, int chord_index, double first_ms, double last_ms)
        : std::runtime_error(line), chord_index(chord_index), first_ms(first_ms), last_ms(last_ms) {}
    int chord_index;
    double first_ms;  // the earlier limit: where the press can first be judged or first reach its note
    double last_ms;   // the later limit: its window's back edge, or the end it must be judged by
};

// The stop schedule_json throws when the margin is 0 and an activation's
// tightest fill figure (the smallest of its fills' engine figures) needs the
// ready note hit early (early_fill_needs_timing): the press would aim on the
// fill's deadline, where the fill no longer appears (FL-19 on
// docs/clone-hero/04-fills.md). A std::runtime_error with the same plain
// line as every other stop, naming the ready chord (ReplayChord::index), so a
// caller tells it from the others by its type.
struct EarlyFillNoRoom : std::runtime_error {
    EarlyFillNoRoom(const std::string& line, int chord_index) : std::runtime_error(line), chord_index(chord_index) {}
    int chord_index;
};

// A band as the file writes it: "from_ms", "to_ms", "from_strict".
nlohmann::json band_json(const Band& band);

// The aim of a press banded by `band` on the chord at `chord_ms`, off the
// chord's time. A chord time before the band's front (a squeeze-out's late
// gem) aims at the front. A chord time on the band's last point or after it
// (a note paid on a Star Power end or just after it) has no aim: the press
// goes on the first read inside its band (the user's option 3). Any other
// chord time is the aim, so the aim is 0.
std::optional<double> band_aim_ms(const Band& band, double chord_ms);

// The groups a chord's gems `places` (into its Chord::note_list(true) order)
// are pressed in, in firing order: `first`, the gem Chord::activation_note
// names on an activation's chord, alone first, then the other gems by
// `multipliers` (each gem's ReplayNote::multiplier, by its place), the lower
// multiplier first, one group per multiplier, each in the order of `places`.
// Empty `places` gives one empty group: a declined chord that sends nothing
// is still one press.
std::vector<std::vector<size_t>> press_groups(const std::vector<int>& multipliers, const std::vector<size_t>& places,
                                              std::optional<size_t> first);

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
// "presses" in chart order, and "margin_ms", the `margin_ms` it applied. A
// press near a Star Power end then takes that margin past the real limits it
// depends on, and on one pad the press that does not carry the margin gives
// up its aim where two aims would break chart order; the rule is in
// replay_schedule.cpp, "the margin". Each activation carries "clamp_tick",
// Activation::clamp_tick, or null. Each chord's gems carry "pad", the gem's
// lane_bit (core/model.h), the one answer to which pad it is. A press timed
// from an end names the activation ("timed_from_end"). Every press row's
// "band" (band_json) is where it may be judged, from one engine owner, and
// "aim_ms" its aim off its chord's time (band_aim_ms; an anchor's is its
// squeeze_judge_times target), or null for no aim. "room_ms" is null with
// no aim. "window_from_ms" and "window_to_ms" are its chord's window edges,
// "rule" which engine answer banded it, "group" its place among its chord's
// groups and "follows" the group it goes down the frame after, or null. Each squeeze
// carries "safe_ms", Hydra's safe sum, and "feasible" from it; a squeeze that
// is not feasible throws, naming its chord, its anchor and the sum. A declined
// chord whose "kept_gems" is empty has nothing of its own to send, so it gets
// no press of its own (D354 item 1). The ready chord of an activation whose
// "early_fill" is "e_critical" gets rule "early_fill" on every gem: end_band
// at the ready chord's time plus "e_offset_ms", aimed on time, and
// moved to `margin_ms` before the band's end when on time would not keep that
// margin, the way an end-judged press is ("the margin" in
// replay_schedule.cpp). A squeeze that needs no timing
// (SPSqueeze::needs_no_timing) is not led for. A squeeze-out's gems paid
// inside get rule "needs_no_timing": their whole window, aimed on time. A
// squeeze-in's press gets rule "needs_no_timing" too, banded by its own end
// as its anchor's aim moves it (a timed squeeze may lead that anchor):
// end_band at that end, aimed on time and kept the margin before it the
// same way. A squeeze-out's late gems get rule
// "needs_no_timing_late": late_gem_band after that end (the whole window
// when that end comes before the window opens), aimed on time when that is
// the margin past the end its anchor gives landing the margin late, else
// moved to the margin past it. Every squeeze-out late gem clears that later
// end, since a press, an anchor's too, only lands at or after its aim; its
// row records that end as "clears_ms".
// It throws naming the chord when no chord is on the
// ready tick, when another rule times that chord too, or when `margin_ms` is
// 0 and the fill needs the early hit (EarlyFillNoRoom). Every declined chord
// gets one more press after its own, rule "skip_fill": no gems, aim and band from its chord's
// window_band, and one pad, written as "pad" (lane_bit), "color" and "cymbal",
// on no gem of a chord whose window is open at the chord's time. A declined
// chord with no such pad, or whose window overlaps another activation gem's
// window, throws naming the chords. A press that cannot keep the margin clear
// of both its limits throws MarginStop. Throws std::runtime_error naming the chord on every case
// with no engine owner, and when the planned presses break chart order on a
// pad (pad_press_order_failure). `replay` is replay_path over the same path's
// windows. `rules` are the rules the path was priced under: a squeeze-out's
// late press holds the gems they pay outside (sqout_late_notes).
nlohmann::json schedule_json(const Song& song, const std::vector<const Activation*>& acts,
                             const ReplayResult& replay, const core::Rules& rules, double margin_ms);

// ---- the command's refusals ------------------------------------------------

// The line `hydra_replay schedule` refuses with when it was given no --path,
// or unset when it was.
std::optional<std::string> path_flag_refusal(const std::string& path_file);

// The margin `hydra_replay schedule --margin` names, in played ms: no flag
// (`flag` unset) gives kDefaultMarginMs, and a whole number of 0 or more, read
// by app::parse_whole_number, gives that number. Anything else throws
// std::runtime_error with a line naming --margin.
double margin_from_flag(const std::optional<std::string>& flag);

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
// `margin_ms` goes to schedule_json unchanged.
nlohmann::json schedule_for_windows(const Song& song, const SearchSettings& settings,
                                    const std::vector<ReplayWindow>& windows, double margin_ms);

}  // namespace hydra::schedule

#endif  // HYDRA_TOOLS_REPLAY_SCHEDULE_H
