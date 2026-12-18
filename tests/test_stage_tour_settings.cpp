// Stage Tour's settings file: the difficulties it takes and the install
// folder only it holds. Clone Hero's file keeps taking and writing exactly
// what it did. Also: Clone Hero's two fill settings leave a Stage Tour
// analysis alone, and stay out of Stage Tour's file.
#include "doctest.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "app/config.h"
#include "app/stagetour_song.h"  // read_stage_tour_song
#include "core/model.h"          // kDefaultEarlyFillWindowMs, kMaxEarlyFillWindowMs
#include "core/winstr.h"         // read_file_text
#include "parse/song.h"          // difficulty_name, kAllDifficulties
#include "scoped_game_mode.h"
#include "search/pather.h"         // analyze_chart
#include "song_digest.h"           // record_hash
#include "stagetour_chart_bytes.h"  // stchart, the Stage Tour song file builder
#include "temp_util.h"
#include "ui/library_parts.h"  // the settings panel's help texts and button label

using hydra::Difficulty;
using hydra::difficulty_name;
using hydra::FillDeadlineRule;
using hydra::app::GameMode;
using hydra::app::kEarlyFillWindowKey;
using hydra::app::kLegacyFillsKey;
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
        CHECK(s.save_file(ini.path, GameMode::StageTour));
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
        CHECK(offered(GameMode::StageTour, d));
        CHECK(!offered(GameMode::CloneHero, d));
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

// Stage Tour starts on its own default difficulty only when its file names
// none. A file that stores Expert, whoever wrote it, still loads as Expert,
// and its next save writes the same line back.
TEST_CASE("stage tour settings: a stored Expert line is kept, not moved to the default") {
    const ScopedGameMode st(GameMode::StageTour);
    const std::string expert = difficulty_name(Difficulty::Expert);
    // The premise: Expert is not Stage Tour's default, so a line moved to the
    // default would show.
    REQUIRE(hydra::app::default_difficulty(GameMode::StageTour) != Difficulty::Expert);
    const std::string line = "view_difficulty=" + expert;
    const TempIni ini("st_stored_expert");
    ini.write(line + "\n");

    const Settings s = Settings::load_file(ini.path, GameMode::StageTour);
    CHECK(s.view_difficulty == expert);
    CHECK(s.difficulty() == Difficulty::Expert);

    REQUIRE(s.save_file(ini.path, GameMode::StageTour));
    std::vector<std::string> difficulty_lines;
    std::ifstream f(ini.path);
    for (std::string saved; std::getline(f, saved);) {
        if (!saved.empty() && saved.back() == '\r') saved.pop_back();
        if (saved.rfind("view_difficulty=", 0) == 0) difficulty_lines.push_back(saved);
    }
    CHECK(difficulty_lines == std::vector<std::string>{line});
}

// A Stage Tour file an earlier build saved may still hold a stage_tour_folder
// line. It loads, the line changes nothing, and the next save leaves it out.
// Clone Hero's file never took the line and still refuses it.
TEST_CASE("stage tour settings: an old install folder line is skipped in Stage Tour's file only") {
    const std::string key = "stage_tour_folder";
    REQUIRE(hydra::app::is_retired_key(hydra::app::kRetiredSettingsKeys, key, GameMode::StageTour));
    const TempIni ini("st_old_folder");
    ini.write(key + "=D:\\Games\\Stage #2\\Stage Tour\n");

    Settings loaded;
    REQUIRE_NOTHROW(loaded = Settings::load_file(ini.path, GameMode::StageTour));
    REQUIRE(loaded.save_file(ini.path, GameMode::StageTour));
    const std::string saved = hydra::read_file_text(ini.path);
    REQUIRE_FALSE(saved.empty());
    CHECK(saved.find(key + "=") == std::string::npos);
    REQUIRE(Settings::defaults(GameMode::StageTour).save_file(ini.path, GameMode::StageTour));
    CHECK(hydra::read_file_text(ini.path) == saved);

    ini.write(key + "=D:\\Stage Tour\n");
    CHECK_THROWS_AS(Settings::load_file(ini.path, GameMode::CloneHero), SettingsFileError);
}

