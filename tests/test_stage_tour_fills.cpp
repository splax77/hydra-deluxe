// Stage Tour's fills (GameRules::fill_landing and GameRules::fill_source).
// Under Stage Tour's rules a chart's fill lands on the last chord inside it,
// its start and end included, that has a pad or cymbal; a kick-only chord
// never takes it, and a fill with no such chord has no activation. A Stage
// Tour song with no fills of its own gets none generated. The owners are
// place_authored_fills (parse/song.cpp) and Song::check_activations
// (core/song.cpp); Clone Hero's placement is tested in test_fill_landing.cpp
// and test_generated_fills.cpp.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/game_rules.h"
#include "core/rules.h"
#include "doors/song_door.h"
#include "load_util.h"
#include "parse/song.h"
#include "stage_tour_songs.h"  // song_under, the songs these tests build

using namespace hydra;

namespace {

using test::stage_tour::Hands;
using test::stage_tour::kRes;
using test::stage_tour::song_under;
using test::stage_tour::TestChord;

// Places `fill` on `song` the way both readers do, with the app's own landing
// slop and no coda.
void place(Song& song, const AuthoredFill& fill) {
    place_authored_fills(song, {fill}, core::default_rules().fill_land_slop_beats, std::nullopt,
                         kTestFillRule);
}

// The ticks of every chord that carries an activation.
std::vector<int64_t> activation_ticks(const Song& song) {
    std::vector<int64_t> out;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation()) out.push_back(ts.timecode.ticks());
    return out;
}

// The fill every placement test writes: beats 2 to 4.
constexpr AuthoredFill kFill{2 * kRes, 4 * kRes};

}  // namespace

TEST_CASE("Stage Tour: a fill lands on its last padded chord, never on a kick-only one") {
    // Inside the fill: a cymbal chord, then a kick-only chord on the fill's
    // end. Outside it: a pad chord before the start and one a tick past the
    // end.
    const int64_t padded_inside = 3 * kRes;
    Song song = song_under(kStageTourRules, {{kRes, Hands::RedPad},
                                            {padded_inside, Hands::YellowCymbal},
                                            {kFill.end, Hands::KickOnly},
                                            {kFill.end + 1, Hands::RedPad}});
    place(song, kFill);

    CHECK(activation_ticks(song) == std::vector<int64_t>{padded_inside});
    // The fill still starts where the chart wrote it.
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation())
            CHECK(fill_start_tick(ts.timecode.ticks(), *ts.activation_length) == kFill.start);
}

TEST_CASE("Stage Tour: a pad chord on the fill's end takes it") {
    Song song = song_under(kStageTourRules, {{3 * kRes, Hands::RedPad},
                                            {kFill.end, Hands::RedPad},
                                            {kFill.end + 1, Hands::YellowCymbal}});
    place(song, kFill);

    CHECK(activation_ticks(song) == std::vector<int64_t>{kFill.end});
}

TEST_CASE("Stage Tour: a pad chord on the fill's start takes it when no later one is padded") {
    Song song = song_under(kStageTourRules, {{kFill.start, Hands::RedPad},
                                            {3 * kRes, Hands::KickOnly},
                                            {kFill.end, Hands::KickOnly}});
    place(song, kFill);

    CHECK(activation_ticks(song) == std::vector<int64_t>{kFill.start});
}

TEST_CASE("Stage Tour: a fill with only kick-only chords inside has no activation") {
    // Pad chords sit a tick before the start and a tick past the end, so only
    // the fill's own bounds keep them out.
    Song song = song_under(kStageTourRules, {{kFill.start - 1, Hands::RedPad},
                                            {3 * kRes, Hands::KickOnly},
                                            {kFill.end, Hands::KickOnly},
                                            {kFill.end + 1, Hands::RedPad}});
    place(song, kFill);

    CHECK(activation_ticks(song).empty());
}

TEST_CASE("Stage Tour: a song with no fills of its own gets none generated") {
    // A pad chord on every beat for sixteen measures.
    std::vector<TestChord> chords;
    for (int64_t beat = 0; beat < 16 * 4; ++beat) chords.push_back({beat * kRes, Hands::RedPad});

    // The same chords under Clone Hero's rules do get generated fills, so the
    // song is one a generator would fill.
    Song clone_hero = song_under(kCloneHeroRules, chords);
    SongTestDoor::check_activations(clone_hero, core::default_rules(), kTestFillRule);
    REQUIRE_FALSE(activation_ticks(clone_hero).empty());

    Song stage_tour = song_under(kStageTourRules, chords);
    SongTestDoor::check_activations(stage_tour, core::default_rules(), kTestFillRule);

    CHECK(activation_ticks(stage_tour).empty());
    CHECK_FALSE(stage_tour.generated_fills.has_value());
    CHECK(std::find(stage_tour.features.begin(), stage_tour.features.end(),
                    std::string(kGeneratedFillsFeature)) == stage_tour.features.end());
}
