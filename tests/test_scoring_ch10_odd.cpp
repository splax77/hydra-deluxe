// Scoring with Clone Hero 1.0's odd notes (core/scoring.h): a note on no pad
// is never hit, pays nothing, and ends the streak once its chord's other
// notes are paid (NL-96 on docs/clone-hero/02-note-list.md); two notes on
// one pad both pay; and a solo holding a note on no pad pays 1.0's bonus
// from its notes hit and its size, on its last chord (SC-45 on
// docs/clone-hero/06-scoring.md). Each odd chord is built through
// Chord::place_shuffled_note and put into a real corpus chart's sequence.

#include "doctest.h"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/model.h"
#include "core/rules.h"
#include "core/scoring.h"
#include "core/song.h"
#include "core/timing.h"
#include "corpus_util.h"
#include "odd_note_chords.h"

using namespace hydra;
using namespace hydra::test::odd_notes;

namespace {

// The first combo the game pays at `multiplier`, read from to_multiplier,
// the owner of the multiplier steps.
int first_combo_at(int multiplier) {
    int combo = 0;
    while (to_multiplier(combo) < multiplier) ++combo;
    return combo;
}

// A corpus chart read as the app's default settings read it.
Song corpus_song(const std::string& name) {
    const std::string chart = corpus::chart_named(name);
    REQUIRE_FALSE(chart.empty());
    return corpus::song(chart, ChartReading{});
}

// Rush - YYZ: the chart the odd chords are put into.
Song yyz() { return corpus_song("Rush - YYZ"); }

// The first chord `table` enters at `combo` or more that ends no fill and
// sits in no solo, with a chord after it.
size_t first_plain_chord_from(const Song& song, const ChordScoreTable& table, int combo) {
    for (size_t i = 0; i + 1 < song.sequence.size(); ++i) {
        const SongTimestamp& ts = song.sequence[i];
        if (table.rows[i].combo_before >= combo && !ts.has_activation() && !ts.flag_solo) return i;
    }
    throw std::runtime_error("no plain chord at that combo");
}

// What a chord or a note pays outside Star Power: its Notes, Combo Bonus,
// Accent Notes and Ghost Notes lines.
int paid(const CategoryScores& s) { return s.notes + s.combo + s.accent + s.ghost; }
int paid(const ChordScoreRow& r) { return r.notes + r.combo + r.accent + r.ghost; }

Chord red() { return placed({pad(NoteColor::Red)}); }
Chord red_with_no_pad() { return placed({pad(NoteColor::Red), no_pad()}); }
Chord red_with_two_no_pad() { return placed({pad(NoteColor::Red), no_pad(), no_pad()}); }

// `chords` in a row, repeated `times` times.
std::vector<Chord> repeated(const std::vector<Chord>& chords, int times) {
    std::vector<Chord> out;
    for (int t = 0; t < times; ++t) out.insert(out.end(), chords.begin(), chords.end());
    return out;
}

std::vector<Chord> joined(std::vector<Chord> a, const std::vector<Chord>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// Writes `chords` over `song`'s chords from position 10 on and makes them
// the song's one solo, as find_solo_sections would list it: every other
// chord loses its solo mark. Returns the solo.
SoloSection put_solo(Song& song, const std::vector<Chord>& chords) {
    constexpr size_t kAt = 10;
    REQUIRE(kAt + chords.size() <= song.sequence.size());
    for (SongTimestamp& ts : song.sequence) ts.flag_solo = false;
    for (size_t k = 0; k < chords.size(); ++k) {
        song.sequence[kAt + k].chord = chords[k];
        song.sequence[kAt + k].flag_solo = true;
    }
    const SoloSection solo{kAt, kAt + chords.size() - 1};
    song.solo_sections = {solo};
    return solo;
}

// The solo's size and the notes of it a player can hit, counted off the
// chords themselves.
void require_solo_size(const Song& song, const SoloSection& solo, int notes, int hits) {
    int n = 0, h = 0;
    for (size_t i = solo.first; i <= solo.last; ++i) {
        for (const ChordNote& note : song.sequence[i].chord.note_list()) {
            ++n;
            if (has_pad(note)) ++h;
        }
    }
    REQUIRE(n == notes);
    REQUIRE(h == hits);
}

// The bonus the table and solo_figures both give the song's one solo, after
// checking that it sits on the solo's last chord alone.
int64_t missed_solo_bonus_paid(const Song& song, const SoloSection& solo) {
    const ChordScoreTable table = chord_score_table(song, core::SqOutRule::FirstNote);
    for (size_t i = solo.first; i < solo.last; ++i) {
        CAPTURE(i);
        CHECK(table.rows[i].solo == 0);
    }
    const std::vector<SoloFigures> figures = solo_figures(song);
    REQUIRE(figures.size() == 1);
    const SoloFigures& f = figures.front();
    REQUIRE(f.steps.size() == solo.last - solo.first + 1);
    for (size_t k = 0; k + 1 < f.steps.size(); ++k) {
        CAPTURE(k);
        CHECK(f.steps[k].bonus_so_far == 0);
    }
    CHECK(f.steps.back().bonus_so_far == f.bonus);
    CHECK(table.rows[solo.last].solo == f.bonus);
    return f.bonus;
}

}  // namespace

TEST_CASE("scoring ch10 odd: a note on no pad pays nothing and ends the streak after its chord") {
    Song song = yyz();
    const ChordScoreTable before = chord_score_table(song, core::SqOutRule::FirstNote);
    const size_t p = first_plain_chord_from(song, before, first_combo_at(4));
    const int streak = before.rows[p].combo_before;
    // So a miss that landed before the cymbal would show in its pay.
    REQUIRE(to_multiplier(streak + 1) > 1);
    song.sequence[p].chord = placed({cymbal(NoteColor::Blue), no_pad()});

    const ChordScoreTable table =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);
    const ChordScoreRow& row = table.rows[p];
    CHECK(row.combo_before == streak);
    // The cymbal is paid first, at the streak the player had: exactly what
    // a lone blue cymbal entered at that streak pays.
    CHECK(row.multiplier == to_multiplier(streak + 1));
    CHECK(paid(row) == paid(category_scores(placed({cymbal(NoteColor::Blue)}), streak)));
    // Then the miss ends the streak.
    CHECK(row.combo_after == 0);
    CHECK(table.rows[p + 1].combo_before == 0);
    // So the next chord's first note pays at 1x.
    CHECK(table.rows[p + 1].multiplier == 1);

