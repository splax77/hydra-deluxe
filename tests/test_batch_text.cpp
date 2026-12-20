// The batch strip's and confirm's text helpers: counts with real plurals and
// thousands grouping, durations, the settings lines the confirm lists and the
// groups the settings sit in.
// Also hydra_batch's choice of which charts a run reads.

#include "doctest.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"  // batch_cant_analyze_text
#include "app/config.h"
#include "app/display_format.h"  // format_duration, time_left_text
#include "app/report.h"  // timing_step_text
#include "cli/batch_scope.h"
#include "core/model.h"  // counted, format_ms_whole, fill_refuses, is_e0
#include "core/fill_rule.h"  // FillDeadlineRule
#include "core/strutil.h"  // starts_with
#include "parse/song.h"  // difficulty_name
#include "scoped_game_mode.h"
#include "search/graph.h"  // fill_rule_name
#include "ui/library_parts.h"

using hydra::counted;
using hydra::app::Settings;
using namespace hydra::ui::detail;

// One, two and a thousand are tests/test_display_format.cpp's; zero is the
// case only this file states.
TEST_CASE("batch text: a count of zero takes the plural noun") {
    CHECK(counted(0, "chart", "charts") == "0 charts");
}

// The user's answer 6 (2026-10-15): the confirm's dim line for the rows in
// scope that can't be analyzed, counted like the confirm's other counts.
TEST_CASE("batch text: the confirm's can't-analyze line") {
    CHECK(hydra::app::batch_cant_analyze_text(59) ==
          "59 of these can't be analyzed. Check the box to try them again.");
    CHECK(hydra::app::batch_cant_analyze_text(1) ==
          "1 of these can't be analyzed. Check the box to try them again.");
    CHECK(hydra::app::batch_cant_analyze_text(12345) ==
          "12,345 of these can't be analyzed. Check the box to try them again.");
}

TEST_CASE("batch text: durations read m:ss under an hour and h:mm:ss over it") {
    CHECK(hydra::app::format_duration(0.0) == "0:00");
    CHECK(hydra::app::format_duration(12 * 60 + 3) == "12:03");
    CHECK(hydra::app::format_duration(3600 + 2 * 60 + 5) == "1:02:05");
    CHECK(hydra::app::format_duration(-3.0) == "0:00");
    // Rounds to the nearest second: a half second rounds up, so 59.5 s reads
    // a whole minute and 59.49 s does not.
    CHECK(hydra::app::format_duration(59.5) == "1:00");
    CHECK(hydra::app::format_duration(59.49) == "0:59");
}

TEST_CASE("batch text: time left reads about m:ss left") {
    CHECK(hydra::app::time_left_text(60 + 30) == "about 1:30 left");
}

TEST_CASE("batch text: the confirm lists the settings a batch runs with") {
    Settings s;  // Expert, Pro Drums, 2x Bass, cap 4, 4 scores, 10 ms
    BatchSettingsSummary d = batch_settings_summary(s);
    CHECK(d.difficulty == "Expert \xC2\xB7 Pro Drums \xC2\xB7 2x Bass");
    CHECK(d.sp_cap == "4 bars (Clone Hero's rule)");
    CHECK(d.score_range == "4 scores");
    CHECK(d.path_limit == "10 ms");

    s.view_difficulty = "Hard";  // 2x Bass (still on) applies at Hard too (D20)
    s.view_prodrums = false;
    s.sp_cap = 1;
    s.depth_mode = hydra::DepthMode::Points;
    s.depth_value = 2000;
    s.mslimit_enabled = false;
    d = batch_settings_summary(s);
    CHECK(d.difficulty == "Hard \xC2\xB7 2x Bass");
    CHECK(d.sp_cap == "1 bar (a what-if)");
    CHECK(d.score_range == "2,000 points");
    CHECK(d.path_limit == "off");
}

