// A pad and the same colour's cymbal at one moment. Stage Tour's table keeps
// them as two notes (GameRules::same_colour_notes, PadAndCymbalApart), each
// its own press; Clone Hero's refuses the second (Refused). Chord::add_note
// owns the rule. Each case builds its chords with add_note and the markers,
// the parsers' own builders, and checks what the chord and category_scores
// answer. Every expected value is read from an owner or from another chord
// the case builds.

#include "doctest.h"

#include <stdexcept>
#include <vector>

#include "core/game_rules.h"
#include "core/model.h"
#include "core/scoring.h"
#include "multiplier_combos.h"
#include "stage_tour_songs.h"  // the chord builders

using namespace hydra;

namespace {

using test::stage_tour::cymbal_then_pad;
using test::stage_tour::pad_then_cymbal;
using test::stage_tour::red_and_yellow;
using test::stage_tour::yellow_pad;

int yellow_pads(const Chord::NoteList& list) {
    int n = 0;
    for (const ChordNote& note : list)
        if (note.colortype == NoteColor::Yellow && !note.is_cymbal()) ++n;
    return n;
}

int yellow_cymbals(const Chord::NoteList& list) {
    int n = 0;
    for (const ChordNote& note : list)
        if (note.colortype == NoteColor::Yellow && note.is_cymbal()) ++n;
    return n;
}

}  // namespace

TEST_CASE("chord second note: under Stage Tour a chord holds a yellow pad and a yellow cymbal") {
    const GameRules& game = kStageTourRules;
    for (const Chord& c : {cymbal_then_pad(game), pad_then_cymbal(game)}) {
        // Both notes are in the note list, sorted or not, and the count is
        // the list's length.
        for (bool sorted : {false, true}) {
            CAPTURE(sorted);
            const Chord::NoteList list = c.note_list(sorted);
            CHECK(list.size() == 2);
            CHECK(yellow_pads(list) == 1);
            CHECK(yellow_cymbals(list) == 1);
            CHECK(c.count() == static_cast<int>(list.size()));
        }
        CHECK(c.hands_count() == c.count());
        // The two orders of adding them make one chord.
        CHECK(c == cymbal_then_pad(game));
        // The chord is not the pad alone, and its code says so.
        CHECK(c != yellow_pad(game));
        CHECK(c.code() != yellow_pad(game).code());
    }
}

TEST_CASE("chord second note: under Stage Tour the pair scores as two plain notes, each its own press") {
    const GameRules& game = kStageTourRules;
    const Chord pair = pad_then_cymbal(game);
    const Chord two_colours = red_and_yellow(game);
    const int plain_pad = yellow_pad(game).note_list()[0].basescore(game);

    // Each note is worth a plain pad, so the base score counts both.
    int base = 0;
    for (const ChordNote& note : pair.note_list()) {
        CHECK(note.basescore(game) == plain_pad);
        base += note.basescore(game);
    }
    CHECK(base == 2 * plain_pad);

    // At every combo the pair pays, and moves the streak and the multiplier,
    // exactly as two notes of two colours do.
    for (int combo : test::combos_through_top_multiplier()) {
        CAPTURE(combo);
        std::vector<CategoryScores> per_note;
        const CategoryScores p = category_scores(pair, combo, &per_note);
        const CategoryScores t = category_scores(two_colours, combo);
        CHECK(per_note.size() == 2);
        CHECK(p.notes == t.notes);
        CHECK(p.combo == t.combo);
        CHECK(p.sp == t.sp);
        CHECK(p.combo_after == combo + pair.count());
        CHECK(p.combo_after == t.combo_after);
        CHECK(p.multiplier_after == t.multiplier_after);
    }

    // The activation note is one of the chord's own notes, the one whose
    // lane_bit is highest.
    const ChordNote& act = pair.activation_note();
    for (const ChordNote& note : pair.note_list()) CHECK(lane_bit(note) <= lane_bit(act));
    CHECK(pair.note_list(true)[activation_place(pair)] == act);
}

