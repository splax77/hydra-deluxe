// Clone Hero 1.0's Note Shuffle can leave a chord with a tom and a cymbal of
// one colour, the same pad twice, or a note on no pad (NL-95 on
// docs/clone-hero/02-note-list.md), and every such note stays a note (NL-96).
// Chord::place_shuffled_note is the one writer that puts them in a chord;
// Chord::note_list owns their order, Chord::count their number and
// Chord::activation_note the flagged one. Each case builds its chords
// through that writer and checks what the chord answers. Every expected
// value is read from an owner (basescore, lane_bit) or from another chord
// the case builds.

#include "doctest.h"

#include <initializer_list>
#include <stdexcept>

#include "core/model.h"

using namespace hydra;

// The whole file sits in its own namespace, so its short helper names never
// meet another test file's in a unity batch.
namespace chord_odd_notes_test {

ChordNote pad(NoteColor colour, NoteDynamicType mark = NoteDynamicType::Normal) {
    ChordNote note{colour};
    note.dynamictype = mark;
    return note;
}

ChordNote cymbal(NoteColor colour, NoteDynamicType mark = NoteDynamicType::Normal) {
    ChordNote note = pad(colour, mark);
    set_lane_flag(note);
    return note;
}

ChordNote no_pad(NoteDynamicType mark = NoteDynamicType::Normal) {
    return pad(NoteColor::NoPad, mark);
}

Chord placed(std::initializer_list<ChordNote> notes) {
    Chord chord;
    for (const ChordNote& note : notes) chord.place_shuffled_note(note);
    return chord;
}

// How many notes of `list` equal `note`.
int copies(const Chord::NoteList& list, const ChordNote& note) {
    int n = 0;
    for (const ChordNote& x : list)
        if (x == note) ++n;
    return n;
}

// Where `note` first sits in `list`; the list's size when it is not there.
size_t listed_at(const Chord::NoteList& list, const ChordNote& note) {
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == note) return i;
    return list.size();
}

TEST_CASE("chord odd notes: two yellow cymbals are two notes") {
    const ChordNote yc = cymbal(NoteColor::Yellow);
    const Chord chord = placed({yc, yc});
    CHECK(chord.count() == 2);
    for (bool sorted : {false, true}) {
        CAPTURE(sorted);
        const Chord::NoteList list = chord.note_list(sorted);
        CHECK(list.size() == 2);
        CHECK(copies(list, yc) == 2);
    }
    // The second note did not replace the first: the chord is not the one
    // yellow cymbal alone.
    CHECK(chord != placed({yc}));
    CHECK(chord.hands_count() == chord.count());
}

TEST_CASE("chord odd notes: a blue tom and a blue cymbal are two notes under Clone Hero's table") {
    const ChordNote bt = pad(NoteColor::Blue);
    const ChordNote bc = cymbal(NoteColor::Blue);
    // add_note, the chart reader's writer, refuses the pair under Clone
    // Hero's table; the shuffle's writer keeps it.
    Chord read;
    read.add_note(NoteColor::Blue);
    CHECK_THROWS_AS(read.add_note(NoteColor::Blue, NoteCymbalType::Cymbal), ChartFileError);

    const Chord tom_first = placed({bt, bc});
    const Chord cymbal_first = placed({bc, bt});
    for (const Chord& chord : {tom_first, cymbal_first}) {
        CHECK(chord.count() == 2);
        const Chord::NoteList list = chord.note_list();
        CHECK(list.size() == 2);
        CHECK(copies(list, bt) == 1);
        CHECK(copies(list, bc) == 1);
        // The pad stays in the lane, as add_note keeps it under Stage Tour.
        CHECK(chord.at(NoteColor::Blue) == bt);
    }
    // A tom and a cymbal are two pads, so the order they came in changes
    // nothing.
    CHECK(tom_first == cymbal_first);
}

TEST_CASE("chord odd notes: a note on no pad is kept, first in the list") {
    const ChordNote bc = cymbal(NoteColor::Blue);
    const Chord chord = placed({bc, no_pad()});
    CHECK(chord.count() == 2);
    const Chord::NoteList list = chord.note_list();
    CHECK(list.size() == 2);
    CHECK_FALSE(has_pad(list[0]));
    CHECK(list[1] == bc);
    // Placed in the other order, it still comes first.
    const Chord other = placed({no_pad(), bc});
    CHECK_FALSE(has_pad(other.note_list()[0]));
    CHECK(other.count() == 2);
}

