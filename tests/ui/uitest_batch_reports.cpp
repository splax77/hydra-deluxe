#include <algorithm>  // sort
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "uitest_harness.h"

#include "../db_file_sql.h"  // tests/ is not on the runner's include path
#include "../doors/background_jobs_door.h"

#include "app/analysis.h"
#include "app/config.h"
#include "app/user_messages.h"  // database_read_sentence
#include "core/model.h"
#include "imgui_internal.h"
#include "ui/app_state.h"
#include "ui/library_jobs.h"
#include "ui/library_parts.h"  // analyze_shown_label, batch_strip_progress

namespace fs = std::filesystem;

namespace uitest {

namespace {

// A child window of the main window, or null. Child window names are
// mangled, so go through WindowInfo; NoError because "not there" is a result.
ImGuiWindow* child_window(ImGuiTestContext* ctx, const char* path) {
    return ctx->WindowInfo(path, ImGuiTestOpFlags_NoError).Window;
}

// Waits until the finished batch's path report has landed in its slot.
bool wait_report_landed(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    return wait_until(ctx, [&] {
        return h.app->report_started &&
               h.app->path_report_build() != hydra::ui::ReportBuild::Building;
    }, 60);
}

// How many library rows the scan the test just ran listed. A fresh store
// holds no result, so a whole-library batch runs every one of them (D76:
// every copy of a chart is a row).
int64_t scanned_rows(Harness& h) {
    return static_cast<int64_t>(h.app->library.rows().size());
}

}  // namespace

// The running strip's progress words come from the strip's own function.
using hydra::ui::detail::batch_strip_progress;

// The background jobs, asked through the tests' door.
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

// Start a whole-library batch from the main window, through the confirm.
// Leaves the ref on the confirm. Shared with uitest_report_windows.cpp, which
// declares it.
void start_library_batch(ImGuiTestContext* ctx) {
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->SetRef("//Analyze library");
    ctx->ItemClick("Start analyzing");
}

// Narrow the library to charts matching `search` and batch them through the
// confirm; waits for the batch and its report to finish. Shared with
// uitest_report_windows.cpp, which declares it.
bool batch_search(ImGuiTestContext* ctx, const std::string& search) {
    Harness& h = harness(ctx);
    ctx->SetRef("//Hydra");
    ctx->ItemInputValue("**/##search", search.c_str());
    if (!wait_until(ctx, [&] { return h.app->search == search; }, 5)) return false;
    const std::string label = hydra::ui::detail::analyze_shown_label(
        static_cast<int64_t>(h.app->library_shown_count()));
    ctx->ItemClick(label.c_str());
    ctx->SetRef("//Analyze library");
    ctx->ItemClick("Start analyzing");
    return wait_until(ctx, [&] {
               return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch);
           }, 300) &&
           wait_report_landed(ctx);
}

// Click the finished strip's X and wait for the strip to go. Shared with
// uitest_report_windows.cpp, which declares it.
void dismiss_done(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return child_window(ctx, "//Hydra/##batchdone") != nullptr; }, 5));
    if (ctx->IsError()) return;
    ctx->SetRef(child_window(ctx, "//Hydra/##batchdone"));
    ctx->ItemClick("X##dismissdone");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
    ctx->SetRef("//Hydra");
}

// The tables the open "Analyze library" confirm drew on the last frame, top to
// bottom; none when the box is not open. Shared with uitest_stagetour.cpp,
// which declares it.
std::vector<ImGuiTable*> batch_confirm_tables(ImGuiTestContext* ctx) {
    std::vector<ImGuiTable*> out;
    const ImGuiWindow* box = ctx->WindowInfo("//Analyze library", ImGuiTestOpFlags_NoError).Window;
    if (box == nullptr) return out;
    ImGuiContext& g = *ImGui::GetCurrentContext();
    for (int i = 0; i < g.Tables.GetMapSize(); ++i)
        if (ImGuiTable* t = g.Tables.TryGetMapData(i))
            if (t->InnerWindow == box && t->LastFrameActive == box->LastFrameActive)
                out.push_back(t);
    std::sort(out.begin(), out.end(),
              [](const ImGuiTable* a, const ImGuiTable* b) { return a->OuterRect.Min.y < b->OuterRect.Min.y; });
    return out;
}

