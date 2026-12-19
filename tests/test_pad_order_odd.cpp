// The pad-order functions (core/pad_order.h), the multiplier squeeze
// (MultSqueeze, core/model.h) and the replay's note writer
// (tools/replay_json.cpp) on chords Clone Hero 1.0's Note Shuffle can leave
// (NL-95 on docs/clone-hero/02-note-list.md): one pad twice, or a note on no
// pad. Each case reads a .chart with the real parser for the chords' times and
// windows, then puts a chord built through Chord::place_shuffled_note, the one
// writer of such chords, in one place of that list.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "chart_text.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"
#include "core/replay.h"
#include "core/timing.h"
#include "load_util.h"
#include "odd_note_chords.h"
#include "parse/chart_reading.h"
#include "replay_json.h"

using namespace hydra;
using namespace hydra::test::odd_notes;

namespace {

// The parsed chords of a chart whose [ExpertDrums] section holds `lines`, read
// at song speed `speed_percent`.
ChordTimes drum_chords(const std::string& lines, int speed_percent = kNormalSpeedPercent) {
    ChartReading reading;
    reading.speed_percent = speed_percent;
    const std::vector<uint8_t> data = testchart::chart_bytes(testchart::section("ExpertDrums", lines));
    return chord_times(load_songbytes_chart(data, reading));
}

double opens_ms(const ChordTimes& chords, size_t place) {
    return first_judge_ms(chords.ms[place], chords.sides_ms[place]);
}
double closes_ms(const ChordTimes& chords, size_t place) {
    return last_judge_ms(chords.ms[place], chords.sides_ms[place]);
}

// The place in `chord`'s Chord::note_list(true) of its first note on no pad.
size_t no_pad_place(const Chord& chord) {
    const Chord::NoteList notes = chord.note_list(true);
    for (size_t i = 0; i < notes.size(); ++i)
        if (!has_pad(notes[i])) return i;
    FAIL("the chord holds no note on no pad");
    return 0;
}

// The place in `chord`'s Chord::note_list(true) of its first note on a pad.
size_t pad_place(const Chord& chord) {
    const Chord::NoteList notes = chord.note_list(true);
    for (size_t i = 0; i < notes.size(); ++i)
        if (has_pad(notes[i])) return i;
    FAIL("the chord holds no note on a pad");
    return 0;
}

}  // namespace

TEST_CASE("same_pad: a note on no pad is on one pad with no note, and asking does not throw") {
    const ChordNote none = no_pad();
    const ChordNote yellow = cymbal(NoteColor::Yellow);
    CHECK_FALSE(same_pad(none, yellow));
    CHECK_FALSE(same_pad(yellow, none));
    // Two notes on no pad are not on one pad either: neither is pressed.
    CHECK_FALSE(same_pad(none, no_pad()));
    // The two notes of a doubled pad are on one pad.
    const Chord doubled = placed({cymbal(NoteColor::Yellow), cymbal(NoteColor::Yellow)});
    const Chord::NoteList two = doubled.note_list(true);
    REQUIRE(two.size() == 2);
    CHECK(same_pad(two[0], two[1]));
}

