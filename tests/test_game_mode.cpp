// The two game modes' own files: Stage Tour's database and settings never
// touch Clone Hero's, and the reverse (plan 2026-12-12-stage-tour, GC2 and
// GC3). Also the speed limits each mode's settings are held to, the database
// sentences, and the record key's difficulty part.
#include "doctest.h"

#include <climits>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <set>
#include <string>

#include "app/config.h"
#include "app/user_messages.h"  // plain_error
#include "core/error_kind.h"
#include "core/game_rules.h"
#include "core/model.h"   // kNormalSpeedPercent
#include "core/winstr.h"  // read_file_text, parent_folder
#include "parse/song.h"   // kAllDifficulties
#include "scratch_paths.h"
#include "temp_util.h"

using hydra::GameRules;
using hydra::kCloneHeroRules;
using hydra::kNormalSpeedPercent;
using hydra::kStageTourRules;
using hydra::app::GameMode;
using hydra::app::Settings;

namespace {

// Opens `mode` for one test and puts the earlier mode back when the scope
// ends, even when a REQUIRE throws.
struct ScopedGameMode {
    GameMode previous;
    explicit ScopedGameMode(GameMode mode) : previous(hydra::app::game_mode()) {
        hydra::app::set_game_mode(mode);
    }
    ~ScopedGameMode() { hydra::app::set_game_mode(previous); }
    ScopedGameMode(const ScopedGameMode&) = delete;
    ScopedGameMode& operator=(const ScopedGameMode&) = delete;
};

// Clone Hero's scratch files (ScratchPaths) plus Stage Tour's own, deleted
// before and after.
struct BothModesScratch {
    std::string st_ini;
    std::string st_db;
    ScratchPaths ch;
    ScopedPathOverrides st;

    explicit BothModesScratch(const std::string& tag)
        : st_ini(testtemp::temp_path(tag + "_st", ".ini")),
          st_db(testtemp::temp_path(tag + "_st", ".db")),
          ch(tag),
          st([this](hydra::app::PathOverrides& o) {
              o.stagetour_ini_path = st_ini;
              o.stagetour_db_path = st_db;
          }) {
        remove_files();
    }
    ~BothModesScratch() { remove_files(); }

    BothModesScratch(const BothModesScratch&) = delete;
    BothModesScratch& operator=(const BothModesScratch&) = delete;

private:
    void remove_files() const {
        std::remove(st_ini.c_str());
        std::remove(st_db.c_str());
    }
};

std::string file_bytes(const std::string& path) { return hydra::read_file_text(path); }

std::string file_name(const std::string& path) {
    return std::filesystem::u8path(path).filename().u8string();
}

}  // namespace

TEST_CASE("game mode: Stage Tour's database is hydra_stagetour.db beside Clone Hero's") {
    // No override for either mode, so both paths are the real ones beside the
    // exe; nothing is opened.
    ScopedPathOverrides real([](hydra::app::PathOverrides& o) {
        o.db_path.clear();
        o.stagetour_db_path.clear();
    });
    const ScopedGameMode st(GameMode::StageTour);
    const std::string st_path = hydra::app::db_path();
    // The name the user's mockup shows for Stage Tour's database (GC2).
    CHECK(file_name(st_path) == "hydra_stagetour.db");
    const std::string ch_path = hydra::app::db_path(GameMode::CloneHero);
    CHECK(file_name(ch_path) == "hydra.db");
    CHECK(hydra::parent_folder(st_path) == hydra::parent_folder(ch_path));

    hydra::app::set_game_mode(GameMode::CloneHero);
    CHECK(hydra::app::db_path() == ch_path);
}

TEST_CASE("game mode: the open mode starts as Clone Hero") {
    // Every caller that never sets a mode keeps today's files.
    CHECK(hydra::app::game_mode() == GameMode::CloneHero);
}

TEST_CASE("game mode: saving Stage Tour's settings leaves Clone Hero's file as it was") {
    BothModesScratch files("mode_st_save");

    Settings ch;
    ch.speed_percent = kCloneHeroRules.max_speed_percent;  // a speed Stage Tour can't hold
    REQUIRE(ch.save());  // the open mode is Clone Hero
    const std::string ch_before = file_bytes(files.ch.ini);
    REQUIRE(!ch_before.empty());

    {
        const ScopedGameMode st(GameMode::StageTour);
        Settings stage = Settings::load();
        // Stage Tour's file does not exist yet, so its settings are the
        // defaults, not Clone Hero's saved speed.
        CHECK(stage.speed_percent == Settings().speed_percent);
        stage.speed_percent = kStageTourRules.max_speed_percent;
        REQUIRE(stage.save());
        CHECK(Settings::load().speed_percent == kStageTourRules.max_speed_percent);
    }

    CHECK(file_bytes(files.ch.ini) == ch_before);
    CHECK(Settings::load().speed_percent == kCloneHeroRules.max_speed_percent);
}

