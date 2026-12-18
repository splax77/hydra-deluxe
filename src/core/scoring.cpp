#include "core/scoring.h"

#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/backend_value.h"  // after_sp_end
#include "core/note_window.h"    // ChordTimes
#include "core/pad_order.h"      // hit_before, PadOrderNote, same_pad
#include "core/timing.h"  // to_multiplier, multiplier_step, kStarPowerMultiplier

namespace hydra {

namespace {

// One note's price: what it is worth at 1x (ChordNote::basescore, the one
// rule for that) and what it pays at a combo multiplier, and the same two
// for the note with no ghost or accent mark (ChordNote::plain_basescore).
// Every share category_scores reports, and multsqueeze_gain's two orders,
// read this.
struct NoteValue {
    int at_1x;
    int paid;
    int plain_at_1x;
    int plain_paid;
};

// `game` is the rules of the chord the note is in (Chord::game_rules).
NoteValue note_value(const ChordNote& note, int multiplier, const GameRules& game) {
    const int at_1x = note.basescore(game);
    const int plain_at_1x = note.plain_basescore(game);
    return {at_1x, at_1x * multiplier, plain_at_1x, plain_at_1x * multiplier};
}

// Whether the note's ghost or accent mark earns anything: its price above an
// unmarked copy's, as ChordNote::basescore sets it.
bool mark_pays(const NoteValue& value) { return value.at_1x != value.plain_at_1x; }

// How a note's points are booked over the score lines: a ghost or accent's
// own line holds the pad's 50 at 1x, the Notes line holds the rest of the 1x
// value, and the Combo Bonus line everything the multiplier adds on top. A
// mark that earns nothing (mark_pays) gets no line, so `accent` and `ghost`
// are passed only for a mark that pays.
LineShares line_shares(int at_1x, int paid, bool accent, bool ghost) {
    LineShares out;
    out.accent = accent ? kNoteBasePoints : 0;
    out.ghost = ghost ? kNoteBasePoints : 0;
    out.notes = at_1x - out.accent - out.ghost;
    out.combo = paid - at_1x;
    return out;
}

}  // namespace

// A chord holds one note per pad, so the pad names the note.
size_t activation_place(const Chord& chord) {
    const ChordNote& flagged = chord.activation_note();
    const Chord::NoteList ordering = chord.note_list(true);
    for (size_t i = 0; i < ordering.size(); ++i)
        if (same_pad(ordering[i], flagged)) return i;
    throw std::logic_error("activation_place: the activation note is not in its chord's list");
}

// The squeeze-out rule's one body: which notes the game pays outside Star
// Power when a chord is squeezed out. FirstNote takes note 0 only; WholeChord
// takes every note.
bool sqout_pays_outside(size_t place, core::SqOutRule sqout_rule) {
    return place == 0 || sqout_rule == core::SqOutRule::WholeChord;
}

std::vector<size_t> sqout_late_notes(const Chord& chord, core::SqOutRule sqout_rule) {
    std::vector<size_t> out;
    const size_t count = chord.note_list(true).size();
    for (size_t place = 0; place < count; ++place)
        if (sqout_pays_outside(place, sqout_rule)) out.push_back(place);
    return out;
}

CategoryScores category_scores(const Chord& chord, int combo,
                                std::vector<CategoryScores>* per_note,
                                core::SqOutRule sqout_rule) {
    const Chord::NoteList ordering = chord.note_list(true);
    const GameRules& game = chord.game_rules();
    CategoryScores out;
    const MultiplierStep step = multiplier_step(combo, static_cast<int>(ordering.size()));
    out.multiplier = step.first;
    out.multiplier_after = step.last;

    if (per_note) {
        per_note->clear();
        per_note->reserve(ordering.size());
    }
    for (size_t i = 0; i < ordering.size(); ++i) {
        const ChordNote& note = ordering[i];
        combo += 1;
        const int combo_multiplier = to_multiplier(combo);

        const NoteValue value = note_value(note, combo_multiplier, game);
        const bool marked = mark_pays(value);
        const LineShares own = line_shares(value.at_1x, value.paid, marked && note.is_accent(),
                                           marked && note.is_ghost());
        // Star Power multiplies the whole paid value by kStarPowerMultiplier,
        // so its own share is that many copies less the one already paid.
        const int sp = (kStarPowerMultiplier - 1) * value.paid;
        // SqOut: the notes that lose their SP doubling (sqout_pays_outside).
        // A lost doubling is the note's paid value.
        const bool loses_sp = sqout_pays_outside(i, sqout_rule);
        const int note_sqout = loses_sp ? value.paid : 0;

        out.notes += own.notes;
        out.combo += own.combo;
        out.sp += sp;
        out.accent += own.accent;
        out.ghost += own.ghost;
        out.sqout_reduction += note_sqout;

        if (per_note) {
            CategoryScores note_scores;
            note_scores.notes = own.notes;
            note_scores.combo = own.combo;
            note_scores.sp = sp;
            note_scores.accent = own.accent;
            note_scores.ghost = own.ghost;
            note_scores.sqout_reduction = note_sqout;
            note_scores.multiplier = combo_multiplier;
            note_scores.multiplier_after = combo_multiplier;
            note_scores.combo_after = combo;
            // What the ghost or accent earns: this note's paid value less a
            // plain note's on the same pad at the same multiplier, in all and
            // by score line.
            note_scores.dynamics_bonus = value.paid - value.plain_paid;
            const LineShares plain = line_shares(value.plain_at_1x, value.plain_paid, false, false);
            note_scores.dynamics_shares.notes = own.notes - plain.notes;
            note_scores.dynamics_shares.combo = own.combo - plain.combo;
            note_scores.dynamics_shares.accent = own.accent - plain.accent;
            note_scores.dynamics_shares.ghost = own.ghost - plain.ghost;
            per_note->push_back(note_scores);
        }
    }
    out.combo_after = combo;
    return out;
}

int solo_note_count(const Chord& chord, bool flag_solo) {
    return flag_solo ? chord.count() : 0;
}

int solo_bonus(const Chord& chord, bool flag_solo) {
    // Solo bonus: this many points per note hit inside a solo section.
    constexpr int kSoloBonusPerNote = 100;
    return kSoloBonusPerNote * solo_note_count(chord, flag_solo);
}

std::vector<SoloFigures> solo_figures(const Song& song) {
    std::vector<SoloFigures> out;
    out.reserve(song.solo_sections.size());
    for (const SoloSection& s : song.solo_sections) {
        SoloFigures f;
        f.steps.reserve(s.last - s.first + 1);
        for (size_t i = s.first; i <= s.last; ++i) {
            const SongTimestamp& ts = song.sequence[i];
            f.notes += solo_note_count(ts.chord, ts.flag_solo);
            f.bonus += solo_bonus(ts.chord, ts.flag_solo);
            f.steps.push_back({i, f.notes, f.bonus});
        }
        out.push_back(std::move(f));
    }
    return out;
}

ChordScoreTable chord_score_table(const Song& song, core::SqOutRule sqout_rule,
                                  ChordScoreDetail detail) {
    const bool with_notes = detail == ChordScoreDetail::WithNotes;
    ChordScoreTable out;
    out.rows.reserve(song.sequence.size());
    if (with_notes) out.notes.reserve(static_cast<size_t>(song.note_count()));

    // One scratch list reused for every chord, so keeping the notes costs no
    // allocation per chord.
    std::vector<CategoryScores> per_note;
    int combo = 0;
    for (const SongTimestamp& ts : song.sequence) {
        // A fill chord's notes are always listed, so its activation note's
        // shares come off the same per-note list at both detail levels.
        const bool ends_fill = ts.has_activation();
        const CategoryScores sg = category_scores(
            ts.chord, combo, with_notes || ends_fill ? &per_note : nullptr, sqout_rule);
        // The row is filled in place in the list, because a row built on the
        // stack and then copied in leaves the CPU waiting on the copy.
        ChordScoreRow& row = out.rows.emplace_back();
        row.notes = sg.notes;
        row.combo = sg.combo;
        row.sp = sg.sp;
        row.sqout_sp = sg.sqout_sp();
        row.accent = sg.accent;
        row.ghost = sg.ghost;
        row.solo = solo_bonus(ts.chord, ts.flag_solo);
        row.multiplier = sg.multiplier;
        row.multiplier_after = sg.multiplier_after;
        row.combo_before = combo;
        row.combo_after = sg.combo_after;
        if (ends_fill) row.fill_note_loss = per_note.at(activation_place(ts.chord)).dynamics_shares;
        row.note_begin = static_cast<uint32_t>(out.notes.size());
        if (with_notes) out.notes.insert(out.notes.end(), per_note.begin(), per_note.end());
        row.note_end = static_cast<uint32_t>(out.notes.size());
        combo = sg.combo_after;
    }
    return out;
}

bool passed_fill_note_pays_plain(FillDeadlineRule rule) {
    switch (rule) {
        case FillDeadlineRule::Ch11: return true;
        case FillDeadlineRule::Ch10: return false;
    }
    throw std::logic_error("passed_fill_note_pays_plain: a fill rule with no reading");
}

int notes_sp_points(const std::vector<CategoryScores>& per_note,
                    const std::vector<size_t>& places) {
    int out = 0;
    for (const size_t place : places) out += per_note.at(place).sp;
    return out;
}

namespace {

// The notes the same-pad order forces before squeezed-in chord `place`
// (hit_before), added to `forced` by chord place.
void add_hit_before(const ChordTimes& chords, int place, int64_t end_tick,
                    std::map<int, std::set<size_t>>& forced) {
    for (const PadOrderNote& n : hit_before(chords, place, end_tick))
        forced[n.chord_place].insert(n.note_place);
}

}  // namespace

bool sqin_forces_sqout(const ChordTimes& chords, int64_t sqin_tick, int64_t end_tick,
                       std::optional<int64_t> sqout_tick) {
    if (!sqout_tick || !core::after_sp_end(sqin_tick, end_tick) ||
        !core::after_sp_end(*sqout_tick, end_tick))
        return false;
    const std::optional<int> place = chords.at(sqin_tick);
    if (!place)
        throw std::logic_error("sqin_forces_sqout: the squeezed-in tick " +
                               std::to_string(sqin_tick) + " names no chord");
    // The squeeze press is a hit made while Star Power is on, so it forces
    // its own chord (SP-29) as well as the notes hit_before lists.
    if (*sqout_tick == sqin_tick) return true;
    for (const PadOrderNote& n : hit_before(chords, *place, end_tick))
        if (chords.ticks[static_cast<size_t>(n.chord_place)] == *sqout_tick) return true;
    return false;
}

std::vector<ForcedSpRow> forced_sp_points(const ChordTimes& chords,
                                          const std::vector<ChordScoreRow>& rows,
                                          const std::vector<int64_t>& sqin_ticks,
                                          int64_t end_tick, std::optional<int64_t> sqout_tick,
                                          core::SqOutRule sqout_rule) {
    // Chord place -> the places of its forced notes, in note_list(true)
    // order. A set, so a note two squeeze-ins both force is paid once.
    std::map<int, std::set<size_t>> forced;
    // Whether some squeeze-in forces the squeezed-out chord. That chord's pay
    // is the squeeze-out rule's (sqout_pays_outside), so it gets no row here.
    bool sqout_forced = false;
    for (const int64_t tick : sqin_ticks) {
        if (!core::after_sp_end(tick, end_tick)) continue;
        const std::optional<int> place = chords.at(tick);
        if (!place)
            throw std::logic_error("forced_sp_points: the squeezed-in tick " +
                                   std::to_string(tick) + " names no chord");
        // The squeeze press itself is a hit made while Star Power is on, so
        // every note of the squeezed chord is paid (SP-29).
        std::set<size_t>& own = forced[*place];
        const size_t count = chords.chords[static_cast<size_t>(*place)].note_list(true).size();
        for (size_t k = 0; k < count; ++k) own.insert(k);
        add_hit_before(chords, *place, end_tick, forced);
        if (sqin_forces_sqout(chords, tick, end_tick, sqout_tick)) sqout_forced = true;
    }

    std::vector<ForcedSpRow> out;
    out.reserve(forced.size());
    std::vector<CategoryScores> per_note;
    for (const auto& [place, notes] : forced) {
        const size_t at = static_cast<size_t>(place);
        const int64_t tick = chords.ticks.at(at);
        if (sqout_forced && *sqout_tick == tick) continue;
        category_scores(chords.chords.at(at), rows.at(at).combo_before, &per_note, sqout_rule);
        out.push_back(ForcedSpRow{
            tick, notes_sp_points(per_note, std::vector<size_t>(notes.begin(), notes.end()))});
    }
    return out;
}

int forced_on(const std::vector<ForcedSpRow>& forced, int64_t tick) {
    for (const ForcedSpRow& f : forced)
        if (f.tick == tick) return f.sp_points;
    return 0;
}

int multsqueeze_gain(const Chord& chord, int combo) {
    // The multiplier each position is paid at, from the payout itself.
    std::vector<CategoryScores> per_note;
    category_scores(chord, combo, &per_note);
    const GameRules& game = chord.game_rules();
    const std::vector<ChordNote> best = chord.notes(true);
    const size_t n = best.size();
    int best_total = 0, worst_total = 0;
    for (size_t i = 0; i < n; ++i) {
        best_total += note_value(best[i], per_note[i].multiplier, game).paid;
        worst_total += note_value(best[n - 1 - i], per_note[i].multiplier, game).paid;
    }
    return best_total - worst_total;
}

}  // namespace hydra
