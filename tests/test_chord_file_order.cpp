// The order each chord's notes were read from the chart file in
// (Song::chord_file_order), which the .mid and .chart readers keep under
// Clone Hero 1.0's rules, the order 1.0's Note Shuffle walks (NL-91 on
// docs/clone-hero/02-note-list.md). Under 1.1's rules nothing is kept.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "chart_text.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"
#include "load_util.h"  // the loaders with no chart id
#include "midi_util.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "testdata_dirs.h"  // corpus::root

using namespace hydra;

namespace {

// The Expert pitch of a lane: the kick's pitch, then red, yellow, blue and
// green in NoteColor order (DifficultyChartCodes).
uint8_t expert_pitch(NoteColor lane) {
    const int kick = difficulty_chart_codes(Difficulty::Expert).kick_pitch;
    return static_cast<uint8_t>(kick + static_cast<int>(lane) - static_cast<int>(NoteColor::Kick));
}

// A .mid drum track's flam marker and blue tom marker, as the chart format
// writes them: a note on 109 covers the notes it spans with a flam, and a note
// on 111 makes the blue notes it spans toms.
constexpr uint8_t kFlamMarker = 109;
constexpr uint8_t kBlueTomMarker = 111;

ChartReading pro_reading() {
    ChartReading reading;
    reading.prodrums = true;
    reading.noteshuffle = false;
    return reading;
}

std::vector<NoteColor> lanes_of(const ChordReadOrder& order) {
    return std::vector<NoteColor>(order.begin(), order.end());
}

// A .mid whose PART DRUMS holds `events` (built with testmidi's builders).
std::vector<uint8_t> drums_mid(std::vector<std::vector<uint8_t>> events) {
    using namespace testmidi;
    events.insert(events.begin(), track_name("PART DRUMS"));
    events.push_back(end_of_track());
    return smf_drums(concat(events));
}

// One chord at tick 0 whose note-ons come green, red, yellow: out of lane
// order, so a reader that sorted would give another order.
std::vector<uint8_t> green_red_yellow_mid() {
    using namespace testmidi;
    return drums_mid({note_on(expert_pitch(NoteColor::Green), 100),
                      note_on(expert_pitch(NoteColor::Red), 100),
                      note_on(expert_pitch(NoteColor::Yellow), 100),
                      after(240, note_off(expert_pitch(NoteColor::Green))),
                      note_off(expert_pitch(NoteColor::Red)),
                      note_off(expert_pitch(NoteColor::Yellow))});
}

}  // namespace

TEST_CASE("file order: a .mid chord keeps its note-on order under 1.0 rules") {
    const Song song = load_songbytes_mid(green_red_yellow_mid(), pro_reading(),
                                         core::default_rules(), FillDeadlineRule::Ch10);
    REQUIRE(song.sequence.size() == 1);
    REQUIRE(song.chord_file_order.size() == 1);
    CHECK(lanes_of(song.chord_file_order[0]) ==
          std::vector<NoteColor>{NoteColor::Green, NoteColor::Red, NoteColor::Yellow});
}

TEST_CASE("file order: a .chart chord keeps its N-line order under 1.0 rules") {
    // N 4 is green, N 1 red, N 2 yellow; the cymbal marker on yellow adds no
    // note, so it adds nothing to the order.
    const std::string lines = testchart::line(0, "N 4 0") + testchart::line(0, "N 1 0") +
                              testchart::line(0, "N 2 0") + testchart::line(0, "N 66 0");
    const Song song =
        load_songbytes_chart(testchart::chart_bytes(testchart::section("ExpertDrums", lines)),
                             pro_reading(), core::default_rules(), FillDeadlineRule::Ch10);
    REQUIRE(song.sequence.size() == 1);
    REQUIRE(song.chord_file_order.size() == 1);
    CHECK(lanes_of(song.chord_file_order[0]) ==
          std::vector<NoteColor>{NoteColor::Green, NoteColor::Red, NoteColor::Yellow});
}

TEST_CASE("file order: nothing is kept under 1.1 rules") {
    const Song mid = load_songbytes_mid(green_red_yellow_mid(), pro_reading(),
                                        core::default_rules(), FillDeadlineRule::Ch11);
    CHECK(mid.sequence.size() == 1);
    CHECK(mid.chord_file_order.empty());
    const std::string lines = testchart::line(0, "N 4 0") + testchart::line(0, "N 1 0");
    const Song chart =
        load_songbytes_chart(testchart::chart_bytes(testchart::section("ExpertDrums", lines)),
                             pro_reading(), core::default_rules(), FillDeadlineRule::Ch11);
    CHECK(chart.sequence.size() == 1);
    CHECK(chart.chord_file_order.empty());
}