// The settings column's three groups, each setting stated where the column
// draws it: the chart, the game's rules, the paths kept.
TEST_CASE("settings groups: each panel setting sits in its group") {
    using hydra::app::AnalysisSetting;
    CHECK(setting_group(AnalysisSetting::Difficulty) == SettingGroup::Chart);
    CHECK(setting_group(AnalysisSetting::ProDrums) == SettingGroup::Chart);
    CHECK(setting_group(AnalysisSetting::Bass2x) == SettingGroup::Chart);
    CHECK(setting_group(AnalysisSetting::NoteShuffle) == SettingGroup::Chart);
    CHECK(setting_group(AnalysisSetting::SpCap) == SettingGroup::Rules);
    CHECK(setting_group(AnalysisSetting::Fills) == SettingGroup::Rules);
    CHECK(setting_group(AnalysisSetting::EarlyFillWindow) == SettingGroup::Rules);
    CHECK(setting_group(AnalysisSetting::SongSpeed) == SettingGroup::Rules);
    CHECK(setting_group(AnalysisSetting::ScoreRange) == SettingGroup::PathsKept);
    CHECK(setting_group(AnalysisSetting::PathLimit) == SettingGroup::PathsKept);
    CHECK(setting_group(AnalysisSetting::SafePaths) == SettingGroup::PathsKept);
}

// The panel's order keeps each group's rows together: walking it, the group
// never goes back to one it has left.
TEST_CASE("settings groups: the panel's order never splits a group") {
    const hydra::app::AnalysisField* previous = nullptr;
    for (const hydra::app::AnalysisField& field : hydra::app::kAnalysisFields) {
        if (previous) {
            INFO(static_cast<int>(previous->setting) << " then " << static_cast<int>(field.setting));
            CHECK(static_cast<int>(setting_group(previous->setting)) <=
                  static_cast<int>(setting_group(field.setting)));
        }
        previous = &field;
    }
}

