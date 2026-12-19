// The three spellings of a chord that holds Clone Hero 1.0's odd notes (a
// note on no pad, a tom and a cymbal of one colour, one pad twice; NL-95 and
// NL-96 on docs/clone-hero/02-note-list.md): its name in brackets
// (Chord::rowstr, through note_label), its short form (Chord::notationstr) and
// its code (Chord::code). The chords are built through
// Chord::place_shuffled_note, the one writer of odd notes. The bracketed name
// and the short form are the screen's text for the two YYZ chords of NL-95;
// every other expected value is read from an owner (note_list, has_pad,
// color_notationstr, operator==) or from another chord the case builds.

#include "doctest.h"

#include <initializer_list>
#include <string>
#include <vector>

#include "core/game_rules.h"
#include "core/model.h"
#include "odd_note_chords.h"
#include "stage_tour_songs.h"  // the Stage Tour chord builders

using namespace hydra;

// The whole file sits in its own namespace, so its short helper names never
// meet another test file's in a unity batch.
namespace chord_odd_notes_text_test {

using test::odd_notes::cymbal;
using test::odd_notes::no_pad;
using test::odd_notes::pad;
using test::odd_notes::placed;

size_t times_found(const std::string& text, const std::string& part) {
    size_t n = 0;
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

// Chords that hold odd notes, each a different chord (operator==).
std::vector<Chord> odd_chords() {
    const ChordNote yt = pad(NoteColor::Yellow), yc = cymbal(NoteColor::Yellow);
    const ChordNote bc = cymbal(NoteColor::Blue), bt = pad(NoteColor::Blue);
    const ChordNote gt = pad(NoteColor::Green);
    return {
        placed({yc, yc}),
        placed({yc, cymbal(NoteColor::Yellow, NoteDynamicType::Ghost)}),
        placed({bc, no_pad()}),
        placed({bc, no_pad(NoteDynamicType::Ghost)}),
        placed({bc, bc}),
        placed({bc, bt}),
        placed({gt, gt}),
        placed({pad(NoteColor::Kick), gt, gt}),
        placed({yc, yt, yc}),
        placed({yc, yt, yt}),
        placed({no_pad(NoteDynamicType::Ghost), no_pad(NoteDynamicType::Accent)}),
        placed({no_pad(NoteDynamicType::Accent), no_pad(NoteDynamicType::Ghost)}),
        placed({pad(NoteColor::Red), no_pad(), bc, bc}),
        placed({yc, yc, yc}),
    };
}

TEST_CASE("chord odd notes text: YYZ's two chords read as NL-95 shows them") {
    // Tick 24960: a note on no pad beside a blue cymbal.
    const Chord no_pad_chord = placed({cymbal(NoteColor::Blue), no_pad()});
    CHECK(no_pad_chord.rowstr() == "[No pad - Blue cymbal]");
    CHECK(no_pad_chord.notationstr() == "[-   B ]");
    // Tick 23760: two yellow cymbals.
    const Chord doubled = placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)});
    CHECK(doubled.rowstr() == "[Yellow cymbal - Yellow cymbal]");
    CHECK(doubled.notationstr() == "[  YY  ]");
}

TEST_CASE("chord odd notes text: every note is named, a note on no pad as \"No pad\" under either drum setting") {
    for (const Chord& chord : odd_chords()) {
        CAPTURE(chord.code());
        size_t no_pads = 0;
        for (const ChordNote& note : chord.note_list())
            if (!has_pad(note)) ++no_pads;
        for (bool pro : {true, false}) {
            CAPTURE(pro);
            const std::string row = chord.rowstr(pro);
            // One name per note, joined by " - ".
            CHECK(times_found(row, " - ") + 1 == static_cast<size_t>(chord.count()));
            CHECK(times_found(row, "No pad") == no_pads);
        }
    }
    // A ghost note on no pad keeps its mark beside its name.
    CHECK(no_pad(NoteDynamicType::Ghost).str() ==
          "No pad (" + dynamic_label(NoteDynamicType::Ghost) + ")");
}

TEST_CASE("chord odd notes text: the short form writes a letter per note of each colour and a dash per note on no pad") {
    const NoteColor lanes[] = {NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue,
                               NoteColor::Green};
    for (const Chord& chord : odd_chords()) {
        CAPTURE(chord.code());
        const std::string text = chord.notationstr();
        CAPTURE(text);
        size_t no_pads = 0;
        for (const ChordNote& note : chord.note_list())
            if (!has_pad(note)) ++no_pads;
        // The dashes stand in front of the slots, one per note on no pad.
        CHECK(text.substr(1, no_pads) == std::string(no_pads, '-'));
        CHECK(times_found(text, "-") == no_pads);
        for (NoteColor c : lanes) {
            size_t notes = 0;
            for (const ChordNote& note : chord.note_list())
                if (note.colortype == c) ++notes;
            CAPTURE(color_notationstr(c));
            CHECK(times_found(text, color_notationstr(c)) == notes);
        }
    }
    // A tom and a cymbal of one colour also write the letter twice.
    CHECK(placed({pad(NoteColor::Blue), cymbal(NoteColor::Blue)}).notationstr() ==
          placed({cymbal(NoteColor::Blue), cymbal(NoteColor::Blue)}).notationstr());
}

