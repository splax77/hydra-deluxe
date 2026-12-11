// Replay — score an arbitrary Star Power path chord by chord, the way the
// engine scores it.
//
// The search never walks a chart note by note; it walks a graph whose edges
// carry pre-summed scores, so nothing in it can answer "what was this one
// chord worth on this path?". This module answers exactly that, by replaying
// the chart against a list of Star Power windows. It owns no scoring rule:
//
//   - A chord's path-free points (notes, combo, accent, ghost, solo, its SP
//     value and squeezed-out SP value, its multipliers and combo) are rows
//     of chord_score_table (core/scoring.h), the table ScoreGraph::build
//     sums its edges from.
//   - Whether a window pays a chord's doubling, and how much, is
//     core::paid_by_sp and core::backend_row_value (core/backend_value.h),
//     the functions the search calls, fed the points forced_sp_points
//     (core/scoring.h) says the same-pad order forces.
//   - Which side of the SP end and of a squeeze-out a chord sits on is
//     core::after_sp_end and core::sqout_position, in the same header.
//
// The one question answered here is which windows can still pay a chord,
// and hydra_replay's selfcheck is the test that it agrees with the graph.
//
// It exists so the hydra_replay CLI and its self-check can price a user's own
// path and prove the pricing against the engine's own numbers. The Preview's
// score box reads it too, search/pather.h turns its windows into pins
// (pinned_windows), and core/stars.cpp reads ReplayScore.

#ifndef HYDRA_CORE_REPLAY_H
#define HYDRA_CORE_REPLAY_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/model.h"
#include "core/scoring.h"  // ForcedSpRow
#include "core/song.h"

namespace hydra {

// One activation's Star Power window, in ticks. `deact_tick` is the
// deactivation node D — for a stored activation, the tick the search
// stamped onto it; it need not be a chord tick.
struct ReplayWindow {
    int64_t act_tick = 0;
    int64_t deact_tick = 0;

    // Set when the activation ends on a squeeze-out: the tick of the phrase
    // chord squeezed out (Activation::sqout_tick). What that chord and the
    // ones after it are paid is core::backend_row_value's answer, and what
    // the chord loses is CategoryScores::sqout_reduction under the rules'
    // sqout_rule.
    std::optional<int64_t> sqout_tick;

    // The same squeeze-out as an ms offset from D, for display, and as typed
    // by hand in `--acts`. replay_path reads only the tick; see
    // sqout_needs_resolving and resolve_window_sqout below.
    std::optional<double> sqout_offset_ms;

    // The phrase chords this window squeezed in, when known: a stored path's
    // SqIn steps (windows_for_path). A typed window carries none. A phrase
    // is squeezed in only once (D34), so resolve_sqout_note and
    // ambiguous_window_warnings skip these when they name the engine's chord.
    // replay_path reads it for the notes the same-pad order forces the
    // window to pay (forced_sp_points, core/scoring.h), the search's answer.
    std::vector<int64_t> sqin_ticks;

    // The window comes off a stored record (windows_for_path, or a dump of
    // one), so its record says how it ended: with the squeeze-out above, or
    // plainly at D. A plainly ended window's end was D, so the only chord
    // the engine could have squeezed out there is a late one (D36). A typed
    // window has no history and may mean either side (core::sqout_chords).
    bool from_record = false;
};

// The phrase chord a typed SqOut offset means.
struct SqOutNote {
    int64_t tick = 0;
    double offset_ms = 0.0;  // its real offset from D
};

// Resolve w.sqout_offset_ms to the phrase chord nearest D + offset, among
// the phrase chords strictly within kSqueezeWindowMs of D on either side.
// The engine only ever squeezes out its newest phrase at or before D or the
// first one after D that it did not already squeeze in (core::sqout_chords;
// w.sqin_ticks, D34; D36); a typed window may mean either. When the nearest
// one is any other chord this refuses (D274, decision 20: "Refuse with a message"). Throws
// std::runtime_error, with a message naming both chords, in that case; also
// when no single chord is nearest (D83), when there is no candidate, or when
// w has no offset.
SqOutNote resolve_sqout_note(const Song& song, const ReplayWindow& w);

// Whether `w` names its squeeze-out by an offset alone, so replay_path
// cannot read it until resolve_window_sqout has run. The one statement of
// that rule: replay_path's refusal and resolve_window_sqout both ask it.
bool sqout_needs_resolving(const ReplayWindow& w);

// Resolve `w` in place when sqout_needs_resolving says so: set its
// sqout_tick to resolve_sqout_note's chord and return that note, so a
// caller can say which chord it used. Returns nothing, and leaves `w` as it
// is, for any other window. Throws what resolve_sqout_note throws. Every
// reader of a typed or dumped window list goes through this (hydra_replay
// score, and pinned_windows for target).
std::optional<SqOutNote> resolve_window_sqout(const Song& song, ReplayWindow& w);

// The six score categories a Path stores, in the same order.
struct ReplayScore {
    int64_t notes = 0;
    int64_t combo = 0;
    int64_t sp = 0;
    int64_t solo = 0;
    int64_t accent = 0;
    int64_t ghost = 0;
    // Path::base_unpaid: what passed-over fills took off notes, accent and
    // ghost (LineShares::in_base of each one's ChordScoreRow::fill_note_loss
    // that was charged). Not part of total(), which lost those points.
    int64_t base_unpaid = 0;