namespace {

// The running strip shows the chart being worked on and live counts. Its Stop
// button and its width must not move as they change. The gate steps the run
// one chart at a time, so the strip is provably on screen for every change.
void test_batch_strip_drift(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const int64_t rows = scanned_rows(h);
    BatchGate gate;
    start_library_batch(ctx);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return gate.started() >= 1; }, 30));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return child_window(ctx, "//Hydra/##batchstrip") != nullptr; }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);  // auto-sized children settle a frame after their content changes
    ImGuiWindow* strip = child_window(ctx, "//Hydra/##batchstrip");
    IM_CHECK(strip != nullptr);
    ctx->SetRef(strip);
    const ImRect stop0 = ctx->ItemInfo("Stop").RectFull;
    const float width0 = strip->Size.x;
    for (int step = 1; step <= 6; ++step) {
        // Chart `step` finishes and is counted; the next one starts and is
        // held. Every frame until then (and two after, so the screen shows
        // it), Stop and the strip stay put.
        gate.allow(step);
        // A test limit the user approved (D43), not an app setting. The batch
        // runs on a worker thread, so it is a real-work limit (WaitLimit).
        const WaitLimit limit(WaitKind::RealWork, 60);
        int frames_after = 2;
        while (frames_after > 0) {
            IM_CHECK(!limit.run_out());
            ctx->Yield();
            if (gate.started() > step &&
                BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot()->completed >= step)
                --frames_after;
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            strip = child_window(ctx, "//Hydra/##batchstrip");
            IM_CHECK(strip != nullptr);  // the gate holds the run open
            ctx->SetRef(strip);
            const ImRect stop = ctx->ItemInfo("Stop").RectFull;
            IM_CHECK_FLOAT_NEAR_EQ(stop.Min.x, stop0.Min.x, 0.01f);
            IM_CHECK_FLOAT_NEAR_EQ(stop.Min.y, stop0.Min.y, 0.01f);
            IM_CHECK_FLOAT_NEAR_EQ(strip->Size.x, width0, 0.01f);
        }
        // With one worker, chart `step` is counted (with every copy of it,
        // D76) and the next one is held, so the job's count and chart stay
        // put until the next allow(). The strip's drawn line names that count,
        // out of the rows the scan listed, and that chart.
        const hydra::ui::BatchJob::Snapshot s = *BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot();
        IM_CHECK_EQ_NO_RET(static_cast<int64_t>(s.total), rows);
        IM_CHECK_NO_RET(!s.current_title.empty());
        const std::string text = visible_text(h);
        IM_CHECK_NO_RET(text.find(batch_strip_progress(false, false, s.completed, rows)) != std::string::npos);
        IM_CHECK_NO_RET(text.find("Now: " + s.current_title) != std::string::npos);
        if (ctx->IsError()) return;
    }
    BackgroundJobsTestDoor::jobs(*h.app).stop_batch();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch); }, 300));
    if (ctx->IsError()) return;
    dismiss_done(ctx);
}

void test_settings_and_reports(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;

    // A view-setting toggle lands in the INI at once.
    bool before = h.app->settings.view_bass2x;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");
    ctx->Yield();
    IM_CHECK_NO_RET(h.app->settings.view_bass2x != before);
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).view_bass2x != before);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");  // restore
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // Batch-analyze just the first chart (search narrows the batch), which
    // builds the path report; with auto-open off its window stays shut.
    // In quotes, so the word search matches the title as one phrase.
    const std::string title = "\"" + h.app->library_row_at(0).title + "\"";
    IM_CHECK_NO_RET(batch_search(ctx, title));
    IM_CHECK_NO_RET(h.app->path_report_build() == hydra::ui::ReportBuild::Ready);
    IM_CHECK_NO_RET(!h.app->path_report.window_open);
    if (ctx->IsError()) return;
    ctx->SetRef(child_window(ctx, "//Hydra/##batchdone"));
    ctx->ItemClick("Open report");
    IM_CHECK_NO_RET(h.app->path_report.window_open);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(window_named("###pathreport") != nullptr);
    if (ctx->IsError()) return;
    dismiss_done(ctx);
}

