#include "ui/library_view.h"
#include "ui/library_parts.h"

#include "imgui.h"
#include "ui/details_view.h"
#include "ui/fonts.h"
#include "ui/report_window.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>

#include "ui/app_shell.h"

namespace hydra::ui {

namespace {

// The library pane: heading, search box, chips and table (library_table.cpp),
// or the empty-library message, if there is one to show, when it has no rows.
void render_library_pane(AppState& app) {
    detail::render_library(app);
    if (!app.library.rows().empty()) return;
    const std::string message = detail::empty_library_message(app.settings, app.scan_coming());
    if (!message.empty()) ImGui::TextUnformatted(message.c_str());
}

// The library and, when a song is open, the song panel beside it, in the
// room right of the settings column (render_main_window draws the column
// first, so the width read here is what it leaves). The library's right edge
// drags (ImGuiChildFlags_ResizeX); with no song open the library takes the
// full room. The panel's "Hide library" button
// (library_hidden()) gives the panel the full width instead, and the library
// comes back at its remembered share.
//
// The split is kept as the library's share of the width, in hydra_ui.ini's
// [Hydra][Layout] section, and only a drag changes it. The child itself
// saves nothing (NoSavedSettings): ImGui would save the full width of the
// frames with no song open, clamp it to the largest split on the next open,
// and so squeeze every later panel down to its minimum.
void render_library_and_panel(AppState& app) {
    LibraryViewState& ui = app.library_ui;
    const bool panel = app.details_open();
    const float avail_w = ImGui::GetContentRegionAvail().x;
    // Read once: the panel's button can flip it later this frame.
    const bool library_shown = !(panel && library_hidden());
    if (!library_shown) {
        // Counts as a closed panel, so the split sets its width again from
        // the share when the library comes back.
        ui.panel_was_open = false;
    } else if (panel) {
        const LibrarySplitBounds bounds = library_split_bounds(avail_w);
        ImGui::SetNextWindowSizeConstraints(ImVec2(bounds.min_w, 0.0f),
                                            ImVec2(bounds.max_w, FLT_MAX));
        // Set the width from the share when the panel opens or the room
        // changes. Setting it turns the drag off for that one frame (ImGui
        // drops ResizeX under a SetNextWindowSize), so only then.
        // A new UI scale moves the minimums, so it counts as a change too.
        const bool set_width = !ui.panel_was_open || ui.split_set_for_w != avail_w ||
                               ui.split_set_for_px != px(1.0f);
        if (set_width) {
            ImGui::SetNextWindowSize(ImVec2(library_split_width(avail_w, library_share()), 0.0f),
                                     ImGuiCond_Always);
            ui.split_set_for_w = avail_w;
            ui.split_set_for_px = px(1.0f);
        }
        ImGui::BeginChild("##library", ImVec2(avail_w * kDefaultLibraryShare, 0.0f),
                          ImGuiChildFlags_ResizeX, ImGuiWindowFlags_NoSavedSettings);
        const float w = ImGui::GetWindowWidth();
        // Any other change of width is the user dragging the edge.
        if (!set_width && std::fabs(w - ui.library_w) > 0.5f && avail_w > 0.0f)
            remember_library_share(w / avail_w);
        ui.library_w = w;
        ui.panel_was_open = true;
    } else {
        ImGui::BeginChild("##library", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoSavedSettings);
        ui.panel_was_open = false;
    }
    if (library_shown) {
        render_library_pane(app);
        ImGui::EndChild();
    } else {
        // The pane's own tick (render_library): with the library hidden, a
        // finished scan is still collected.
        app.tick_library(ImGui::GetTime());
    }

    if (panel) {
        if (library_shown) ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kPanelBg);
        ImGui::BeginChild("##songpanel", ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleColor();
        render_song_panel(app);
        ImGui::EndChild();
    }
}

}  // namespace

LibrarySplitBounds library_split_bounds(float room) {
    const float min_w = px(kMinLibraryW);
    return {min_w, std::max(min_w, room - px(kMinSongPanelW))};
}

float library_split_width(float room, float share) {
    const LibrarySplitBounds b = library_split_bounds(room);
    return std::clamp(share * room, b.min_w, b.max_w);
}

namespace {

// The primary window: fixed to the full viewport, no title bar/resize/
// move/collapse of its own -- a single window that IS the app rather than a
// panel floating inside it. The main window and the startup screen both begin
// it here; the caller ends it.
void begin_hydra_window() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    // Not NoSavedSettings: the library table's resizable column widths save
    // through the window's settings (tables inherit the flag), and losing
    // them every launch made resizing columns pointless. Position/size are
    // forced every frame anyway, so nothing else can drift.
    ImGui::Begin("Hydra", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
}

// The box a store open shows once store_open_shown() says so: its words and
// its bar, centred in the room the Hydra window had when it began (`top` and
// `room`, read right after begin_hydra_window). The startup screen draws it on
// an empty window; the main window draws it over the old mode's library while
// a mode switch opens the new mode's store. Drawn last, so it lies on top.
void render_store_open_box(AppState& app, ImVec2 top, ImVec2 room) {
    if (!app.store_open_shown()) return;
    const StoreOpenProgress p = app.store_open_progress();
    const bool bar = p.rows_total > 0;
    // The box's height, to centre it: one row per line it draws.
    const ImGuiStyle& style = ImGui::GetStyle();
    const int text_rows = p.upgrading ? 3 : 1;
    const float box_h = text_rows * ImGui::GetTextLineHeightWithSpacing() +
                        (bar ? ImGui::GetFrameHeightWithSpacing() : 0.0f) +
                        2.0f * style.WindowPadding.y;
    const float box_w = px(kProgressBoxWidth);
    ImGui::SetCursorPos(ImVec2(top.x + std::max(0.0f, (room.x - box_w) * 0.5f),
                               top.y + std::max(0.0f, (room.y - box_h) * 0.5f)));
    ImGui::BeginChild("##startup", ImVec2(box_w, 0.0f),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY |
                          ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoSavedSettings);
    if (p.upgrading) {
        ImGui::TextWrapped("%s", StoreOpenProgress::kUpgradeHeading);
        ImGui::TextWrapped("%s", StoreOpenProgress::kUpgradeNote);
    }
    ImGui::TextUnformatted(p.label().c_str());
    if (bar) {
        // The store's counts: rows of one library file, far below INT_MAX.
        progress_bar_counted(static_cast<int>(p.rows_done), static_cast<int>(p.rows_total));
    }
    ImGui::EndChild();
}

}  // namespace

void render_startup_screen(AppState& app) {
    begin_hydra_window();
    render_store_open_box(app, ImGui::GetCursorPos(), ImGui::GetContentRegionAvail());
    ImGui::End();
}

void render_main_window(AppState& app) {
    begin_hydra_window();
    // Where the open box goes if a mode switch's open runs long: the same
    // place the startup screen puts it.
    const ImVec2 box_top = ImGui::GetCursorPos();
    const ImVec2 box_room = ImGui::GetContentRegionAvail();

    // Both report jobs are collected by AppState::update_background_jobs,
    // which hands their results to the report windows.

    // Reap a ladder fetch left running when the picker was dismissed: it has
    // nothing left to show, and its thread should be joined.
    if (!app.dm_picker_open && app.dm_fetch_finished()) app.dismiss_dm_fetch();

    // Every scan but the toolbar button's lands here (AppState::request_scan).
    // start_scan may refuse, and says why itself.
    if (app.request_scan) {
        app.request_scan = false;
        app.start_scan();
    }

    // The version bar is the window's first row, above the toolbar.
    detail::render_version_bar(app);
    detail::render_actions_row(app);
    // The settings column, while open, starts straight under its button on
    // the left edge. Everything else under the toolbar goes in one group on
    // its line, so it shares the room to the column's right; with the column
    // folded that room is the full width. A group keeps the Hydra window's
    // ID stack, which the folder manager's modal needs (its button opened it
    // from this window).
    detail::render_settings_column(app);
    ImGui::BeginGroup();
    detail::render_toolbar_notices(app);
    // The scan and batch strips sit between the toolbar and the library (the
    // Batch mockup).
    detail::render_scan_strip(app);
    detail::render_scan_done(app);
    detail::announce_other_library_scan(app);
    detail::render_batch_strip(app);
    detail::render_batch_done(app);
    // The library pane's tick collects a finished scan (AppState::collect_scan),
    // so a job that goes inside this call is one that just ended.
    const bool had_scan = app.scan_held();
    render_library_and_panel(app);
    if (had_scan && !app.scan_held()) detail::announce_finished_scan(app);
    ImGui::EndGroup();
    render_store_open_box(app, box_top, box_room);

    detail::render_batch_confirm(app);
    if (app.dm_picker_open) detail::render_dm_picker_modal(app);

    ImGui::End();

    // The report windows (D103), each its own OS window beside this one,
    // called every frame, open or not: a hidden window lets go of a result a
    // newer one replaced (D280), and otherwise keeps its rows (D271 item 7).
    // Each window clears its slot's window_open itself when it closes. The
    // path report's close then runs AppState::close_path_report through the
    // window's close callback, which ends a question the window was asking.
    draw_path_report_window(&app.path_report.window_open, path_report_input(app),
                            *app.path_window_ui);
    draw_dm_report_window(&app.dm_report.window_open, dm_report_input(app), *app.dm_window_ui);
}

}  // namespace hydra::ui