namespace {

// The two fill settings' lines as a file holds them, each off its default:
// the 1.0 fills switch on, and the early fill window at the top of its range.
std::string fill_lines() {
    const Settings d;
    REQUIRE(d.fill_rule != FillDeadlineRule::Ch10);
    REQUIRE(hydra::kMaxEarlyFillWindowMs != d.early_fill_window_ms);
    return std::string(hydra::app::kLegacyFillsKey) + "=1\n" + hydra::app::kEarlyFillWindowKey + "=" +
           std::to_string(hydra::kMaxEarlyFillWindowMs) + "\n";
}

bool holds_key(const std::string& file_text, const char* key) {
    return file_text.find(std::string(key) + "=") != std::string::npos;
}

}  // namespace

// Stage Tour has no early fill (has_early_fill), so its file neither takes nor
// writes the two fill settings. A file an earlier Hydra saved holds both lines;
// it still loads, reads the defaults, and its next save drops them.
TEST_CASE("stage tour settings: Stage Tour's file reads the fill settings' lines as defaults and drops them") {
    const TempIni ini("st_fill_keys");
    ini.write(fill_lines());
    const Settings s = Settings::load_file(ini.path, GameMode::StageTour);
    // The defaults a Stage Tour file starts from (Settings::load_file).
    const Settings d = Settings::defaults(GameMode::StageTour);
    CHECK(s.fill_rule == d.fill_rule);
    CHECK(s.early_fill_window_ms == d.early_fill_window_ms);

    REQUIRE(s.save_file(ini.path, GameMode::StageTour));
    const std::string saved = hydra::read_file_text(ini.path);
    // The premise: the save wrote the file, so a missing line is left out,
    // not lost.
    REQUIRE_FALSE(saved.empty());
    CHECK_FALSE(holds_key(saved, kLegacyFillsKey));
    CHECK_FALSE(holds_key(saved, kEarlyFillWindowKey));

    // Whatever the two fields hold, a Stage Tour save leaves them out. The
    // settings the first save wrote, with only the two fill fields changed, so
    // any difference between the two files comes from those fields.
    Settings changed = s;
    changed.fill_rule = FillDeadlineRule::Ch10;
    changed.early_fill_window_ms = hydra::kMaxEarlyFillWindowMs;
    REQUIRE(changed.fill_rule != s.fill_rule);
    REQUIRE(changed.early_fill_window_ms != s.early_fill_window_ms);
    REQUIRE(changed.save_file(ini.path, GameMode::StageTour));
    CHECK(hydra::read_file_text(ini.path) == saved);
}

// Clone Hero's file takes the same two lines and writes them back.
TEST_CASE("stage tour settings: Clone Hero's file keeps the fill settings' lines") {
    const TempIni ini("ch_fill_keys");
    ini.write(fill_lines());
    const Settings s = Settings::load_file(ini.path, GameMode::CloneHero);
    CHECK(s.fill_rule == FillDeadlineRule::Ch10);
    CHECK(s.early_fill_window_ms == hydra::kMaxEarlyFillWindowMs);

    REQUIRE(s.save_file(ini.path, GameMode::CloneHero));
    const std::string saved = hydra::read_file_text(ini.path);
    CHECK(holds_key(saved, kLegacyFillsKey));
    CHECK(holds_key(saved, kEarlyFillWindowKey));
    const Settings again = Settings::load_file(ini.path, GameMode::CloneHero);
    CHECK(again.fill_rule == FillDeadlineRule::Ch10);
    CHECK(again.early_fill_window_ms == hydra::kMaxEarlyFillWindowMs);
}

