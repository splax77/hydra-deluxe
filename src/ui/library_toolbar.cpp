#include "ui/library_parts.h"

#include "app/config.h"     // GameMode, database_file_name
#include "app/dm_report.h"  // why_not_comparable, compare_tooltip
#include "app/stagetour_library.h"  // scan_stage_tour_package, library_listed_line
#include "app/user_messages.h"
#include "core/model.h"
#include "imgui.h"
#include "stagetour/install.h"    // InstallSearch, kStageTourAppId
#include "stagetour/package.h"    // kPackageVersion, read_package_index_file
#include "stagetour/song_file.h"  // install_files
#include "ui/fonts.h"
#include "ui/generation.h"
#include "ui/text_role.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace hydra::ui::detail {

// The status line, on its own wrapping line under the toolbar. News is
// neutral and fades (AppState::kStatusFadeSeconds); a problem is orange and
// stays until its X is clicked.
void render_status_line(AppState& app) {
    // The watcher starts at "seen" for this app's counter, so startup does
    // not start a fade.
    GenerationWatcher& generation = app.library_ui.status_watcher;
    double& shown_at = app.library_ui.status_shown_at;
    if (generation.changed(app.status_generation)) shown_at = ImGui::GetTime();
    if (shown_at < 0.0 || app.status_message.empty()) return;
    if (!app.status_is_problem && ImGui::GetTime() - shown_at > AppState::kStatusFadeSeconds) return;
    if (app.status_is_problem) {
        if (ImGui::SmallButton("X##dismissstatus")) {
            app.dismiss_status();
            return;
        }
        hint("Dismiss");
        ImGui::SameLine();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, app.status_is_problem ? kWarningColor : kDefaultTextColor);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(app.status_message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

std::string analyze_shown_label(int64_t count) {
    return "Analyze shown (" + group_thousands(count) + ")...";
}

namespace {

// The Game folder window's id, which its button's OpenPopup and its own
// BeginPopupModal both name. It is the window's title.
constexpr const char* kGameFolderModalId = "Stage Tour game folder";

// The mode switch's look, from the approved mockup: the open mode's segment
// is light with dark letters, the other is clear.
const ImVec4 kModeOnColor{0xd9 / 255.0f, 0xd9 / 255.0f, 0xd9 / 255.0f, 1.0f};
const ImVec4 kModeOnTextColor{0x15 / 255.0f, 0x15 / 255.0f, 0x15 / 255.0f, 1.0f};
const ImVec4 kModeOffColor{0.0f, 0.0f, 0.0f, 0.0f};
const ImVec4 kModeOffTextColor{0xd0 / 255.0f, 0xd0 / 255.0f, 0xd0 / 255.0f, 1.0f};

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
    if (off && app.batch_running() &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", AppState::kBatchRunningStatus);
}

// The Game folder window, Stage Tour's in place of Clone Hero's Song folders:
// where the install is, how it was found, what the song package holds, how
// many of its songs the library lists, and which database keeps the results.
// With no install it shows the search's reason. Either way "Choose another
// folder..." hands a folder the user picks to
// AppState::choose_stage_tour_folder.
void render_game_folder_window(AppState& app) {
    if (!ImGui::BeginPopupModal(kGameFolderModalId, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextUnformatted(
        "Hydra ships no Stage Tour data. It finds your own Stage Tour install and reads the songs from it.");
    const stagetour::InstallSearch& install = app.stage_tour_install();
    if (install.found()) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kFolderListBg);
        ImGui::BeginChild("installfolder", ImVec2(px(600), ImGui::GetTextLineHeightWithSpacing() + px(8)),
                          ImGuiChildFlags_Borders);
        {
            ScopedFont font(TextRole::Notation);
            text_ellipsized(install.folder.c_str());
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        // The package's song count, read from its index (S2's reader) once
        // per install folder: the index is the package's plain start, so no
        // song is decrypted. A package that cannot be read says why.
        static std::string counted_folder;
        static std::string package_songs;
        // The songs the game hides, read from its manifest through the
        // library scan's own reader, once per install folder. A manifest
        // that cannot be read says why in the "In the library" row.
        static std::vector<app::HiddenSong> hidden_songs;
        static std::string hidden_error;
        if (counted_folder != install.folder) {
            counted_folder = install.folder;
            try {
                const stagetour::PackageIndex index =
                    stagetour::read_package_index_file(stagetour::install_files(install.folder).package);
                package_songs = counted(static_cast<int64_t>(index.songs.size()), "song", "songs");
            } catch (const std::exception& e) {
                package_songs = app::plain_error_line(e);
            }
            hidden_songs.clear();
            hidden_error.clear();
            try {
                stagetour::SongSource source(install.folder, install.decrypt);
                hidden_songs = app::scan_stage_tour_package(source.package(), source.keys(),
                                                            source.decryptor(), install.build_id)
                                   .hidden;
            } catch (const std::exception& e) {
                hidden_error = app::plain_error_line(e);
            }
        }
        const std::string found_by =
            install.found_by == stagetour::InstallSource::ChosenFolder
                ? std::string("The folder you chose")
                : "Steam's library list (app " + std::string(stagetour::kStageTourAppId) + ")";
        const std::string package =
            "version " + std::to_string(stagetour::kPackageVersion) + ", " + package_songs;
        const std::string listed =
            hidden_error.empty() ? app::library_listed_line(app.library.rows().size(), hidden_songs)
                                 : hidden_error;
        const std::string kept_in = std::string(app::database_file_name(app::GameMode::StageTour)) +
                                    ", apart from Clone Hero's " +
                                    std::string(app::database_file_name(app::GameMode::CloneHero));
        if (ImGui::BeginTable("##installfacts", 2, ImGuiTableFlags_SizingFixedFit)) {
            const auto fact = [](const char* name, const std::string& value) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextColored(kNewSongColor, "%s", name);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(value.c_str());
            };
            fact("Found by", found_by);
            fact("Song package", package);
            fact("In the library", listed);
            fact("Results kept in", kept_in);
            ImGui::EndTable();
        }
    } else {
        ImGui::PushStyleColor(ImGuiCol_Text, kWarningColor);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + px(600));
        ImGui::TextUnformatted(install.reason.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }

    if (ImGui::Button("Choose another folder...")) {
        if (auto folder = pick_folder(app)) app.choose_stage_tour_folder(*folder);
    }
    ImGui::SameLine();
    if (ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
    render_status_line(app);
    ImGui::EndPopup();
}

}  // namespace

// The toolbar: the mode switch, the open mode's library-wide actions, then
// the analysis settings, and the last report on the right. Stage Tour's row
// is the mockup's: Game folder..., Scan library and Analyze library..., with
// no dmleaderboards comparison (AppState::dm_comparison_offered).
void render_actions_row(AppState& app) {
    const bool batch_busy = app.batch_running();
    auto busy_tooltip = [&] {
        if (batch_busy && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal |
                                               ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", AppState::kBatchRunningStatus);  // D114 item 12
    };

    mode_segment(app, "Clone Hero", app::GameMode::CloneHero);
    ImGui::SameLine(0.0f, 0.0f);
    mode_segment(app, "Stage Tour", app::GameMode::StageTour);
    ImGui::SameLine();
    const bool stage_tour = app.game_mode() == app::GameMode::StageTour;

    if (stage_tour) {
        if (ImGui::Button("Game folder...")) ImGui::OpenPopup(kGameFolderModalId);
    } else {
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
    }
    ImGui::SameLine();

    const bool scan_off = !app.can_scan();
    begin_disabled_button(scan_off);
    if (ImGui::Button("Scan library")) {
        app.start_scan();
        if (app.scan_job) ImGui::OpenPopup(scan_modal_id(app.game_mode()));
    }
    end_disabled_button(scan_off);
    busy_tooltip();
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
    busy_tooltip();

    // app::dm_report::why_not_comparable says whether these settings can be
    // compared with the leaderboard, asked of the profile the page is built
    // at. When they can't, the button is off and its tooltip is the gate's
    // sentence. Only Clone Hero offers the comparison.
    if (app.dm_comparison_offered()) {
        ImGui::SameLine();
        const std::string refused = app::dm_report::why_not_comparable(app.settings);
        const bool compare_off = !refused.empty();
        begin_disabled_button(compare_off);
        if (ImGui::Button("Compare with dmleaderboards...")) {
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

    // The path report, at the right, when AppState::path_report_button_shown
    // says so. While one builds the button says so, and still opens the
    // window in its building state.
    const bool building = app.path_report_build() == ReportBuild::Building;
    const bool show_report = app.path_report_button_shown();
    const float report_w = std::max(button_slot_width("Open path report"),
                                    button_slot_width("Building path report..."));

    // The analysis settings, after the library actions. Its label is cut
    // short of the path report button.
    render_settings_button(app,
                           show_report ? report_w + ImGui::GetStyle().ItemSpacing.x : 0.0f);

    if (show_report) {
        ImGui::SameLine();
        place_control_at_right_edge(report_w);
        if (ImGui::Button(building ? "Building path report..." : "Open path report",
                          ImVec2(report_w, 0.0f)))
            app.show_path_report();
    }

    render_status_line(app);
    // A bad settings or rules file is not a passing message: it stays under
    // the toolbar for as long as analysis is off.
    analysis_off_notice(app.analysis_off_lines(), /*with_errors=*/true);
    render_folder_manager(app);
    render_game_folder_window(app);
}

}  // namespace hydra::ui::detail
