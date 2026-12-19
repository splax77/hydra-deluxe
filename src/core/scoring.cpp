#include "core/scoring.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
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

// How many of `notes` a player can hit: every note but one on no pad
// (has_pad), which Clone Hero 1.0 keeps as a note that is never hit (NL-96 on
// docs/clone-hero/02-note-list.md).
int hit_count(const Chord::NoteList& notes) {
    int n = 0;
    for (const ChordNote& note : notes)
        if (has_pad(note)) ++n;
    return n;
}

// A solo's size and the notes of it a player can hit, the two numbers its
// bonus is worked out from.
struct SoloCount {
    int notes = 0;
    int hits = 0;
};

SoloCount solo_count(const Song& song, const SoloSection& s) {
    SoloCount out;
    for (size_t i = s.first; i <= s.last; ++i) {
        const SongTimestamp& ts = song.sequence[i];
        out.notes += solo_note_count(ts.chord, ts.flag_solo);
        out.hits += solo_hit_count(ts.chord, ts.flag_solo);
    }
    return out;
}

// The percent a Clone Hero 1.0 solo must reach to pay anything. The game
// works its bonus out at 50 percent or more, then its message ladder sets the
// bonus to 0 below 60 (SC-45 on docs/clone-hero/06-scoring.md,
// code/4045/missed_note.cs lines 411 to 418 and 439 to 446), so 60 is where
// pay starts.
constexpr int kCh10SoloPaysFromPercent = 60;

// What a solo pays, when not every one of its notes can be hit: Clone Hero
// 1.0's bonus at the solo's end, from its notes hit and its size (SC-45),
// in the game's float arithmetic (code/4045/missed_note.cs lines 413 and
// 469). nullopt for a solo whose every note can be hit, which pays
// solo_bonus per chord. Only 1.0's Note Shuffle leaves a note on no pad
// (NL-95), so only a solo under "1.0 rules" can have a miss. The one answer
// to how a solo with a missed note pays: chord_score_table and solo_figures
// both ask it.
std::optional<int64_t> missed_solo_bonus(const SoloCount& count) {
    if (count.hits == count.notes) return std::nullopt;
    const float h = static_cast<float>(count.hits);
    const float n = static_cast<float>(count.notes);
    const int percent = static_cast<int>(h / n * 100.0f);
    if (percent < kCh10SoloPaysFromPercent) return int64_t{0};
    return int64_t{static_cast<int>(h * ((h / n - 0.5f) * 2.0f) * 10.0f) * 10};
}

}  // namespace

// The activation note is a note on a pad (Chord::activation_note), and of two
// notes on its pad the first placed, which note_list(true) lists first
// (Chord::note_list keeps a pad's notes in placed order). So the first note
// on its pad is the one. A note on no pad has no pad to compare, so it is
// passed over.
size_t activation_place(const Chord& chord) {
    const ChordNote& flagged = chord.activation_note();
    const Chord::NoteList ordering = chord.note_list(true);
    for (size_t i = 0; i < ordering.size(); ++i)
        if (has_pad(ordering[i]) && same_pad(ordering[i], flagged)) return i;
    throw std::logic_error("activation_place: the activation note is not in its chord's list");
}

// The squeeze-out rule's one body: which notes the game pays outside Star
// Power when a chord is squeezed out. FirstNote takes the first note hit
// only; WholeChord takes every note hit.
bool sqout_pays_outside(size_t hit_place, core::SqOutRule sqout_rule) {
    return hit_place == 0 || sqout_rule == core::SqOutRule::WholeChord;
}

std::vector<size_t> sqout_late_notes(const Chord& chord, core::SqOutRule sqout_rule) {
    std::vector<size_t> out;
    const Chord::NoteList ordering = chord.note_list(true);
    size_t hit_place = 0;
    for (size_t place = 0; place < ordering.size(); ++place) {
        if (!has_pad(ordering[place])) continue;  // never hit, so never late
        if (sqout_pays_outside(hit_place++, sqout_rule)) out.push_back(place);
    }
    return out;
}