// The path report's buttons: the toolbar's "Open path report" appears once a
// report exists, "Open automatically" persists and then opens the next report
// by itself, and "Also re-analyze" re-analyzes a stored chart.
void test_report_buttons(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    // Offered with nothing built: opening analyzes the library first.
    IM_CHECK_NO_RET(ctx->ItemExists("**/Open path report"));

    // Batch just the first chart (the search narrows the batch).
    const std::string title = "\"" + h.app->library_row_at(0).title + "\"";
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(batch_search(ctx, title));
    IM_CHECK_NO_RET(!h.app->path_report.window_open);  // auto-open is off

    // Tick "Open automatically" in the finished strip: it persists at once.
    if (ctx->IsError()) return;
    ctx->SetRef(child_window(ctx, "//Hydra/##batchdone"));
    ctx->ItemClick("Open automatically");
    IM_CHECK_NO_RET(h.app->settings.auto_open_report);
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).auto_open_report);
    if (ctx->IsError()) return;
    dismiss_done(ctx);
    if (ctx->IsError()) return;

    // The toolbar now offers the report, and opens its window on a click.
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("**/Open path report"); }, 5));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Open path report");
    IM_CHECK_NO_RET(h.app->path_report.window_open);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(window_named("###pathreport") != nullptr);
    h.app->close_path_report();  // the window's X, through its close callback

    // "Also re-analyze" re-analyzes the stored chart, and the confirm says so.
    const std::string label = hydra::ui::detail::analyze_shown_label(
        static_cast<int64_t>(h.app->library_shown_count()));
    if (ctx->IsError()) return;
    ctx->ItemClick(label.c_str());
    ctx->Yield(2);
    ctx->SetRef("//Analyze library");
    // The box is found by its id after ###, the same in every game. Its words
    // name songs by the open game's word (GameRules::songs_word); the check
    // fails if the box draws some other word.
    ctx->ItemCheck("###redo");
    IM_CHECK_NO_RET(h.app->batch_redo);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    const std::string redo_words = std::string("Also re-analyze ") +
                                   hydra::app::game_rules(h.app->game_mode()).songs_word +
                                   " that already have a result";
    IM_CHECK_NO_RET(visible_text(h).find(redo_words) != std::string::npos);
    IM_CHECK_NO_RET(visible_text(h).find("re-analyzing 1 that already has a result") != std::string::npos);
    if (ctx->IsError()) return;
    ctx->ItemClick("Cancel");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    if (ctx->IsError()) return;
    IM_CHECK(batch_search(ctx, title));
    IM_CHECK_EQ_NO_RET(BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot()->skipped, 0);  // nothing skipped: redone

    // With auto-open on, the new report opened its window by itself.
    IM_CHECK_NO_RET(h.app->path_report.window_open);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(window_named("###pathreport") != nullptr);
    if (ctx->IsError()) return;
    dismiss_done(ctx);
    h.app->batch_redo = false;
}

// With "Note Shuffle" ticked, the confirm's settings line names it after the
// drum settings; unticked, the line is as before.
void test_batch_confirm_note_shuffle(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemCheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_noteshuffle; }, 5));

    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    IM_CHECK_NO_RET(visible_text(h).find("Expert \xC2\xB7 Pro Drums \xC2\xB7 2x Bass \xC2\xB7 Note Shuffle") !=
             std::string::npos);
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);

    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.view_noteshuffle; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    const std::string text = visible_text(h);
    IM_CHECK_NO_RET(text.find("Expert \xC2\xB7 Pro Drums \xC2\xB7 2x Bass") != std::string::npos);
    // The settings panel's own row still reads "Note Shuffle"; only the
    // confirm's line drops it.
    IM_CHECK_NO_RET(text.find("\xC2\xB7 Note Shuffle") == std::string::npos);
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
}

