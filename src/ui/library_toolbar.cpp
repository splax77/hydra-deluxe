#include "ui/library_parts.h"

#include "app/config.h"     // GameMode
#include "app/dm_report.h"  // why_not_comparable, compare_tooltip
#include "app/user_messages.h"
#include "core/model.h"
#include "imgui.h"
#include "ui/generation.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace hydra::ui::detail {

// The status line, on its own wrapping line under the toolbar: the open
// game's own line (AppState::status_line). News is neutral and fades
// (AppState::kStatusFadeSeconds), timed from the first frame its own tab
// draws it; a problem is orange and stays until its X is clicked.
void render_status_line(AppState& app) {
    const app::GameMode game = app.game_mode();
    const AppState::StatusLine& line = app.status_line(game);
    // Each game's watcher starts at "seen" for its line's counter, so startup
    // does not start a fade.
    LibraryViewState::StatusFade& fade = app.library_ui.status_fade(game);
    if (fade.watcher.changed(line.generation)) fade.shown_at = ImGui::GetTime();
    const double shown_at = fade.shown_at;
    if (shown_at < 0.0 || line.message.empty()) return;
    if (!line.is_problem && ImGui::GetTime() - shown_at > AppState::kStatusFadeSeconds) return;
    if (!line.is_problem) app.deadlines.add(shown_at + AppState::kStatusFadeSeconds);
    if (line.is_problem) {
        if (ImGui::SmallButton("X##dismissstatus")) {
            app.dismiss_status();
            return;
        }
        hint("Dismiss");
        ImGui::SameLine();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, line.is_problem ? kWarningColor : kDefaultTextColor);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(line.message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

std::string analyze_shown_label(int64_t count) {
    return "Analyze shown (" + group_thousands(count) + ")...";
}

namespace {

// The mode switch's look, from the approved mockup: the open mode's segment
// is light with dark letters, the other is clear.
const ImVec4 kModeOnColor{0xd9 / 255.0f, 0xd9 / 255.0f, 0xd9 / 255.0f, 1.0f};
const ImVec4 kModeOnTextColor{0x15 / 255.0f, 0x15 / 255.0f, 0x15 / 255.0f, 1.0f};
const ImVec4 kModeOffColor{0.0f, 0.0f, 0.0f, 0.0f};
const ImVec4 kModeOffTextColor{0xd0 / 255.0f, 0xd0 / 255.0f, 0xd0 / 255.0f, 1.0f};

// The tooltip of the button just drawn while a batch or a scan keeps it
// greyed: the status line's own sentence for that (D114 item 12). The mode
// switch is greyed by the other library's scan too (`other_library_scan`).
void busy_tooltip(const AppState& app, bool other_library_scan = false) {
    const bool scan = app.scan_running() || (other_library_scan && app.other_library_scan_held());
    const char* busy = app.settings_lock() == AppState::SettingsLock::Batch
                           ? AppState::kBatchRunningStatus
                       : scan ? AppState::kScanRunningStatus
                              : nullptr;
    if (busy &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", busy);
}

// One segment of the mode switch. A click on the other mode asks
// AppState::set_game_mode, the switch's one entry point; it is off while
// AppState::can_switch_mode says no.
void mode_segment(AppState& app, const char* label, app::GameMode mode) {
    const bool on = app.game_mode() == mode;
    ImGui::PushStyleColor(ImGuiCol_Button, on ? kModeOnColor : kModeOffColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? kModeOnColor : ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, on ? kModeOnColor : ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    ImGui::PushStyleColor(ImGuiCol_Text, on ? kModeOnTextColor : kModeOffTextColor);
    const bool off = !on && !app.can_switch_mode();
    begin_disabled_button(off);
    if (ImGui::Button(label) && !on) app.set_game_mode(mode);
    end_disabled_button(off);
    ImGui::PopStyleColor(4);
    if (off) busy_tooltip(app, /*other_library_scan=*/true);
}

}  // namespace

// The toolbar: the analysis settings, the mode switch, the open mode's
// library-wide actions, and the last report on the right. Stage Tour's row
// has Scan library and Analyze library..., with no folder button and no
// dmleaderboards comparison (AppState::dm_comparison_shown).
void render_actions_row(AppState& app) {
    // The settings button comes first, but its label is cut short of the
    // rest of the row, so it is handed the rest's width as drawn last frame.
    render_settings_button(app, app.library_ui.actions_rest_w);

    ImGui::BeginGroup();
    mode_segment(app, "Clone Hero", app::GameMode::CloneHero);
    ImGui::SameLine(0.0f, 0.0f);
    mode_segment(app, "Stage Tour", app::GameMode::StageTour);
    ImGui::SameLine();
    // Songs from the game's install need no folders: only a mode whose songs
    // are chart files has the folder button.
    if (app::game_rules(app.game_mode()).song_source != LibraryKind::GameInstall) {
        // Buttons with live counts take the width of their widest label, so the
        // row doesn't reflow under the mouse when a count changes.
        int folder_count = (int)app.settings.chartfolders.size();
        char manage_label[64];
        std::snprintf(manage_label, sizeof(manage_label), "Manage folders... (%d)", folder_count);
        std::string manage_widest =
            "Manage folders... (" + widest_digits(digit_count(folder_count)) + ")";
        if (button_in_slot(manage_label, button_slot_width(manage_widest.c_str())))
            ImGui::OpenPopup(kFoldersModalId);
        hint("Add or remove the folders Hydra scans for charts");
        ImGui::SameLine();
    }

    const bool scan_off = !app.can_scan();
    begin_disabled_button(scan_off);
    if (ImGui::Button("Scan library")) app.start_scan();
    end_disabled_button(scan_off);
    busy_tooltip(app);
    ImGui::SameLine();

    // The button counts and runs the rows on screen, the heading's own number
    // (D115). When neither the search nor a chip narrows the table, that is the
    // whole library and the button says so. A search that does not parse, like
    // "stars:9", narrows nothing (D48, Q15).
    const bool narrowed = app.library.narrowed();
    const int64_t library_size = static_cast<int64_t>(app.library.rows().size());
    const int64_t analyzable = static_cast<int64_t>(app.library_shown_count());
    const std::string label =
        narrowed ? analyze_shown_label(analyzable) : std::string("Analyze library...");
    // The slot fits the widest count this library can show, commas included:
    // the label's only digits are the count's.
    std::string sample = analyze_shown_label(library_size);
    const char widest = widest_digits(1)[0];
    for (char& c : sample)
        if (c >= '0' && c <= '9') c = widest;
    const float analyze_w =
        std::max(button_slot_width("Analyze library..."), button_slot_width(sample.c_str()));
    // Off with nothing to analyze, or when AppState::can_analyze says no.
    const bool analyze_off = analyzable == 0 || !app.can_analyze();
    begin_disabled_button(analyze_off);
    if (button_in_slot(label.c_str(), analyze_w)) app.open_batch_confirm();
    end_disabled_button(analyze_off);
    busy_tooltip(app);

    // app::dm_report::why_not_comparable says whether these settings can be
    // compared with the leaderboard, asked of the profile the page is built
    // at. When they can't, the button is off and its tooltip is the gate's
    // sentence. AppState::dm_comparison_shown says whether the button is
    // drawn, and a click starts nothing unless dm_comparison_offered says so.
    if (app.dm_comparison_shown()) {
        ImGui::SameLine();
        const std::string refused = app::dm_report::why_not_comparable(app.settings);
        const bool compare_off = !refused.empty();
        begin_disabled_button(compare_off);
        if (ImGui::Button("Compare with dmleaderboards...") && app.dm_comparison_offered()) {
            // Fresh picker: a comparison still building stops (parked, not
            // joined); the picker opens on its next frame.
            app.cancel_dm_report();
            app.reopen_dm_picker();
        }
        end_disabled_button(compare_off);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
            if (compare_off)
                ImGui::SetTooltip("%s", refused.c_str());
            else
                ImGui::SetTooltip("%s", app::dm_report::compare_tooltip().c_str());
        }
    }
    ImGui::EndGroup();
    const float actions_w = ImGui::GetItemRectSize().x;

    // The path report, at the right, when AppState::path_report_button_shown
    // says so. While one builds the button says so, and still opens the
    // window in its building state.
    const bool building = app.path_report_build() == ReportBuild::Building;
    const bool show_report = app.path_report_button_shown();
    const float report_w = std::max(button_slot_width("Open path report"),
                                    button_slot_width("Building path report..."));
    app.library_ui.actions_rest_w =
        actions_w + (show_report ? ImGui::GetStyle().ItemSpacing.x + report_w : 0.0f);

    if (show_report) {
        ImGui::SameLine();
        place_control_at_right_edge(report_w);
        if (ImGui::Button(building ? "Building path report..." : "Open path report",
                          ImVec2(report_w, 0.0f)))
            app.show_path_report();
    }
}

void render_toolbar_notices(AppState& app) {
    render_status_line(app);
    // A bad settings or rules file is not a passing message: it stays under
    // the toolbar for as long as analysis is off.
    analysis_off_notice(app.analysis_off_lines(), /*with_errors=*/true);
    render_folder_manager(app);
}

}  // namespace hydra::ui::detail