// The confirm's lines in each game: which settings get a line and in what
// order, each line's name and value, and the groups they sit under.
TEST_CASE("batch confirm: the lines in each game, in order, under their groups") {
    using hydra::app::AnalysisSetting;
    using hydra::app::GameMode;
    const Settings s;
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        INFO("Stage Tour: " << (game == GameMode::StageTour));
        const bool early_fills = hydra::has_early_fill(hydra::app::game_rules(game));
        // The box's lines: Difficulty, the cap in every game, the two fill
        // lines only in a game with an early fill, then the rest.
        std::vector<AnalysisSetting> expected{AnalysisSetting::Difficulty, AnalysisSetting::SpCap};
        if (early_fills) {
            expected.push_back(AnalysisSetting::Fills);
            expected.push_back(AnalysisSetting::EarlyFillWindow);
        }
        for (const AnalysisSetting rest : {AnalysisSetting::SongSpeed, AnalysisSetting::ScoreRange,
                                           AnalysisSetting::PathLimit, AnalysisSetting::SafePaths})
            expected.push_back(rest);

        const std::vector<BatchConfirmLine> lines = batch_confirm_lines(s, game);
        const std::vector<std::string> names = batch_confirm_names(game);
        // The value each line must show, read from the owners the summary
        // wraps (describe_settings, cap_value_text, fill_rule_name), never
        // from the summary's own fields, so a line given another setting's
        // value fails here. Difficulty's line is checked on its own words
        // below.
        const hydra::app::SettingsText values = hydra::app::describe_settings(s.to_analysis_settings(game));
        const std::vector<std::pair<AnalysisSetting, std::string>> owner_values{
            {AnalysisSetting::SpCap, hydra::app::cap_value_text(s.sp_cap, game)},
            {AnalysisSetting::Fills, hydra::fill_rule_name(s.fill_rule, hydra::FillRuleNameStyle::Long)},
            {AnalysisSetting::EarlyFillWindow, values.early_fill},
            {AnalysisSetting::SongSpeed, values.speed},
            {AnalysisSetting::ScoreRange, values.depth},
            {AnalysisSetting::PathLimit, values.timing},
            {AnalysisSetting::SafePaths, values.safe_paths},
        };
        const std::string difficulty = hydra::difficulty_name(s.difficulty(game));
        REQUIRE(lines.size() == expected.size());
        REQUIRE(names.size() == lines.size());
        std::vector<std::string> shown;
        for (size_t i = 0; i < lines.size(); ++i) {
            INFO(lines[i].name << ": " << lines[i].value);
            CHECK(lines[i].setting == expected[i]);
            CHECK(lines[i].name == names[i]);
            CHECK(lines[i].name == batch_confirm_name(lines[i].setting, game));
            // The confirm names a line as the column names its setting, but
            // for the fill rule's line.
            if (lines[i].setting != AnalysisSetting::Fills)
                CHECK(lines[i].name == setting_name(lines[i].setting, game));
            if (lines[i].setting == AnalysisSetting::Difficulty) {
                // The Difficulty line starts with the game's difficulty; its
                // switches follow it ("the confirm lists the settings a
                // batch runs with", above, checks their words).
                CHECK(hydra::starts_with(lines[i].value, difficulty));
            } else {
                const auto owner = std::find_if(
                    owner_values.begin(), owner_values.end(),
                    [&](const std::pair<AnalysisSetting, std::string>& v) { return v.first == lines[i].setting; });
                REQUIRE(owner != owner_values.end());
                CHECK(lines[i].value == owner->second);
            }
            shown.push_back(lines[i].value);
            if (i > 0)
                CHECK(static_cast<int>(setting_group(lines[i - 1].setting)) <=
                      static_cast<int>(setting_group(lines[i].setting)));
        }
        // At these settings no two lines show the same value, so the value
        // checks above can tell a line given another line's value.
        std::sort(shown.begin(), shown.end());
        CHECK(std::adjacent_find(shown.begin(), shown.end()) == shown.end());
        // The fill rule and the early fill window have a line exactly where
        // the game has an early fill.
        const auto count = [&lines](AnalysisSetting setting) {
            return std::count_if(lines.begin(), lines.end(),
                                 [setting](const BatchConfirmLine& l) { return l.setting == setting; });
        };
        CHECK(count(AnalysisSetting::Fills) == (early_fills ? 1 : 0));
        CHECK(count(AnalysisSetting::EarlyFillWindow) == (early_fills ? 1 : 0));
        // The cap has one line in every game; the loop above checks its name.
        CHECK(count(AnalysisSetting::SpCap) == 1);
    }
    // A setting named on another setting's line sits in that line's group, so
    // the Difficulty line's switches stay under the Chart heading.
    for (const hydra::app::AnalysisField& f : hydra::app::kAnalysisFields)
        CHECK(setting_group(batch_confirm_line_of(f.setting)) == setting_group(f.setting));
    CHECK(batch_confirm_line_of(AnalysisSetting::ProDrums) == AnalysisSetting::Difficulty);
    CHECK(batch_confirm_line_of(AnalysisSetting::Bass2x) == AnalysisSetting::Difficulty);
    CHECK(batch_confirm_line_of(AnalysisSetting::NoteShuffle) == AnalysisSetting::Difficulty);
}