// The confirm's "Safe paths" line (Safe paths plan, S3 check C): it reads the
// value describe_settings gives the settings the app holds, "on" on a fresh
// settings file and "off" once the panel's box is unticked.
void test_batch_confirm_safe_paths(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    using hydra::ui::detail::kSafePathsName;
    auto confirm_reads = [&](bool on) {
        ctx->SetRef("//Hydra");
        ctx->ItemClick("Analyze library...");
        ctx->Yield(2);
        IM_CHECK_NO_RET(h.app->batch_confirm_pending);
        const std::string word =
            hydra::app::describe_settings(h.app->settings.to_analysis_settings()).safe_paths;
        IM_CHECK_EQ_NO_RET(hydra::ui::detail::batch_settings_summary(h.app->settings).safe_paths, word);
        IM_CHECK_EQ_NO_RET(word, std::string(on ? "on" : "off"));
        // ImGui's text log writes a table row's cells on one line, each after
        // a "|"; the fill card test in pbtest_coach.cpp reads its rows the
        // same way.
        const std::string row = std::string(kSafePathsName) + " | " + word;
        if (!on_screen(h, row))
            IM_ERRORF("the confirm has no row reading \"%s\"", row.c_str());
        if (ctx->IsError()) return;
        ctx->KeyPress(ImGuiKey_Escape);
        ctx->Yield(2);
        IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    };
    IM_CHECK_NO_RET(h.app->settings.safe_paths);
    if (ctx->IsError()) return;
    confirm_reads(true);
    if (ctx->IsError()) return;

    ctx->SetRef("//Hydra");
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##safepaths");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.safe_paths; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    confirm_reads(false);
}

// The confirm lists every setting and the real count; Escape backs out,
// Enter starts, and the batch runs in the strip, not a modal.
void test_batch_confirm(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    std::string text = visible_text(h);
    // The store is fresh, so the question is the no-result one, and it counts
    // every row the scan just listed. Its wording is batch_question's.
    IM_CHECK_EQ_NO_RET(h.app->batch_scope_with_result(), 0);
    const std::string question = h.app->batch_question(false);
    IM_CHECK_NO_RET(text.find(question) != std::string::npos);
    IM_CHECK_NO_RET(question.find(hydra::counted(scanned_rows(h), "chart", "charts")) != std::string::npos);
    // Every setting the run will use is listed, in the words
    // batch_settings_summary gives the settings the app holds.
    const hydra::ui::detail::BatchSettingsSummary settings =
        hydra::ui::detail::batch_settings_summary(h.app->settings);
    for (const std::string* line : {&settings.difficulty, &settings.sp_cap, &settings.fills,
                                    &settings.early_fill, &settings.speed, &settings.score_range,
                                    &settings.path_limit, &settings.safe_paths}) {
        if (line->empty() || text.find(*line) == std::string::npos)
            IM_ERRORF("the confirm does not list the setting \"%s\"", line->c_str());
    }
    if (ctx->IsError()) return;
    ctx->SetRef("//Analyze library");
    // Nothing has a result yet, so there is nothing to re-analyze.
    // The re-analyze box, by its id after ###, the same in every game.
    IM_CHECK_NO_RET((ctx->ItemInfo("###redo").ItemFlags & ImGuiItemFlags_Disabled) != 0);

    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
    if (ctx->IsError()) return;

    BatchGate gate;  // hold the run open, or it can end before the strip draws
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    ctx->KeyPress(ImGuiKey_Enter);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch); }, 5));
    IM_CHECK_NO_RET(!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));  // no modal while it runs
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return child_window(ctx, "//Hydra/##batchstrip") != nullptr; }, 10));
    BackgroundJobsTestDoor::jobs(*h.app).stop_batch();
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch); }, 300));
    if (ctx->IsError()) return;
    dismiss_done(ctx);
}

