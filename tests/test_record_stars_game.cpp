// A saved result's star count is counted under the song's own game: a Stage
// Tour song's under Stage Tour's star table, a Clone Hero song's under Clone
// Hero's. The record carries the game from the analysis (HydraRecord::
// game_rules, set by analyze_chart), and store::record_of counts the stars.
//
// Each chart here is one where the two games' tables give the best path a
// different count, so a record counted under the wrong game fails the check.
// The test asks the two counts of path_stars and requires them to differ
// before it checks which one was stored.

#include "doctest.h"

#include <cstdint>
#include <optional>
#include <string>

#include "app/config.h"        // Settings
#include "chart_text.h"        // testchart::chart_text, section, line
#include "core/game_rules.h"   // kCloneHeroRules, kStageTourRules
#include "core/stars.h"        // path_stars
#include "load_util.h"         // load_songtext_chart
#include "parse/stagetour_chart.h"
#include "search/pather.h"     // analyze_chart
#include "stagetour_install.h" // snare_song_file
#include "store/record_store.h"

namespace {

using hydra::HydraRecord;
using hydra::kCloneHeroRules;
using hydra::kStageTourRules;
using hydra::Path;
using hydra::path_stars;

// The star count the store saves for `record`: prepare_record, the one way an
// analysis becomes a saved record, under the profile of the settings it ran
// under.
std::optional<int> saved_stars(const hydra::app::Settings& settings, const HydraRecord& record) {
    return hydra::store::prepare_record(hydra::store::ChartHash::from_digest_hex("song"),
                                        settings.profile(), record)
        .record.stars;
}

// A Clone Hero drum chart with the notes of stinstall::snare_song_file: a
// snare every quarter note for 16 measures, with Star Power phrases over
// beats 8 to 11 and 24 to 27.
std::string snare_chart_text() {
    constexpr int64_t kResolution = 192;  // ticks per quarter note
    std::string lines;
    for (int beat = 0; beat < 64; ++beat) {
        const int64_t tick = beat * kResolution;
        if (beat == 8 || beat == 24) lines += testchart::line(tick, "S 2 " + std::to_string(4 * kResolution));
        lines += testchart::line(tick, "N 1 0");
    }
    return testchart::chart_text(testchart::section("ExpertDrums", lines), kResolution);
}

}  // namespace

TEST_CASE("a saved Stage Tour result stores the stars Stage Tour's table gives its best path") {
    const hydra::app::Settings settings{};
    const hydra::Song song =
        hydra::stagetour::read_stagetour_chart(stinstall::snare_song_file(), settings.reading(), settings.rules,
                                               settings.fill_rule)
            .song;
    REQUIRE(song.game_rules == &kStageTourRules);
    const HydraRecord record = hydra::analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(record.paths.empty());
    const Path& best = record.best_path();

    // The chart is one where the two games' counts differ.
    const int stage_tour = path_stars(best, kStageTourRules);
    REQUIRE(stage_tour != path_stars(best, kCloneHeroRules));

    CHECK(saved_stars(settings, record) == stage_tour);
    // The library's row reads the same count.
    CHECK(hydra::store::record_of(hydra::store::ChartHash::from_digest_hex("song"), record)
              .summary()
              .stars == stage_tour);
}

TEST_CASE("a saved Clone Hero result stores the stars Clone Hero's table gives its best path") {
    const hydra::app::Settings settings{};
    const hydra::Song song = hydra::load_songtext_chart(snare_chart_text());
    REQUIRE(song.game_rules == &kCloneHeroRules);
    const HydraRecord record = hydra::analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(record.paths.empty());
    const Path& best = record.best_path();

    // The chart is one where the two games' counts differ.
    const int clone_hero = path_stars(best, kCloneHeroRules);
    REQUIRE(clone_hero != path_stars(best, kStageTourRules));

    CHECK(saved_stars(settings, record) == clone_hero);
    CHECK(hydra::store::record_of(hydra::store::ChartHash::from_digest_hex("song"), record)
              .summary()
              .stars == clone_hero);
}
