// Note Shuffle under Clone Hero 1.0's rules: apply_note_shuffle_ch10 and its
// parts, checked against the game's rules on docs/clone-hero/02-note-list.md
// (NL-85 to NL-88 and NL-90 to NL-95). The charts here are hand-written note
// lists; the lanes are lane_bit's values (core/model.h).

#include "doctest.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/model.h"
#include "parse/note_shuffle.h"
#include "parse/note_shuffle_ch10.h"

using namespace hydra;

namespace {

uint32_t lane_of(NoteColor colour, bool cymbal = false) {
    ChordNote note{colour};
    if (cymbal) set_lane_flag(note);
    return lane_bit(note);
}

Ch10ShuffleNote pad(int64_t tick, NoteColor colour, bool cymbal = false) {
    return {tick, lane_of(colour, cymbal), false};
}

Ch10ShuffleNote kick(int64_t tick) { return {tick, lane_of(NoteColor::Kick), true}; }

const std::string kZeros(32, '0');

}  // namespace

TEST_CASE("Note Shuffle 1.0: the seed sums the checksum's upper-case hex text") {
    CHECK(ch10_shuffle_seed(kZeros) == 32 * '0');
    // One checksum in either case gives one seed, and a letter counts as its
    // upper-case form.
    CHECK(ch10_shuffle_seed("399260dd1470fb58b6286b035f755900") ==
          ch10_shuffle_seed("399260DD1470FB58B6286B035F755900"));
    CHECK(ch10_shuffle_seed(std::string(31, '0') + "a") - ch10_shuffle_seed(kZeros) == 'A' - '0');
    CHECK_THROWS_AS(ch10_shuffle_seed(std::string(31, '0')), std::invalid_argument);
    CHECK_THROWS_AS(ch10_shuffle_seed(std::string(31, '0') + "g"), std::invalid_argument);
}

TEST_CASE("Note Shuffle 1.0: Unity's generator seeds by 1812433253 and draws below its range") {
    UnityRandom seeded(1);
    const std::array<uint32_t, 4> state = seeded.state();
    CHECK(state[0] == 1u);
    CHECK(state[1] == 1812433254u);

    // Every draw of Pro Drums' range (NL-86) is one of its pads, and every
    // pad comes up.
    const int range = 7;
    UnityRandom rng(ch10_shuffle_seed(kZeros));
    std::set<int> seen;
    for (int i = 0; i < 1000; ++i) {
        const int d = rng.range(0, range);
        CHECK(d >= 0);
        CHECK(d < range);
        seen.insert(d);
    }
    CHECK(seen.size() == static_cast<size_t>(range));
    CHECK_THROWS_AS(rng.range(3, 3), std::invalid_argument);
}

TEST_CASE("Note Shuffle 1.0: kicks keep their lane, and every note gets one entry") {
    for (const bool pro : {true, false}) {
        CAPTURE(pro);
        // A cymbal only on Pro Drums: Drums folds cymbals before it shuffles
        // (NL-89).
        const std::vector<Ch10ShuffleNote> notes = {
            kick(100), pad(100, NoteColor::Red), pad(100, NoteColor::Yellow, pro),
            kick(200), pad(200, NoteColor::Blue),
            kick(300),
            pad(400, NoteColor::Green), kick(400),
        };
        const Ch10ShuffleResult r = apply_note_shuffle_ch10(kZeros, notes, pro);
        REQUIRE(r.outcome == NoteShuffleResult::Shuffled);
        REQUIRE(r.lanes.size() == notes.size());
        for (size_t i = 0; i < notes.size(); ++i)
            if (notes[i].kick) CHECK(r.lanes[i] == notes[i].lane);
    }
}

TEST_CASE("Note Shuffle 1.0: only the four-colour chord hangs, never a chart that starts on tick 0") {
    // A chord on all four colours, then a chord with no copy source: the
    // next draw has no free pad (NL-88), whatever the seed.
    const std::vector<Ch10ShuffleNote> four_colours = {
        pad(100, NoteColor::Red), pad(100, NoteColor::Yellow), pad(100, NoteColor::Blue), pad(100, NoteColor::Green),
        pad(200, NoteColor::Red),
    };
    // The first four notes on tick 0, which is 1.1's zero-seed hang (NL-88
    // says 1.0's seed never makes it).
    const std::vector<Ch10ShuffleNote> tick_zero = {
        kick(0), pad(0, NoteColor::Red), pad(0, NoteColor::Yellow), pad(0, NoteColor::Blue),
        pad(100, NoteColor::Red),
    };
    for (const std::string checksum : {kZeros, std::string("399260dd1470fb58b6286b035f755900"),
                                       std::string("1b1f76ed94d8e4399ae1fa8141ece3d1")}) {
        for (const bool pro : {true, false}) {
            CAPTURE(checksum);
            CAPTURE(pro);
            const Ch10ShuffleResult hang = apply_note_shuffle_ch10(checksum, four_colours, pro);
            CHECK(hang.outcome == NoteShuffleResult::GameFreezes);
            CHECK(hang.lanes.empty());
            const Ch10ShuffleResult zero = apply_note_shuffle_ch10(checksum, tick_zero, pro);
            CHECK(zero.outcome == NoteShuffleResult::Shuffled);
            CHECK(zero.lanes.size() == tick_zero.size());
        }
    }
}