TEST_CASE("chord odd notes text: a chord with no odd note spells as add_note's chord does") {
    // Every set of lanes, with every choice of cymbal on the three cymbal
    // lanes, built once through the shuffle's writer and once through
    // add_note, the parsers' builder.
    const NoteColor lanes[] = {NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue,
                               NoteColor::Green};
    for (unsigned mask = 1; mask < 32; ++mask) {
        for (unsigned flags = 0; flags < 8; ++flags) {
            Chord shuffled;
            Chord read;
            unsigned cymbal_lane = 0;
            for (unsigned i = 0; i < 5; ++i) {
                const NoteColor c = lanes[i];
                const bool flagged = allows_cymbals(c) && ((flags >> cymbal_lane++) & 1u);
                if (!(mask & (1u << i))) continue;
                shuffled.place_shuffled_note(flagged ? cymbal(c) : pad(c));
                read.add_note(c, flagged ? NoteCymbalType::Cymbal : NoteCymbalType::Normal);
            }
            CAPTURE(read.code());
            CHECK(shuffled.code() == read.code());
            CHECK(shuffled.notationstr() == read.notationstr());
            CHECK(shuffled.rowstr(true) == read.rowstr(true));
            CHECK(shuffled.rowstr(false) == read.rowstr(false));
        }
    }
}

TEST_CASE("chord odd notes text: Stage Tour's pad and cymbal keep one letter in the short form") {
    const GameRules& game = kStageTourRules;
    using test::stage_tour::cymbal_then_pad;
    using test::stage_tour::pad_then_cymbal;
    using test::stage_tour::yellow_pad;
    CHECK(pad_then_cymbal(game).notationstr() == yellow_pad(game).notationstr());
    CHECK(cymbal_then_pad(game).notationstr() == yellow_pad(game).notationstr());
    // The same two notes left by Clone Hero 1.0's shuffle write it twice.
    const Chord shuffled = placed({pad(NoteColor::Yellow), cymbal(NoteColor::Yellow)});
    CHECK(shuffled.notationstr() != yellow_pad(kCloneHeroRules).notationstr());
    CHECK(times_found(shuffled.notationstr(), color_notationstr(NoteColor::Yellow)) == 2);
}

TEST_CASE("chord odd notes text: two chords that differ in an odd note have different codes") {
    const std::vector<Chord> chords = odd_chords();
    // Each odd chord differs from the chord without its odd notes.
    CHECK(placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)}).code() !=
          placed({cymbal(NoteColor::Yellow)}).code());
    CHECK(placed({cymbal(NoteColor::Blue), no_pad()}).code() != placed({cymbal(NoteColor::Blue)}).code());
    // No two of the odd chords share a code: each pair differs (operator==),
    // and so does its code.
    for (size_t i = 0; i < chords.size(); ++i) {
        for (size_t j = i + 1; j < chords.size(); ++j) {
            CAPTURE(chords[i].code());
            CAPTURE(chords[j].code());
            CHECK(chords[i] != chords[j]);
            CHECK(chords[i].code() != chords[j].code());
        }
    }
}

TEST_CASE("chord odd notes text: equal chords share a code, and the order that matters is note_list's") {
    const NoteDynamicType ghost = NoteDynamicType::Ghost;
    const NoteDynamicType accent = NoteDynamicType::Accent;
    const ChordNote yc = cymbal(NoteColor::Yellow), bc = cymbal(NoteColor::Blue);
    // Odd notes on different pads, or one on no pad, were placed in another
    // order, but note_list lists them the same way: the chords are equal.
    const Chord a = placed({yc, bc, cymbal(NoteColor::Yellow, ghost), cymbal(NoteColor::Blue, ghost)});
    const Chord b = placed({yc, bc, cymbal(NoteColor::Blue, ghost), cymbal(NoteColor::Yellow, ghost)});
    CHECK(a == b);
    CHECK(a.code() == b.code());
    const Chord c = placed({yc, no_pad(ghost), cymbal(NoteColor::Yellow, ghost)});
    const Chord d = placed({yc, cymbal(NoteColor::Yellow, ghost), no_pad(ghost)});
    CHECK(c == d);
    CHECK(c.code() == d.code());
    // Two odd notes on one pad, or on no pad, are listed in the order placed,
    // so the other order is another chord, and its code differs.
    const Chord e = placed({yc, cymbal(NoteColor::Yellow, ghost), cymbal(NoteColor::Yellow, accent)});
    const Chord f = placed({yc, cymbal(NoteColor::Yellow, accent), cymbal(NoteColor::Yellow, ghost)});
    CHECK(e != f);
    CHECK(e.code() != f.code());
    const Chord g = placed({no_pad(ghost), no_pad(accent)});
    const Chord h = placed({no_pad(accent), no_pad(ghost)});
    CHECK(g != h);
    CHECK(g.code() != h.code());
}

}  // namespace chord_odd_notes_text_test