TEST_CASE("file order: a flam's two notes take the flammed note's place") {
    // Clone Hero 1.0's flam step leaves the flammed note where it was read,
    // on the pad it moves it to, and puts the added note right after it
    // (code/4045/note_order.cs lines 116 to 167). A kick read before or after
    // the flammed note keeps its own place.
    using namespace testmidi;
    const uint8_t kick = expert_pitch(NoteColor::Kick);
    const uint8_t red = expert_pitch(NoteColor::Red);
    const uint8_t blue = expert_pitch(NoteColor::Blue);
    const uint8_t green = expert_pitch(NoteColor::Green);
    const std::vector<uint8_t> mid = drums_mid({
        note_on(kFlamMarker, 100),
        // Tick 0: kick, then red. Red gains a yellow tom after it.
        note_on(kick, 100), note_on(red, 100),
        after(120, note_off(kick)), note_off(red),
        // Tick 480: red, then kick.
        after(360, note_on(red, 100)), note_on(kick, 100),
        after(120, note_off(red)), note_off(kick),
        // Tick 960: a green cymbal (no tom marker), then kick. 1.0 moves the
        // flammed green note down to blue and adds the green after it.
        after(360, note_on(green, 100)), note_on(kick, 100),
        after(120, note_off(green)), note_off(kick),
        // Tick 1440: a blue tom, then kick. 1.0 moves the flammed blue tom
        // down to yellow and adds a green tom after it (NL-97).
        after(360, note_on(kBlueTomMarker, 100)), note_on(blue, 100), note_on(kick, 100),
        after(120, note_off(blue)), note_off(kick), note_off(kBlueTomMarker),
        note_off(kFlamMarker),
    });
    const Song song =
        load_songbytes_mid(mid, pro_reading(), core::default_rules(), FillDeadlineRule::Ch10);
    REQUIRE(song.sequence.size() == 4);
    REQUIRE(song.chord_file_order.size() == 4);
    using C = NoteColor;
    CHECK(lanes_of(song.chord_file_order[0]) == std::vector<C>{C::Kick, C::Red, C::Yellow});
    CHECK(lanes_of(song.chord_file_order[1]) == std::vector<C>{C::Red, C::Yellow, C::Kick});
    CHECK(lanes_of(song.chord_file_order[2]) == std::vector<C>{C::Blue, C::Green, C::Kick});
    CHECK(lanes_of(song.chord_file_order[3]) == std::vector<C>{C::Yellow, C::Green, C::Kick});
}

TEST_CASE("file order: every chord of the flam test chart keeps each of its notes once") {
    // The chart puts a flam marker over every chord and holds a disco section,
    // so the order is carried through the flam step and the disco flip.
    const std::string flam_chart = corpus::root() + "/test_flammarker/flammarker_authored.mid";
    for (const bool prodrums : {false, true}) {
        for (const bool bass2x : {false, true}) {
            CAPTURE(prodrums);
            CAPTURE(bass2x);
            ChartReading reading;
            reading.prodrums = prodrums;
            reading.bass2x = bass2x;
            reading.noteshuffle = false;
            const Song ch10 = load_songpath_mid(flam_chart, reading, core::default_rules(),
                                                FillDeadlineRule::Ch10);
            REQUIRE_FALSE(ch10.sequence.empty());
            REQUIRE(ch10.chord_file_order.size() == ch10.sequence.size());
            for (size_t i = 0; i < ch10.sequence.size(); ++i) {
                const Chord& chord = ch10.sequence[i].chord;
                CAPTURE(ch10.sequence[i].timecode.ticks());
                CAPTURE(chord.code());
                std::vector<NoteColor> held;
                for (const ChordNote& note : chord.note_list()) held.push_back(note.colortype);
                std::vector<NoteColor> kept = lanes_of(ch10.chord_file_order[i]);
                std::sort(held.begin(), held.end());
                std::sort(kept.begin(), kept.end());
                CHECK(kept == held);
            }
            const Song ch11 = load_songpath_mid(flam_chart, reading, core::default_rules(),
                                                FillDeadlineRule::Ch11);
            CHECK(ch11.chord_file_order.empty());
        }
    }
}