    // The no-pad note is still one of the chord's notes, and its own entry
    // holds no points.
    const Chord::NoteList listed = song.sequence[p].chord.note_list(true);
    REQUIRE(row.note_end - row.note_begin == listed.size());
    REQUIRE(listed.size() == 2);
    int missed_seen = 0;
    for (size_t k = 0; k < listed.size(); ++k) {
        if (has_pad(listed[k])) continue;
        ++missed_seen;
        const CategoryScores& own = table.notes[row.note_begin + k];
        CHECK(paid(own) == 0);
        CHECK(own.sp == 0);
        CHECK(own.sqout_reduction == 0);
        CHECK(own.dynamics_bonus == 0);
    }
    CHECK(missed_seen == 1);
}

TEST_CASE("scoring ch10 odd: a squeeze-out's first note is the first note hit, never one on no pad") {
    // note_list(true) lists the no-pad note ahead of the cymbal, so a rule
    // that counted places from the list's start would name the note nobody
    // hits.
    const Chord chord = placed({cymbal(NoteColor::Blue), no_pad()});
    const Chord::NoteList listed = chord.note_list(true);
    REQUIRE_FALSE(has_pad(listed[0]));

    const std::vector<size_t> late = sqout_late_notes(chord, core::SqOutRule::FirstNote);
    REQUIRE(late.size() == 1);
    CHECK(has_pad(listed[late.front()]));

    // The squeeze-out takes the cymbal's doubling, as it does from a lone
    // blue cymbal at the same streak.
    const int streak = first_combo_at(4);
    CHECK(category_scores(chord, streak).sqout_reduction ==
          category_scores(placed({cymbal(NoteColor::Blue)}), streak).sqout_reduction);
}

TEST_CASE("scoring ch10 odd: the activation note's place passes over a note on no pad") {
    const Chord chord = placed({pad(NoteColor::Red), no_pad()});
    const Chord::NoteList listed = chord.note_list(true);
    const size_t place = activation_place(chord);
    REQUIRE(place < listed.size());
    CHECK(listed[place] == chord.activation_note());
    CHECK(has_pad(listed[place]));
}

