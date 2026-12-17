// Unit tests for core/game_rules: Clone Hero's instance is today's rules,
// moved from their owners, a Song read with no game named carries it, and
// each asker beside the table agrees with the engine owner it speaks for.

#include "doctest.h"

#include <cstdint>
#include <optional>

#include "core/game_rules.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/song.h"
#include "core/stars.h"
#include "multiplier_combos.h"

using namespace hydra;

namespace {

// The two tables, so each asker case asks both.
const GameRules* const kBothGames[] = {&kCloneHeroRules, &kStageTourRules};

}  // namespace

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

    SUBCASE("stars: an icon for every star, and no gold tier") {
        CHECK(ch.star_icons == ch.star_count);
        CHECK_FALSE(has_gold_stars(ch));
        for (int stars = 0; stars <= ch.star_count; ++stars) {
            CAPTURE(stars);
            CHECK_FALSE(is_gold_star_count(stars, ch));
        }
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

TEST_CASE("game rules: Stage Tour's highest star count is its gold tier, not a sixth star") {
    const GameRules& st = kStageTourRules;
    CHECK(has_gold_stars(st));
    CHECK(is_gold_star_count(st.star_count, st));
    // Every count below it is a plain one, so the row fills before it turns.
    for (int stars = 0; stars < st.star_count; ++stars) {
        CAPTURE(stars);
        CHECK_FALSE(is_gold_star_count(stars, st));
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

// Each asker below is checked against the engine owner whose branch it names,
// under both tables, so an asker that reads the wrong field or answers the
// other way round disagrees with the owner for one of the two games.

TEST_CASE("game rules: has_per_note_window says whether window_side_ms reads the neighbours") {
    for (const GameRules* game : kBothGames) {
        CAPTURE(game->game_name);
        // A note with no neighbour and one with neighbours close on both
        // sides. A window worked out per note gives them different sides; a
        // fixed one gives both the same.
        const double close_gap_ms = 2.0 * kWindowFrontMs;
        const double lone = window_side_ms(std::nullopt, std::nullopt, *game);
        const double crowded = window_side_ms(close_gap_ms, close_gap_ms, *game);
        CHECK(has_per_note_window(*game) == (lone != crowded));
    }
}

TEST_CASE("game rules: dynamics_change_pay says whether ChordNote::basescore pays a mark") {
    for (const GameRules* game : kBothGames) {
        CAPTURE(game->game_name);
        for (NoteDynamicType mark : {NoteDynamicType::Ghost, NoteDynamicType::Accent}) {
            Chord chord(*game);
            ChordNote& note = chord.add_note(NoteColor::Red);
            note.dynamictype = mark;
            // plain_basescore is the same note's price with no mark on it.
            CHECK(dynamics_change_pay(*game) ==
                  (note.basescore(*game) != note.plain_basescore(*game)));
        }
    }
}

TEST_CASE("game rules: can_have_multiplier_squeeze agrees with MultSqueeze::applies") {
    // Every Stage Tour gem pays the same (docs/stage-tour/README.md, section
    // 4, "Notes"), so only Clone Hero can have a multiplier squeeze.
    CHECK(can_have_multiplier_squeeze(kCloneHeroRules));
    CHECK_FALSE(can_have_multiplier_squeeze(kStageTourRules));

    // A pad and a cymbal of another colour in one chord, under each table, at
    // every combo up to the top multiplier: the engine finds a squeeze in it
    // exactly when the asker says the game can have one.
    for (const GameRules* game : kBothGames) {
        CAPTURE(game->game_name);
        Chord chord(*game);
        chord.add_note(NoteColor::Yellow);
        set_lane_flag(chord.add_note(NoteColor::Blue));
        CHECK(chord.count() == 2);

        bool engine_squeezes = false;
        for (int combo : test::combos_through_top_multiplier())
            if (MultSqueeze::applies(chord, combo)) engine_squeezes = true;
        CHECK(can_have_multiplier_squeeze(*game) == engine_squeezes);
    }
}