CategoryScores category_scores(const Chord& chord, int combo,
                                std::vector<CategoryScores>* per_note,
                                core::SqOutRule sqout_rule) {
    const Chord::NoteList ordering = chord.note_list(true);
    const GameRules& game = chord.game_rules();
    CategoryScores out;
    // A note on no pad is never hit (NL-96), so it pays nothing and is left
    // out of the multiplier walk: only the hit notes step the combo.
    const int hits = hit_count(ordering);
    const MultiplierStep step = multiplier_step(combo, hits);
    out.multiplier = step.first;
    out.multiplier_after = step.last;

    if (per_note) {
        per_note->clear();
        per_note->reserve(ordering.size());
    }
    // The note's place among the chord's hit notes, which the squeeze-out
    // rule counts in (sqout_pays_outside).
    size_t hit_place = 0;
    for (size_t i = 0; i < ordering.size(); ++i) {
        const ChordNote& note = ordering[i];
        if (!has_pad(note)) {
            // Its own row holds no points, at the multiplier the streak has.
            if (per_note) {
                CategoryScores missed;
                missed.multiplier = to_multiplier(combo);
                missed.multiplier_after = missed.multiplier;
                missed.combo_after = combo;
                per_note->push_back(missed);
            }
            continue;
        }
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
        const bool loses_sp = sqout_pays_outside(hit_place++, sqout_rule);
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
    // A note on no pad ends the streak once its window passes, after the
    // chord's other notes are paid (NL-96), so the chord leaves a streak of 0.
    const bool streak_ends = hits != static_cast<int>(ordering.size());
    out.combo_after = streak_ends ? 0 : combo;
    // The multiplier the next chord starts at is the one a streak of 0 gives,
    // which is what the Preview's disc and MultSqueeze::multiplier read.
    if (streak_ends) out.multiplier_after = to_multiplier(0);
    return out;
}

int solo_note_count(const Chord& chord, bool flag_solo) {
    return flag_solo ? chord.count() : 0;
}

int solo_hit_count(const Chord& chord, bool flag_solo) {
    return flag_solo ? hit_count(chord.note_list()) : 0;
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
        int hits = 0;
        for (size_t i = s.first; i <= s.last; ++i) {
            const SongTimestamp& ts = song.sequence[i];
            f.notes += solo_note_count(ts.chord, ts.flag_solo);
            hits += solo_hit_count(ts.chord, ts.flag_solo);
            f.bonus += solo_bonus(ts.chord, ts.flag_solo);
            f.steps.push_back({i, hits, f.bonus});
        }
        // A solo with a missed note pays only at its end, so nothing is
        // earned before its last chord.
        if (const std::optional<int64_t> missed = missed_solo_bonus({f.notes, hits})) {
            for (SoloFigures::AtChord& step : f.steps) step.bonus_so_far = 0;
            f.bonus = *missed;
            f.steps.back().bonus_so_far = f.bonus;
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
    // A solo with a missed note pays 1.0's bonus on its last chord, which is
    // when the game pays it, and nothing on its other chords.
    for (const SoloSection& s : song.solo_sections) {
        const std::optional<int64_t> missed = missed_solo_bonus(solo_count(song, s));
        if (!missed) continue;
        for (size_t i = s.first; i <= s.last; ++i) out.rows[i].solo = 0;
        out.rows[s.last].solo = static_cast<int>(*missed);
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
    // Only the hit notes take a position; a note on no pad (has_pad) is in
    // neither order, since nobody hits it.
    const Chord::NoteList listed = chord.note_list(true);
    std::vector<ChordNote> best;
    std::vector<int> multipliers;
    for (size_t i = 0; i < listed.size(); ++i) {
        if (!has_pad(listed[i])) continue;
        best.push_back(listed[i]);
        multipliers.push_back(per_note[i].multiplier);
    }
    // The worst order is the best one reversed, except that two notes on one
    // pad keep their placed order, which Clone Hero 1.0 never swaps (O34).
    std::vector<ChordNote> worst(best.rbegin(), best.rend());
    for (size_t i = 0; i < worst.size();) {
        size_t j = i + 1;
        while (j < worst.size() && same_pad(worst[i], worst[j])) ++j;
        std::reverse(worst.begin() + static_cast<std::ptrdiff_t>(i),
                     worst.begin() + static_cast<std::ptrdiff_t>(j));
        i = j;
    }
    const size_t n = best.size();
    int best_total = 0, worst_total = 0;
    for (size_t i = 0; i < n; ++i) {
        best_total += note_value(best[i], multipliers[i], game).paid;
        worst_total += note_value(worst[i], multipliers[i], game).paid;
    }
    return best_total - worst_total;
}

}  // namespace hydra