TEST_CASE("settings button: lists only the settings that differ from the defaults") {
    Settings s;
    CHECK(settings_changes_summary(s) == "defaults");
    CHECK(settings_button_label(s, false) == "Analysis settings: defaults");
    CHECK(settings_button_label(s, true) == "Analysis settings: defaults (locked)");

    // Each setting on its own gives that setting's one phrase.
    {
        Settings t;
        t.view_difficulty = "Hard";
        CHECK(settings_changes_summary(t) == "Hard");
    }
    {
        Settings t;
        t.view_prodrums = false;
        CHECK(settings_changes_summary(t) == "Pro Drums off");
    }
    {
        Settings t;
        t.view_bass2x = false;
        CHECK(settings_changes_summary(t) == "2x Bass off");
    }
    {
        Settings t;
        t.view_noteshuffle = true;
        CHECK(settings_changes_summary(t) == "Note Shuffle");
    }
    {
        Settings t;
        t.sp_cap = 5;
        CHECK(settings_changes_summary(t) == "SP cap 5 bars");
        t.sp_cap = 1;
        CHECK(settings_changes_summary(t) == "SP cap 1 bar");
    }
    {
        Settings t;
        t.fill_rule = hydra::FillDeadlineRule::Ch10;
        CHECK(settings_changes_summary(t) == "1.0 rules");
    }
    {
        Settings t;
        t.depth_value = 100;
        t.depth_mode = hydra::DepthMode::Points;
        CHECK(settings_changes_summary(t) == "Score range 100 points");
        t.depth_value = 4;  // the unit alone differs
        CHECK(settings_changes_summary(t) == "Score range 4 points");
        t.depth_mode = hydra::DepthMode::Scores;
        t.depth_value = 2000;  // the number alone differs
        CHECK(settings_changes_summary(t) == "Score range 2,000 scores");
    }
    {
        Settings t;
        t.mslimit_value = 20;
        CHECK(settings_changes_summary(t) == "Path limit 20 ms");
        t.mslimit_enabled = false;
        CHECK(settings_changes_summary(t) == "Path limit off");
        t.mslimit_value = 10;  // the tick alone differs
        CHECK(settings_changes_summary(t) == "Path limit off");
    }

    // Several at once keep the table's order.
    s.mslimit_value = 20;
    s.view_noteshuffle = true;
    s.view_difficulty = "Hard";
    s.sp_cap = 5;
    CHECK(settings_changes_summary(s) ==
          "Hard \xC2\xB7 Note Shuffle \xC2\xB7 SP cap 5 bars \xC2\xB7 Path limit 20 ms");
    CHECK(settings_button_label(s, true) ==
          "Analysis settings: Hard \xC2\xB7 Note Shuffle \xC2\xB7 SP cap 5 bars \xC2\xB7 "
          "Path limit 20 ms (locked)");
}

TEST_CASE("settings reset: the tooltip says what a click undoes, or why it can't") {
    Settings s;
    CHECK(reset_settings_tooltip(s, false) == "The settings are already the defaults.");
    CHECK(reset_settings_tooltip(s, true) == "Stop the batch to change these.");
    s.view_prodrums = false;
    s.sp_cap = 5;
    CHECK(reset_settings_tooltip(s, false) == "Resets: Pro Drums off \xC2\xB7 SP cap 5 bars");
    CHECK(reset_settings_tooltip(s, true) == "Stop the batch to change these.");
}

// D74 item 3: the scan modal's running counts group thousands like every
// other count.
TEST_CASE("batch text: the scan dialog's counts read 1,234") {
    CHECK(scan_folders_found_text(1234) == "Discovering folders... (1,234 found)");
    CHECK(scan_reused_text(1234) == "1,234 unchanged since last scan, reused.");
}

TEST_CASE("batch text: the confirm's Fills line names the fill rule") {
    Settings s;
    s.fill_rule = hydra::FillDeadlineRule::Ch11;
    CHECK(batch_settings_summary(s).fills == "Clone Hero 1.1");
    s.fill_rule = hydra::FillDeadlineRule::Ch10;
    CHECK(batch_settings_summary(s).fills == "Clone Hero 1.0");
}

// The user's "Add a line" answer: the confirm lists the early-fill window,
// worded like Path limit.
TEST_CASE("batch text: the confirm's Early fill window line reads the window in ms") {
    Settings s;
    CHECK(batch_settings_summary(s).early_fill ==
          hydra::format_ms_whole(hydra::kDefaultEarlyFillWindowMs));
    s.early_fill_window_ms = hydra::kMaxEarlyFillWindowMs;
    CHECK(batch_settings_summary(s).early_fill ==
          hydra::format_ms_whole(hydra::kMaxEarlyFillWindowMs));
}

// The confirm's Song speed line is describe_settings' words for the speed,
// at the default and at a speed set away from it.
TEST_CASE("batch text: the confirm's Song speed line reads describe_settings") {
    Settings s;
    CHECK(batch_settings_summary(s).speed ==
          hydra::app::describe_settings(s.to_analysis_settings()).speed);
    s.speed_percent = 150;
    CHECK(batch_settings_summary(s).speed ==
          hydra::app::describe_settings(s.to_analysis_settings()).speed);
    CHECK(batch_settings_summary(s).speed !=
          batch_settings_summary(Settings{}).speed);
}

