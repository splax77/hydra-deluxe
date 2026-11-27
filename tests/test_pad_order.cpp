// Chart order on one pad (core/pad_order.h): which earlier notes a press on a
// chord's pads has to hit first, and whether a hit moved off its chord's time
// leaves every nearby same-pad note a moment to be hit. Each case writes a
// .chart, reads it with the real parser at a named song speed where it
// matters, and asks hit_before or same_pad_walk about the parsed chords.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "chart_text.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"
#include "load_util.h"
#include "parse/chart_reading.h"

using namespace hydra;

namespace {

// The parsed chords of a chart whose [ExpertDrums] section holds `lines`.
ChordTimes drum_chords(const std::string& lines, const ChartReading& reading = ChartReading{}) {
    const std::vector<uint8_t> data = testchart::chart_bytes(testchart::section("ExpertDrums", lines));
    return chord_times(load_songbytes_chart(data, reading));
}

ChordTimes drums_with_pro(const std::string& lines, bool pro) {
    ChartReading reading;
    reading.prodrums = pro;
    return drum_chords(lines, reading);
}

// The parsed chords of the same section read at song speed `speed_percent`.
ChordTimes drums_at_speed(const std::string& lines, int speed_percent) {
    ChartReading reading;
    reading.speed_percent = speed_percent;
    return drum_chords(lines, reading);
}

// The earliest and latest judge time of the chord at `place`, from the list's
// own window sides.
double opens_ms(const ChordTimes& chords, int place) {
    const size_t p = static_cast<size_t>(place);
    return first_judge_ms(chords.ms[p], chords.sides_ms[p]);
}
double closes_ms(const ChordTimes& chords, int place) {
    const size_t p = static_cast<size_t>(place);
    return last_judge_ms(chords.ms[p], chords.sides_ms[p]);
}

// The note a PadOrderNote names.
ChordNote note_at(const ChordTimes& chords, const PadOrderNote& n) {
    return chords.chords[static_cast<size_t>(n.chord_place)].note_list(true)[n.note_place];
}

// The place of the chord on `tick`; the case's chart puts one there.
int chord_place_on(const ChordTimes& chords, int64_t tick) {
    const std::optional<int> place = chords.at(tick);
    REQUIRE(place.has_value());
    return *place;
}

// The parsed note of `color` in the chord on `tick`.
ChordNote note_of(const ChordTimes& chords, int64_t tick, NoteColor color) {
    const std::optional<ChordNote>& note = chords.chords[static_cast<size_t>(chord_place_on(chords, tick))].at(color);
    REQUIRE(note.has_value());
    return *note;
}

// Whether `out` names the note of `color` in the chord on `tick`.
bool returns(const ChordTimes& chords, const std::vector<PadOrderNote>& out, int64_t tick, NoteColor color) {
    const int place = chord_place_on(chords, tick);
    for (const PadOrderNote& n : out)
        if (n.chord_place == place && note_at(chords, n).colortype == color) return true;
    return false;
}

}  // namespace

TEST_CASE("hit_before: a kick run returns every earlier kick after the tick, and not a Blue in one of them") {
    const ChordTimes chords = drum_chords(
        "  192 = N 0 0\n"
        "  384 = N 0 0\n  384 = N 3 0\n"
        "  576 = N 0 0\n"
        "  768 = N 0 0\n"
        "  960 = N 0 0\n");
    // The Blue is on another pad than the kick, by the game's lane bit.
    REQUIRE_FALSE(same_pad(note_of(chords, 384, NoteColor::Blue), note_of(chords, 960, NoteColor::Kick)));
    REQUIRE(lane_bit(note_of(chords, 384, NoteColor::Blue)) != lane_bit(note_of(chords, 960, NoteColor::Kick)));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 960), 0);
    CHECK(out.size() == 4);
    for (int64_t tick : {192, 384, 576, 768}) {
        CAPTURE(tick);
        CHECK(returns(chords, out, tick, NoteColor::Kick));
    }
    CHECK_FALSE(returns(chords, out, 384, NoteColor::Blue));
    // The chord's own kick is the caller's to add.
    CHECK_FALSE(returns(chords, out, 960, NoteColor::Kick));
    // Chart order: each returned note's chord is no earlier than the one before.
    for (size_t i = 1; i < out.size(); ++i) CHECK(out[i - 1].chord_place <= out[i].chord_place);
}