// The confirm box's layout in Clone Hero (T3-A1 to A4). Cancel starts on the
// re-analyze checkbox's left edge, with Start analyzing after it: fails if
// the buttons stay on the right. The settings are three tables, one per group
// of the settings column, with no outer border, their values starting at one
// x: fails if the list stays one bordered block or a group's values start
// elsewhere. Each group's title is drawn, and under it each of that group's
// lines as a "name | value" row (ImGui's text log writes a table row's cells
// that way): fails if a heading or a line is missing or under another
// heading. The groups are evenly spaced: fails if the gap from the first
// table to the second differs from the gap from the second to the third.
void test_batch_confirm_layout(ImGuiTestContext* ctx) {
    using hydra::ui::detail::BatchConfirmLine;
    using hydra::ui::detail::SettingGroup;
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->game_mode() == hydra::app::GameMode::CloneHero);
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    if (ctx->IsError()) return;

    // T3-A1: the buttons on the left edge, Cancel first.
    ctx->SetRef("//Analyze library");
    const ImRect redo = ctx->ItemInfo("###redo").RectFull;
    const ImRect cancel = ctx->ItemInfo("Cancel").RectFull;
    const ImRect start = ctx->ItemInfo("Start analyzing").RectFull;
    IM_CHECK_EQ_NO_RET(cancel.Min.x, redo.Min.x);
    IM_CHECK_GE_NO_RET(start.Min.x, cancel.Max.x);
    if (ctx->IsError()) return;

    // T3-A2: three borderless tables whose values start at one x.
    const std::vector<ImGuiTable*> tables = batch_confirm_tables(ctx);
    IM_CHECK_EQ_NO_RET(tables.size(), size_t{3});
    if (ctx->IsError()) return;
    for (const ImGuiTable* t : tables) {
        IM_CHECK_EQ_NO_RET(t->Flags & ImGuiTableFlags_BordersOuter, 0);
        IM_CHECK_EQ_NO_RET(t->ColumnsCount, 2);
        if (ctx->IsError()) return;
        // Each name cell is its text plus a spacer, so the edges can differ by
        // float rounding; a group fitted to its own names differs by px.
        IM_CHECK_LE_NO_RET(ImFabs(t->Columns[1].MinX - tables.front()->Columns[1].MinX), 0.01f);
    }
    if (ctx->IsError()) return;

    // T3-A3: each group's title, then its lines, in the box's drawn text. The
    // box's text runs from its question to its last button.
    const std::string text = h.frame_text.text;
    const std::string question = h.app->batch_question(h.app->batch_redo);
    const size_t box_start = text.find(question);
    IM_CHECK_NO_RET(box_start != std::string::npos);
    if (ctx->IsError()) return;
    const size_t box_end = text.find("Start analyzing", box_start);
    IM_CHECK_NO_RET(box_end != std::string::npos);
    if (ctx->IsError()) return;
    const std::string box_text = text.substr(box_start + question.size(), box_end - box_start - question.size());
    const hydra::app::GameMode mode = h.app->game_mode();
    const std::vector<BatchConfirmLine> lines = hydra::ui::detail::batch_confirm_lines(h.app->settings, mode);
    size_t at = 0;
    for (const SettingGroup group : {SettingGroup::Chart, SettingGroup::Rules, SettingGroup::PathsKept}) {
        const std::string title = hydra::ui::detail::setting_group_title(group, mode);
        at = box_text.find(title, at);
        if (at == std::string::npos) {
            IM_ERRORF("the confirm has no heading \"%s\" after the one before it", title.c_str());
            return;
        }
        at += title.size();
        for (const BatchConfirmLine& line : lines) {
            if (hydra::ui::detail::setting_group(line.setting) != group) continue;
            const std::string row = line.name + " | " + line.value;
            at = box_text.find(row, at);
            if (at == std::string::npos) {
                IM_ERRORF("the confirm has no row \"%s\" under \"%s\"", row.c_str(), title.c_str());
                return;
            }
            at += row.size();
        }
    }

    // T3-A4: the groups evenly spaced.
    const float first_gap = tables[1]->OuterRect.Min.y - tables[0]->OuterRect.Max.y;
    const float second_gap = tables[2]->OuterRect.Min.y - tables[1]->OuterRect.Max.y;
    IM_CHECK_LE_NO_RET(ImFabs(first_gap - second_gap), 0.01f);  // within float rounding
    if (ctx->IsError()) return;

    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
}

