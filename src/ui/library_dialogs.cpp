#include "ui/library_parts.h"

#include "app/analysis.h"        // batch_cant_analyze_text
#include "app/display_format.h"  // kFactSeparator, format_duration, time_left_text
#include "app/user_messages.h"
#include "core/fill_rule.h"  // legacy_fills_for
#include "core/model.h"
#include "core/strutil.h"
#include "imgui.h"
#include "search/graph.h"  // fill_rule_name
#include "store/record_store.h"
#include "ui/fonts.h"
#include "ui/text_role.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "ui/win32_dialogs.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace hydra::ui {

namespace {

HWND main_hwnd() {
    return static_cast<HWND>(ImGui::GetMainViewport()->PlatformHandleRaw);
}

}  // namespace

namespace detail {

std::optional<std::string> pick_folder(AppState& app) {
    bool dialog_failed = false;
    std::optional<std::string> folder = browse_for_folder(main_hwnd(), &dialog_failed);
    if (!folder && dialog_failed) app.set_problem("The folder picker could not be opened.");
    return folder;
}

namespace {

// The strips' colours. The done and problem backgrounds are the theme's
// (kDoneStripBg, kProblemStripBg). Each text colour was measured on its
// strip: (250,250,250) is 11.97:1 on the running strip; the secondary lines are 9.47:1, 9.27:1 and 9.38:1 on the running,
// done and problem strips; the teal bar on its track (strip_progress_bar) is
// 6.4:1.
const ImVec4 kStripBg{22 / 255.0f, 57 / 255.0f, 58 / 255.0f, 1.0f};
const ImVec4 kStripText2{200 / 255.0f, 230 / 255.0f, 230 / 255.0f, 1.0f};
const ImVec4 kDoneText2{196 / 255.0f, 220 / 255.0f, 199 / 255.0f, 1.0f};
const ImVec4 kProblemText2{230 / 255.0f, 205 / 255.0f, 180 / 255.0f, 1.0f};

// Enter or keypad Enter this frame.
bool enter_pressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
           ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
}

// The strip's counts, worded by app::batch_counts_text.
std::string batch_counts(const BatchJob::Snapshot& s) {
    return app::batch_counts_text(s.analyzed, s.failed, s.skipped);
}

// How far a running strip has got: "  D of T", the end of its first line.
std::string strip_count_tail(int64_t done, int64_t total) {
    return "  " + group_thousands(done) + " of " + group_thousands(total);
}

// A running strip's time: how long it has run, then what is left once that
// is known.
std::string strip_time_text(double elapsed_s, const std::optional<double>& left_s) {
    std::string time = app::format_duration(elapsed_s) + " elapsed";
    if (left_s) time += app::kFactSeparator + app::time_left_text(*left_s);
    return time;
}

// The setting values both summaries print in `game`, worded by
// app::describe_settings: the batch confirm and the settings button wrap
// them in their own words.
app::SettingsText setting_values(const app::Settings& s, app::GameMode game) {
    return app::describe_settings(s.to_analysis_settings(game));
}

// The summary's field that holds a confirm line's value.
const std::string& summary_value(const BatchSettingsSummary& d, app::AnalysisSetting setting) {
    using app::AnalysisSetting;
    switch (setting) {
    case AnalysisSetting::Difficulty: return d.difficulty;
    case AnalysisSetting::SpCap: return d.sp_cap;
    case AnalysisSetting::Fills: return d.fills;
    case AnalysisSetting::EarlyFillWindow: return d.early_fill;
    case AnalysisSetting::SongSpeed: return d.speed;
    case AnalysisSetting::ScoreRange: return d.score_range;
    case AnalysisSetting::PathLimit: return d.path_limit;
    case AnalysisSetting::SafePaths: return d.safe_paths;
    case AnalysisSetting::ProDrums:
    case AnalysisSetting::Bass2x:
    case AnalysisSetting::NoteShuffle: break;  // named on the Difficulty line
    }
    // A setting batch_confirm_line_of gives a line of its own, with no field
    // here; the confirm-lines test in tests/test_batch_text.cpp fails on it.
    throw std::logic_error("batch confirm: a line has no value");
}

}  // namespace

SettingGroup setting_group(app::AnalysisSetting setting) {
    using app::AnalysisSetting;
    switch (setting) {
    case AnalysisSetting::Difficulty:
    case AnalysisSetting::ProDrums:
    case AnalysisSetting::Bass2x:
    case AnalysisSetting::NoteShuffle: return SettingGroup::Chart;
    case AnalysisSetting::SpCap:
    case AnalysisSetting::Fills:
    case AnalysisSetting::EarlyFillWindow:
    case AnalysisSetting::SongSpeed: return SettingGroup::Rules;
    case AnalysisSetting::ScoreRange:
    case AnalysisSetting::PathLimit:
    case AnalysisSetting::SafePaths: return SettingGroup::PathsKept;
    }
    throw std::logic_error("settings groups: a panel setting has no group");
}