TEST_CASE("hit_before: a yellow cymbal before a yellow tom shares its pad only with Pro Drums off") {
    const std::string lines =
        "  192 = N 2 0\n  192 = N 66 0\n"
        "  384 = N 2 0\n";

    // Pro Drums on: the parser keeps the cymbal, its lane bit differs from the
    // tom's, and the press on the tom need not hit it first.
    const ChordTimes pro = drums_with_pro(lines, true);
    const ChordNote pro_cymbal = note_of(pro, 192, NoteColor::Yellow);
    const ChordNote pro_tom = note_of(pro, 384, NoteColor::Yellow);
    REQUIRE(pro_cymbal.is_cymbal());
    REQUIRE_FALSE(pro_tom.is_cymbal());
    REQUIRE(lane_bit(pro_cymbal) != lane_bit(pro_tom));
    CHECK_FALSE(same_pad(pro_cymbal, pro_tom));
    CHECK(hit_before(pro, chord_place_on(pro, 384), 0).empty());

    // Pro Drums off: the parser drops the cymbal flag (cymbal_counts), the two
    // notes get one lane bit, and the cymbal is returned for the tom.
    const ChordTimes plain = drums_with_pro(lines, false);
    const ChordNote plain_cymbal = note_of(plain, 192, NoteColor::Yellow);
    const ChordNote plain_tom = note_of(plain, 384, NoteColor::Yellow);
    REQUIRE_FALSE(plain_cymbal.is_cymbal());
    REQUIRE(lane_bit(plain_cymbal) == lane_bit(plain_tom));
    CHECK(same_pad(plain_cymbal, plain_tom));
    const std::vector<PadOrderNote> out = hit_before(plain, chord_place_on(plain, 384), 0);
    CHECK(out.size() == 1);
    CHECK(returns(plain, out, 192, NoteColor::Yellow));
}

TEST_CASE("hit_before: a double kick before a kick is returned, because the two share a pad") {
    const ChordTimes chords = drum_chords(
        "  192 = N 32 0\n"
        "  384 = N 0 0\n");
    const ChordNote twox = note_of(chords, 192, NoteColor::Kick);
    const ChordNote kick = note_of(chords, 384, NoteColor::Kick);
    REQUIRE(twox.is2x);
    REQUIRE_FALSE(kick.is2x);
    REQUIRE(lane_bit(twox) == lane_bit(kick));
    CHECK(same_pad(twox, kick));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 384), 0);
    CHECK(out.size() == 1);
    CHECK(returns(chords, out, 192, NoteColor::Kick));
}

TEST_CASE("hit_before: a note at or before the tick, or after the chord, is never returned") {
    const ChordTimes chords = drum_chords(
        "  0 = N 0 0\n"
        "  192 = N 0 0\n"
        "  384 = N 0 0\n"
        "  576 = N 0 0\n"
        "  768 = N 0 0\n");
    // The tick is the second kick's own: that kick is at it, not after it.
    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 576), 192);
    CHECK(out.size() == 1);
    CHECK(returns(chords, out, 384, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 0, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 192, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 768, NoteColor::Kick));

    // A tick at or past every earlier chord leaves nothing to hit first.
    CHECK(hit_before(chords, chord_place_on(chords, 576), 384).empty());
    // A place that is not in the list is refused.
    CHECK_THROWS_AS(hit_before(chords, static_cast<int>(chords.chords.size()), 0), std::out_of_range);
    CHECK_THROWS_AS(hit_before(chords, -1, 0), std::out_of_range);
}

