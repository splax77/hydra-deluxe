// Per-chord score breakdown — the hottest function in chart analysis.
//
// Each note is priced once, as ChordNote::basescore (the owner of a note's
// 1x value) under its chord's game (Chord::game_rules) times its combo
// multiplier, and every share below is read off that one value.

#ifndef HYDRA_CORE_SCORING_H
#define HYDRA_CORE_SCORING_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"

namespace hydra {

struct ChordTimes;  // core/note_window.h

// One note's points split over the four score lines category_scores books a
// note's own pay in: Notes, Combo Bonus, Accent Notes and Ghost Notes. They
// are four of the six lines a path totals (ReplayScore, core/replay.h, and
// Path); Star Power and the solo bonus are booked apart. A struct of its own
// because ReplayScore's header reads this one, so it cannot be reused here.
struct LineShares {
    int notes = 0;
    int combo = 0;
    int accent = 0;
    int ghost = 0;
    int total() const { return notes + combo + accent + ghost; }
    // The part that sits in the lines the chart base score sums
    // (base_score_total, core/model.h).
    int64_t in_base() const { return base_score_total(notes, ghost, accent); }
    bool operator==(const LineShares& o) const {
        return notes == o.notes && combo == o.combo && accent == o.accent && ghost == o.ghost;
    }
    bool operator!=(const LineShares& o) const { return !(*this == o); }
};

struct CategoryScores {
    int notes = 0;
    int combo = 0;
    int sp = 0;
    int accent = 0;
    int ghost = 0;
    int sqout_reduction = 0;
    // The SP points this chord keeps when it is squeezed out: the chord's SP
    // value minus the lost doubling. The one place that subtraction lives.
    int sqout_sp() const { return sp - sqout_reduction; }
    // The combo multiplier applied to the chord's first note (base-sorted),
    // the same note the SqOut calculation reads: MultiplierStep::first
    // (core/timing.h). Per note, that note's own.
    int multiplier = 1;
    // The multiplier applied to the chord's last note: what the game's disc
    // shows once the whole chord is hit, MultiplierStep::last. Per note, the
    // same as `multiplier`. A chord holding a note on no pad leaves a streak of
    // 0, so its multiplier_after is the 1x a streak of 0 gives.
    int multiplier_after = 1;
    // The combo once the chord is hit: the combo passed in plus the chord's
    // note count, and 0 when the chord holds a note on no pad (has_pad), whose
    // miss ends the streak after the chord's other notes are paid. Per note,
    // the combo once that note is hit; a note on no pad, never hit, keeps the
    // combo it found.
    int combo_after = 0;
    // Per note only (left 0 on the chord total): the points this note's
    // ghost or accent earns, multiplier included -- its paid value less a
    // plain note's on the same pad. A mis-hit dynamic note loses exactly
    // this, twice over inside Star Power. `accent` and `ghost` above hold
    // only the pad's 50, before the multiplier, and nothing for a mark the
    // chord's game does not pay for.
    int dynamics_bonus = 0;
    // Per note only: dynamics_bonus split over the score lines, this note's
    // own shares less a plain note's on the same pad at the same multiplier.
    // All zeros for a plain note.
    LineShares dynamics_shares;
};

// Notes are read base-sorted (Chord::notes(true)); the tie order is
// observable through the SqOut calculation, which reads the first note hit.
// A note on no pad (has_pad) is never hit: it pays nothing, does not step
// the combo, and its per-note entry holds no points.
//
// If per_note is given, it is filled with one CategoryScores per note, in
// that same order, holding each note's own share of the six totals below.
// Displays and tools read it, and so does the engine's same-pad pay
// (forced_sp_points below). It does not change the aggregate that gets
// returned.
// sqout_rule decides which notes' SP doubling sqout_reduction takes: the
// notes sqout_pays_outside names.
CategoryScores category_scores(const Chord& chord, int combo,
                                std::vector<CategoryScores>* per_note = nullptr,
                                core::SqOutRule sqout_rule = core::SqOutRule::FirstNote);

// Whether the note at `hit_place` among a chord's hit notes, taken in
// Chord::note_list(true) order and leaving out notes on no pad (has_pad), is
// paid outside Star Power when the chord is squeezed out under `sqout_rule`:
// the squeeze-out rule's one body. category_scores asks it per note.
bool sqout_pays_outside(size_t hit_place, core::SqOutRule sqout_rule);

// Every place in `chord`'s Chord::note_list(true) order whose note
// sqout_pays_outside names, in order: the gems a squeeze-out's late press
// holds (hydra_replay schedule). A note on no pad is never one.
std::vector<size_t> sqout_late_notes(const Chord& chord, core::SqOutRule sqout_rule);

// How many of a chord's notes count toward a solo's size: all of them when
// the chord is in a solo section (flag_solo), else none. A note on no pad
// counts too (SC-44 on docs/clone-hero/06-scoring.md).
int solo_note_count(const Chord& chord, bool flag_solo);

// How many of those notes a player can hit: solo_note_count's, less the
// notes on no pad (has_pad).
int solo_hit_count(const Chord& chord, bool flag_solo);

// The solo bonus a chord earns: kSoloBonusPerNote for each of its notes when
// the chord is in a solo section (flag_solo), else 0. A solo section with a
// note on no pad does not pay by chord: it pays Clone Hero 1.0's bonus from
// its notes hit and its size, on its last chord (SC-45); chord_score_table
// and solo_figures put it there.
int solo_bonus(const Chord& chord, bool flag_solo);

// One solo section's figures (Song::solo_sections), the one walk over a
// solo's chords. The Preview's solo box shows them and the replay withholds
// the running bonus until the section's last chord; each chord's share is
// solo_note_count's, solo_hit_count's and solo_bonus's, except in a solo
// with a note on no pad, which earns its whole bonus on its last step.
struct SoloFigures {
    // One of the section's chords, at Song::sequence position `chord`: the
    // section's notes hit and bonus once this chord is hit, this chord's
    // included.
    struct AtChord {
        size_t chord = 0;
        int notes_hit = 0;
        int64_t bonus_so_far = 0;
    };
    std::vector<AtChord> steps;  // one per chord, first to last; never empty
    // The solo's size: every note of its chords (solo_note_count). The last
    // step's notes_hit is less only when the solo holds a note on no pad.
    int notes = 0;
    int64_t bonus = 0;        // the solo's bonus: the last step's bonus_so_far
};

// The figures of every solo section in `song`, in Song::solo_sections order.
std::vector<SoloFigures> solo_figures(const Song& song);

// The percent of a solo's notes the game's box shows with `hit` of `total`
// notes hit: the game's own sum, done in 32-bit float and truncated, so it
// can read one below the exact percent (53 of 100 shows 52). 0 when `total`
// is 0. The one place a solo's percent is worked out: the bonus of a solo
// with a missed note and the Preview's solo box both call it.
int solo_percent(int hit, int total);

// The percent a Clone Hero 1.0 solo must reach to pay anything. The game
// works its bonus out at 50 percent or more, then its message ladder sets the
// bonus to 0 below 60 (SC-45 on docs/clone-hero/06-scoring.md,
// code/4045/missed_note.cs lines 411 to 418 and 439 to 446), so 60 is where
// pay starts. The ladder's own message steps are the Preview's
// (app::solo_end_message), which also reads this one for its 60 step.
inline constexpr int kCh10SoloPaysFromPercent = 60;

// One chord's points, the same on every path: category_scores at the chart's
// running combo, plus solo_bonus. Two things depend on the path, and the row
// holds the price of each. The Star Power doubling: core::backend_row_value
// prices it from `sp` and `sqout_sp`. And whether the path passed over the
// fill this chord ends: `fill_note_loss` is what that costs when
// passed_fill_note_pays_plain says it costs anything.
struct ChordScoreRow {
    int notes = 0;
    int combo = 0;
    int sp = 0;
    int sqout_sp = 0;  // CategoryScores::sqout_sp
    int accent = 0;
    int ghost = 0;
    int solo = 0;      // solo_bonus, or a missed-note solo's whole bonus on its last chord
    int multiplier = 1;        // CategoryScores::multiplier
    int multiplier_after = 1;  // CategoryScores::multiplier_after
    int combo_before = 0;
    int combo_after = 0;       // CategoryScores::combo_after
    // On a chord that ends a fill (SongTimestamp::has_activation), the
    // dynamics_shares of its activation note (Chord::activation_note): what
    // that note's ghost or accent earns, by score line. All zeros on every
    // other chord, and when that note is plain. Kept at both detail levels.
    LineShares fill_note_loss;
    // This chord's notes are ChordScoreTable::notes[note_begin, note_end);
    // an empty range when the table was built without them.
    uint32_t note_begin = 0;
    uint32_t note_end = 0;
};

// Whether chord_score_table also keeps each note's own CategoryScores.
enum class ChordScoreDetail { ChordsOnly, WithNotes };

struct ChordScoreTable {
    // One row per Song::sequence entry, in chart order.
    std::vector<ChordScoreRow> rows;
    // Every chord's per-note CategoryScores, in chart order and in the order
    // category_scores fills them; empty under ChordsOnly.
    std::vector<CategoryScores> notes;
};

// The chart's chord-score table: one walk over the chart, one combo counter.
// The counter goes to 0 after a chord holding a note on no pad
// (CategoryScores::combo_after). ScoreGraph::build sums its edges from it and
// replay_path prices chords from it, so the two never walk the chart apart.
ChordScoreTable chord_score_table(const Song& song, core::SqOutRule sqout_rule,
                                  ChordScoreDetail detail = ChordScoreDetail::ChordsOnly);

// Whether the activation note of a fill the path passes over while Star Power
// can activate pays its plain value under `rule`, so the path loses that
// chord's ChordScoreRow::fill_note_loss. The one reading of that question.
// Clone Hero 1.1 hits that note without its ghost or accent mark (SC-43 on
// docs/clone-hero/06-scoring.md). Clone Hero 1.0 judges it by the pad's last
// press strength, which Hydra cannot know, so there Hydra assumes the right
// strength, as it does for every ghost and accent.
bool passed_fill_note_pays_plain(FillDeadlineRule rule);

// The place of `chord`'s activation note (Chord::activation_note) in its
// Chord::note_list(true), the order category_scores lists per-note scores in.
// The one answer to which note of a chord is its activation note; throws
// std::logic_error if the note is not in the list.
size_t activation_place(const Chord& chord);

// The Star Power points of the notes at `places` in a chord's per-note list
// (category_scores' per_note): the sum of their CategoryScores::sp. Throws
// std::out_of_range for a place past the list.
int notes_sp_points(const std::vector<CategoryScores>& per_note,
                    const std::vector<size_t>& places);

// One chord a window must pay because of the same-pad order: its tick and
// the Star Power points of the notes the order forces inside.
struct ForcedSpRow {
    int64_t tick = 0;
    int sp_points = 0;
};

// Whether the squeezed-in chord on `sqin_tick` forces the window's
// squeezed-out chord (`sqout_tick`) to be hit while Star Power is on. A
// squeeze-in after the final end `end_tick` (core::after_sp_end) forces its
// own chord and the earlier same-pad notes after that end (hit_before), so
// this is true when the squeezed-out chord is one of those. Such a chord would
// have to be hit both inside and outside Star Power, so the squeeze cannot be
// played as planned. False when `sqout_tick` is unset. Throws
// std::logic_error when a squeeze-in after the end names no chord.
bool sqin_forces_sqout(const ChordTimes& chords, int64_t sqin_tick, int64_t end_tick,
                       std::optional<int64_t> sqout_tick);

// What one Star Power window pays because the game hits a pad's notes in
// chart order (core/pad_order.h). Every squeezed-in chord in `sqin_ticks`
// that sits after the window's final end `end_tick` (core::after_sp_end) is
// hit while Star Power is on, and so is every earlier note on its pads that
// sits after that end (hit_before). Each such chord gets one row, in chart
// order, holding the sum of those notes' CategoryScores::sp at the combo
// `rows` holds before it. core::backend_row_value takes a row's sum as its
// forced_sp_points. The window's squeezed-out chord (`sqout_tick`) gets no
// row even when a squeeze-in forces it (sqin_forces_sqout): its pay is the
// squeeze-out rule's. `chords` and `rows` are the song's chord_times and
// chord_score_table rows, one per Song::sequence entry. Throws
// std::logic_error when a squeezed-in tick names no chord.
std::vector<ForcedSpRow> forced_sp_points(const ChordTimes& chords,
                                          const std::vector<ChordScoreRow>& rows,
                                          const std::vector<int64_t>& sqin_ticks,
                                          int64_t end_tick, std::optional<int64_t> sqout_tick,
                                          core::SqOutRule sqout_rule);

// The forced points of the chord on `tick` in a forced_sp_points list, or 0:
// what core::backend_row_value takes as that row's forced_sp_points.
int forced_on(const std::vector<ForcedSpRow>& forced, int64_t tick);

// What hitting a chord in the right order gains over the wrong order, in
// points, when the chord straddles a multiplier step (a multiplier squeeze).
// Each note is paid at the multiplier category_scores pays its position. The
// best order is Chord::notes(true), cheapest first, so the dearest notes land
// past the step; the worst order is the reverse. MultSqueeze::gain calls it.
int multsqueeze_gain(const Chord& chord, int combo);

}  // namespace hydra

#endif  // HYDRA_CORE_SCORING_H