// The panel row's tooltip: one check per sentence, each beside the rule in
// core/model.h that makes it true.
TEST_CASE("batch text: the Early fill window help text") {
    const std::string help = early_fill_window_help_text();
    const auto says = [&help](const std::string& sentence) {
        INFO(sentence);
        CHECK(help.find(sentence) != std::string::npos);
    };
    const double w = hydra::kDefaultEarlyFillWindowMs;

    // fill_refuses: ready up to the window after the deadline still spawns.
    says("Ready up to this many ms after the deadline, you can still summon the fill by "
         "hitting early; later than that, the fill never spawns.");
    CHECK_FALSE(hydra::fill_refuses(-w, w));
    CHECK(hydra::fill_refuses(-w - 1.0, w));

    // is_e0: ready less than the window before the deadline is an E.
    says("Ready less than this many ms before the deadline, the activation is marked E.");
    CHECK(hydra::is_e0(w - 1.0, 0, w));
    CHECK_FALSE(hydra::is_e0(w, 0, w));

    // At a window of 0, an activation whose fill still spawns is no E.
    says("At 0 no activation is an early fill.");
    CHECK_FALSE(hydra::fill_refuses(0.0, 0.0));
    CHECK_FALSE(hydra::is_e0(0.0, 0, 0.0));
    CHECK(hydra::fill_refuses(-1.0, 0.0));

    // The most it allows is the timing step, and the setting clamps there.
    says(hydra::app::report::timing_step_text() + " ms is the most it allows.");
    CHECK(Settings::clamp(&Settings::early_fill_window_ms, hydra::kMaxEarlyFillWindowMs + 1) ==
          hydra::kMaxEarlyFillWindowMs);
}

// The user's limit for this tooltip: "the tooltip can contain a short
// description of what that means, two sentences maximum." (session
// 2a1bdb5f-07b8-4376-b5fa-5840198f63fa). A sentence ends at a full stop that
// is followed by a space or ends the text; the stop inside "1.0" ends none.
TEST_CASE("batch text: the 1.0 rules help text is two sentences at most and names both games") {
    const std::string help = legacy_fills_help_text();
    REQUIRE(!help.empty());
    int sentences = 0;
    for (size_t i = 0; i < help.size(); ++i)
        if (help[i] == '.' && (i + 1 == help.size() || help[i + 1] == ' ')) ++sentences;
    CAPTURE(help);
    CHECK(sentences >= 1);
    CHECK(sentences <= 2);
    // Each game version is named by its one owner, in the long style.
    for (hydra::FillDeadlineRule rule : {hydra::FillDeadlineRule::Ch10, hydra::FillDeadlineRule::Ch11})
        CHECK(help.find(hydra::fill_rule_name(rule, hydra::FillRuleNameStyle::Long)) !=
              std::string::npos);
}

// The "1.0 rules" setting also picks which game's Note Shuffle a chart gets,
// so its help names that setting by the Note Shuffle row's own label.
TEST_CASE("batch text: the 1.0 rules help text names the Note Shuffle setting") {
    const std::string help = legacy_fills_help_text();
    CAPTURE(help);
    CHECK(help.find(kNoteShuffleName) != std::string::npos);
}

// The Note Shuffle row's help follows the version the fill rule picks, so it
// names both game versions, never 1.1 alone, and the setting that picks.
TEST_CASE("batch text: the Note Shuffle row's help names both game versions") {
    const std::string help = note_shuffle_help_text();
    CAPTURE(help);
    for (hydra::FillDeadlineRule rule : {hydra::FillDeadlineRule::Ch10, hydra::FillDeadlineRule::Ch11})
        CHECK(help.find(hydra::fill_rule_name(rule, hydra::FillRuleNameStyle::Long)) !=
              std::string::npos);
    CHECK(help.find(hydra::app::kLegacyFillsName) != std::string::npos);
}