// The strip with several workers at once, as the real app runs a batch. Three
// workers each hold a chart at the gate, so three charts run together. The
// strip counts each one as it finishes, Pause stops new charts while the
// running ones finish, Resume refills every worker, and Stop drops the charts
// still running without counting them.
void test_batch_strip_workers(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const int64_t rows = scanned_rows(h);
    // The words themselves, pinned as literals: the strip checks below call
    // the function, so only these fail if a lead word or the count text changes.
    IM_CHECK_STR_EQ_NO_RET(batch_strip_progress(false, false, 0, 3).c_str(), "Analyzing...  0 of 3");
    IM_CHECK_STR_EQ_NO_RET(batch_strip_progress(false, true, 2, 10).c_str(), "Paused  2 of 10");
    IM_CHECK_STR_EQ_NO_RET(batch_strip_progress(true, false, 1234, 5678).c_str(),
                    "Stopping...  1,234 of 5,678");
    IM_CHECK_STR_EQ_NO_RET(batch_strip_progress(true, true, 1, 2).c_str(), "Stopping...  1 of 2");
    if (ctx->IsError()) return;
    constexpr int kWorkers = 3;
    BatchGate gate(kWorkers);
    start_library_batch(ctx);

    // Frames run for a while with nothing let through. A fourth chart can
    // never reach the gate: every worker is busy. Three workers and a
    // 10-frame, 2 ms settle are test limits the user approved (D43).
    auto settle = [&] {
        for (int i = 0; i < 10; ++i) {
            ctx->Yield();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };
    auto strip_text = [&] { return visible_text(h); };
    auto has = [&](const std::string& s) { return strip_text().find(s) != std::string::npos; };

    IM_CHECK_NO_RET(wait_until(ctx, [&] { return gate.started() == kWorkers; }, 30));
    if (ctx->IsError()) return;
    settle();
    IM_CHECK_EQ_NO_RET(gate.started(), kWorkers);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return child_window(ctx, "//Hydra/##batchstrip") != nullptr; }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(has(batch_strip_progress(false, false, 0, rows)));
    IM_CHECK_NO_RET(has("Now: "));
    if (ctx->IsError()) return;
    ImGuiWindow* strip = child_window(ctx, "//Hydra/##batchstrip");
    IM_CHECK_NO_RET(strip != nullptr);
    if (ctx->IsError()) return;
    ctx->SetRef(strip);
    const ImRect stop0 = ctx->ItemInfo("Stop").RectFull;

    // Two charts finish. Their workers each take the next chart, so three
    // are held again and two are counted.
    gate.allow(2);
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot()->completed == 2 &&
               gate.started() == 2 + kWorkers;
    }, 60));
    IM_CHECK_NO_RET(has(batch_strip_progress(false, false, 2, rows)));
    if (ctx->IsError()) return;
    const ImRect stop1 = ctx->ItemInfo("Stop").RectFull;
    IM_CHECK_FLOAT_NEAR_EQ(stop1.Min.x, stop0.Min.x, 0.01f);
    IM_CHECK_FLOAT_NEAR_EQ(stop1.Min.y, stop0.Min.y, 0.01f);

    // Pause with three charts running. They finish and are counted, but no
    // worker starts another.
    ctx->ItemClick("Pause");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot()->paused; }, 5));
    gate.allow(2 + kWorkers);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot()->completed == 2 + kWorkers;
    }, 60));
    if (ctx->IsError()) return;
    settle();
    IM_CHECK_EQ_NO_RET(gate.started(), 2 + kWorkers);
    IM_CHECK_NO_RET(has(batch_strip_progress(false, true, 2 + kWorkers, rows)));
    IM_CHECK_NO_RET(!has("Now: "));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("Resume"));

    // Resume fills every worker again.
    if (ctx->IsError()) return;
    ctx->ItemClick("Resume");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return gate.started() == 2 + 2 * kWorkers; }, 30));
    IM_CHECK_NO_RET(has(batch_strip_progress(false, false, 2 + kWorkers, rows)));
    IM_CHECK_NO_RET(has("Now: "));

    // Stop: the three held charts are dropped, not counted and not failed.
    if (ctx->IsError()) return;
    ctx->ItemClick("Stop");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch); }, 300));
    const hydra::ui::BatchJob::Snapshot done = *BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot();
    IM_CHECK_EQ_NO_RET(done.completed, 2 + kWorkers);
    IM_CHECK_EQ_NO_RET(done.failed, 0);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return child_window(ctx, "//Hydra/##batchdone") != nullptr; }, 5));
    IM_CHECK_NO_RET(has("Stopped:"));
    // A stopped run builds no path report. The wait above ran frames after
    // the finish, so update_background_jobs has already made that choice.
    IM_CHECK_NO_RET(!h.app->report_started);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Report));
    if (ctx->IsError()) return;
    dismiss_done(ctx);
}

