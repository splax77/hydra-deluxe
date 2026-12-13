// The display owners in src/app/display_format (a percentage and the
// Preview's clock) and the number-formatting owners in src/core/model.h
// (thousands commas, counted nouns, whole milliseconds). D48 settled the
// rounding and plural rules.

#include "doctest.h"

#include <string>

#include "app/display_format.h"
#include "core/game_rules.h"  // kCloneHeroRules, kStageTourRules
#include "core/model.h"

using hydra::app::clock_str;
using hydra::app::format_percent;
using hydra::counted;
using hydra::format_ms_whole;
using hydra::group_thousands;
using hydra::has_have;

TEST_CASE("star_factor_hint: says without the solo bonus only where the game's average multiplier counts solo points and the chart has a solo") {
    const std::string plain =
        "The average multiplier a path needs for this many stars. The cutoff is the Base score times this factor.";
    const std::string without_solo =
        "The average multiplier without the solo bonus a path needs for this many stars. The cutoff is the "
        "Base score times this factor.";
    // Stage Tour's results screen counts solo points in its average multiplier
    // and its stars leave them out, so a chart with a solo needs the words.
    CHECK(hydra::app::star_factor_hint(hydra::kStageTourRules, 16900) == without_solo);
    CHECK(hydra::app::star_factor_hint(hydra::kStageTourRules, 0) == plain);
    // Clone Hero's average multiplier already leaves solo points out.
    CHECK(hydra::app::star_factor_hint(hydra::kCloneHeroRules, 16900) == plain);
    CHECK(hydra::app::star_factor_hint(hydra::kCloneHeroRules, 0) == plain);
}

TEST_CASE("format_percent: nearest at the asked decimals") {
    // 12 of 453 is 2.65%, so the nearest whole percent is 3, not 2.
    CHECK(format_percent(12, 453, 0) == "3%");
    CHECK(format_percent(999, 1000, 0) == "100%");
    // A score 10 points short of optimal, as the leaderboard page shows it.
    CHECK(format_percent(198010, 198020, 2) == "99.99%");
    CHECK(format_percent(198020, 198020, 2) == "100.00%");
}

TEST_CASE("clock_str: the total rounds to whole ms before it splits") {
    // 0.4 ms before the minute rounds up to the minute, never to 0:60.000.
    CHECK(clock_str(59999.6) == "1:00.000");
    // The values "build_time_box: timestamp, measure, tempo" pins through the
    // time box.
    CHECK(clock_str(1300.0) == "0:01.300");
    CHECK(clock_str(64000.0) == "1:04.000");
    CHECK(clock_str(0.0) == "0:00.000");
}

// D48 Q12: counts take commas from 1,000. The checks sit on each digit
// boundary: no comma below 1,000, the first at 1,000, a second at 1,000,000,
// and none in front of a group of exactly three digits.
TEST_CASE("group_thousands: a comma every three digits, minus first") {
    CHECK(group_thousands(0) == "0");
    CHECK(group_thousands(999) == "999");
    CHECK(group_thousands(1000) == "1,000");
    CHECK(group_thousands(228710) == "228,710");
    CHECK(group_thousands(1234567) == "1,234,567");
    // The input is a signed int64_t, so the sign branch has to hold on its
    // own: the minus goes first and is not counted as a digit, so a negative
    // never reads "-,234,567".
    CHECK(group_thousands(-1234567) == "-1,234,567");
}

// D48 Q12: one rule everywhere. Caps 1 and 1000 are the plan's examples.
TEST_CASE("counted: singular at 1, commas from 1,000") {
    CHECK(counted(1, "bar", "bars") == "1 bar");
    CHECK(counted(2, "bar", "bars") == "2 bars");
    CHECK(counted(1000, "bar", "bars") == "1,000 bars");
    CHECK(std::string(has_have(1)) == "has");
    CHECK(std::string(has_have(2)) == "have");
}

// D48 Q2: whole-ms text rounds to nearest. No exact half is pinned.
TEST_CASE("format_ms_whole: nearest whole millisecond with the unit") {
    CHECK(format_ms_whole(12.4) == "12 ms");
    CHECK(format_ms_whole(12.6) == "13 ms");
    CHECK(format_ms_whole(12.25) == "12 ms");
    CHECK(format_ms_whole(163.0) == "163 ms");
}