TEST_CASE("chord second note: under Stage Tour a third yellow, or a second red, is refused") {
    const GameRules& game = kStageTourRules;
    Chord c = pad_then_cymbal(game);
    CHECK_THROWS_AS(c.add_note(NoteColor::Yellow), ChartFileError);
    CHECK_THROWS_AS(c.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal), ChartFileError);
    CHECK(c == pad_then_cymbal(game));

    // Two pads of one colour are not a pad and its cymbal.
    Chord pads = yellow_pad(game);
    CHECK_THROWS_AS(pads.add_note(NoteColor::Yellow), ChartFileError);
    CHECK(pads.count() == 1);

    // The snare has no cymbal, so it has no second note.
    Chord red(game);
    red.add_note(NoteColor::Red);
    CHECK_THROWS_AS(red.add_note(NoteColor::Red), ChartFileError);
    CHECK(red.count() == 1);
}

TEST_CASE("chord second note: add_note keeps each note's own flag, and a refused cymbal leaves the chord as it was") {
    const GameRules& game = kStageTourRules;
    Chord c(game);

    // A pad into an empty lane, then that colour's cymbal beside it: each
    // reference add_note hands back is its own note, with its own flag.
    ChordNote& pad = c.add_note(NoteColor::Yellow);
    CHECK(pad.colortype == NoteColor::Yellow);
    CHECK_FALSE(pad.is_cymbal());
    ChordNote& cymbal = c.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal);
    CHECK(cymbal.colortype == NoteColor::Yellow);
    CHECK(cymbal.is_cymbal());
    CHECK(&pad != &cymbal);

    // A cymbal into an empty lane carries its flag from the start.
    ChordNote& blue = c.add_note(NoteColor::Blue, NoteCymbalType::Cymbal);
    CHECK(blue.colortype == NoteColor::Blue);
    CHECK(blue.is_cymbal());

    // The chord holds all three, each as add_note made it, and none of them
    // is a ghost, an accent or a 2x kick.
    const Chord::NoteList list = c.note_list();
    CHECK(list.size() == 3);
    CHECK(yellow_pads(list) == 1);
    CHECK(yellow_cymbals(list) == 1);
    for (const ChordNote& note : list) {
        CHECK_FALSE(note.is_dynamic());
        CHECK_FALSE(note.is2x);
    }
    CHECK(c.at(NoteColor::Yellow).has_value());
    CHECK_FALSE(c.at(NoteColor::Yellow)->is_cymbal());
    CHECK(c.at(NoteColor::Blue).has_value());
    CHECK(c.at(NoteColor::Blue)->is_cymbal());

    // A cymbal on a lane that cannot carry one is the existing error, and
    // the empty lane it named stays empty: no note is left half-built.
    const Chord before = c;
    CHECK_FALSE(c.at(NoteColor::Red).has_value());
    CHECK_THROWS_AS(c.add_note(NoteColor::Red, NoteCymbalType::Cymbal), std::logic_error);
    CHECK_FALSE(c.at(NoteColor::Red).has_value());
    CHECK_FALSE(c.at(NoteColor::Kick).has_value());
    CHECK_THROWS_AS(c.add_note(NoteColor::Kick, NoteCymbalType::Cymbal), std::logic_error);
    CHECK_FALSE(c.at(NoteColor::Kick).has_value());
    CHECK(c == before);
    CHECK(c.count() == 3);
}

TEST_CASE("chord second note: under Stage Tour a marker on a two-note colour is refused loudly") {
    // A marker names a colour, not which of its two notes it marks.
    const GameRules& game = kStageTourRules;
    Chord c = pad_then_cymbal(game);
    CHECK_THROWS_AS(c.apply_cymbal(NoteColor::Yellow), std::logic_error);
    CHECK_THROWS_AS(c.apply_ghost(NoteColor::Yellow), std::logic_error);
    CHECK_THROWS_AS(c.apply_accent(NoteColor::Yellow), std::logic_error);
    CHECK_THROWS_AS(c.apply_disco_flip(), std::logic_error);
    CHECK(c == pad_then_cymbal(game));
}

TEST_CASE("chord second note: under Clone Hero the same second note is refused") {
    const GameRules& game = kCloneHeroRules;
    {
        Chord c(game);
        c.add_note(NoteColor::Yellow);
        c.apply_cymbal(NoteColor::Yellow);
        CHECK_THROWS_AS(c.add_note(NoteColor::Yellow), ChartFileError);
        CHECK(c.count() == 1);
        CHECK(c.note_list().size() == 1);
    }
    {
        Chord c(game);
        c.add_note(NoteColor::Yellow);
        CHECK_THROWS_AS(c.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal), ChartFileError);
        CHECK(c == yellow_pad(game));
    }
}