// The finished strip: the report is ready, Open report opens its window, and
// there is no Show in folder (D103).
void test_batch_done_strip(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(batch_search(ctx, "Burnout"));
    IM_CHECK_NO_RET(h.app->path_report_build() == hydra::ui::ReportBuild::Ready);
    IM_CHECK_NO_RET(!h.app->path_report.window_open);  // auto-open is off
    if (ctx->IsError()) return;
    ImGuiWindow* done = child_window(ctx, "//Hydra/##batchdone");
    IM_CHECK_NO_RET(done != nullptr);
    IM_CHECK_NO_RET(visible_text(h).find("The path report is ready.") != std::string::npos);
    if (ctx->IsError()) return;
    ctx->SetRef(done);
    IM_CHECK_NO_RET(!ctx->ItemExists("Show in folder"));
    if (ctx->IsError()) return;
    ctx->ItemClick("Open report");
    IM_CHECK_NO_RET(h.app->path_report.window_open);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(window_named("###pathreport") != nullptr);
    // Closing the window only hides it and the report stays (D271 item 7), so
    // the strip keeps its "ready" line and its Open report button, and the
    // button opens the window again at once, with no build.
    h.app->close_path_report();
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(child_window(ctx, "//Hydra/##batchdone") != nullptr);
    IM_CHECK_NO_RET(visible_text(h).find("The path report is ready.") != std::string::npos);
    if (ctx->IsError()) return;
    ctx->SetRef(child_window(ctx, "//Hydra/##batchdone"));
    IM_CHECK_NO_RET(ctx->ItemExists("Open report"));
    if (ctx->IsError()) return;
    ctx->ItemClick("Open report");
    IM_CHECK_NO_RET(h.app->path_report.window_open);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Report));
    IM_CHECK_NO_RET(h.app->path_report_build() == hydra::ui::ReportBuild::Ready);
    h.app->close_path_report();
    if (ctx->IsError()) return;
    ctx->Yield(3);
    ctx->SetRef(child_window(ctx, "//Hydra/##batchdone"));
    // "Open automatically" is a setting, and the strip is its only place, so
    // it stays after the close (D103 item 28's 2026-10-09 answer) and still
    // works.
    IM_CHECK_NO_RET(ctx->ItemExists("Open automatically"));
    if (ctx->IsError()) return;
    ctx->ItemClick("Open automatically");
    IM_CHECK_NO_RET(h.app->settings.auto_open_report);
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).auto_open_report);
    if (ctx->IsError()) return;
    ctx->ItemClick("Open automatically");
    IM_CHECK_NO_RET(!h.app->settings.auto_open_report);
    IM_CHECK_NO_RET(!hydra::app::Settings::load_file(h.ini_path).auto_open_report);
    if (ctx->IsError()) return;
    ctx->ItemClick("X##dismissdone");
    ctx->Yield(3);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("**/Open path report"); }, 5));
}

// News fades; a problem stays until dismissed.
void test_status_line(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    // The open's own scan puts its news on the same line when it ends.
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !jobs_busy(h); }, 60));
    if (ctx->IsError()) return;
    h.app->dismiss_status();
    ctx->SetRef("//Hydra");
    h.app->set_status("Saved the thing.");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.frame_text.text.find("Saved the thing.") != std::string::npos);
    // The fade in the harness's fixed frame time, plus the first frame past
    // its edge.
    const int fade_frames = static_cast<int>(std::ceil(
                                hydra::ui::AppState::kStatusFadeSeconds / ImGui::GetIO().DeltaTime)) +
                            1;
    if (ctx->IsError()) return;
    ctx->Yield(fade_frames);
    IM_CHECK_NO_RET(h.frame_text.text.find("Saved the thing.") == std::string::npos);

    h.app->set_problem("The thing broke.");
    if (ctx->IsError()) return;
    ctx->Yield(fade_frames);
    IM_CHECK_NO_RET(h.frame_text.text.find("The thing broke.") != std::string::npos);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/X##dismissstatus");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->status_message().empty());
}

// D72 item 4: when the store can't say which charts already have a result,
// the Analyze-library click shows the database sentence in the status line,
// opens no confirm, and Hydra keeps running.
void test_analyze_db_fails(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    // A second connection drops the scratch library's records table.
    IM_CHECK_NO_RET(hydra::test::run_sql_on_file(h.db_path, "DROP TABLE records"));
    if (ctx->IsError()) return;

    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(3);
    const std::string sentence = hydra::app::database_read_sentence();
    IM_CHECK_NO_RET(h.frame_text.text.find(sentence) != std::string::npos);
    IM_CHECK_NO_RET(h.app->status_is_problem());
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
    // Still running: the next frames draw.
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(h.frame_text.text.find(sentence) != std::string::npos);
}

