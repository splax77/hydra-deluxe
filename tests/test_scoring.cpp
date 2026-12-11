// The squeeze-out rule's one body (core/scoring.h): sqout_late_notes names
// the notes a squeezed-out chord pays outside Star Power, and category_scores
// takes exactly their doubling away. And the chord table's fill-note loss
// (ChordScoreRow::fill_note_loss): what a fill chord's activation note
// would lose if its ghost or accent paid plain.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "core/model.h"
#include "core/rules.h"
#include "core/scoring.h"
#include "core/song.h"
#include "core/timing.h"

using namespace hydra;

namespace {

// The first combo the game pays at `multiplier`, read from to_multiplier,
// the owner of the multiplier steps.
int first_combo_at(int multiplier) {
    int combo = 0;
    while (to_multiplier(combo) < multiplier) ++combo;
    return combo;
}

int first_x2_combo() { return first_combo_at(2); }

// Adds a note in lane `color` to `chord`, with the mark `dyn`, on the cymbal
// when `cymbal`.
void add_marked_note(hydra::Chord& chord, NoteColor color, NoteDynamicType dyn, bool cymbal = false) {
    ChordNote& n = chord.add_note(color);
    n.dynamictype = dyn;
    if (cymbal) n.cymbaltype = NoteCymbalType::Cymbal;
}

// One chord of a chart the test writes, and whether it ends a fill.
struct WrittenChord {
    hydra::Chord chord;
    bool ends_fill = false;
};

// `lead_in` plain red notes, enough to reach the multiplier the test wants.
std::vector<WrittenChord> plain_lead_in(int lead_in) {
    std::vector<WrittenChord> out;
    for (int i = 0; i < lead_in; ++i) {
        WrittenChord w;
        add_marked_note(w.chord, NoteColor::Red, NoteDynamicType::Normal);
        out.push_back(w);
    }
    return out;
}

// A chart of `chords`, one beat apart at 120 BPM. A fill chord's fill is one
// beat long.
Song write_chart(const std::vector<WrittenChord>& chords) {
    const int64_t beat = 192;
    Song song(beat);
    song.bpm_changes[0] = 120.0;
    song.build_timing();
    int64_t tick = 0;
    for (const WrittenChord& w : chords) {
        SongTimestamp ts;
        ts.timecode = song.timecode(tick);
        ts.chord = w.chord;
        if (w.ends_fill) ts.activation_length = beat;
        song.sequence.push_back(ts);
        tick += beat;
    }
    return song;
}

// The per-note scores a WithNotes table keeps for the note in lane `color` of
// the chord at `place`.
const CategoryScores& note_in_lane(const ChordScoreTable& table, const Song& song, size_t place,
                                   NoteColor color) {
    const hydra::Chord::NoteList ordering = song.sequence.at(place).chord.note_list(true);
    const ChordScoreRow& row = table.rows.at(place);
    for (size_t i = 0; i < ordering.size(); ++i)
        if (ordering[i].colortype == color) return table.notes.at(row.note_begin + i);
    throw std::logic_error("note_in_lane: the chord has no note in that lane");
}

}  // namespace

TEST_CASE("scoring: a squeezed-out chord pays its first note outside Star Power, or every note under the whole-chord rule") {
    // A kick, a red and a blue: three plain notes of one price, so the
    // base-sorted order keeps lane order and the kick is the first note.
    hydra::Chord three;  // qualified: windows.h declares a Chord too
    three.add_note(NoteColor::Kick);
    three.add_note(NoteColor::Red);
    three.add_note(NoteColor::Blue);
    const hydra::Chord::NoteList order = three.note_list(true);
    REQUIRE(order.size() == 3);
    const size_t kick_place = 0;
    CHECK(order[kick_place].colortype == NoteColor::Kick);

    CHECK(sqout_late_notes(three, core::SqOutRule::FirstNote) == std::vector<size_t>{kick_place});
    std::vector<size_t> every_place;
    for (size_t place = 0; place < order.size(); ++place) every_place.push_back(place);
    CHECK(sqout_late_notes(three, core::SqOutRule::WholeChord) == every_place);
    CHECK(sqout_late_notes(hydra::Chord{}, core::SqOutRule::WholeChord).empty());
}