std::string setting_group_title(SettingGroup group, app::GameMode game) {
    switch (group) {
    case SettingGroup::Chart: return "Chart";
    case SettingGroup::Rules: return std::string(app::game_name(game)) + " rules";
    case SettingGroup::PathsKept: return "Paths kept";
    }
    throw std::logic_error("settings groups: a group has no title");
}

std::string setting_name(app::AnalysisSetting setting, app::GameMode game) {
    using app::AnalysisSetting;
    switch (setting) {
    case AnalysisSetting::Difficulty: return kDifficultyName;
    case AnalysisSetting::ProDrums: return kProDrumsName;
    case AnalysisSetting::Bass2x: return kBass2xName;
    case AnalysisSetting::NoteShuffle: return kNoteShuffleName;
    case AnalysisSetting::SpCap: return app::cap_name(game);
    case AnalysisSetting::Fills: return kLegacyFillsName;
    case AnalysisSetting::EarlyFillWindow: return kEarlyFillWindowName;
    case AnalysisSetting::SongSpeed: return kSongSpeedName;
    case AnalysisSetting::ScoreRange: return kScoreRangeName;
    case AnalysisSetting::PathLimit: return kPathLimitName;
    case AnalysisSetting::SafePaths: return kSafePathsName;
    }
    throw std::logic_error("settings names: a panel setting has no name");
}

bool game_offers_setting(app::AnalysisSetting setting, app::GameMode game) {
    using app::AnalysisSetting;
    const GameRules& rules = app::game_rules(game);
    switch (setting) {
    case AnalysisSetting::Bass2x:
    case AnalysisSetting::NoteShuffle: return rules.chart_modifier_rows;
    case AnalysisSetting::SpCap: return rules.sp_cap_row;
    case AnalysisSetting::Fills:
    case AnalysisSetting::EarlyFillWindow: return has_early_fill(rules);
    case AnalysisSetting::Difficulty:
    case AnalysisSetting::ProDrums:
    case AnalysisSetting::SongSpeed:
    case AnalysisSetting::ScoreRange:
    case AnalysisSetting::PathLimit:
    case AnalysisSetting::SafePaths: return true;
    }
    throw std::logic_error("settings column: a panel setting has no offer rule");
}

bool summary_names_setting(app::AnalysisSetting setting, app::GameMode game) {
    return setting == app::AnalysisSetting::SpCap || game_offers_setting(setting, game);
}

BatchSettingsSummary batch_settings_summary(const app::Settings& s, app::GameMode game) {
    using app::AnalysisSetting;
    BatchSettingsSummary out;
    out.difficulty = difficulty_name(s.difficulty(game));
    if (s.view_prodrums) out.difficulty += app::kFactSeparator + std::string(kProDrumsName);
    if (summary_names_setting(AnalysisSetting::Bass2x, game) && s.effective_bass2x())
        out.difficulty += app::kFactSeparator + std::string(kBass2xName);
    if (summary_names_setting(AnalysisSetting::NoteShuffle, game) && s.view_noteshuffle)
        out.difficulty += app::kFactSeparator + std::string(kNoteShuffleName);
    const app::SettingsText values = setting_values(s, game);
    out.sp_cap_name = batch_confirm_name(AnalysisSetting::SpCap, game);
    out.sp_cap = app::cap_value_text(s.sp_cap, game);
    out.fill_lines = summary_names_setting(AnalysisSetting::Fills, game);
    if (out.fill_lines) {
        out.fills = fill_rule_name(s.fill_rule, FillRuleNameStyle::Long);
        out.early_fill = values.early_fill;
    }
    out.speed = values.speed;
    out.score_range = values.depth;
    out.path_limit = values.timing;
    out.safe_paths = values.safe_paths;
    return out;
}

BatchSettingsSummary batch_settings_summary(const app::Settings& s) {
    return batch_settings_summary(s, app::game_mode());
}

app::AnalysisSetting batch_confirm_line_of(app::AnalysisSetting setting) {
    using app::AnalysisSetting;
    switch (setting) {
    case AnalysisSetting::ProDrums:
    case AnalysisSetting::Bass2x:
    case AnalysisSetting::NoteShuffle: return AnalysisSetting::Difficulty;
    default: return setting;
    }
}

std::string batch_confirm_name(app::AnalysisSetting setting, app::GameMode game) {
    if (setting == app::AnalysisSetting::Fills) return "Fills";
    return setting_name(setting, game);
}

std::vector<app::AnalysisSetting> batch_confirm_settings(app::GameMode game) {
    std::vector<app::AnalysisSetting> out;
    for (const app::AnalysisField& field : app::kAnalysisFields) {
        const app::AnalysisSetting line = batch_confirm_line_of(field.setting);
        if (!summary_names_setting(line, game)) continue;
        if (std::find(out.begin(), out.end(), line) != out.end()) continue;
        out.push_back(line);
    }
    return out;
}

std::vector<std::string> batch_confirm_names(app::GameMode game) {
    std::vector<std::string> out;
    for (const app::AnalysisSetting setting : batch_confirm_settings(game))
        out.push_back(batch_confirm_name(setting, game));
    return out;
}