namespace {

// An Expert drum chart of 64 quarter notes with accented and ghosted notes,
// six Star Power phrases, and five fills. Each fill holds one or two chords,
// and the last of them, which carries the activation, is an accented cymbal
// or a ghosted pad: the note a passed fill's rule decides the price of in
// Clone Hero (passed_fill_note_pays_plain, core/scoring.h).
stchart::Chart fill_settings_chart() {
    constexpr int64_t q = stchart::kUsPerQuarter;
    stchart::Chart c;
    for (int beat = 0; beat < 64; ++beat) {
        stchart::Note n{beat * q, 0, 0};
        switch (beat % 4) {
            case 0: n.lanes = stchart::kSnare | stchart::kKick; break;
            case 1: n.lanes = stchart::kYellowCymbal; n.dynamics = stchart::kYellowAccent; break;
            case 2: n.lanes = stchart::kBluePad; n.dynamics = stchart::kBlueGhost; break;
            default: n.lanes = stchart::kGreenPad | stchart::kKick; break;
        }
        c.notes[3].push_back(n);
    }
    c.sp = {{2 * q, 4 * q}, {6 * q, 8 * q}, {16 * q, 18 * q},
            {26 * q, 28 * q}, {38 * q, 40 * q}, {50 * q, 52 * q}};
    c.fills = {{12 * q + q / 4, 13 * q}, {20 * q + q / 4, 22 * q}, {33 * q + q / 4, 34 * q},
               {44 * q + q / 4, 45 * q}, {57 * q + q / 4, 58 * q}};
    return c;
}

}  // namespace

// Stage Tour has no fill deadline (GameRules::fill_deadline), so Clone Hero's
// two fill settings, the 1.0 fills switch and the early fill window, must not
// change a Stage Tour analysis. The song is read and searched the way the
// batch and a click both do it (app::stage_tour_item_analyzer: the reader,
// then analyze_chart), under each switch and at both ends of the window's
// range. Only the two settings the record keeps as its own may differ.
TEST_CASE("stage tour settings: the fill switch and early fill window leave a Stage Tour analysis alone") {
    const ScopedGameMode st(GameMode::StageTour);
    const std::vector<uint8_t> file = stchart::song_file(fill_settings_chart());

    const auto analyzed = [&](FillDeadlineRule fill_rule, int window_ms) {
        Settings s;
        s.fill_rule = fill_rule;
        s.early_fill_window_ms = window_ms;
        const hydra::app::AnalysisSettings a = s.to_analysis_settings();
        hydra::Song song = hydra::app::read_stage_tour_song(file, a);
        hydra::HydraRecord record = hydra::analyze_chart(song, a);
        return std::make_pair(std::move(song), std::move(record));
    };

    const Settings defaults;
    const auto [base_song, base] = analyzed(defaults.fill_rule, defaults.early_fill_window_ms);
    // The premise of every check below: the song is Stage Tour's, it holds
    // fills, and the best path activates, so the fill rule has fills to judge.
    REQUIRE(base_song.game_rules == &hydra::kStageTourRules);
    REQUIRE(std::count_if(base_song.sequence.begin(), base_song.sequence.end(),
                          [](const hydra::SongTimestamp& ts) { return ts.has_activation(); }) >=
            2);
    REQUIRE_FALSE(base.paths.empty());
    REQUIRE_FALSE(base.best_path().all_activations().empty());

    for (const FillDeadlineRule fill_rule : {FillDeadlineRule::Ch11, FillDeadlineRule::Ch10}) {
        for (const int window_ms : {0, hydra::kMaxEarlyFillWindowMs}) {
            const bool ch10_fills = fill_rule == FillDeadlineRule::Ch10;
            CAPTURE(ch10_fills);
            CAPTURE(window_ms);
            hydra::HydraRecord record = analyzed(fill_rule, window_ms).second;
            // The record keeps the run's two settings as its own.
            CHECK(record.fill_rule == fill_rule);
            CHECK(record.early_fill_window_ms == static_cast<double>(window_ms));
            // Everything else is the same answer: with those two set back,
            // the whole engine result hashes the same (digest::record_hash).
            record.fill_rule = base.fill_rule;
            record.early_fill_window_ms = base.early_fill_window_ms;
            CHECK(hydra::digest::record_hash(record) == hydra::digest::record_hash(base));
        }
    }
}