TEST_CASE("game mode: saving Clone Hero's settings leaves Stage Tour's file as it was") {
    BothModesScratch files("mode_ch_save");

    std::string st_before;
    {
        const ScopedGameMode st(GameMode::StageTour);
        Settings stage;
        stage.speed_percent = kStageTourRules.min_speed_percent;
        REQUIRE(stage.save());
        st_before = file_bytes(files.st_ini);
        REQUIRE(!st_before.empty());
    }

    Settings ch = Settings::load();
    ch.speed_percent = kCloneHeroRules.min_speed_percent;
    REQUIRE(ch.save());

    CHECK(file_bytes(files.st_ini) == st_before);
    const ScopedGameMode st(GameMode::StageTour);
    CHECK(Settings::load().speed_percent == kStageTourRules.min_speed_percent);
}

TEST_CASE("game mode: each mode's song speed is held to its own game's limits") {
    for (GameMode mode : {GameMode::CloneHero, GameMode::StageTour}) {
        const GameRules& rules = hydra::app::game_rules(mode);
        CHECK(Settings::clamp(&Settings::speed_percent, INT_MAX, mode) == rules.max_speed_percent);
        CHECK(Settings::clamp(&Settings::speed_percent, INT_MIN, mode) == rules.min_speed_percent);
    }
    CHECK(&hydra::app::game_rules(GameMode::CloneHero) == &kCloneHeroRules);
    CHECK(&hydra::app::game_rules(GameMode::StageTour) == &kStageTourRules);

    // One file read under each mode: a speed past Stage Tour's top lands on
    // Stage Tour's top only when the file is Stage Tour's.
    const std::string path = testtemp::temp_path("mode_speed_file", ".ini");
    {
        Settings s;
        s.speed_percent = kCloneHeroRules.max_speed_percent;
        REQUIRE(s.save_file(path));
    }
    CHECK(Settings::load_file(path, GameMode::CloneHero).speed_percent ==
          kCloneHeroRules.max_speed_percent);
    CHECK(Settings::load_file(path, GameMode::StageTour).speed_percent ==
          kStageTourRules.max_speed_percent);
    // With no mode named, the open mode's limits apply.
    {
        const ScopedGameMode st(GameMode::StageTour);
        CHECK(Settings::load_file(path).speed_percent == kStageTourRules.max_speed_percent);
        CHECK(Settings::clamp(&Settings::speed_percent, INT_MAX) == kStageTourRules.max_speed_percent);
    }
    std::remove(path.c_str());
}

TEST_CASE("game mode: the database sentences name the open mode's file") {
    const std::string st_name(hydra::app::database_file_name(GameMode::StageTour));
    const std::string ch_name(hydra::app::database_file_name(GameMode::CloneHero));
    for (hydra::ErrorKind kind : {hydra::ErrorKind::DatabaseWrite, hydra::ErrorKind::DatabaseUpgrade,
                                  hydra::ErrorKind::OldLibrarySetAsideFailed}) {
        const hydra::KindedError e(kind, "Access is denied.");
        INFO("kind ", static_cast<int>(kind));
        const std::string in_ch = hydra::app::plain_error(e);
        CHECK(in_ch.find("using " + ch_name) != std::string::npos ||
              in_ch.find("(" + ch_name + ")") != std::string::npos);
        const ScopedGameMode st(GameMode::StageTour);
        const std::string in_st = hydra::app::plain_error(e);
        CHECK(in_st.find(st_name) != std::string::npos);
        CHECK(in_st.find(ch_name) == std::string::npos);
    }
}

TEST_CASE("game mode: every difficulty is filed under its own record key") {
    // Stage Tour's Beginner plays Easy's notes and Expert+ plays Expert's
    // (docs/stage-tour/README.md, section 2), so a key that named only the
    // notes would file two difficulties' results as one. The key names the
    // difficulty itself: every difficulty there is gives a different key.
    for (bool prodrums : {true, false}) {
        for (bool bass2x : {true, false}) {
            std::set<std::string> keys;
            for (hydra::Difficulty d : hydra::kAllDifficulties)
                keys.insert(hydra::app::chartmode_key(
                    hydra::ChartReading{d, prodrums, bass2x, false, kNormalSpeedPercent}));
            CHECK(keys.size() == std::size(hydra::kAllDifficulties));
        }
    }
}