    int64_t total() const { return score_total(notes, combo, sp, solo, accent, ghost); }
    // The chart's base score from these categories, by the sum
    // Path::chart_base_score uses (base_score_total, core/model.h), plus
    // base_unpaid, as Path::chart_base_score adds it.
    int64_t chart_base_score() const { return base_score_total(notes, ghost, accent) + base_unpaid; }
    void add(const ReplayScore& o) {
        notes += o.notes;
        combo += o.combo;
        sp += o.sp;
        solo += o.solo;
        accent += o.accent;
        ghost += o.ghost;
        base_unpaid += o.base_unpaid;
    }
    bool operator==(const ReplayScore& o) const {
        return notes == o.notes && combo == o.combo && sp == o.sp &&
               solo == o.solo && accent == o.accent && ghost == o.ghost &&
               base_unpaid == o.base_unpaid;
    }
};

// The six score categories, in the order hydra_replay's JSON
// (tools/replay_json.h) and its check output print them. One list, so the
// names and the fields cannot drift.
struct ReplayScoreField {
    const char* name;
    int64_t ReplayScore::*member;
};
inline constexpr ReplayScoreField kReplayScoreFields[] = {
    {"notes", &ReplayScore::notes},   {"combo", &ReplayScore::combo},
    {"sp", &ReplayScore::sp},         {"solo", &ReplayScore::solo},
    {"accent", &ReplayScore::accent}, {"ghost", &ReplayScore::ghost},
};

// One note of one chord, in the base-sorted order category_scores reads
// (Chord::notes(true)). `sp_points` is what this note contributes to the
// chord's doubling; it is reported whether or not the chord is under Star
// Power, so a caller can see what a window would be worth.
struct ReplayNote {
    NoteColor color = NoteColor::Kick;
    bool cymbal = false;
    int sp_points = 0;
    // The combo multiplier this note was paid at, as category_scores applied
    // it. Notes of one chord can differ when the chord straddles a step of
    // to_multiplier (core/timing.h).
    int multiplier = 1;
    // What this note's ghost or accent earned, multiplier included
    // (CategoryScores::dynamics_bonus); 0 for a plain note, and 0 for the
    // activation note of a fill the path passed over when that note paid
    // plain (replay_path's passed_fill_ticks). A mis-hit dynamic note pays
    // sp_points minus this.
    int dynamics_bonus = 0;
    // Ghost, accent or neither, copied from ChordNote::dynamictype.
    NoteDynamicType dynamic = NoteDynamicType::Normal;
};

// One window that paid a chord's doubling (ReplayChord::paid_by): the window's
// two ticks, which name it whatever order the caller listed the windows in,
// and the chord's offset from that window's SP end (offset_from_sp_end).
struct ReplayPayment {
    int64_t act_tick = 0;
    int64_t deact_tick = 0;
    double offset_ms = 0.0;
    bool operator==(const ReplayPayment& o) const {
        return act_tick == o.act_tick && deact_tick == o.deact_tick && offset_ms == o.offset_ms;
    }
    bool operator!=(const ReplayPayment& o) const { return !(*this == o); }
};

// One scored chord.
struct ReplayChord {
    int index = 0;
    int64_t tick = 0;
    double ms = 0.0;
    // Where the chord sits, as the screen prints it (format_measure in core/timing.h).
    std::string position;
    double measures_decimal = 0.0;
    std::string chord_code;
    std::vector<ReplayNote> notes;

    bool is_fill = false;           // the chord carries an activation fill
    bool is_solo = false;
    bool is_sp_phrase_end = false;  // the chord ends an SP phrase