// The cap row's help in each game is the sentence the user chose: chose "Same
// sentence, Stage Tour's name (Recommended)" to "Stage Power cap help: today
// the (?) beside Clone Hero's SP cap reads "4 bars is Clone Hero's rule. Any
// other cap is a what-if: its scores can't be reached in the game." Should
// Stage Tour's row read the same sentence with its own game's name: "4 bars
// is Stage Tour's rule. Any other cap is a what-if: its scores can't be
// reached in the game."?" (session d2769b92-e6a3-4d40-ad44-aed1ea565fb4)
TEST_CASE("batch text: the cap row's help names the open game's rule") {
    using hydra::app::GameMode;
    CHECK(sp_cap_help_text(GameMode::StageTour) ==
          "4 bars is Stage Tour's rule. Any other cap is a what-if: its scores can't be reached in "
          "the game.");
    CHECK(sp_cap_help_text(GameMode::CloneHero) ==
          "4 bars is Clone Hero's rule. Any other cap is a what-if: its scores can't be reached in "
          "the game.");
    // Neither game's help names the other game.
    CHECK(sp_cap_help_text(GameMode::StageTour).find(hydra::app::game_name(GameMode::CloneHero)) ==
          std::string::npos);
    CHECK(sp_cap_help_text(GameMode::CloneHero).find(hydra::app::game_name(GameMode::StageTour)) ==
          std::string::npos);
}

// hydra_replay's --noteshuffle help prints the same sentence the row does.
TEST_CASE("batch text: the Note Shuffle row's help holds the shared version sentence") {
    const std::string help = note_shuffle_help_text();
    CAPTURE(help);
    CHECK(help.find(hydra::app::note_shuffle_version_text()) != std::string::npos);
}

TEST_CASE("batch text: the empty library says what to do next") {
    Settings s;
    s.chartfolders.clear();
    CHECK(std::string(empty_library_message(s)).find("Manage folders...") != std::string::npos);
    s.chartfolders.push_back("C:\\songs");
    CHECK(std::string(empty_library_message(s)).find("Scan library") != std::string::npos);
    CHECK(std::string(empty_library_message(s)).find("Manage folders") == std::string::npos);
}

// With a scan on its way, neither game asks for one. With no folders there is
// nothing to scan, so that message stays.
TEST_CASE("batch text: the empty library asks for no scan while one is on its way") {
    using hydra::app::GameMode;
    Settings s;
    s.chartfolders.push_back("C:\\songs");
    for (const GameMode mode : {GameMode::CloneHero, GameMode::StageTour}) {
        const ScopedGameMode game(mode);
        CHECK_FALSE(std::string(empty_library_message(s, false)).empty());
        CHECK(std::string(empty_library_message(s, true)).empty());
    }
    s.chartfolders.clear();
    const ScopedGameMode game(GameMode::CloneHero);
    CHECK(std::string(empty_library_message(s, true)).find("Manage folders...") !=
          std::string::npos);
}

// The hooks-from-scratch plan, section 2 (the user's approval, 2026-10-25): a
// whole-library run is asked for by name.
using hydra::cli::batch_scope;
using hydra::cli::batch_scope_error;
using hydra::cli::BatchScope;

TEST_CASE("hydra_batch: the whole library needs --whole-library, and folders run alone") {
    CHECK(batch_scope(true, false) == BatchScope::Library);
    CHECK(batch_scope(false, true) == BatchScope::Folders);
    CHECK(batch_scope(false, false) == BatchScope::Refused);
    CHECK(batch_scope(true, true) == BatchScope::Ambiguous);

    CHECK(batch_scope_error(BatchScope::Refused) ==
          "A run over the whole library needs --whole-library. Name chart folders to analyze "
          "just those.");
    CHECK(batch_scope_error(BatchScope::Ambiguous) ==
          "--whole-library analyzes every folder in the app's settings, so it takes no folder "
          "names.");
    CHECK(batch_scope_error(BatchScope::Library).empty());
    CHECK(batch_scope_error(BatchScope::Folders).empty());
}
