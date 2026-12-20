// The main window's pieces, shared between the files that draw it. Only the
// library files include this; everything else uses library_view.h.
//
// library_view.cpp     render_main_window: lays the window out (the library
//                      and the song panel side by side), reaps finished
//                      jobs, and places everything below
// version_bar.cpp      the version bar above the toolbar
// library_toolbar.cpp  the status line and the actions row
// settings_bar.cpp     the "Analysis settings" button on the actions row and
//                      its panel
// library_table.cpp    the search box and the library table
// library_dialogs.cpp  the Song folders, Analyze library and Compare
//                      dmleaderboards user modals, and the scan and batch strips

#ifndef HYDRA_UI_LIBRARY_PARTS_H
#define HYDRA_UI_LIBRARY_PARTS_H

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app/config.h"
#include "app/library_query.h"  // SearchTip
#include "ui/app_state.h"

namespace hydra::ui::detail {

// version_bar.cpp
// The bar across the top of the window: the app's name and version, and the
// update status from AppState::version_bar_status with the update buttons.
void render_version_bar(AppState& app);

// library_toolbar.cpp
void render_status_line(AppState& app);
void render_actions_row(AppState& app);
// What sits under the action row before the strips: the status line, the
// analysis-off notice and the folder manager. Drawn in the room right of the
// settings column, inside the Hydra window, whose ID the folder button's
// OpenPopup used.
void render_toolbar_notices(AppState& app);
// The batch button's label while the search or a chip narrows the table
// (LibraryModel::narrowed), with the count of rows on screen: the button, its
// width sample and the GUI tests.
std::string analyze_shown_label(int64_t count);

// settings_bar.cpp
// The "Analysis settings: ..." button, the first item on the action row. A
// click opens or folds the settings column. `room_after` is the width the
// rest of the row needs to its right, so a folded label is cut short of it;
// the rest follows on the button's line when it fits there.
void render_settings_button(AppState& app, float room_after);
// The settings column: the form the button opens, on the window's left edge
// under the action row, while it is open or sliding. Everything else under
// the action row goes on its line, to its right.
void render_settings_column(AppState& app);
// The legacy-fills switch's name (app/config.h).
using app::kLegacyFillsName;
// The help text beside the kLegacyFillsName checkbox.
std::string legacy_fills_help_text();
// The early-fill window's name, as the panel row, the settings button's
// phrase and the batch confirm's line all print it.
inline constexpr const char* kEarlyFillWindowName = "Early fill window";
// The song speed's name, as the settings button's phrase and the batch
// confirm's line both print it.
inline constexpr const char* kSongSpeedName = "Song speed";
// The safe-paths switch's name (app/config.h).
using app::kSafePathsName;
// The three chart-mode switches' names, as the settings button's phrase and
// the batch confirm's difficulty line both print them.
inline constexpr const char* kProDrumsName = "Pro Drums";
inline constexpr const char* kBass2xName = "2x Bass";
inline constexpr const char* kNoteShuffleName = "Note Shuffle";
// The Difficulty, Score range and Path limit names, as the panel row, the
// settings button's phrase and the batch confirm's line print them.
inline constexpr const char* kDifficultyName = "Difficulty";
inline constexpr const char* kScoreRangeName = "Score range";
inline constexpr const char* kPathLimitName = "Path limit";
// The help text beside the kNoteShuffleName checkbox.
std::string note_shuffle_help_text();
// The help text beside the "Early fill window" box. Its top edge is the
// timing step, as report::timing_step_text prints it.
std::string early_fill_window_help_text();
// The help text beside `mode`'s "Difficulty" box. A game whose table offers
// more difficulties than Clone Hero's (GameRules::difficulty_list) adds what
// its list holds, read from app::offered_difficulties.
std::string difficulty_help_text(app::GameMode mode);
// The help text beside `mode`'s "Song speed" box. The normal speed is
// core/model.h's; the box's two ends are the mode's GameRules, the ones the
// key table clamps to.
std::string song_speed_help_text(app::GameMode mode);
// The help text beside `mode`'s Star Power cap box (app::cap_name): the cap
// that is `mode`'s own rule, named by app::game_name.
std::string sp_cap_help_text(app::GameMode mode);
// The settings button's label at the open mode's defaults
// (app::Settings::defaults): the button keeps its place on the action row
// while this label fits there.
std::string default_settings_button_label();

// library_table.cpp: the whole library pane (heading, search, chips, table).
// Called every frame inside the "##library" child, even when the library is
// empty: it also runs AppState::tick_library.
void render_library(AppState& app);
// The library table's ImGui id for the open game. Songs from the game's
// install have a table of their own, so the column state hydra_ui.ini keeps
// for the chart folders' table is never touched by it. The table draws under
// this id, and the uitests find its rows by it.
const char* library_table_id(const AppState& app);
// The short line under the search box, before the Search tips link.
inline constexpr const char* kSearchLineText = "Type any words, or narrow it down.";

// library_dialogs.cpp
void render_folder_manager(AppState& app);
// The folder picker over the main window: the folder the user picked, or
// nothing on a cancel. When the picker could not open it also puts "The folder
// picker could not be opened." on the problem line. The Song folders window's
// "Add folder..." calls it.
std::optional<std::string> pick_folder(AppState& app);
void render_dm_picker_modal(AppState& app);

// The running scan's strip, and the finished scan's (AppState::last_scan),
// which shows for a cancelled scan or one with problems and stays until its X
// is clicked. The startup's scan of the other mode's library
// (AppState::other_library_scan) shows the same two strips, in that game's
// words, beside the open library's; its finished strip shows only where
// AppState::other_library_scan_result_to_show says.
void render_scan_strip(AppState& app);
void render_scan_done(AppState& app);
// Puts scan_done_text on the status line for a collected scan that leaves no
// strip. The main window calls it once, on the frame the scan is collected.
void announce_finished_scan(AppState& app);
// The same for the other library's collected scan, on that library's own
// game's status line (AppState::status_line), whichever tab is open; the main
// window calls it every frame, and it lets that scan's result go once it is
// said.
void announce_other_library_scan(AppState& app);

// The scan strip's two running counts: folders found so far, and charts the
// rescan cache reused.
std::string scan_folders_found_text(int64_t folders_seen);
std::string scan_reused_text(int64_t charts_cached);
// The scan strip's line for the phase `p` is in: what it is doing and how far.
// Empty when there is nothing to count yet.
std::string scan_strip_line(const ScanProgress& p, const GameRules& game);
// How a scan that was not cancelled ended: what it found, and the heading over
// its problems.
std::string scan_done_text(int64_t charts_found, const GameRules& game);
std::string scan_problems_text(int64_t problems);
inline constexpr const char* kScanCancelledText = "Scan cancelled. The library was left unchanged.";

// The running batch strip's lead word and "N of M" count, the start of its
// first line: the strip and the GUI tests.
std::string batch_strip_progress(bool stopping, bool paused, int64_t completed, int64_t total);

// The groups of the settings column, in the order it draws them: the chart,
// the game's rules, and the paths kept. The batch confirm lists its lines
// under the same groups.
enum class SettingGroup { Chart, Rules, PathsKept };
// The group a panel setting sits in. The settings column and the batch
// confirm both ask here.
SettingGroup setting_group(app::AnalysisSetting setting);
// A group's heading in `game`'s words.
std::string setting_group_title(SettingGroup group, app::GameMode game);
// A setting's name in the settings column, in `game`'s words: the constants
// above, and app::cap_name for the cap.
std::string setting_name(app::AnalysisSetting setting, app::GameMode game);
// Whether `game` offers a setting: the settings column draws its row, and the
// batch confirm and the settings button's summary name it. It asks the game's
// GameRules::chart_modifier_rows, GameRules::sp_cap_row and has_early_fill
// (core/model.h) about the settings each one covers.
bool game_offers_setting(app::AnalysisSetting setting, app::GameMode game);

// The values of the settings lines the batch confirm lists, in the confirm's
// order; batch_confirm_lines names each line. A setting the game does not
// offer (game_offers_setting) leaves its string empty.
struct BatchSettingsSummary {
    std::string difficulty;   // "Expert · Pro Drums · 2x Bass"
    std::string sp_cap;       // app::cap_value_text, "4 bars (Clone Hero's rule)"
    std::string fills;        // "Clone Hero 1.1" or "Clone Hero 1.0"
    std::string early_fill;   // "60 ms"
    std::string speed;        // "100%"
    std::string score_range;  // "2 scores" or "2,000 points"
    std::string path_limit;   // "10 ms" or "off"
    std::string safe_paths;   // "on" or "off"
};
// The summary in `game`'s words, or in the open mode's (app::game_mode).
BatchSettingsSummary batch_settings_summary(const app::Settings& s, app::GameMode game);
BatchSettingsSummary batch_settings_summary(const app::Settings& s);

// The setting whose batch confirm line shows `setting`: Pro Drums, 2x Bass
// and Note Shuffle are named on the Difficulty line, and every other setting
// has a line of its own.
app::AnalysisSetting batch_confirm_line_of(app::AnalysisSetting setting);
// A line's name in the batch confirm, in `game`'s words. It is setting_name's
// but for the fill rule's line, which names the rule it shows.
std::string batch_confirm_name(app::AnalysisSetting setting, app::GameMode game);
// The settings the batch confirm gives a line in `game`, in its order: each
// line once (batch_confirm_line_of), in app::kAnalysisFields' order, where
// game_offers_setting offers it.
std::vector<app::AnalysisSetting> batch_confirm_settings(app::GameMode game);
// The names of those lines in `game`, in the same order.
std::vector<std::string> batch_confirm_names(app::GameMode game);
// One line of the batch confirm's settings list. Its group is
// setting_group(setting).
struct BatchConfirmLine {
    app::AnalysisSetting setting;
    std::string name;
    std::string value;
};
// The batch confirm's lines for `s` in `game`, in order, each value the
// matching field of batch_settings_summary.
std::vector<BatchConfirmLine> batch_confirm_lines(const app::Settings& s, app::GameMode game);

// The panel settings that differ from the defaults
// (app::Settings::with_analysis_defaults), one phrase each in the panel's
// order, joined with " · ": "Hard · Note Shuffle". "defaults" when none differ.
std::string settings_changes_summary(const app::Settings& s);
// The settings button's label: "Analysis settings: " and the summary above,
// ending in " (locked)" while the settings are locked.
std::string settings_button_label(const app::Settings& s, bool locked);
// True when the summary above names no setting: nothing for "Reset to
// defaults" to undo, so the button greys out.
bool settings_at_defaults(const app::Settings& s);
// The id of the modal opened from outside its owner's function: the opener's
// OpenPopup and the owner's BeginPopupModal must name the same id, or the
// modal never opens. The uitests drive it by this label. The id is also its
// window's title.
inline constexpr const char* kFoldersModalId = "Song folders";

// The Search tips popup's rows for `game`: app::search_tips(game), less the
// folder key where the songs come from the game's install
// (GameRules::song_source), whose list has no folder column.
std::vector<app::SearchTip> shown_search_tips(app::GameMode game);
// The line the settings panel shows while a batch holds the settings.
inline constexpr const char* kSettingsLockedText = "Stop the batch to change these.";
// "Reset to defaults"'s tooltip: "Resets: " and the summary above, or why
// the button is greyed out (locked, or already the defaults).
std::string reset_settings_tooltip(const app::Settings& s, bool locked);

// What the library area says when there are no charts: add a folder first,
// or scan the folders you have. With `scan_coming` (AppState::scan_coming) a
// message that asks for a scan is empty, and the caller draws nothing.
const char* empty_library_message(const app::Settings& s, bool scan_coming = false);

// The batch confirm popup, the running strip and the finished strip.
void render_batch_confirm(AppState& app);
void render_batch_strip(AppState& app);
void render_batch_done(AppState& app);

}  // namespace hydra::ui::detail

#endif  // HYDRA_UI_LIBRARY_PARTS_H