    // The chord's row of chord_score_table: the combo before and after it
    // (what the game's combo counter shows once it is hit) and the
    // multipliers CategoryScores::multiplier and ::multiplier_after name.
    int combo_before = 0;
    int combo_after = 0;
    int multiplier = 1;
    int multiplier_after = 1;
    // Star Power paid this chord something: at least one window's
    // core::paid_by_sp is true for it (decision D2). A squeezed-out chord
    // whose SP points are 0 reads false; a partly paid one reads true.
    bool in_sp = false;
    // multiplier_after, doubled when in_sp (shown_multiplier): doubled only
    // when Star Power paid this chord something. It is Hydra's figure, not a
    // claim about what the game's disc reads on a chord hit just after SP ends.
    int multiplier_shown = 1;

    // The chord's full Star Power value and its value as a squeezed-out
    // chord: its chord_score_table row's `sp` and `sqout_sp`, the two values
    // core::backend_row_value prices the doubling from. Filled with
    // scores_only too, since they come from the row, not the notes.
    int sp_value = 0;
    int sqout_sp_value = 0;

    ReplayScore points;
    ReplayScore cum;

    // The running total as the game's counter shows it: a solo's bonus is
    // withheld until the last chord of that solo run, then paid in full.
    int64_t cum_onscreen_total = 0;

    // Every window whose core::paid_by_sp is true for this chord, in the
    // order replay_path sorts its windows, which does not depend on the
    // caller's order: the same loop that sets in_sp fills it, so it is
    // non-empty exactly when in_sp is true. hydra_replay's schedule
    // command reads it. Filled with scores_only too.
    std::vector<ReplayPayment> paid_by;
};

// One window as replay_path priced it: the values it passed to
// core::backend_row_value for every chord, so a caller can ask that function
// the same question at another time. Each is the replay's own value, never
// worked out again.
struct ReplayWindowPrice {
    int64_t act_tick = 0;
    int64_t deact_tick = 0;
    // The deactivation node's time; a chord's offset is
    // offset_from_sp_end(chord ms, deact_ms).
    double deact_ms = 0.0;
    // The squeezed-out chord, for core::sqout_position.
    std::optional<int64_t> sqout_tick;
    // What the same-pad order forces this window to pay (forced_sp_points);
    // forced_on reads a chord's entry.
    std::vector<ForcedSpRow> forced;
};

struct ReplayResult {
    std::vector<ReplayChord> chords;
    ReplayScore final;
    // One per window, in the order replay_path sorts them, the order
    // ReplayChord::paid_by lists them in. Filled with scores_only too.
    std::vector<ReplayWindowPrice> windows;
};

// How much of each row replay_path fills in.
struct ReplayOptions {
    // Leave each row's chord_code, position and notes empty, and skip the work that
    // builds them. Every score field (points, cum, cum_onscreen_total,
    // multipliers, combo, in_sp) and ReplayResult::final are the same as a
    // full replay's. The Preview sets it: its score box reads ms,
    // cum_onscreen_total, multiplier_shown, multiplier_after and combo_after
    // off each row, and
    // PathReplay::faithful() reads final (app/preview_view.cpp build_score).
    // ambiguous_window_warnings and tools/bench.cpp set it too.
    // Set it field by field (`ReplayOptions o; o.scores_only = true;`): the
    // project is C++17, which has no designated initializers.
    bool scores_only = false;
};

// Score `song` under `windows` (any order; they are sorted here). An empty
// list scores the chart with no Star Power anywhere. Throws
// std::invalid_argument for a window sqout_needs_resolving names.
//
// One pass over the chords. Only the windows that can still pay the current
// chord are checked (replay.cpp explains why a window that leaves can never
// pay again), so many activations cost little more than a few.
//
// `passed_fill_ticks` are the fills the path passed over (passed_fill_ticks
// below, for a stored path), and `fill_rule` is the game version the path is
// priced under. When passed_fill_note_pays_plain (core/scoring.h) says so for
// `fill_rule`, each listed fill's chord loses its row's fill_note_loss, and
// its activation note reports a dynamics_bonus of 0. Throws
// std::invalid_argument for a listed tick that is not a fill chord's.
ReplayResult replay_path(const Song& song, std::vector<ReplayWindow> windows,
                         const core::Rules& rules = core::default_rules(),
                         const ReplayOptions& options = {},
                         const std::vector<int64_t>& passed_fill_ticks = {},
                         FillDeadlineRule fill_rule = FillDeadlineRule::Ch11);

// Every fill `path` passed over: each activation's skipped_fill_ticks in
// walk order, then its trailing_skipped_fill_ticks. The one list replay_path
// is handed for a stored path.
std::vector<int64_t> passed_fill_ticks(const Path& path);

// The six score categories off a stored Path, in ReplayScore's shape, so a
// caller can compare it against a ReplayResult::final with operator==
// instead of listing all six fields at each comparison site.
ReplayScore score_of(const Path& path);

// The Star Power windows a stored path describes: one per activation, with
// its deactivation node read straight off the record (Activation::deact_tick,
// stamped by the search) and, when the activation squeezed out, the SqOut
// tick and offset read from Activation::sqout_row (the squeeze-out's one
// stored form). An activation with no SP-end steps, which only a hand-built
// one can be, is skipped, so a path that yields fewer windows than it has
// activations cannot be replayed faithfully.
// replay_stored_path below checks that before a score is trusted.
std::vector<ReplayWindow> windows_for_path(const Path& path);

// The phrases a stored activation squeezed in: its SqIn steps. The one
// statement of that rule; windows_for_path and hydra_replay's dump
// (paths_json) both ask it, so a window read back from a dump knows them too.
std::vector<int64_t> sqin_phrase_ticks(const Activation& act);

// A stored path replayed, with the two checks that say whether the replay
// stands for it. The one place those checks live: hydra_replay's selfcheck,
// the Preview's score and the corpus tests all read them from here.
struct PathReplay {
    std::vector<ReplayWindow> windows;  // windows_for_path
    ReplayResult result;
    ReplayScore stored;                 // score_of(path)
    size_t activations = 0;             // path.walk_activations().size()