TEST_CASE("chord odd notes: two chords that differ only in an odd note are unequal") {
    const ChordNote yc = cymbal(NoteColor::Yellow);
    const ChordNote yc_accent = cymbal(NoteColor::Yellow, NoteDynamicType::Accent);
    // Built the same way, they are equal, so the checks below can fail only
    // on the odd note.
    CHECK(placed({yc, yc}) == placed({yc, yc}));
    CHECK(placed({yc, yc}) != placed({yc, yc_accent}));
    CHECK(placed({yc, no_pad()}) == placed({yc, no_pad()}));
    CHECK(placed({yc, no_pad()}) != placed({yc, no_pad(NoteDynamicType::Ghost)}));
    CHECK(placed({yc, no_pad()}) != placed({yc}));
}

TEST_CASE("chord odd notes: base sorting keeps one pad's notes in the order placed") {
    const ChordNote ghost = cymbal(NoteColor::Yellow, NoteDynamicType::Ghost);
    const ChordNote accent = cymbal(NoteColor::Yellow, NoteDynamicType::Accent);
    for (bool ghost_first : {true, false}) {
        CAPTURE(ghost_first);
        const Chord chord = ghost_first ? placed({ghost, accent}) : placed({accent, ghost});
        const Chord::NoteList sorted = chord.note_list(true);
        CHECK(sorted.size() == 2);
        CHECK((listed_at(sorted, ghost) < listed_at(sorted, accent)) == ghost_first);
    }

    // A ghost placed before a plain note on its pad stays ahead of it, though
    // it is worth more, so the sort alone would put it after. A green tom,
    // on another pad and listed after both, is still sorted by its worth to
    // the front.
    const ChordNote plain = cymbal(NoteColor::Yellow);
    const ChordNote green = pad(NoteColor::Green);
    REQUIRE(ghost.basescore() > plain.basescore());
    REQUIRE(green.basescore() < plain.basescore());
    const Chord chord = placed({ghost, green, plain});
    const Chord::NoteList listed = chord.note_list();
    REQUIRE(listed_at(listed, green) == 2);
    const Chord::NoteList sorted = chord.note_list(true);
    CHECK(sorted.size() == 3);
    CHECK(listed_at(sorted, ghost) < listed_at(sorted, plain));
    CHECK(listed_at(sorted, green) == 0);
}

TEST_CASE("chord odd notes: the activation note is the first placed on the highest pad") {
    const ChordNote ghost = cymbal(NoteColor::Green, NoteDynamicType::Ghost);
    const ChordNote accent = cymbal(NoteColor::Green, NoteDynamicType::Accent);
    CHECK(placed({ghost, accent}).activation_note() == ghost);
    CHECK(placed({accent, ghost}).activation_note() == accent);
    // A further note on a lower pad does not change which pad is highest.
    const Chord with_tom = placed({pad(NoteColor::Green), accent, ghost, pad(NoteColor::Green)});
    CHECK(lane_bit(with_tom.activation_note()) == lane_bit(accent));
    CHECK(with_tom.activation_note() == accent);

    // A chord of one note on no pad has no pad to flag.
    CHECK_THROWS(placed({no_pad()}).activation_note());
    // With a kick beside it, the kick is flagged, as on any chord with no pad.
    const ChordNote kick = pad(NoteColor::Kick);
    CHECK(placed({kick, no_pad()}).activation_note() == kick);
}

TEST_CASE("chord odd notes: add_note still refuses a chart file's duplicate under Clone Hero's table") {
    Chord chord;
    chord.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal);
    CHECK_THROWS_AS(chord.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal), ChartFileError);
    CHECK_THROWS_AS(chord.add_note(NoteColor::Yellow), ChartFileError);
    CHECK(chord.count() == 1);

    // A chord that holds odd notes refuses it too.
    Chord odd = placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)});
    const Chord before = odd;
    CHECK_THROWS_AS(odd.add_note(NoteColor::Yellow), ChartFileError);
    CHECK(odd == before);
}

TEST_CASE("chord odd notes: a note on no pad has no lane") {
    const Chord chord = placed({no_pad(), cymbal(NoteColor::Blue)});
    CHECK_THROWS_AS(chord.at(NoteColor::NoPad), std::logic_error);
    Chord writable = chord;
    CHECK_THROWS_AS(writable.at(NoteColor::NoPad), std::logic_error);
    CHECK_THROWS_AS(lane_bit(no_pad()), std::logic_error);
    CHECK_FALSE(has_pad(no_pad()));
    CHECK_FALSE(has_pad(no_pad(NoteDynamicType::Accent)));

    // Every note in a lane has a pad, flagged or not, marked or not.
    for (NoteColor colour : {NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue,
                             NoteColor::Green}) {
        for (NoteDynamicType mark :
             {NoteDynamicType::Normal, NoteDynamicType::Ghost, NoteDynamicType::Accent}) {
            const int colour_value = static_cast<int>(colour);
            const int mark_value = static_cast<int>(mark);
            CAPTURE(colour_value);
            CAPTURE(mark_value);
            CHECK(has_pad(pad(colour, mark)));
            if (lane_allows_flag(colour)) {
                CHECK(has_pad(cymbal(colour, mark)));
            }
        }
    }
}