TEST_CASE("scoring: a chord crossing the x2 step pays each note at its own multiplier and a squeeze-out loses the late notes' doubling") {
    // A red and a kick hit two short of the x2 combo: the first note lands
    // one short of it and pays at x1, the second lands on it and pays at x2.
    const int x2_from = first_x2_combo();
    const int combo_before = x2_from - 2;

    hydra::Chord chord;
    chord.add_note(NoteColor::Red);
    chord.add_note(NoteColor::Kick);
    // Both are plain pads, each worth kNoteBasePoints at 1x (model.h).
    const int first_paid = kNoteBasePoints * 1;
    const int second_paid = kNoteBasePoints * 2;
    // Star Power pays kStarPowerMultiplier copies of each paid value; its
    // share is the copies beyond the one already paid.
    const int sp_share = (kStarPowerMultiplier - 1) * (first_paid + second_paid);

    const CategoryScores first = category_scores(chord, combo_before, nullptr, core::SqOutRule::FirstNote);
    const CategoryScores whole = category_scores(chord, combo_before, nullptr, core::SqOutRule::WholeChord);
    for (const CategoryScores* s : {&first, &whole}) {
        CHECK(s->notes == kNoteBasePoints + kNoteBasePoints);
        CHECK(s->combo == second_paid - kNoteBasePoints);
        CHECK(s->sp == sp_share);
        CHECK(s->accent == 0);
        CHECK(s->ghost == 0);
        CHECK(s->multiplier == 1);
        CHECK(s->multiplier_after == 2);
        CHECK(s->combo_after == x2_from);
    }
    // A lost doubling is the note's paid value: FirstNote loses the first
    // note's, WholeChord both.
    CHECK(first.sqout_reduction == first_paid);
    CHECK(whole.sqout_reduction == first_paid + second_paid);
    CHECK(first.sqout_sp() == sp_share - first_paid);
    CHECK(whole.sqout_sp() == sp_share - first_paid - second_paid);
}

TEST_CASE("scoring: a fill chord's row loss is its activation note's accent bonus, by score line, at that note's multiplier") {
    // The fill's last chord, at x4: an accented blue cymbal on the highest
    // pad (the activation note) and a ghost red tom below it.
    auto fill_chart = [](NoteDynamicType blue_mark) {
        std::vector<WrittenChord> chords = plain_lead_in(first_combo_at(4));
        WrittenChord fill;
        add_marked_note(fill.chord, NoteColor::Red, NoteDynamicType::Ghost);
        add_marked_note(fill.chord, NoteColor::Blue, blue_mark, true);
        fill.ends_fill = true;
        chords.push_back(fill);
        return write_chart(chords);
    };
    const Song song = fill_chart(NoteDynamicType::Accent);
    const size_t last = song.sequence.size() - 1;
    const ChordScoreTable table =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);
    const ChordScoreRow& row = table.rows.at(last);
    const CategoryScores& cymbal = note_in_lane(table, song, last, NoteColor::Blue);
    const CategoryScores& ghost = note_in_lane(table, song, last, NoteColor::Red);

    // The chart puts the fill chord past x1, and the two notes' bonuses
    // apart, so a loss at the wrong multiplier, off the ghost or off the
    // whole chord would each read differently.
    REQUIRE(cymbal.multiplier > 1);
    REQUIRE(cymbal.dynamics_bonus > 0);
    REQUIRE(ghost.dynamics_bonus > 0);
    REQUIRE(cymbal.dynamics_bonus != ghost.dynamics_bonus);

    CHECK(row.fill_note_loss.total() == cymbal.dynamics_bonus);
    CHECK(row.fill_note_loss.accent == cymbal.accent);
    CHECK(row.fill_note_loss.ghost == cymbal.ghost);
    CHECK(row.fill_note_loss.accent == kNoteBasePoints);
    CHECK(row.fill_note_loss.ghost == 0);
    CHECK(row.fill_note_loss == cymbal.dynamics_shares);

    // Each line of the loss is what that line of the chord's row drops by
    // when the blue cymbal is plain and nothing else changes. A plain cymbal
    // sorts below the ghost, but at x4 both notes pay x4 in either order.
    const Song plain_song = fill_chart(NoteDynamicType::Normal);
    const ChordScoreTable plain_table = chord_score_table(plain_song, core::SqOutRule::FirstNote);
    const ChordScoreRow& plain_row = plain_table.rows.at(last);
    REQUIRE(row.multiplier == row.multiplier_after);
    REQUIRE(plain_row.multiplier == row.multiplier);
    REQUIRE(plain_row.multiplier_after == row.multiplier_after);
    CHECK(row.notes - plain_row.notes == row.fill_note_loss.notes);
    CHECK(row.combo - plain_row.combo == row.fill_note_loss.combo);
    CHECK(row.accent - plain_row.accent == row.fill_note_loss.accent);
    CHECK(row.ghost - plain_row.ghost == row.fill_note_loss.ghost);
    CHECK(base_score_total(row.notes, row.ghost, row.accent) -
              base_score_total(plain_row.notes, plain_row.ghost, plain_row.accent) ==
          row.fill_note_loss.in_base());
}