TEST_CASE("hit_before: a chord on two pads returns earlier notes on either pad") {
    const ChordTimes chords = drum_chords(
        "  192 = N 0 0\n"
        "  384 = N 1 0\n"
        "  576 = N 2 0\n"
        "  768 = N 0 0\n  768 = N 1 0\n");
    REQUIRE(lane_bit(note_of(chords, 576, NoteColor::Yellow)) != lane_bit(note_of(chords, 768, NoteColor::Kick)));
    REQUIRE(lane_bit(note_of(chords, 576, NoteColor::Yellow)) != lane_bit(note_of(chords, 768, NoteColor::Red)));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 768), 0);
    CHECK(out.size() == 2);
    CHECK(returns(chords, out, 192, NoteColor::Kick));
    CHECK(returns(chords, out, 384, NoteColor::Red));
    CHECK_FALSE(returns(chords, out, 576, NoteColor::Yellow));
}

// ---- the same-pad walk (same_pad_walk) --------------------------------------
// Three chords one beat apart. At the game's top speed a beat of this chart's
// 120 BPM is a few ms, so each chord's window reaches its neighbours'; the
// first and last chords have one neighbour each, so their windows are wider
// than the middle one's (chord_sides_ms).

namespace {

std::string three_chords(const std::string& middle_note) {
    return "  9600 = N 0 0\n"
           "  9792 = " + middle_note + "\n"
           "  9984 = N 0 0\n";
}

}  // namespace

TEST_CASE("same_pad_walk: a late hit past the next same-pad note's window end fails; on another pad it passes") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // The first chord's window closes after the middle one's, so a late hit of
    // the first chord can be judged inside its own window and past the
    // middle chord's.
    REQUIRE(closes_ms(kicks, 1) < closes_ms(kicks, 0));
    const double t = (closes_ms(kicks, 1) + closes_ms(kicks, 0)) / 2.0;
    REQUIRE(t > kicks.ms[0]);
    CHECK(same_pad_walk(kicks, PlacedHit{0, t}, std::nullopt) == std::optional<int>(1));

    // The middle chord on the red pad shares no pad with the kick (G4), and the
    // last kick's window is still open at the hit.
    const ChordTimes red_middle = drums_at_speed(three_chords("N 1 0"), kMaxSpeedPercent);
    REQUIRE_FALSE(same_pad(note_of(red_middle, 9792, NoteColor::Red), note_of(red_middle, 9600, NoteColor::Kick)));
    REQUIRE(red_middle.ms == kicks.ms);
    REQUIRE(red_middle.sides_ms == kicks.sides_ms);
    CHECK_FALSE(same_pad_walk(red_middle, PlacedHit{0, t}, std::nullopt).has_value());

    // At normal speed the chords' windows do not meet, so a late hit at its
    // own window's end leaves the next kick free.
    const ChordTimes normal = drums_at_speed(three_chords("N 0 0"), kNormalSpeedPercent);
    REQUIRE(closes_ms(normal, 0) < opens_ms(normal, 1));
    CHECK_FALSE(same_pad_walk(normal, PlacedHit{0, closes_ms(normal, 0)}, std::nullopt).has_value());
}

TEST_CASE("same_pad_walk: an early hit before an earlier same-pad note's window opens fails") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // The last chord's window opens before the middle one's, so an early hit
    // of the last chord can be judged before the middle chord can be hit.
    REQUIRE(opens_ms(kicks, 2) < opens_ms(kicks, 1));
    const double t = (opens_ms(kicks, 2) + opens_ms(kicks, 1)) / 2.0;
    REQUIRE(t < kicks.ms[2]);
    // The first kick opens before the hit, so the middle one is the chord that
    // cannot be hit first.
    REQUIRE(opens_ms(kicks, 0) < t);
    CHECK(same_pad_walk(kicks, PlacedHit{2, t}, std::nullopt) == std::optional<int>(1));

    // With the middle chord on another pad, only the first kick is read, and
    // it can be hit before the moved one.
    const ChordTimes red_middle = drums_at_speed(three_chords("N 1 0"), kMaxSpeedPercent);
    REQUIRE(red_middle.ms == kicks.ms);
    REQUIRE(red_middle.sides_ms == kicks.sides_ms);
    CHECK_FALSE(same_pad_walk(red_middle, PlacedHit{2, t}, std::nullopt).has_value());
}

