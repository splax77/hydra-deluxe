// The hit window under each game's rules (window_side_ms in
// core/note_window.h, reading GameRules from core/game_rules.h). Stage Tour's
// drum window is one fixed side that song speed widens above the chart's own
// speed; Clone Hero's is worked out per note from its gaps and has no speed
// term. The Clone Hero formula itself is tests/test_note_window.cpp's.

#include "doctest.h"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "core/game_rules.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/song.h"
#include "record_fixtures.h"  // test::build_fixture_song

using namespace hydra;

namespace {

// A chart at 120 BPM, 192 ticks a beat, with one Red chord on each tick of
// `ticks`, timed at song speed `speed_percent` (test::build_fixture_song) and
// read under `game`.
Song red_chords_at(const std::vector<int64_t>& ticks, int speed_percent, const GameRules& game) {
    std::vector<test::FixtureNote> notes;
    for (int64_t tick : ticks) notes.push_back({tick});
    Song song = test::build_fixture_song(192, 120.0, notes, speed_percent);
    song.game_rules = &game;
    return song;
}

// The song speed ratio a song timed at `speed_percent` runs at, from the
// speed's owner (SongTiming::speed_ratio).
double speed_ratio_at(int speed_percent) {
    return red_chords_at({0}, speed_percent, kCloneHeroRules).timing().speed_ratio();
}

// Gaps that reach every branch of Clone Hero's per-note window. Half of
// `close` is under the front clamp, so Clone Hero holds such a side at its
// floor; half of `far` is past the back clamp, so it holds it at its cap
// (half_gap_ms). An unset gap is no neighbour, and 0 is a neighbour at the
// same time.
const double kCloseGapMs = kWindowFrontMs;
const double kFarGapMs = 4 * kWindowBackMs;
const std::vector<std::pair<std::optional<double>, std::optional<double>>> kGaps{
    {std::nullopt, std::nullopt}, {0.0, 0.0},       {kCloseGapMs, kCloseGapMs},
    {kFarGapMs, kFarGapMs},       {kCloseGapMs, kFarGapMs}, {std::nullopt, kCloseGapMs},
};

// Chords 20 ticks (52 ms) apart and one 1960 ticks after them: the close
// chords sit at Clone Hero's floor and the last one at its cap.
const std::vector<int64_t> kCloseThenFarTicks{0, 20, 40, 2000};

}  // namespace

TEST_CASE("stage tour window: the side is the game's fixed side whatever the gaps") {
    REQUIRE(kStageTourRules.fixed_window_side_ms.has_value());
    const double fixed = *kStageTourRules.fixed_window_side_ms;
    const double own_speed = speed_ratio_at(kNormalSpeedPercent);
    // The gaps matter under Clone Hero: close and far neighbours give two
    // different sides there.
    REQUIRE(window_side_ms(kCloseGapMs, kCloseGapMs) != window_side_ms(kFarGapMs, kFarGapMs));
    for (size_t g = 0; g < kGaps.size(); ++g) {
        CAPTURE(g);
        CHECK(window_side_ms(kGaps[g].first, kGaps[g].second, kStageTourRules, own_speed) == fixed);
    }
}

TEST_CASE("stage tour window: song speed widens the side above the chart's own speed and leaves it below") {
    REQUIRE(kStageTourRules.fixed_window_side_ms.has_value());
    const double fixed = *kStageTourRules.fixed_window_side_ms;

    SUBCASE("the game's fastest speed: the side times the speed ratio") {
        const double fastest = speed_ratio_at(kStageTourRules.max_speed_percent);
        REQUIRE(fastest > speed_ratio_at(kNormalSpeedPercent));
        for (size_t g = 0; g < kGaps.size(); ++g) {
            CAPTURE(g);
            CHECK(window_side_ms(kGaps[g].first, kGaps[g].second, kStageTourRules, fastest) ==
                  doctest::Approx(fixed * fastest));
        }
    }

    SUBCASE("the game's slowest speed: the side is unchanged") {
        const double slowest = speed_ratio_at(kStageTourRules.min_speed_percent);
        REQUIRE(slowest < speed_ratio_at(kNormalSpeedPercent));
        for (size_t g = 0; g < kGaps.size(); ++g) {
            CAPTURE(g);
            CHECK(window_side_ms(kGaps[g].first, kGaps[g].second, kStageTourRules, slowest) == fixed);
        }
    }
}

TEST_CASE("stage tour window: a Stage Tour song's chords all get the game's side at the song's speed") {
    REQUIRE(kStageTourRules.fixed_window_side_ms.has_value());
    const double fixed = *kStageTourRules.fixed_window_side_ms;
    const Song song = red_chords_at(kCloseThenFarTicks, kStageTourRules.max_speed_percent, kStageTourRules);
    const double speed = song.timing().speed_ratio();
    REQUIRE(speed > speed_ratio_at(kNormalSpeedPercent));

    const ChordTimes chords = chord_times(song);
    REQUIRE(chords.sides_ms.size() == kCloseThenFarTicks.size());
    for (size_t i = 0; i < chords.sides_ms.size(); ++i) {
        CAPTURE(i);
        CHECK(chords.sides_ms[i] == doctest::Approx(fixed * speed));
        // The overlap check's reach (ChordTimes::widest_side_ms) covers every
        // chord's window.
        CHECK(chords.sides_ms[i] <= chords.widest_side_ms());
    }
}

TEST_CASE("stage tour window: Clone Hero's window has no speed term") {
    // At either end of Clone Hero's speed range the side is the one the gaps
    // give at the chart's own speed.
    for (const int percent : {kCloneHeroRules.min_speed_percent, kCloneHeroRules.max_speed_percent}) {
        CAPTURE(percent);
        const double speed = speed_ratio_at(percent);
        REQUIRE(speed != speed_ratio_at(kNormalSpeedPercent));
        for (size_t g = 0; g < kGaps.size(); ++g) {
            CAPTURE(g);
            const std::optional<double> before = kGaps[g].first;
            const std::optional<double> after = kGaps[g].second;
            CHECK(window_side_ms(before, after, kCloneHeroRules, speed) == window_side_ms(before, after));
        }
    }

    // A Clone Hero song timed at its fastest speed: each chord's side is the
    // per-note side its played gaps give, and the overlap check's reach
    // covers every one.
    const Song song = red_chords_at(kCloseThenFarTicks, kCloneHeroRules.max_speed_percent, kCloneHeroRules);
    const ChordTimes chords = chord_times(song);
    REQUIRE(chords.sides_ms.size() == kCloseThenFarTicks.size());
    for (size_t i = 0; i < chords.sides_ms.size(); ++i) {
        CAPTURE(i);
        const std::optional<double> before =
            i > 0 ? std::optional<double>(chords.ms[i] - chords.ms[i - 1]) : std::nullopt;
        const std::optional<double> after =
            i + 1 < chords.ms.size() ? std::optional<double>(chords.ms[i + 1] - chords.ms[i]) : std::nullopt;
        CHECK(chords.sides_ms[i] == window_side_ms(before, after));
        CHECK(chords.sides_ms[i] <= chords.widest_side_ms());
    }
}