TEST_CASE("pad_press_order_failure: two presses of one doubled chord at its chart time are not out of order") {
    // Two red chords one beat apart at the game's top speed, so each window
    // covers the gap (as in test_pad_order.cpp's press-order case).
    ChordTimes reds = drum_chords("  9600 = N 1 0\n  9792 = N 1 0\n", kMaxSpeedPercent);
    REQUIRE(reds.chords.size() == 2);
    reds.chords[0] = placed({pad(NoteColor::Red), pad(NoteColor::Red)});
    REQUIRE(reds.chords[0].count() == 2);
    const double a_ms = reds.ms[0];
    const double s_ms = reds.ms[1];
    REQUIRE(closes_ms(reds, 0) >= s_ms);
    REQUIRE(opens_ms(reds, 1) <= a_ms);

    // Both notes of the doubled chord pressed at its chart time, then the next
    // chord at its own: no failure, in either list order.
    CHECK_FALSE(pad_press_order_failure(reds, {PlacedHit{0, a_ms, {}}, PlacedHit{0, a_ms, {}}, PlacedHit{1, s_ms, {}}})
                    .has_value());
    CHECK_FALSE(pad_press_order_failure(reds, {PlacedHit{1, s_ms, {}}, PlacedHit{0, a_ms, {}}, PlacedHit{0, a_ms, {}}})
                    .has_value());

    // Between chords the order is still strict, and it is held against the
    // later of the doubled chord's two presses: a next press after the
    // earlier one but not after the later one fails on the next chord.
    const double quarter = a_ms + (s_ms - a_ms) / 4.0;
    const double half = a_ms + (s_ms - a_ms) / 2.0;
    const double three_quarters = a_ms + 3.0 * (s_ms - a_ms) / 4.0;
    CHECK(pad_press_order_failure(reds, {PlacedHit{0, quarter, {}}, PlacedHit{0, three_quarters, {}},
                                         PlacedHit{1, half, {}}}) == std::optional<int>(1));
    CHECK(pad_press_order_failure(reds, {PlacedHit{0, a_ms, {}}, PlacedHit{0, a_ms, {}}, PlacedHit{1, a_ms, {}}}) ==
          std::optional<int>(1));
    // Each press of the doubled chord is still held to its own window.
    CHECK(pad_press_order_failure(reds, {PlacedHit{0, a_ms, {}}, PlacedHit{0, opens_ms(reds, 0) - 1.0, {}}}) ==
          std::optional<int>(0));
}

TEST_CASE("hit_before, chords_share_pad and notes_on_pad: a note on no pad joins nothing, a doubled pad joins twice") {
    const std::string reds = "  192 = N 1 0\n  384 = N 1 0\n  576 = N 1 0\n";

    SUBCASE("a chord with a note on no pad beside a red") {
        ChordTimes chords = drum_chords(reds);
        REQUIRE(chords.chords.size() == 3);
        chords.chords[1] = placed({pad(NoteColor::Red), no_pad()});
        const size_t red = pad_place(chords.chords[1]);

        // The later red must hit the earlier reds first, and not the note on
        // no pad.
        const std::vector<PadOrderNote> out = hit_before(chords, 2, 0);
        REQUIRE(out.size() == 2);
        CHECK(out[0].chord_place == 0);
        CHECK(out[1].chord_place == 1);
        CHECK(out[1].note_place == red);

        CHECK(chords_share_pad(chords, 1, 2));
        CHECK(notes_on_pad(chords, 1, pad(NoteColor::Red)) == std::vector<size_t>{red});
        CHECK(notes_on_pad(chords, 1, no_pad()).empty());
    }

    SUBCASE("a chord whose only note is on no pad") {
        ChordTimes chords = drum_chords(reds);
        REQUIRE(chords.chords.size() == 3);
        chords.chords[1] = placed({no_pad()});
        CHECK_FALSE(chords_share_pad(chords, 0, 1));
        CHECK_FALSE(chords_share_pad(chords, 1, 2));
        const std::vector<PadOrderNote> out = hit_before(chords, 2, 0);
        REQUIRE(out.size() == 1);
        CHECK(out[0].chord_place == 0);
        CHECK(hit_before(chords, 1, 0).empty());
    }

    SUBCASE("a doubled red") {
        ChordTimes chords = drum_chords(reds);
        REQUIRE(chords.chords.size() == 3);
        chords.chords[1] = placed({pad(NoteColor::Red), pad(NoteColor::Red)});
        // Both notes of the doubled chord are hit before the later red.
        const std::vector<PadOrderNote> out = hit_before(chords, 2, 0);
        REQUIRE(out.size() == 3);
        CHECK(out[1].chord_place == 1);
        CHECK(out[1].note_place == 0);
        CHECK(out[2].chord_place == 1);
        CHECK(out[2].note_place == 1);
        CHECK(notes_on_pad(chords, 1, pad(NoteColor::Red)) == std::vector<size_t>{0, 1});
    }
}