// The comparison only means something at Expert; off it, the button is
// disabled (with the reason on hover) instead of posting a refusal after the
// click. The cap setting never disables it: the comparison runs at Clone
// Hero's cap whatever the setting (D271 item 8).
void test_compare_disabled(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    auto disabled = [&] {
        return (ctx->ItemInfo("Compare with dmleaderboards...").ItemFlags &
                ImGuiItemFlags_Disabled) != 0;
    };
    IM_CHECK_NO_RET(!disabled());
    h.app->settings.sp_cap = 6;
    h.app->commit_settings();
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(!disabled());
    h.app->settings.view_difficulty = "Hard";
    h.app->commit_settings();
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(disabled());
    h.app->settings.view_difficulty = "Expert";
    h.app->settings.sp_cap = hydra::kCloneHeroSpCap;
    h.app->commit_settings();
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(!disabled());
}

// Escape closes Song folders.
void test_dialog_keys(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    ctx->SetRef("//Hydra");
    // By ID, not by name: outside a frame there is no current window for
    // ImGui::IsPopupOpen(const char*) to hash the name against.
    const ImGuiID folders_popup = ctx->GetID("//Hydra/Song folders");
    ctx->ItemClick("Manage folders... (1)");
    ctx->Yield(2);
    IM_CHECK_NO_RET(ImGui::IsPopupOpen(folders_popup, ImGuiPopupFlags_AnyPopupLevel));
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!ImGui::IsPopupOpen(folders_popup, ImGuiPopupFlags_AnyPopupLevel));
}

// After a whole-library batch, the finished strip's analyzed count and the
// library's Analyzed chip both equal the rows the store holds a result for.
// The batch saves charts in groups and counts a chart only once its group is
// on disk (D86), so no chart the strip counted can be missing from the store.
void test_batch_chip_count(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const int64_t rows = scanned_rows(h);
    start_library_batch(ctx);
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch);
    }, 300));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_report_landed(ctx));
    const hydra::ui::BatchJob::Snapshot done = *BackgroundJobsTestDoor::jobs(*h.app).batch_snapshot();
    // The run went through every row the scan listed (a fresh store skips
    // none), and the finished strip draws its counts.
    IM_CHECK_EQ_NO_RET(static_cast<int64_t>(done.analyzed + done.failed + done.skipped), rows);
    IM_CHECK_NO_RET(visible_text(h).find(hydra::app::batch_counts_text(done.analyzed, done.failed,
                                                                done.skipped)) != std::string::npos);
    if (ctx->IsError()) return;
    dismiss_done(ctx);
    if (ctx->IsError()) return;

    // The store's own answer: the confirm plans from one store read, and its
    // skip plan counts the rows whose chart has a result (Ready) or a stored
    // failure (CantAnalyze, BatchPlan::cant_analyze).
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    const int64_t stored = h.app->batch_plan.skipped - h.app->batch_plan.cant_analyze;
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    IM_CHECK_EQ_NO_RET(static_cast<int64_t>(done.analyzed), stored);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    const std::string chip =
        "**/" + hydra::ui::chip_label(hydra::ui::StatusChip::Analyzed, static_cast<size_t>(stored));
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists(chip.c_str()); }, 10));
}

}  // namespace

const std::vector<TestEntry>& batch_report_tests() {
    static const std::vector<TestEntry> entries = {
        {"batch-strip-drift", test_batch_strip_drift},
        {"settings-and-reports", test_settings_and_reports},
        {"report-buttons", test_report_buttons},
        {"batch-confirm", test_batch_confirm},
        {"batch-confirm-layout", test_batch_confirm_layout},
        {"batch-confirm-note-shuffle", test_batch_confirm_note_shuffle},
        {"batch-confirm-safe-paths", test_batch_confirm_safe_paths},
        {"batch-strip-workers", test_batch_strip_workers},
        {"batch-done-strip", test_batch_done_strip},
        {"status-line", test_status_line},
        {"analyze-db-fails", test_analyze_db_fails},
        {"compare-disabled", test_compare_disabled},
        {"dialog-keys", test_dialog_keys},
        {"batch-chip-count", test_batch_chip_count},
    };
    return entries;
}

}  // namespace uitest