    // Every activation became a window.
    bool all_windows() const { return windows.size() == activations; }
    // The replay's six totals equal the stored ones.
    bool totals_match() const { return result.final == stored; }
    // Both: the replay provably stands for the path.
    bool faithful() const { return all_windows() && totals_match(); }
};

// Replay `path` through its own windows and its own passed-over fills
// (passed_fill_ticks), under `fill_rule`: the game version the path was
// analysed under. Replays even when some activation yields no window, so a
// caller can report what did not match.
PathReplay replay_stored_path(const Song& song, const Path& path,
                              const core::Rules& rules = core::default_rules(),
                              const ReplayOptions& options = {},
                              FillDeadlineRule fill_rule = FillDeadlineRule::Ch11);

// The windows a hand-typed window list may have priced too high, one
// plain-English line each.
//
// A squeeze-out lives on the note that ends a Star Power phrase: the player
// delays that note until after Star Power has run out, so it is not doubled.
// The chords it can be about are the ones the engine could squeeze out there
// (core::sqout_chords, D36): for a stored window that ended plainly, the
// first phrase chord after the deactivation node that it did not squeeze
// in; for a typed window, that one or its newest phrase chord at or before
// the node. A window with such a chord is ambiguous: the score is right if
// the player did not squeeze, and high by what the squeeze-out costs if
// they did, and nothing in the window list says which. So this reports the doubt
// and nothing else: it never changes a score and never invents an offset.
// The line quotes that cost in points: `result`'s total minus the total of
// the same windows replayed with this one squeezed out on that chord, under
// `rules`. That is the chord's own sqout_reduction under `rules.sqout_rule`
// plus the full doubling of every later chord the window paid, since Star
// Power ends before the squeezed-out chord. `rules`, `passed_fill_ticks` and
// `fill_rule` must be what `result` was replayed under.
//
// It warns only when the window paid that chord (`result` must be the replay
// of these same windows): a chord past the leeway after D was never doubled,
// so squeezing it out changes nothing. A window that already carries a
// squeeze-out offset or chord is settled and is never reported.
std::vector<std::string> ambiguous_window_warnings(
    const Song& song, const ReplayResult& result,
    const std::vector<ReplayWindow>& windows, const core::Rules& rules,
    const std::vector<int64_t>& passed_fill_ticks = {},
    FillDeadlineRule fill_rule = FillDeadlineRule::Ch11);

// Not offered: a simulated SP meter and skip count. A straightforward
// simulation (one bar per phrase completed outside Star Power, capped at 4,
// kSpActivationBars to activate, a passed fill with that many banked is a
// skip) does not reproduce the engine. The meter misses bars a squeeze-out
// leaves behind, and the skip count over-counts fills the engine knew could
// not actually be summoned in time. Read both off the record instead
// (Activation::sp_meter / ::skips), which is what `hydra_replay dump` does.

}  // namespace hydra

#endif  // HYDRA_CORE_REPLAY_H
