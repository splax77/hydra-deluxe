// Tests for core/break_list: which gaps between notes are breaks.

#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

#include "app/preview_view.h"
#include "core/break_list.h"
#include "core/game_rules.h"
#include "core/rules.h"
#include "corpus_util.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "record_fixtures.h"  // build_fixture_song
#include "stagetour_chart_bytes.h"

using namespace hydra;

namespace {

// One red note on each tick, at 120 BPM and 480 ticks a beat: 960 ticks a
// second at full speed, so every time below is an exact double.
constexpr int64_t kTicksPerSecond = 960;
Song notes_at(const std::vector<int64_t>& ticks, int speed_percent = kNormalSpeedPercent) {
    std::vector<test::FixtureNote> notes;
    for (int64_t t : ticks) notes.push_back({t});
    return test::build_fixture_song(480, 120.0, notes, speed_percent);
}

// Requires one break, from `start_ms` to `end_ms`.
void require_only_break(const Song& song, double start_ms, double end_ms) {
    const std::vector<SongBreak> breaks = find_breaks(song.sequence);
    REQUIRE(breaks.size() == 1);
    CHECK(breaks[0].start_ms == doctest::Approx(start_ms));
    CHECK(breaks[0].end_ms == doctest::Approx(end_ms));
}

}  // namespace

TEST_CASE("find_breaks: exactly 10 seconds is no break, one tick longer is") {
    const int64_t first = kTicksPerSecond;
    const int64_t ten_on = first + 10 * kTicksPerSecond;
    CHECK(find_breaks(notes_at({first, ten_on}).sequence).empty());
    const Song longer = notes_at({first, ten_on + 1});
    require_only_break(longer, longer.timecode(first).ms(), longer.timecode(ten_on + 1).ms());
}

TEST_CASE("find_breaks: the gap before the first note counts from 0") {
    CHECK(find_breaks(notes_at({10 * kTicksPerSecond}).sequence).empty());
    require_only_break(notes_at({12 * kTicksPerSecond}), 0.0, 12000.0);
}

TEST_CASE("find_breaks: nothing after the last note is a break") {
    // The song runs a minute past its last note.
    const Song song = notes_at({0, kTicksPerSecond});
    const app::PreviewScene scene = app::build_preview_scene(
        song, nullptr, kCloneHeroSpCap, core::default_rules(), /*song_length_ms=*/61000.0);
    CHECK(scene.breaks.empty());
}

TEST_CASE("find_breaks: a song with no notes has no break, and its scene builds") {
    const Song song = notes_at({});
    CHECK(find_breaks(song.sequence).empty());
    const app::PreviewScene scene = app::build_preview_scene(song, nullptr);
    CHECK(scene.breaks.empty());
    CHECK(scene.strong_beat_ms.empty());
}

TEST_CASE("find_breaks: two long gaps make two breaks, in time order") {
    const std::vector<SongBreak> breaks = find_breaks(
        notes_at({0, 11 * kTicksPerSecond, 12 * kTicksPerSecond, 24 * kTicksPerSecond}).sequence);
    REQUIRE(breaks.size() == 2);
    CHECK(breaks[0].end_ms == doctest::Approx(11000.0));
    CHECK(breaks[1].start_ms == doctest::Approx(12000.0));
}

TEST_CASE("find_breaks: the 10 seconds is played time") {
    // Six seconds at full speed, twelve at half.
    const std::vector<int64_t> ticks = {0, 6 * kTicksPerSecond};
    CHECK(find_breaks(notes_at(ticks).sequence).empty());
    require_only_break(notes_at(ticks, 50), 0.0, 12000.0);
}

TEST_CASE("find_breaks: a Stage Tour chart follows the same rule") {
    // A snare at 0, 9, 21 and 22 seconds, through the real reader: only the
    // 12-second gap is a break.
    stchart::Chart c;
    for (int64_t s : {0, 9, 21, 22}) c.notes[3].push_back({s * 1'000'000, stchart::kSnare});
    ChartReading reading;
    reading.difficulty = Difficulty::Expert;
    reading.prodrums = true;
    const stagetour::StageTourChart chart = stagetour::read_stagetour_chart(
        stchart::song_file(c), reading, core::default_rules(), kTestFillRule);
    REQUIRE(chart.song.game_rules == &kStageTourRules);
    REQUIRE(chart.song.sequence.size() == 4);
    require_only_break(chart.song, chart.song.sequence[1].timecode.ms(),
                       chart.song.sequence[2].timecode.ms());
}

TEST_CASE("find_breaks: Lunaris has one break") {
    // Its ExpertDrums track writes notes at ticks 40704 and 45024 and none
    // between, and no other gap as long.
    const std::string path = corpus::chart_named("Moonlight Haze - Lunaris");
    REQUIRE_FALSE(path.empty());
    const Song& song = corpus::song(path, ChartReading{});
    require_only_break(song, song.timecode(40704).ms(), song.timecode(45024).ms());
}