TEST_CASE("same_pad_walk: a hit's note on no pad walks no pad, and the walk does not throw") {
    // Three red chords one beat apart at the game's top speed: the first and
    // last chords have one neighbour each, so the first chord's window closes
    // after the middle one's (as in test_pad_order.cpp's walk cases).
    ChordTimes chords = drum_chords("  9600 = N 1 0\n  9792 = N 1 0\n  9984 = N 1 0\n", kMaxSpeedPercent);
    REQUIRE(chords.chords.size() == 3);
    chords.chords[0] = placed({pad(NoteColor::Red), no_pad()});
    const Chord& moved = chords.chords[0];
    REQUIRE(closes_ms(chords, 1) < closes_ms(chords, 0));
    const double t = (closes_ms(chords, 1) + closes_ms(chords, 0)) / 2.0;
    REQUIRE(t > chords.ms[0]);

    // Only the note on no pad hit late: it holds no chord, so nothing fails.
    CHECK_FALSE(same_pad_walk(chords, PlacedHit{0, t, {no_pad_place(moved)}}, std::nullopt).has_value());
    // The red hit late passes the middle red's window end, as a plain red would.
    CHECK(same_pad_walk(chords, PlacedHit{0, t, {pad_place(moved)}}, std::nullopt) == std::optional<int>(1));
    // Every note hit late: the red's failure, not a throw.
    CHECK(same_pad_walk(chords, PlacedHit{0, t, {}}, std::nullopt) == std::optional<int>(1));
}

TEST_CASE("MultSqueeze::applies: a note on no pad adds nothing to the streak and has no worth to squeeze") {
    // Two notes straddle the 2x step from here, one does not.
    const int combo = kX2StartCombo - 2;
    REQUIRE(crosses_multiplier_step(combo, 2));
    REQUIRE_FALSE(crosses_multiplier_step(combo, 1));

    // A blue cymbal and a note on no pad: one note is hit, so no step is
    // straddled, though the two notes' prices differ.
    const Chord cymbal_and_none = placed({cymbal(NoteColor::Blue), no_pad()});
    REQUIRE(cymbal_and_none.count() == 2);
    CHECK_FALSE(MultSqueeze::applies(cymbal_and_none, combo));

    // A red, a blue cymbal and a note on no pad: the two notes on a pad
    // straddle the step and differ, as the chord without the note on no pad.
    const Chord with_none = placed({pad(NoteColor::Red), cymbal(NoteColor::Blue), no_pad()});
    const Chord without = placed({pad(NoteColor::Red), cymbal(NoteColor::Blue)});
    REQUIRE(MultSqueeze::applies(without, combo));
    CHECK(MultSqueeze::applies(with_none, combo));
    // From one note further back, a red and a blue cymbal fall short of the
    // step and all four notes would reach it: the notes on no pad do not push
    // the chord over.
    const int short_combo = combo - 1;
    REQUIRE_FALSE(crosses_multiplier_step(short_combo, 2));
    REQUIRE(crosses_multiplier_step(short_combo, 4));
    CHECK_FALSE(MultSqueeze::applies(placed({pad(NoteColor::Red), cymbal(NoteColor::Blue), no_pad(), no_pad()}),
                                     short_combo));

    // The advice names no note on no pad: it is the chord's advice without it.
    const MultSqueeze odd(with_none, combo);
    const MultSqueeze plain(without, combo);
    CHECK(odd.howto(true) == plain.howto(true));
    CHECK(odd.howto(true).find(note_label(no_pad(), true)) == std::string::npos);
}

TEST_CASE("replay_note_json: a note on no pad is written by its name, a note on a pad by its colour") {
    ReplayNote none;
    none.color = NoteColor::NoPad;
    const std::string none_colour = replay_note_json(none)["color"].get<std::string>();
    CHECK_FALSE(none_colour.empty());
    CHECK(none_colour == note_label(no_pad(), true));

    ReplayNote yellow;
    yellow.color = NoteColor::Yellow;
    yellow.cymbal = true;
    CHECK(replay_note_json(yellow)["color"].get<std::string>() == color_str(NoteColor::Yellow));
}