std::vector<BatchConfirmLine> batch_confirm_lines(const app::Settings& s, app::GameMode game) {
    const BatchSettingsSummary d = batch_settings_summary(s, game);
    std::vector<BatchConfirmLine> out;
    for (const app::AnalysisSetting setting : batch_confirm_settings(game))
        out.push_back({setting, batch_confirm_name(setting, game), summary_value(d, setting)});
    return out;
}

namespace {

// A switch's phrase: its name when on, its name and " off" when off.
std::string switch_phrase(const std::string& name, bool on) {
    return on ? name : name + " off";
}

// One panel setting in the summary's words, as `s` has it in the open mode.
std::string change_phrase(const app::Settings& s, const app::SettingsText& values,
                          app::AnalysisSetting setting) {
    using app::AnalysisSetting;
    const std::string name = setting_name(setting, app::game_mode());
    switch (setting) {
    case AnalysisSetting::Difficulty: return difficulty_name(s.difficulty());
    case AnalysisSetting::ProDrums: return switch_phrase(name, s.view_prodrums);
    case AnalysisSetting::Bass2x: return switch_phrase(name, s.effective_bass2x());
    case AnalysisSetting::NoteShuffle: return switch_phrase(name, s.view_noteshuffle);
    case AnalysisSetting::SpCap: return name + " " + values.cap;
    case AnalysisSetting::Fills: return switch_phrase(name, legacy_fills_for(s.fill_rule));
    case AnalysisSetting::EarlyFillWindow: return name + " " + values.early_fill;
    case AnalysisSetting::SongSpeed: return name + " " + values.speed;
    case AnalysisSetting::ScoreRange: return name + " " + values.depth;
    case AnalysisSetting::PathLimit: return name + " " + values.timing;
    case AnalysisSetting::SafePaths: return switch_phrase(name, s.safe_paths);
    }
    // A panel setting added to app::AnalysisSetting without words here; the
    // Reset test in tests/test_config.cpp walks every one and fails on this.
    throw std::logic_error("settings summary: a panel setting has no phrase");
}

// One phrase per panel setting that differs from its default, in panel order
// (Settings::analysis_changes, which is what a reset undoes).
// settings_changes_summary words it; settings_at_defaults asks if it's empty.
// It names the settings the batch confirm names (summary_names_setting).
std::vector<std::string> settings_change_phrases(const app::Settings& s) {
    const app::GameMode game = app::game_mode();
    const app::SettingsText values = setting_values(s, game);
    std::vector<std::string> out;
    for (const app::AnalysisSetting setting : s.analysis_changes()) {
        if (!summary_names_setting(setting, game)) continue;
        out.push_back(change_phrase(s, values, setting));
    }
    return out;
}

}  // namespace

std::string settings_changes_summary(const app::Settings& s) {
    std::string out;
    for (const std::string& phrase : settings_change_phrases(s)) {
        if (!out.empty()) out += app::kFactSeparator;
        out += phrase;
    }
    return out.empty() ? "defaults" : out;
}

std::string settings_button_label(const app::Settings& s, bool locked) {
    return "Analysis settings: " + settings_changes_summary(s) + (locked ? " (locked)" : "");
}

bool settings_at_defaults(const app::Settings& s) {
    return settings_change_phrases(s).empty();
}

std::string reset_settings_tooltip(const app::Settings& s, bool locked) {
    if (locked) return kSettingsLockedText;
    if (settings_at_defaults(s)) return "The settings are already the defaults.";
    return "Resets: " + settings_changes_summary(s);
}

std::string scan_folders_found_text(int64_t folders_seen) {
    return "Discovering folders... (" + group_thousands(folders_seen) + " found)";
}

std::string scan_reused_text(int64_t charts_cached) {
    return group_thousands(charts_cached) + " unchanged since last scan, reused.";
}

std::string batch_strip_progress(bool stopping, bool paused, int64_t completed, int64_t total) {
    const std::string lead = stopping ? "Stopping..." : paused ? "Paused" : "Analyzing...";
    return lead + strip_count_tail(completed, total);
}

std::string scan_strip_line(const ScanProgress& p, const GameRules& game) {
    switch (p.phase) {
    case ScanProgress::Phase::Enumerating:
        // Songs from the game's install sit in no folders, so the scan counts none.
        return game.song_source == LibraryKind::UserFolders ? scan_folders_found_text(p.folders_seen)
                                                            : std::string();
    case ScanProgress::Phase::Reading:
        return std::string("Reading ") + game.songs_word + "..." +
               strip_count_tail(p.charts_done, p.charts_total);
    case ScanProgress::Phase::Writing: return "Writing library...";
    case ScanProgress::Phase::Done: break;  // the finished strip's to say
    }
    return {};
}

std::string scan_done_text(int64_t charts_found, const GameRules& game) {
    return "Done: " + counted(charts_found, game.song_word, game.songs_word) + " found.";
}

std::string scan_problems_text(int64_t problems) {
    // "problems", not "skipped items": the list can also carry a failed
    // library write, which is not a skipped chart.
    return counted(problems, "problem", "problems") + " during the scan:";
}

