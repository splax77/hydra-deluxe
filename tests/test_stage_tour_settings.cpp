// Stage Tour's settings file: the difficulties it takes and the install
// folder only it holds (plan 2026-12-12-stage-tour, task U3). Clone Hero's
// file keeps taking and writing exactly what it did.
#include "doctest.h"

#include <cctype>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "app/config.h"
#include "core/winstr.h"  // read_file_text
#include "parse/song.h"   // difficulty_name, kAllDifficulties
#include "scoped_game_mode.h"
#include "temp_util.h"

using hydra::Difficulty;
using hydra::difficulty_name;
using hydra::app::GameMode;
using hydra::app::Settings;
using hydra::app::SettingsFileError;

namespace {

// A temp file deleted when the scope ends, even when a REQUIRE throws.
struct TempIni {
    std::string path;
    explicit TempIni(const char* tag) : path(testtemp::temp_path(tag, ".ini")) {
        std::remove(path.c_str());
    }
    ~TempIni() { std::remove(path.c_str()); }
    TempIni(const TempIni&) = delete;
    TempIni& operator=(const TempIni&) = delete;

    void write(const std::string& text) const {
        std::ofstream f(path, std::ios::trunc);
        f << text;
    }
};

bool offered(GameMode mode, Difficulty d) {
    for (Difficulty o : hydra::app::offered_difficulties(mode))
        if (o == d) return true;
    return false;
}

}  // namespace

TEST_CASE("stage tour settings: every difficulty Stage Tour offers round-trips through its file") {
    REQUIRE(!hydra::app::offered_difficulties(GameMode::StageTour).empty());
    const TempIni ini("st_difficulty_roundtrip");
    const ScopedGameMode st(GameMode::StageTour);
    for (Difficulty d : hydra::app::offered_difficulties(GameMode::StageTour)) {
        CAPTURE(difficulty_name(d));
        Settings s;
        s.view_difficulty = difficulty_name(d);
        REQUIRE(s.save_file(ini.path, GameMode::StageTour));
        const Settings r = Settings::load_file(ini.path);
        CHECK(r.view_difficulty == difficulty_name(d));
        CHECK(r.difficulty() == d);
        CHECK(r.reading().difficulty == d);
    }
}

TEST_CASE("stage tour settings: Beginner and Expert+ load in any case, and only in Stage Tour's file") {
    const TempIni ini("st_difficulty_case");
    for (Difficulty d : {Difficulty::Beginner, Difficulty::ExpertPlus}) {
        CAPTURE(difficulty_name(d));
        // Stage Tour offers it and Clone Hero does not, the premise of the
        // checks below.
        REQUIRE(offered(GameMode::StageTour, d));
        REQUIRE(!offered(GameMode::CloneHero, d));
        // The name in upper case, so a match that is not case-blind fails.
        std::string shouted = difficulty_name(d);
        for (char& c : shouted) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        ini.write("view_difficulty=" + shouted + "\n");

        CHECK(Settings::load_file(ini.path, GameMode::StageTour).view_difficulty ==
              difficulty_name(d));
        CHECK_THROWS_AS(Settings::load_file(ini.path, GameMode::CloneHero), SettingsFileError);
    }
}

TEST_CASE("stage tour settings: Clone Hero's refusal names only Clone Hero's difficulties") {
    const TempIni ini("ch_difficulty_refusal");
    ini.write(std::string("view_difficulty=") + difficulty_name(Difficulty::ExpertPlus) + "\n");
    std::string message;
    try {
        (void)Settings::load_file(ini.path, GameMode::CloneHero);
    } catch (const SettingsFileError& e) {
        message = e.what();
    }
    REQUIRE(!message.empty());
    for (Difficulty d : hydra::kAllDifficulties) {
        CAPTURE(difficulty_name(d));
        CHECK(message.find(difficulty_name(d)) != std::string::npos);
    }
    CHECK(message.find(difficulty_name(Difficulty::Beginner)) == std::string::npos);
}

TEST_CASE("stage tour settings: a Stage Tour difficulty name reads as Expert under Clone Hero") {
    // Settings::difficulty() looks among the open mode's difficulties, so
    // Clone Hero's reading of a word it does not offer stays what it was.
    Settings s;
    s.view_difficulty = difficulty_name(Difficulty::ExpertPlus);
    {
        const ScopedGameMode ch(GameMode::CloneHero);
        CHECK(s.difficulty() == Difficulty::Expert);
    }
    const ScopedGameMode st(GameMode::StageTour);
    CHECK(s.difficulty() == Difficulty::ExpertPlus);
}

TEST_CASE("stage tour settings: the install folder round-trips through Stage Tour's file only") {
    const TempIni ini("st_folder");
    Settings s;
    // A # inside, which a folder path may hold, so a comment rule that cut
    // it would show.
    s.stage_tour_folder = "D:\\Games\\Stage #2\\Stage Tour";

    REQUIRE(s.save_file(ini.path, GameMode::StageTour));
    CHECK(Settings::load_file(ini.path, GameMode::StageTour).stage_tour_folder ==
          s.stage_tour_folder);

    // Clone Hero's file never holds it: saved under Clone Hero, the file is
    // the one a Settings without the folder writes.
    REQUIRE(s.save_file(ini.path, GameMode::CloneHero));
    const std::string with_folder = hydra::read_file_text(ini.path);
    REQUIRE(Settings{}.save_file(ini.path, GameMode::CloneHero));
    CHECK(hydra::read_file_text(ini.path) == with_folder);
}

TEST_CASE("stage tour settings: Clone Hero's file refuses the install folder's line") {
    // The line Stage Tour's own file writes, handed to Clone Hero's reader.
    const TempIni ini("ch_refuses_folder");
    Settings s;
    s.stage_tour_folder = "D:\\Stage Tour";
    REQUIRE(s.save_file(ini.path, GameMode::StageTour));
    std::vector<std::string> folder_lines;
    {
        std::ifstream f(ini.path);
        std::string line;
        while (std::getline(f, line))
            if (line.find(s.stage_tour_folder) != std::string::npos) folder_lines.push_back(line);
    }
    REQUIRE(folder_lines.size() == 1);
    ini.write(folder_lines.front() + "\n");
    CHECK_THROWS_AS(Settings::load_file(ini.path, GameMode::CloneHero), SettingsFileError);
    CHECK(Settings::load_file(ini.path, GameMode::StageTour).stage_tour_folder ==
          s.stage_tour_folder);
}

TEST_CASE("stage tour settings: the install folder is not an analysis setting") {
    // Choosing another install keys no result again: the profile, the
    // panel's change list and the reset all leave it out.
    const Settings d;
    Settings s;
    s.stage_tour_folder = "D:\\Stage Tour";
    CHECK(s.profile() == d.profile());
    CHECK(s.analysis_changes().empty());
    CHECK(s.with_analysis_defaults().stage_tour_folder == s.stage_tour_folder);
}
