// Chart order on one pad (core/pad_order.h): which earlier notes a press on a
// chord's pads has to hit first. Each case writes a .chart, reads it with the
// real parser and asks hit_before about the parsed chords.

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

// The note a PadOrderNote names.
const ChordNote& note_at(const ChordTimes& chords, const PadOrderNote& n) {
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
