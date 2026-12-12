// Unit tests for core/game_rules: Clone Hero's instance is today's rules,
// moved from their owners, and a Song read with no game named carries it.

#include "doctest.h"

#include <cstdint>

#include "core/game_rules.h"
#include "core/model.h"
#include "core/song.h"
#include "core/stars.h"

using namespace hydra;

// Each Clone Hero field holds the value its owner holds today, read from that
// owner by name, so every owner that later reads the field returns what it
// returns now.
TEST_CASE("game rules: Clone Hero's instance holds today's values") {
    const GameRules& ch = kCloneHeroRules;

    SUBCASE("note value: the cymbal bonus and what a ghost or accent pays") {
        CHECK(ch.cymbal_bonus_points == kCymbalBonusPoints);
        // ChordNote::basescore doubles a ghost or accent note.
        CHECK(ch.dynamics_pay == DynamicsPay::Doubled);
    }

    SUBCASE("a chord refuses a second note of one colour") {
        // Chord::add_note throws on a second note in one colour's slot.
        CHECK(ch.same_colour_notes == SameColourNotes::Refused);
    }

    SUBCASE("stars: the same multiplier table, not a copy of it") {
        CHECK(ch.star_multipliers == kStarMultipliers.data());
        CHECK(ch.star_count == kMaxStars);
    }

    SUBCASE("song speed limits") {
        CHECK(ch.min_speed_percent == kMinSpeedPercent);
        CHECK(ch.max_speed_percent == kMaxSpeedPercent);
    }

    SUBCASE("fills: the deadline, where fills come from and where they land") {
        // The engine refuses an activation by the deadline of the run's
        // FillDeadlineRule (fill_refuses).
        CHECK(ch.fill_deadline == FillDeadline::ByFillRule);
        // Song::check_activations generates fills for a chart with none.
        CHECK(ch.fill_source == FillSource::ChartOrGenerated);
        // place_authored_fills lands a fill on the nearest chord (chords_around).
        CHECK(ch.fill_landing == FillLanding::NearestChord);
    }

    SUBCASE("hit window: per note from its neighbours, with no speed term") {
        // window_side_ms works each note's side out from its gaps, so there
        // is no fixed side.
        CHECK_FALSE(ch.fixed_window_side_ms.has_value());
        CHECK(ch.window_speed_scale == WindowSpeedScale::None);
    }
}

TEST_CASE("game rules: the two instances are two games") {
    // Stage Tour's instance is its own object, so a song read under it can be
    // told from a Clone Hero song by the instance it carries.
    CHECK(&kStageTourRules != &kCloneHeroRules);
}

TEST_CASE("game rules: a song read with no game named carries Clone Hero's") {
    // Any resolution: the rules a song carries do not depend on it.
    const int64_t any_resolution = 192;
    const Song song(any_resolution);
    REQUIRE(song.game_rules != nullptr);
    CHECK(song.game_rules == &kCloneHeroRules);

    // A copy carries the same instance, not a copy of the table.
    const Song copied = song;
    CHECK(copied.game_rules == &kCloneHeroRules);
}