TEST_CASE("scoring ch10 odd: two yellow cymbals at 4x pay twice one cymbal's 4x value") {
    Song song = yyz();
    const ChordScoreTable before = chord_score_table(song, core::SqOutRule::FirstNote);
    const size_t p = first_plain_chord_from(song, before, first_combo_at(4));
    const int streak = before.rows[p].combo_before;
    song.sequence[p].chord = placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)});

    const ChordScoreTable table =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);
    const ChordScoreRow& row = table.rows[p];
    REQUIRE(row.multiplier == 4);
    REQUIRE(row.multiplier_after == 4);
    const CategoryScores one = category_scores(placed({cymbal(NoteColor::Yellow)}), streak);
    REQUIRE(one.multiplier == 4);
    CHECK(paid(row) == 2 * paid(one));
    CHECK(row.note_end - row.note_begin == 2);
    CHECK(row.combo_after == streak + 2);
}

TEST_CASE("scoring ch10 odd: a solo of ten notes with one on no pad pays 1.0's bonus on its last chord") {
    Song song = yyz();
    const SoloSection solo =
        put_solo(song, joined(joined(repeated({red()}, 4), {red_with_no_pad()}), repeated({red()}, 4)));
    require_solo_size(song, solo, 10, 9);
    // SC-45's pay for 9 notes hit of 10, in the game's float arithmetic:
    // int(9 * ((9 / 10 - 0.5) * 2) * 10) * 10.
    CHECK(missed_solo_bonus_paid(song, solo) == 720);

    const SoloFigures f = solo_figures(song).front();
    CHECK(f.notes == 10);
    CHECK(f.steps.back().notes_hit == 9);
}

TEST_CASE("scoring ch10 odd: a 1.0 solo pays nothing below 60 percent, and pays at 60") {
    SUBCASE("4 of 10 hit, below half") {
        Song song = yyz();
        const SoloSection solo =
            put_solo(song, joined(repeated({red_with_two_no_pad()}, 3), {red()}));
        require_solo_size(song, solo, 10, 4);
        CHECK(missed_solo_bonus_paid(song, solo) == 0);
    }
    SUBCASE("11 of 20 hit, 55 percent") {
        Song song = yyz();
        const SoloSection solo =
            put_solo(song, joined(repeated({red_with_no_pad()}, 9), repeated({red()}, 2)));
        require_solo_size(song, solo, 20, 11);
        CHECK(missed_solo_bonus_paid(song, solo) == 0);
    }
    SUBCASE("6 of 10 hit, 60 percent") {
        Song song = yyz();
        const SoloSection solo =
            put_solo(song, joined(repeated({red_with_no_pad()}, 4), repeated({red()}, 2)));
        require_solo_size(song, solo, 10, 6);
        // int(6 * ((6 / 10 - 0.5) * 2) * 10) * 10.
        CHECK(missed_solo_bonus_paid(song, solo) == 120);
    }
}

TEST_CASE("scoring ch10 odd: a solo with no note on no pad pays every chord solo_bonus as before") {
    const Song song = corpus_song("Jack Wall - Snakeskin Boots");
    REQUIRE_FALSE(song.solo_sections.empty());
    const ChordScoreTable table = chord_score_table(song, core::SqOutRule::FirstNote);
    const std::vector<SoloFigures> figures = solo_figures(song);
    REQUIRE(figures.size() == song.solo_sections.size());
    for (size_t k = 0; k < figures.size(); ++k) {
        CAPTURE(k);
        const SoloSection& s = song.solo_sections[k];
        int64_t sum = 0;
        for (size_t i = s.first; i <= s.last; ++i) {
            CAPTURE(i);
            const SongTimestamp& ts = song.sequence[i];
            CHECK(table.rows[i].solo == solo_bonus(ts.chord, ts.flag_solo));
            sum += solo_bonus(ts.chord, ts.flag_solo);
        }
        CHECK(figures[k].bonus == sum);
        CHECK(figures[k].steps.back().notes_hit == figures[k].notes);
    }
}

TEST_CASE("scoring ch10 odd: a chart with no note on no pad never resets the streak") {
    for (const char* name : {"Rush - YYZ", "Jack Wall - Snakeskin Boots"}) {
        CAPTURE(name);
        const Song song = corpus_song(name);
        const ChordScoreTable table = chord_score_table(song, core::SqOutRule::FirstNote);
        REQUIRE(table.rows.size() == song.sequence.size());
        int previous_after = 0;
        for (size_t i = 0; i < table.rows.size(); ++i) {
            CAPTURE(i);
            const ChordScoreRow& row = table.rows[i];
            CHECK(row.combo_before == previous_after);
            CHECK(row.combo_after == row.combo_before + song.sequence[i].chord.count());
            previous_after = row.combo_after;
        }
    }
}
