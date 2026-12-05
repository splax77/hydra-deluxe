// The dmleaderboards comparison's window: the shared report frame
// (ui/report_window.h) filled with the comparison's rows, columns
// (app/dm_report_view.h), tiles (dm_tiles) and its Status control.

#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/dm_report_view.h"
#include "app/export_name.h"  // local_date, dm_report_export_name
#include "app/html_page.h"  // charts_search_hint
#include "app/user_messages.h"
#include "imgui.h"
#include "ui/app_state.h"  // AppState
#include "ui/report_window.h"

namespace hydra::ui {

// Everything the window keeps between frames. A new result starts it fresh.
struct DmWindow : report_frame::WindowState<app::dm_report::GeneratedDmReport,
                                           app::dm_report::DmReportRow,
                                           app::dm_report_view::StatusChoice> {
    int status = app::report_view::kEveryRowChoice;
};

std::shared_ptr<DmWindow> new_dm_window() { return std::make_shared<DmWindow>(); }

namespace {

using app::dm_report::DmReportRow;
using app::dm_report::GeneratedDmReport;
using app::report_view::TableView;
namespace dm_view_rules = app::dm_report_view;

// The heading's words after "Hydra", which also name the exported sheet.
constexpr const char* kDmHeading = "vs dmleaderboards";

// The controls' choices, handed to the view.
void apply_filters(DmWindow& w) {
    w.view->set_search(w.memory.search);
    w.view->set_keep(dm_view_rules::dm_keep(w.choices[static_cast<size_t>(w.status)].status));
    w.tiles_dirty = true;
}

// Lets the window's view of the rows go, and the cells fitted from them.
void drop_rows(DmWindow& w) {
    w.view.reset();
    w.widths = {};
    w.memory.fitted.clear();
    w.tiles.clear();
}

void rebuild(DmWindow& w, const std::shared_ptr<const GeneratedDmReport>& result) {
    drop_rows(w);
    w.memory.reset();
    w.status = app::report_view::kEveryRowChoice;
    w.tiles_dirty = true;
    w.built_from = result;
    if (!result || result->rows.empty()) return;
    std::vector<std::string> texts;
    texts.reserve(result->rows.size());
    for (const DmReportRow& r : result->rows) texts.push_back(dm_view_rules::dm_search_text(r));
    w.view = std::make_unique<TableView<DmReportRow>>(
        app::report_view::shared_rows(result, &GeneratedDmReport::rows), std::move(texts),
        dm_view_rules::dm_columns());
    w.widths = report_frame::measure(*w.view);
    w.view->set_sort({dm_view_rules::dm_first_sort()});
    w.choices = dm_view_rules::status_choices();
    w.labels.clear();
    for (const dm_view_rules::StatusChoice& c : w.choices) w.labels.push_back(c.label);
    apply_filters(w);
}

// Tiles, controls, count line and table: a Ready comparison with rows.
void draw_body(DmWindow& w, const report_frame::Frame& frame, const DmReportInput& input) {
    TableView<DmReportRow>& view = *w.view;
    if (w.tiles_dirty) {
        w.tiles = app::dm_report::dm_tiles(view.rows(), view.visible());
        w.tiles_dirty = false;
    }
    report_frame::tiles(w.tiles);

    if (report_frame::search_box(w.memory, app::html::charts_search_hint().c_str()))
        apply_filters(w);
    if (report_frame::dropdown("##status", w.labels, w.status)) apply_filters(w);
    report_frame::count_line(w.memory, view.count_line(dm_view_rules::kNoun));

    if (view.visible().empty()) {
        if (report_frame::nothing_matches()) {
            w.memory.clear_search();
            w.status = app::report_view::kEveryRowChoice;
            apply_filters(w);
        }
        return;
    }
    report_frame::table("##dmtable", w.memory, view, w.widths, dm_row_look(), input.callbacks,
                        ImGui::GetContentRegionAvail().y - report_frame::footer_height(frame));
}

// Whose scores the window shows: the one place that picks between the last
// player picked (AppState::dm_player_name, set before that player's scores
// fetch) and the report's own username. Anything that names the
// comparison's player asks here rather than choosing again.
std::string comparison_player(const std::string& picked, const GeneratedDmReport* result) {
    if (!picked.empty()) return picked;
    return result ? result->username : std::string();
}

}  // namespace

report_frame::RowLook<DmReportRow> dm_row_look() {
    report_frame::RowLook<DmReportRow> look;
    look.chip = [](const DmReportRow& r) { return app::dm_report::status_token(r.status); };
    // A score whose chart the library doesn't list has nothing to select
    // (D103 item 12).
    look.clickable = [](const DmReportRow& r) {
        return r.status != app::dm_report::kStatusNotInLibrary;
    };
    look.unclickable_hint =
        app::dm_report::status_words(app::dm_report::kStatusNotInLibrary).name;
    return look;
}

void draw_dm_report_window(bool* open, const DmReportInput& input, DmWindow& w) {
    if (!*open) {
        w.memory.was_open = false;
        // The view keeps its whole result alive (shared_rows), so a result
        // that replaced it while hidden lets it go now, not at the reopen.
        if (!report_frame::same_result(w.built_from, input.result)) drop_rows(w);
        return;
    }
    if (!report_frame::same_result(w.built_from, input.result)) rebuild(w, input.result);
    const GeneratedDmReport* result = input.result.get();
    const std::string player = comparison_player(input.player, result);

    report_frame::Frame frame = report_frame::frame_from(input);
    frame.window_name = "dmleaderboards: " + player + " \xE2\x80\x94 Hydra###dmreport";  // U+2014
    frame.heading = kDmHeading;
    frame.export_excel =
        report_frame::export_action(w.view.get(), dm_row_look(), kDmHeading, input.callbacks);
    // The picker box's two sentences; the server gives no count.
    frame.building_lines = {app::kComparisonBuilding, app::kLeaderboardWaking};
    frame.failure_sentence = app::kComparisonFailed;
    frame.compare_another = true;
    // A player with no scores: the counts as the picker box gave them.
    if (result && !w.view) frame.empty_text = app::dm_report::counts_phrase(result->stats);

    if (report_frame::begin(open, frame, w.memory) && w.view) draw_body(w, frame, input);
    report_frame::end(open, frame, w.memory);
}

DmReportInput dm_report_input(AppState& app) {
    const DmReportSlot& slot = app.dm_report;
    DmReportInput in = input_from_slot(slot, app.dm_report_build());
    in.player = app.dm_player_name();
    // The row index is into this frame's result, which the click keeps alive.
    // A score the library doesn't list never calls it (the window's
    // clickable rule). A click selects the chart and never switches the chart
    // mode, whichever mode the comparison was built in (D310 item 3).
    in.callbacks.row_click = [&app, result = slot.result](size_t row) {
        app.select_chart(result->rows[row].identifier);
    };
    in.callbacks.refresh = [&app] { app.request_dm_report(); };
    in.callbacks.try_again = [&app] { app.request_dm_report(); };
    // Cancel while fetching closes the window and goes back to the player
    // list (D103 item 10).
    in.callbacks.cancel = [&app] {
        app.cancel_dm_report();
        app.dm_report.window_open = false;
        app.dm_report.export_note = {};
        app.reopen_dm_picker();
    };
    in.callbacks.compare_another = [&app] { app.reopen_dm_picker(); };
    // Called from the window's header, so the window being drawn is the
    // report window, which the save dialog sits over. The file names the
    // player the window's title names.
    in.callbacks.export_excel = [&app](const app::xlsx::Sheet& sheet) {
        const std::string player = comparison_player(app.dm_player_name(), app.dm_report.result.get());
        app.export_report(sheet,
                          app::dm_report_export_name(player, app::local_date(std::time(nullptr))),
                          ImGui::GetWindowViewport()->PlatformHandleRaw, app.dm_report.export_note);
    };
    // The window clears window_open itself through its `open` flag; the
    // export line goes with the close.
    in.callbacks.close = [&app] { app.dm_report.export_note = {}; };
    return in;
}

}  // namespace hydra::ui