const char* empty_library_message(const app::Settings& s, bool scan_coming) {
    // Songs from the game's install have no song folders: "Scan library"
    // reads them.
    const bool from_install =
        app::game_rules(app::game_mode()).song_source == LibraryKind::GameInstall;
    if (!from_install && s.chartfolders.empty())
        return "No song folders yet. Click \"Manage folders...\" to add the folder your "
               "charts are in, then \"Scan library\".";
    // What is left asks for a scan, and one is already on its way.
    if (scan_coming) return "";
    return from_install
               ? "No songs yet. Click \"Scan library\" to read the songs from your Stage Tour "
                 "install."
               : "No charts found yet. Click \"Scan library\" to read your song folders.";
}

// The "Song folders" modal: the folder list with add/remove, opened from the
// "Manage folders..." button. Folder management lives here so the library
// table owns the main screen: setup is a once-in-a-while task.
void render_folder_manager(AppState& app) {
    // Folder pending removal, confirmed through the nested popup below, so
    // one stray click can't remove a library source.
    std::optional<size_t>& confirm_remove = app.library_ui.confirm_remove;

    if (!ImGui::BeginPopupModal(kFoldersModalId, nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    ImGui::TextUnformatted("Hydra scans these folders (and their subfolders) for charts:");
    float row_h = ImGui::GetTextLineHeightWithSpacing();
    float list_rows =
        std::clamp((float)app.settings.chartfolders.size(), 1.0f, 12.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kFolderListBg);
    ImGui::BeginChild("songfolders", ImVec2(px(620), row_h * list_rows + px(8)),
                      ImGuiChildFlags_Borders);
    if (app.settings.chartfolders.empty()) {
        ImGui::TextDisabled("(None.)");
    } else {
        for (size_t i = 0; i < app.settings.chartfolders.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::PushStyleColor(ImGuiCol_Button, kDeleteButtonColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kDeleteButtonHoveredColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, kDeleteButtonActiveColor);
            if (ImGui::Button("X")) confirm_remove = i;
            ImGui::PopStyleColor(3);
            hint("Remove this folder from the library");
            ImGui::SameLine();
            text_ellipsized(app.settings.chartfolders[i].c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (ImGui::Button("Add folder...")) {
        if (auto folder = pick_folder(app)) {
            bool already = false;
            for (const std::string& f : app.settings.chartfolders)
                if (f == *folder) already = true;
            if (already) {
                app.set_status("That folder is already in the list.");
            } else {
                app.settings.chartfolders.push_back(*folder);
                app.settings.is_rescan = false;
                app.commit_settings();
                app.library_ui.folders_changed = true;
            }
        }
    }
    ImGui::SameLine();
    const bool nested_open = ImGui::IsPopupOpen("Remove folder?");
    bool close = ImGui::Button("Close") ||
                 (!nested_open && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    // A changed list is only real after a scan: offer it right here.
    if (app.library_ui.folders_changed && !app.settings.chartfolders.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("Scan now")) {
            app.request_scan = true;  // the main window starts it next frame
            close = true;
        }
    }
    if (close) {
        app.library_ui.folders_changed = false;
        ImGui::CloseCurrentPopup();
    }
    render_status_line(app);

    // Nested confirm, stacked on top of this modal.
    if (confirm_remove && !ImGui::IsPopupOpen("Remove folder?"))
        ImGui::OpenPopup("Remove folder?");
    if (ImGui::BeginPopupModal("Remove folder?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!confirm_remove || *confirm_remove >= app.settings.chartfolders.size()) {
            confirm_remove.reset();
            ImGui::CloseCurrentPopup();
        } else {
            ImGui::TextUnformatted("Remove this folder from the library?");
            ImGui::TextDisabled("%s", app.settings.chartfolders[*confirm_remove].c_str());
            ImGui::TextUnformatted("Its charts disappear from the list on the next scan.");
            ImGui::Spacing();
            if (ImGui::Button("Remove") || enter_pressed()) {
                app.settings.chartfolders.erase(app.settings.chartfolders.begin() +
                                                (long)*confirm_remove);
                app.settings.is_rescan = false;
                app.commit_settings();
                app.library_ui.folders_changed = true;
                confirm_remove.reset();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                confirm_remove.reset();
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    ImGui::EndPopup();
}

namespace {

// One running scan's strip, in `game`'s words. True when its Cancel was
// clicked this frame.
bool scan_running_strip(const ScanProgress& p, const GameRules& game) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kStripBg);
    ImGui::BeginChild("##scanstrip", ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();

    const ImGuiStyle& style = ImGui::GetStyle();
    const float cancel_w = button_slot_width("Cancel");
    const float button_x = ImGui::GetContentRegionMax().x - cancel_w;
    const float text_w = button_x - ImGui::GetCursorPosX() - style.ItemSpacing.x;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##striptext", ImVec2(text_w, 0.0f), ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleColor();
    const std::string line = scan_strip_line(p, game);
    if (!line.empty()) text_ellipsized(line.c_str());
    strip_progress_bar(app::progress_fraction(p.charts_done, p.charts_total));
    ImGui::PushStyleColor(ImGuiCol_Text, kStripText2);
    if (p.charts_cached > 0) {
        ImGui::TextUnformatted(scan_reused_text(p.charts_cached).c_str());
        ImGui::SameLine();
    }
    ImGui::TextUnformatted(strip_time_text(p.elapsed_s, p.time_left_s).c_str());
    ImGui::PopStyleColor();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPosX(button_x);
    const bool cancel = button_in_slot("Cancel", cancel_w);
    ImGui::EndChild();
    return cancel;
}

// The ImGui ID scope of the other library's strips, so their widgets never
// share an ID with the open library's when both show.
constexpr const char* kOtherLibraryStripId = "otherlibrary";

}  // namespace

// The running scan, in a strip under the toolbar: what it's doing, how far,
// how long, and Cancel. Every scan shows the same strip, whatever started it,
// and the startup's scan of the other mode's library shows one too, in that
// game's words, whose Cancel stops only that scan.
void render_scan_strip(AppState& app) {
    // Read once: each scan finishes on its own thread.
    const std::optional<ScanProgress> held = app.scan_progress();
    if (held && !held->finished && scan_running_strip(*held, app::game_rules(app.game_mode())))
        app.cancel_scan();
    const std::optional<ScanProgress> other = app.other_library_scan_progress();
    if (other && !other->finished && app.other_library_scan()) {
        ImGui::PushID(kOtherLibraryStripId);
        const bool cancel =
            scan_running_strip(*other, app::game_rules(app.other_library_scan()->mode));
        ImGui::PopID();
        if (cancel) app.cancel_other_library_scan();
    }
}

namespace {

// Whether a finished scan leaves its strip: it was cancelled, or it met
// problems. Any other finished scan is the status line's news
// (announce_finished_scan).
bool scan_leaves_strip(const ScanProgress& done) { return done.cancelled || !done.errors.empty(); }

// One finished scan's strip, in `game`'s words. True when its X was clicked
// this frame.
bool scan_done_strip(const ScanProgress& done, const GameRules& game) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, done.cancelled ? kDoneStripBg : kProblemStripBg);
    ImGui::BeginChild("##scandone", ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();

    // The X at the right, placed first so the text can take the rest.
    const float close_w = ImGui::GetFrameHeight();
    const float left_x = ImGui::GetCursorPosX();
    const float top_y = ImGui::GetCursorPosY();
    const float text_w =
        ImGui::GetContentRegionAvail().x - close_w - ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetCursorPosX(left_x + text_w + ImGui::GetStyle().ItemSpacing.x);
    if (ImGui::Button("X##dismissscan", ImVec2(close_w, close_w))) {
        ImGui::EndChild();
        return true;
    }
    hint("Dismiss");

    ImGui::SetCursorPos(ImVec2(left_x, top_y));
    if (done.cancelled) {
        ImGui::TextUnformatted(kScanCancelledText);
    } else {
        ImGui::TextUnformatted(scan_done_text(done.charts_found, game).c_str());
        ImGui::TextColored(kWarningColor, "%s",
                           scan_problems_text(static_cast<int64_t>(done.errors.size())).c_str());
        ImGui::BeginChild("scanerrors", ImVec2(text_w, px(100)), ImGuiChildFlags_Borders);
        for (const std::string& e : done.errors) ImGui::TextUnformatted(e.c_str());
        ImGui::EndChild();
    }
    ImGui::EndChild();
    return false;
}

// The other library's finished scan, while it is still to be shown
// (AppState::OtherLibraryScan::result); none otherwise.
const ScanProgress* other_library_scan_done(const AppState& app) {
    const std::optional<AppState::OtherLibraryScan>& other = app.other_library_scan();
    return other && other->result ? &*other->result : nullptr;
}

}  // namespace

void render_scan_done(AppState& app) {
    if (app.last_scan && scan_leaves_strip(*app.last_scan) &&
        scan_done_strip(*app.last_scan, app::game_rules(app.game_mode())))
        app.last_scan.reset();
    const ScanProgress* other = other_library_scan_done(app);
    if (other && scan_leaves_strip(*other)) {
        ImGui::PushID(kOtherLibraryStripId);
        const bool dismissed =
            scan_done_strip(*other, app::game_rules(app.other_library_scan()->mode));
        ImGui::PopID();
        if (dismissed) app.dismiss_other_library_scan_result();
    }
}

void announce_finished_scan(AppState& app) {
    if (!app.last_scan || scan_leaves_strip(*app.last_scan)) return;
    // A problem on the status line stays until its X is clicked, so a scan
    // nobody asked for never wipes it.
    if (app.status_is_problem) return;
    app.set_status(scan_done_text(app.last_scan->charts_found, app::game_rules(app.game_mode())));
}

void announce_other_library_scan(AppState& app) {
    const ScanProgress* other = other_library_scan_done(app);
    if (!other || scan_leaves_strip(*other)) return;
    // The same rule as announce_finished_scan: a problem on the line stays.
    if (!app.status_is_problem)
        app.set_status(
            scan_done_text(other->charts_found, app::game_rules(app.other_library_scan()->mode)));
    app.dismiss_other_library_scan_result();  // said once
}

// The one question before a batch: how many charts, every setting it will
// run with, and whether to redo charts that already have a result. Esc and
// the title-bar X cancel; Enter starts (unless Cancel has keyboard focus).
// The path report's own confirm is asked in its window instead.
void render_batch_confirm(AppState& app) {
    if (!app.batch_confirm_in_main_window()) return;
    if (!ImGui::IsPopupOpen("Analyze library")) ImGui::OpenPopup("Analyze library");
    pin_next_modal_width(px(520.0f));
    bool open = true;
    if (!ImGui::BeginPopupModal("Analyze library", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        app.close_batch_confirm();  // closed without our buttons
        return;
    }

    // What runs is the plan the box picks (D79).
    const int64_t with = app.batch_scope_with_result();
    const int64_t to_run = app.batch_plan_for(app.batch_redo).todo_rows();
    const std::string question = app.batch_question(app.batch_redo);
    {
        ScopedFont font(TextRole::DialogQuestion);
        ImGui::TextWrapped("%s", question.c_str());
    }

    // The settings, each line under its group's heading (setting_group), the
    // settings column's groups in its order. Each group is a two-column table
    // of its own. Every name cell keeps room for the widest name the box shows
    // in this game or the other one (batch_confirm_names), so every group's
    // values start on one edge, and on the same edge whichever game is open.
    const app::GameMode mode = app.game_mode();
    float widest_name = 0.0f;
    for (const app::GameMode game_named : {mode, app::other_game(mode)})
        for (const std::string& name : batch_confirm_names(game_named))
            widest_name = std::max(widest_name, ImGui::CalcTextSize(name.c_str()).x);
    const std::vector<BatchConfirmLine> lines = batch_confirm_lines(app.settings, mode);
    for (const SettingGroup group : {SettingGroup::Chart, SettingGroup::Rules, SettingGroup::PathsKept}) {
        const bool has_line = std::any_of(lines.begin(), lines.end(), [group](const BatchConfirmLine& line) {
            return setting_group(line.setting) == group;
        });
        if (!has_line) continue;
        group_heading(setting_group_title(group, mode).c_str());
        ImGui::PushID(static_cast<int>(group));
        if (ImGui::BeginTable("##batchsettings", 2, ImGuiTableFlags_SizingFixedFit)) {
            for (const BatchConfirmLine& line : lines) {
                if (setting_group(line.setting) != group) continue;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", line.name.c_str());
                const float rest = widest_name - ImGui::CalcTextSize(line.name.c_str()).x;
                if (rest > 0.0f) {
                    ImGui::SameLine(0.0f, 0.0f);
                    ImGui::Dummy(ImVec2(rest, 0.0f));
                }
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(line.value.c_str());
            }
            ImGui::EndTable();
        }
        ImGui::PopID();
    }
    ImGui::TextDisabled("To change these, cancel and edit Analysis settings on the main screen.");

    const GameRules& game = app::game_rules(app.game_mode());
    // The box's words name songs by the game's word; its id, after ###, is
    // the same in every game.
    const std::string redo_label =
        std::string("Also re-analyze ") + game.songs_word + " that already have a result###redo";
    begin_disabled_checkbox(with == 0);
    ImGui::Checkbox(redo_label.c_str(), &app.batch_redo);
    end_disabled_checkbox(with == 0);
    ImGui::SameLine();
    ImGui::TextDisabled("(%s)", counted(with, game.song_word, game.songs_word).c_str());
    // The rows in scope whose chart is a stored failure: skipped like a
    // result, and tried again by the box (the user's answer 6, 2026-10-15).
    if (const int64_t cant = app.batch_plan.cant_analyze; cant > 0)
        ImGui::TextDisabled("%s", app::batch_cant_analyze_text(cant).c_str());

    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted("It runs in the background, so you can keep browsing. Analysis "
                           "settings stay locked until it finishes or you stop it. Stop keeps "
                           "every result finished so far.");
    ImGui::PopTextWrapPos();

    // Cancel, then Start analyzing, from the box's left edge like every line
    // above them.
    const bool can_start = to_run > 0 && app.can_analyze();
    bool cancel = !open || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    if (ImGui::Button("Cancel")) cancel = true;
    const bool cancel_focused = ImGui::IsItemFocused();
    ImGui::SameLine();
    begin_disabled_button(!can_start);
    bool start = ImGui::Button("Start analyzing");
    end_disabled_button(!can_start);
    ImGui::SetItemDefaultFocus();
    if (can_start && !cancel_focused && enter_pressed()) start = true;

    if (start && can_start) {
        app.start_batch(app.batch_redo);  // clears batch_confirm_pending
        ImGui::CloseCurrentPopup();
    } else if (cancel) {
        app.close_batch_confirm();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// The running batch, in a strip under the toolbar: what it's doing, how far,
// how long, and Pause / Stop. The buttons sit at fixed x so live numbers
// never walk them around.
void render_batch_strip(AppState& app) {
    // Read once: the batch finishes on its own thread.
    const std::optional<BatchJob::Snapshot> held = app.batch_progress();
    if (!held || held->finished) return;
    const BatchJob::Snapshot& s = *held;
    const bool stopping = app.batch_cancelled();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, kStripBg);
    ImGui::BeginChild("##batchstrip", ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();

    const ImGuiStyle& style = ImGui::GetStyle();
    const float pause_w = std::max(button_slot_width("Pause"), button_slot_width("Resume"));
    const float stop_w = button_slot_width("Stop");
    const float buttons_x = ImGui::GetContentRegionMax().x - pause_w - stop_w - style.ItemSpacing.x;
    const float text_w = buttons_x - ImGui::GetCursorPosX() - style.ItemSpacing.x;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##striptext", ImVec2(text_w, 0.0f), ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleColor();
    if (s.preparing) {
        ImGui::TextUnformatted(app::batch_preparing_text(app::game_rules(app.game_mode())).c_str());
    } else {
        std::string line = batch_strip_progress(stopping, s.paused, s.completed, s.total);
        if (!s.current_title.empty() && !s.paused) {
            line += app::kFactSeparator;
            line += "Now: " + s.current_title;
            if (!s.current_artist.empty()) line += app::kFactSeparator + s.current_artist;
        }
        text_ellipsized(line.c_str());

        strip_progress_bar(app::progress_fraction(s.completed, s.total));

        const std::string time = strip_time_text(s.elapsed_s, s.eta_s);
        ImGui::PushStyleColor(ImGuiCol_Text, kStripText2);
        ImGui::TextUnformatted(batch_counts(s).c_str());
        // The time starts right after the counts: text at the left, as
        // apply_theme (ui/theme.cpp) has it (the user's answer 8).
        ImGui::SameLine();
        ImGui::TextUnformatted(time.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPosX(buttons_x);
    const bool pause_off = stopping || s.preparing;
    begin_disabled_button(pause_off);
    if (button_in_slot(s.paused ? "Resume" : "Pause", pause_w)) {
        if (s.paused) app.resume_batch();
        else app.pause_batch();
    }
    end_disabled_button(pause_off);
    ImGui::SameLine();
    begin_disabled_button(stopping);
    if (button_in_slot("Stop", stop_w)) app.stop_batch();
    end_disabled_button(stopping);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        const GameRules& game = app::game_rules(app.game_mode());
        ImGui::SetTooltip("Keeps the %s already finished.",
                          counted(s.analyzed, game.song_word, game.songs_word).c_str());
    }
    ImGui::EndChild();
}

// The finished batch: the counts, how long it took, how its path report
// went, and a way to open it. It stays until its X is clicked.
void render_batch_done(AppState& app) {
    // Read once: the batch finishes on its own thread.
    const std::optional<BatchJob::Snapshot> held = app.batch_progress();
    if (!held || !held->finished) return;
    const BatchJob::Snapshot& s = *held;
    const bool stopped = app.batch_cancelled();
    // The report's outcome shows once this run has started its report
    // (AppState::update_background_jobs); before that the slot holds an
    // older one.
    const ReportBuild build =
        app.report_started ? app.path_report_build() : ReportBuild::None;
    const bool building = build == ReportBuild::Building;
    const bool report_ok = build == ReportBuild::Ready;
    const bool report_failed = build == ReportBuild::Failed;

    const bool problem = report_failed;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, problem ? kProblemStripBg : kDoneStripBg);
    ImGui::BeginChild("##batchdone", ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();
    const ImVec4 text2 = problem ? kProblemText2 : kDoneText2;

    // Buttons at the right, placed first so the text can take the rest.
    const ImGuiStyle& style = ImGui::GetStyle();
    const float close_w = ImGui::GetFrameHeight();
    const float open_w = button_slot_width("Open report");
    const float buttons_w = (report_ok ? open_w + style.ItemSpacing.x : 0.0f) + close_w;
    const float left_x = ImGui::GetCursorPosX();
    const float top_y = ImGui::GetCursorPosY();
    const float text_w = ImGui::GetContentRegionAvail().x - buttons_w - style.ItemSpacing.x;
    ImGui::SetCursorPosX(left_x + text_w + style.ItemSpacing.x);
    if (report_ok) {
        if (button_in_slot("Open report", open_w)) app.show_path_report();
        ImGui::SameLine();
    }
    if (ImGui::Button("X##dismissdone", ImVec2(close_w, close_w))) {
        app.dismiss_batch();  // update_background_jobs reaps the report after this
        ImGui::EndChild();
        return;
    }
    hint("Dismiss");

    ImGui::SetCursorPos(ImVec2(left_x, top_y));
    ImGui::PushTextWrapPos(left_x + text_w);
    ImGui::TextWrapped("%s: %s%stook %s", stopped ? "Stopped" : "Finished",
                       batch_counts(s).c_str(), app::kFactSeparator,
                       app::format_duration(s.elapsed_s).c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, text2);
    if (stopped) {
        ImGui::TextWrapped("Every result finished before Stop is kept.");
    } else if (building) {
        ImGui::TextWrapped("Building the path report...");
    } else if (report_failed) {
        ImGui::TextColored(kWarningColor, "%s", app::kPathReportFailed);
        ImGui::TextWrapped("%s", app.path_report.message.c_str());
        error_detail_line(app.path_report.error);
    } else if (report_ok) {
        ImGui::TextWrapped("%s", app::kPathReportReady);
    }
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();

    // The strip is this setting's only home, so it shows whether or not the
    // report window is open (D103 item 28's 2026-10-09 answer).
    if (app.report_started && !building && !report_failed) {
        if (ImGui::Checkbox("Open automatically", &app.settings.auto_open_report))
            app.commit_settings();
        hint("Open the path report as soon as it's built.");
    }
    // A run that failed as a whole shows its error here, and counts no chart.
    if (!s.run_error.empty()) {
        ImGui::TextColored(kWarningColor, "%s", s.run_error.c_str());
        error_detail_line(s.run_error_detail);
    }
    if (s.failed > 0) {
        const GameRules& game = app::game_rules(app.game_mode());
        const std::string head = counted(s.failed, game.song_word, game.songs_word) + " failed##batchfailures";
        if (ImGui::TreeNode(head.c_str())) {
            // Wrapped: a chart's name and its error can both run long.
            for (size_t i = 0; i < s.failures.size(); ++i) {
                ImGui::TextWrapped("%s", s.failures[i].c_str());
                if (i < s.failure_details.size()) error_detail_line(s.failure_details[i]);
            }
            ImGui::TreePop();
        }
    }
    ImGui::EndChild();
}

// The "Compare dmleaderboards user" modal: fetch the ladder and let the user
// pick a player (filter-as-you-type). Picking closes the box and opens the
// comparison window, which builds the comparison (D103 item 8). The ladder
// fetch can cold-start the render.com backend, so it shows a "still waking
// up" note and a Cancel that abandons the job.
void render_dm_picker_modal(AppState& app) {
    // AppState::reopen_dm_picker asks; the popup opens from this window.
    if (app.dm_picker_popup_pending) {
        app.dm_picker_popup_pending = false;
        ImGui::OpenPopup("Compare dmleaderboards user");
    }
    if (!ImGui::BeginPopupModal("Compare dmleaderboards user", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);

    // Stage 0: still loading the user list.
    if (app.dm_fetch_working()) {
        ImGui::TextUnformatted("Loading the dmleaderboards user list...");
        ImGui::TextDisabled("%s", app::kLeaderboardWaking);
        if (ImGui::Button("Cancel") || escape) {
            app.cancel_dm_fetch();  // parked, never joined here
            app.dm_picker_open = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
        return;
    }
    if (app.dm_fetch_finished()) {
        if (!app.dm_fetch_ok()) {
            ImGui::TextColored(kWarningColor, "Could not load the user list:");
            ImGui::TextWrapped("%s", app.dm_fetch_message().c_str());
            error_detail_line(app.dm_fetch_error());
            ImGui::Spacing();
            if (ImGui::Button("Retry")) app.start_dm_fetch();
            ImGui::SameLine();
            if (ImGui::Button("Close") || escape) {
                app.dismiss_dm_fetch();
                app.dm_picker_open = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
            return;
        }
        // The fetched list lands in dm_users, and the job goes
        // (AppState::land_dm_fetch_users).
        app.land_dm_fetch_users();
    }

    // Stage 1: choose a player.
    ImGui::TextUnformatted("Pick a player to compare against your library:");
    char (&filter)[128] = app.library_ui.dm_filter;
    ImGui::SetNextItemWidth(px(380));
    ImGui::InputTextWithHint("##dmfilter", "filter by name", filter, sizeof(filter));

    const std::string needle = to_lower_ascii(filter);

    ImGui::BeginChild("dmusers", ImVec2(px(480), px(320)), ImGuiChildFlags_Borders);
    if (app.dm_users.empty()) {
        ImGui::TextDisabled("(No users found.)");
    } else {
        for (const net::DmUser& u : app.dm_users) {
            if (!needle.empty() &&
                to_lower_ascii(u.username).find(needle) == std::string::npos)
                continue;
            char label[256];
            const std::string scores = counted(u.total_scores, "score", "scores");
            if (u.elo)
                std::snprintf(label, sizeof(label), "%s  (%s, elo %d)###%s", u.username.c_str(),
                              scores.c_str(), *u.elo, u.id.c_str());
            else
                std::snprintf(label, sizeof(label), "%s  (%s)###%s", u.username.c_str(),
                              scores.c_str(), u.id.c_str());
            bool is_last = u.id == app.settings.dm_last_user;
            if (ImGui::Selectable(label, is_last)) {
                app.start_dm_report(u.id, u.username);
                app.dm_picker_open = false;
                ImGui::CloseCurrentPopup();
            }
        }
    }
    ImGui::EndChild();

    if (ImGui::Button("Close") || (escape && !ImGui::GetIO().WantTextInput)) {
        app.dm_picker_open = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace detail

}  // namespace hydra::ui