// Stage Tour's panel shows its rows only, as Clone Hero's does. What the
// panel used to print under the Chart group about Stage Tour's two extra
// difficulties now sits in the Difficulty row's (?), after the sentence
// Clone Hero's row shows, and Clone Hero's (?) holds none of it: no name of a
// difficulty its list lacks, and nothing Stage Tour's help adds.
TEST_CASE("stage tour settings: the Difficulty help holds the extra difficulties in Stage Tour only") {
    using hydra::ui::detail::difficulty_help_text;
    const std::string clone_hero = difficulty_help_text(GameMode::CloneHero);
    CHECK(!clone_hero.empty());

    // The premise: the two names are Stage Tour's own, so Clone Hero's help
    // has no reason to hold them.
    for (Difficulty d : {Difficulty::Beginner, Difficulty::ExpertPlus}) {
        CAPTURE(difficulty_name(d));
        CHECK(offered(GameMode::StageTour, d));
        CHECK(!offered(GameMode::CloneHero, d));
        CHECK(clone_hero.find(difficulty_name(d)) == std::string::npos);
    }

    const std::string stage_tour = difficulty_help_text(GameMode::StageTour);
    CHECK(stage_tour.substr(0, clone_hero.size()) == clone_hero);
    CHECK(stage_tour.size() > clone_hero.size());
    // What Stage Tour's help adds is what Clone Hero's must not hold.
    const std::string added = stage_tour.substr(clone_hero.size());
    CHECK(clone_hero.find(added) == std::string::npos);
    CHECK(stage_tour.find(difficulty_name(Difficulty::Beginner)) != std::string::npos);
    CHECK(stage_tour.find(difficulty_name(Difficulty::ExpertPlus)) != std::string::npos);
}

// The panel's speed-range line is gone because the Song speed row's (?)
// already names both ends of Stage Tour's range.
TEST_CASE("stage tour settings: the Song speed help names both ends of Stage Tour's range") {
    const hydra::GameRules& rules = hydra::app::game_rules(GameMode::StageTour);
    const std::string help = hydra::ui::detail::song_speed_help_text(GameMode::StageTour);
    CHECK(help.find(std::to_string(rules.min_speed_percent) + "%") != std::string::npos);
    CHECK(help.find(std::to_string(rules.max_speed_percent) + "%") != std::string::npos);
}

// The settings button keeps its place on the action row while its label at
// the defaults fits there. That label is the open mode's: in Stage Tour a
// default-built Settings is not the defaults (its difficulty is Clone
// Hero's), so a label built from one would name a setting. Stage Tour runs
// first, so a label kept from the first mode it was asked in fails in Clone
// Hero.
TEST_CASE("stage tour settings: the settings button's default label is the open mode's") {
    using hydra::ui::detail::default_settings_button_label;
    using hydra::ui::detail::settings_at_defaults;
    using hydra::ui::detail::settings_button_label;
    for (GameMode mode : {GameMode::StageTour, GameMode::CloneHero}) {
        CAPTURE(static_cast<int>(mode));
        const ScopedGameMode open(mode);
        // What "Reset to defaults" leaves behind, the panel's own defaults.
        const Settings reset = Settings{}.with_analysis_defaults();
        CHECK(settings_at_defaults(reset));
        CHECK(default_settings_button_label() == settings_button_label(reset, false));
    }
    // The premise of the Stage Tour pass: a default-built Settings is not
    // Stage Tour's defaults, so the check above can tell the two apart.
    const ScopedGameMode st(GameMode::StageTour);
    CHECK(!settings_at_defaults(Settings{}));
    CHECK(settings_button_label(Settings{}, false) != default_settings_button_label());
}