TEST_CASE("same_pad_walk: a squeeze's two hits on one pad must keep chart order, strictly") {
    // The anchor (first chord) is pressed late and the squeezed note (second
    // chord) early, so the two hits move toward each other.
    const std::string lines =
        "  9600 = N 0 0\n"
        "  9792 = N 0 0\n";
    const ChordTimes kicks = drums_at_speed(lines, kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 2);
    const double a_ms = kicks.ms[0];
    const double s_ms = kicks.ms[1];
    // Both chords' windows cover the whole gap between them, so every time
    // used below is inside each hit's own window.
    REQUIRE(closes_ms(kicks, 0) >= s_ms);
    REQUIRE(opens_ms(kicks, 1) <= a_ms);

    // The anchor judged at the same time as the squeezed press, or after it:
    // each hit's walk meets the other and fails on it.
    const double mid = (a_ms + s_ms) / 2.0;
    const double step = (s_ms - a_ms) / 8.0;
    for (const double anchor_t : {mid, mid + step}) {
        CAPTURE(anchor_t);
        const PlacedHit anchor{0, anchor_t};
        const PlacedHit squeezed{1, mid};
        CHECK(same_pad_walk(kicks, anchor, squeezed) == std::optional<int>(1));
        CHECK(same_pad_walk(kicks, squeezed, anchor) == std::optional<int>(0));
    }

    // Strictly before, with room between: both walks pass.
    const PlacedHit anchor{0, a_ms + (s_ms - a_ms) / 3.0};
    const PlacedHit squeezed{1, a_ms + 2.0 * (s_ms - a_ms) / 3.0};
    CHECK_FALSE(same_pad_walk(kicks, anchor, squeezed).has_value());
    CHECK_FALSE(same_pad_walk(kicks, squeezed, anchor).has_value());

    // On two pads the order is not asked: the same crossed times pass.
    const ChordTimes two_pads = drums_at_speed(
        "  9600 = N 0 0\n"
        "  9792 = N 1 0\n",
        kMaxSpeedPercent);
    REQUIRE(two_pads.ms == kicks.ms);
    const PlacedHit crossed_anchor{0, mid + step};
    const PlacedHit crossed_squeezed{1, mid};
    CHECK_FALSE(same_pad_walk(two_pads, crossed_anchor, crossed_squeezed).has_value());
    CHECK_FALSE(same_pad_walk(two_pads, crossed_squeezed, crossed_anchor).has_value());
}

TEST_CASE("same_pad_walk: a hit on its own chord's time passes whatever surrounds it") {
    const ChordTimes kicks = drums_at_speed(
        "  9600 = N 0 0\n"
        "  9792 = N 0 0\n"
        "  9984 = N 0 0\n"
        "  10176 = N 0 0\n"
        "  10368 = N 0 0\n",
        kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 5);
    for (int place = 0; place < 5; ++place) {
        CAPTURE(place);
        const size_t p = static_cast<size_t>(place);
        // Each neighbour's window reaches this chord's time, so a moved hit
        // here would have to be walked.
        if (place > 0) REQUIRE(closes_ms(kicks, place - 1) >= kicks.ms[p]);
        if (place < 4) REQUIRE(opens_ms(kicks, place + 1) <= kicks.ms[p]);
        // The other hit sits on a neighbour at this chord's time, the order a
        // walk would refuse; the hit is not moved, so it is not walked.
        const int neighbour = place < 4 ? place + 1 : place - 1;
        const PlacedHit other{neighbour, kicks.ms[p]};
        CHECK_FALSE(same_pad_walk(kicks, PlacedHit{place, kicks.ms[p]}, other).has_value());
        CHECK_FALSE(same_pad_walk(kicks, PlacedHit{place, kicks.ms[p]}, std::nullopt).has_value());
    }
}

TEST_CASE("same_pad_walk: a place that is not in the list is refused") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{3, 0.0}, std::nullopt), std::out_of_range);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{-1, 0.0}, std::nullopt), std::out_of_range);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{0, kicks.ms[0] + 1.0}, PlacedHit{3, 0.0}), std::out_of_range);
}