TEST_CASE("chord odd notes: a chord with no odd note is the chord add_note builds") {
    Chord read;
    read.add_note(NoteColor::Kick);
    read.add_note(NoteColor::Red);
    read.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal);
    read.add_note(NoteColor::Green);
    const Chord shuffled = placed({cymbal(NoteColor::Yellow), pad(NoteColor::Kick), pad(NoteColor::Green),
                                   pad(NoteColor::Red)});
    CHECK(shuffled == read);
    CHECK(shuffled.count() == read.count());
    CHECK(shuffled.note_list().size() == read.note_list().size());
    for (size_t i = 0; i < read.note_list().size(); ++i) CHECK(shuffled.note_list()[i] == read.note_list()[i]);
}

TEST_CASE("chord odd notes: the writer refuses what it cannot hold and leaves the chord as it was") {
    // A second kick: the shuffle never moves the kick.
    Chord kick = placed({pad(NoteColor::Kick)});
    CHECK_THROWS_AS(kick.place_shuffled_note(pad(NoteColor::Kick)), std::logic_error);
    CHECK(kick.count() == 1);

    // A note on no pad has no lane, so it carries no lane flag.
    Chord flagged;
    ChordNote stray = no_pad();
    stray.cymbaltype = NoteCymbalType::Cymbal;
    CHECK_THROWS_AS(flagged.place_shuffled_note(stray), std::logic_error);
    CHECK(flagged.count() == 0);

    // More odd notes than kMostOddNotes.
    Chord reds;
    reds.place_shuffled_note(pad(NoteColor::Red));
    for (size_t i = 0; i < Chord::kMostOddNotes; ++i) reds.place_shuffled_note(pad(NoteColor::Red));
    const Chord full_odd = reds;
    CHECK_THROWS_AS(reds.place_shuffled_note(pad(NoteColor::Red)), std::logic_error);
    CHECK(reds == full_odd);
    CHECK(reds.count() == static_cast<int>(Chord::kMostOddNotes) + 1);

    // More notes than kMostNotes: every lane and every second-note slot full.
    Chord every = placed({pad(NoteColor::Kick), pad(NoteColor::Red), pad(NoteColor::Yellow),
                          cymbal(NoteColor::Yellow), pad(NoteColor::Blue), cymbal(NoteColor::Blue),
                          pad(NoteColor::Green), cymbal(NoteColor::Green)});
    REQUIRE(every.count() == static_cast<int>(Chord::kMostNotes));
    const Chord full = every;
    CHECK_THROWS_AS(every.place_shuffled_note(no_pad()), std::logic_error);
    CHECK(every == full);
}

TEST_CASE("chord odd notes: count is the list's length, and a colour's marker writers refuse a doubled colour") {
    const Chord chords[] = {
        placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)}),
        placed({pad(NoteColor::Kick), no_pad(), no_pad(NoteDynamicType::Ghost), cymbal(NoteColor::Blue)}),
        placed({pad(NoteColor::Green), cymbal(NoteColor::Green), pad(NoteColor::Green)}),
    };
    for (const Chord& chord : chords) {
        CHECK(chord.count() == static_cast<int>(chord.note_list().size()));
        CHECK(chord.count() == static_cast<int>(chord.note_list(true).size()));
    }

    // A marker or insert names a colour, not which of its notes it means.
    Chord doubled = placed({pad(NoteColor::Red), pad(NoteColor::Red)});
    const Chord before = doubled;
    CHECK_THROWS_AS(doubled.apply_ghost(NoteColor::Red), std::logic_error);
    CHECK_THROWS_AS(doubled.apply_accent(NoteColor::Red), std::logic_error);
    CHECK_THROWS_AS(doubled.insert_note(pad(NoteColor::Red)), std::logic_error);
    CHECK_THROWS_AS(doubled.apply_disco_flip(), std::logic_error);
    CHECK(doubled == before);
}

}  // namespace chord_odd_notes_test