TEST_CASE("scoring: no row loss for a chord that ends no fill, or for a fill whose activation note is plain") {
    // A chord with an accent and a ghost that ends no fill, then a fill
    // chord whose highest pad is a plain blue cymbal over a ghost red tom.
    std::vector<WrittenChord> chords = plain_lead_in(first_combo_at(2));
    WrittenChord no_fill;
    add_marked_note(no_fill.chord, NoteColor::Red, NoteDynamicType::Ghost);
    add_marked_note(no_fill.chord, NoteColor::Yellow, NoteDynamicType::Accent, true);
    chords.push_back(no_fill);
    WrittenChord plain_top;
    add_marked_note(plain_top.chord, NoteColor::Red, NoteDynamicType::Ghost);
    add_marked_note(plain_top.chord, NoteColor::Blue, NoteDynamicType::Normal, true);
    plain_top.ends_fill = true;
    chords.push_back(plain_top);
    const Song song = write_chart(chords);
    const size_t no_fill_at = song.sequence.size() - 2;
    const size_t plain_top_at = song.sequence.size() - 1;
    const ChordScoreTable table =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);

    // Each of these notes earns a bonus, so a loss read off any of them
    // would not be zero.
    REQUIRE(note_in_lane(table, song, no_fill_at, NoteColor::Red).dynamics_bonus > 0);
    REQUIRE(note_in_lane(table, song, no_fill_at, NoteColor::Yellow).dynamics_bonus > 0);
    REQUIRE(note_in_lane(table, song, plain_top_at, NoteColor::Red).dynamics_bonus > 0);

    for (size_t i = 0; i < table.rows.size(); ++i) {
        CAPTURE(i);
        CHECK(table.rows[i].fill_note_loss == LineShares{});
    }
}

TEST_CASE("scoring: a fill whose activation note is a ghost books its loss as Ghost Notes, and the lower accent keeps its bonus") {
    // The fill's last chord: a ghost green cymbal on the highest pad over an
    // accented red tom.
    std::vector<WrittenChord> chords = plain_lead_in(first_combo_at(2));
    WrittenChord fill;
    add_marked_note(fill.chord, NoteColor::Red, NoteDynamicType::Accent);
    add_marked_note(fill.chord, NoteColor::Green, NoteDynamicType::Ghost, true);
    fill.ends_fill = true;
    chords.push_back(fill);
    const Song song = write_chart(chords);
    const size_t last = song.sequence.size() - 1;
    const ChordScoreTable table =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);
    const ChordScoreRow& row = table.rows.at(last);
    const CategoryScores& ghost_cymbal = note_in_lane(table, song, last, NoteColor::Green);
    const CategoryScores& accent_tom = note_in_lane(table, song, last, NoteColor::Red);
    REQUIRE(accent_tom.dynamics_bonus > 0);

    CHECK(row.fill_note_loss.ghost == kNoteBasePoints);
    CHECK(row.fill_note_loss.accent == 0);
    CHECK(row.fill_note_loss.total() == ghost_cymbal.dynamics_bonus);
    CHECK(row.fill_note_loss.total() != ghost_cymbal.dynamics_bonus + accent_tom.dynamics_bonus);
}

TEST_CASE("scoring: the fill-note loss is the same with and without per-note detail") {
    // Fill chords at x1, x2 and x4: an accented activation note, a ghost
    // one, and a plain one over a ghost, between chords that end no fill.
    auto fill_of = [](NoteColor top, NoteDynamicType top_mark, NoteDynamicType low_mark) {
        WrittenChord w;
        add_marked_note(w.chord, NoteColor::Red, low_mark);
        add_marked_note(w.chord, top, top_mark, true);
        w.ends_fill = true;
        return w;
    };
    std::vector<WrittenChord> chords;
    chords.push_back(fill_of(NoteColor::Blue, NoteDynamicType::Accent, NoteDynamicType::Ghost));
    for (const WrittenChord& w : plain_lead_in(first_combo_at(2))) chords.push_back(w);
    chords.push_back(fill_of(NoteColor::Green, NoteDynamicType::Ghost, NoteDynamicType::Accent));
    for (const WrittenChord& w : plain_lead_in(first_combo_at(4))) chords.push_back(w);
    chords.push_back(fill_of(NoteColor::Yellow, NoteDynamicType::Normal, NoteDynamicType::Ghost));
    chords.push_back(fill_of(NoteColor::Blue, NoteDynamicType::Accent, NoteDynamicType::Normal));
    const Song song = write_chart(chords);

    const ChordScoreTable chords_only = chord_score_table(song, core::SqOutRule::FirstNote);
    const ChordScoreTable with_notes =
        chord_score_table(song, core::SqOutRule::FirstNote, ChordScoreDetail::WithNotes);
    CHECK(chords_only.notes.empty());
    REQUIRE(chords_only.rows.size() == with_notes.rows.size());
    int with_loss = 0;
    for (size_t i = 0; i < with_notes.rows.size(); ++i) {
        CAPTURE(i);
        CHECK(chords_only.rows[i].fill_note_loss == with_notes.rows[i].fill_note_loss);
        if (with_notes.rows[i].fill_note_loss != LineShares{}) ++with_loss;
    }
    // The chart holds fill chords with a loss, so the comparison is not of
    // zeros alone.
    REQUIRE(with_loss > 0);
}