TEST_CASE("Note Shuffle 1.0: a chord's second note copies after its first has moved, onto a pad its chord holds") {
    // Drums, three chords: A is red and yellow, B red and blue, C yellow then
    // red. The checksum is one under which A's higher pad and B's lower pad
    // both come out blue.
    const std::vector<Ch10ShuffleNote> notes = {
        pad(100, NoteColor::Red), pad(100, NoteColor::Yellow),  // A
        pad(200, NoteColor::Red), pad(200, NoteColor::Blue),    // B
        pad(300, NoteColor::Yellow), pad(300, NoteColor::Red),  // C
    };
    const Ch10ShuffleResult r = apply_note_shuffle_ch10(std::string(31, '0') + "E", notes, false);
    REQUIRE(r.outcome == NoteShuffleResult::Shuffled);
    REQUIRE(r.lanes.size() == notes.size());
    const std::vector<uint32_t>& out = r.lanes;

    // C's pattern, red and yellow, is A's, so C's first note (yellow, the
    // higher of the two) copies A's higher new pad (NL-87).
    CHECK(out[4] == std::max(out[0], out[1]));
    // That pad is blue, which with C's red left makes C's pattern red and
    // blue, B's pattern (NL-94). So C's red, the lower, copies B's lower new
    // pad, also blue: a pad its chord already holds (NL-95).
    CHECK(out[4] == lane_of(NoteColor::Blue));
    CHECK(std::min(out[2], out[3]) == out[4]);
    CHECK(out[5] == out[4]);
    // Read once at the chord's first note, C's pattern stays red and yellow,
    // which is not B's, so the red note would draw, and a draw never takes a
    // colour its chord holds.
}

TEST_CASE("Note Shuffle 1.0: the order of one chord's notes changes which note takes which pad") {
    // The chord's first note takes the first draw and its second note the
    // first later draw of another colour, so swapping the two notes swaps
    // their pads (NL-91).
    const std::vector<Ch10ShuffleNote> red_first = {pad(100, NoteColor::Red), pad(100, NoteColor::Yellow)};
    const std::vector<Ch10ShuffleNote> yellow_first = {pad(100, NoteColor::Yellow), pad(100, NoteColor::Red)};
    for (const bool pro : {true, false}) {
        CAPTURE(pro);
        const Ch10ShuffleResult a = apply_note_shuffle_ch10(kZeros, red_first, pro);
        const Ch10ShuffleResult b = apply_note_shuffle_ch10(kZeros, yellow_first, pro);
        REQUIRE(a.lanes.size() == 2);
        REQUIRE(b.lanes.size() == 2);
        CHECK(a.lanes[0] != b.lanes[1]);  // the red note
        CHECK(a.lanes[1] != b.lanes[0]);  // the yellow note
        CHECK(a.lanes[0] == b.lanes[0]);
    }
}

TEST_CASE("Note Shuffle 1.0: a tick that goes back, or a lane that is not one pad, is refused") {
    CHECK_THROWS_AS(apply_note_shuffle_ch10(kZeros, {pad(200, NoteColor::Red), pad(100, NoteColor::Red)}, true),
                    std::invalid_argument);
    CHECK_THROWS_AS(apply_note_shuffle_ch10(kZeros, {{100, 0, false}}, true), std::invalid_argument);
    CHECK_THROWS_AS(apply_note_shuffle_ch10(
                        kZeros, {{100, lane_of(NoteColor::Red) | lane_of(NoteColor::Yellow), false}}, true),
                    std::invalid_argument);
    CHECK_THROWS_AS(apply_note_shuffle_ch10(kZeros, {{100, lane_of(NoteColor::Kick), false}}, true),
                    std::invalid_argument);
}
