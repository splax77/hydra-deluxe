// When Hydra's frame loop draws and when it waits (ui/frame_pacing.h), read
// from the decision the runner works out after every frame
// (Engine::note_decision). Frames keep coming here whatever it says, so a test
// checks what the loop of the real window would have done.

#include <cmath>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "uitest_harness.h"

#include "../doors/background_jobs_door.h"
#include "../doors/file_check_cache_door.h"
#include "../testdata_dirs.h"
#include "../wait_util.h"  // tests/ is not on the runner's include path

#include "app/user_messages.h"  // kComparisonBuilding
#include "imgui_internal.h"
#include "ui/app_state.h"
#include "ui/frame_pacing.h"
#include "ui/library_jobs.h"
#include "ui/preview_controller.h"

namespace fs = std::filesystem;

namespace uitest {

void start_library_batch(ImGuiTestContext* ctx);  // uitest_batch_reports.cpp
bool wait_scan_collected(ImGuiTestContext* ctx, Harness& h);  // uitest_library.cpp

namespace {

using hydra::ui::AppState;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::FrameDecision;
using hydra::ui::JobKind;

constexpr double kStillWaitSeconds = 60;

// One decision and what stood on screen and in the app when it was made.
struct PacedFrame {
    FrameDecision decision;
    double now = 0.0;
    bool busy = false;     // AppState::any_job_running()
    bool playing = false;  // PreviewController::playing()
    bool switching = false;
    size_t rows = 0;  // library rows
    bool search_pending = false;
    double search_applied_at = 0.0;
    bool hover_waits = false;  // a delayed tooltip's item is hovered
    std::optional<double> cursor_anim;  // the active text box's blink clock
    std::string text;
    // What a pacer told nothing about the app says: the picture alone.
    bool picture_draws = false;
};

// Keeps every decision made while it lives.
class PacingRecorder {
public:
    explicit PacingRecorder(Harness& h) : h_(h) {
        h_.hooks.frame_paced = [this](const FrameDecision& d) { note(d); };
    }
    ~PacingRecorder() { h_.hooks.frame_paced = nullptr; }
    PacingRecorder(const PacingRecorder&) = delete;
    PacingRecorder& operator=(const PacingRecorder&) = delete;
    std::vector<PacedFrame> frames;

private:
    void note(const FrameDecision& d) {
        PacedFrame f;
        f.decision = d;
        f.now = ImGui::GetTime();
        f.text = h_.frame_text.text;
        picture_.frame_drawn();
        f.picture_draws = picture_.decide({}, f.now).draw;
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        f.hover_waits = g.HoverItemDelayId != 0;
        if (const ImGuiInputTextState* state = ImGui::GetInputTextState(g.ActiveId))
            f.cursor_anim = state->CursorAnim;
        if (const AppState* app = h_.app.get()) {
            f.busy = app->any_job_running();
            f.playing = app->preview && app->preview->playing();
            f.switching = app->mode_switch_pending();
            f.rows = app->library.rows().size();
            f.search_pending = app->library_ui.search_pending;
            f.search_applied_at = app->library_ui.search_applied_at;
        }
        frames.push_back(std::move(f));
    }

    Harness& h_;
    hydra::ui::FramePacer picture_;
};

// A fresh app over one small folder of the corpus, scanned.
void scan_small_library(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    h.app->settings.chartfolders = {
        (fs::u8path(corpus::root()) / "common" / "IB24" / "T1").u8string()};
    scan_library(ctx);
}

// Parks the mouse on the main window's corner, where no item is.
void park_mouse(ImGuiTestContext* ctx) {
    const ImGuiWindow* main = ctx->GetWindowByRef("//Hydra");
    IM_CHECK(main != nullptr);
    ctx->MouseMoveToPos(ImVec2(main->Pos.x + 2.0f, main->Pos.y + 2.0f));
}

// Waits until the loop would wait for a message alone: nothing changes and
// nothing is due.
bool wait_still(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    return wait_until(ctx, [&] { return !h.decision.draw && !h.decision.deadline; },
                      kStillWaitSeconds);
}

// Waits until the loop would wait, whatever it waits for.
bool wait_waiting(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    return wait_until(ctx, [&] { return !h.decision.draw; }, kStillWaitSeconds);
}

// The library on screen with nothing running and no input: the loop waits for
// a message alone, and goes on doing so. It fails if an idle screen keeps
// asking for frames. Then a batch: the loop draws on every frame the batch or
// its report works and on the frame after, and waits again once both are done.
void test_pacing_idle_and_batch(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    park_mouse(ctx);
    IM_CHECK(wait_still(ctx));
    {
        PacingRecorder idle(h);
        ctx->Yield(60);
        for (const PacedFrame& f : idle.frames)
            IM_CHECK(!f.decision.draw && !f.decision.deadline);
    }

    PacingRecorder run(h);
    start_library_batch(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    park_mouse(ctx);
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->report_started && !h.app->any_job_running() &&
               !BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Report);
    }, 300));
    size_t busy_frames = 0, ends = 0;
    for (size_t i = 0; i < run.frames.size(); ++i) {
        const bool was_busy = i > 0 && run.frames[i - 1].busy;
        if (run.frames[i].busy) ++busy_frames;
        if (was_busy && !run.frames[i].busy) ++ends;
        if (run.frames[i].busy || was_busy) IM_CHECK(run.frames[i].decision.draw);
    }
    IM_CHECK_GT(busy_frames, (size_t)0);
    IM_CHECK_GT(ends, (size_t)0);
    park_mouse(ctx);
    IM_CHECK(wait_waiting(ctx));
}

// A job that starts and ends inside one frame. No decision sees it working,
// yet the next frame is drawn, and that frame collects it. It fails if such a
// scan sits finished until the mouse moves. The scan the open asks for goes
// first, over a folder with no charts, so the library is still empty.
void test_pacing_job_inside_one_frame(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const fs::path no_charts = fs::u8path(h.temp_dir) / "pacing_no_charts";
    std::error_code ec;
    fs::remove_all(no_charts, ec);
    IM_CHECK(fs::create_directories(no_charts, ec));
    // No frame has started the open's scan yet, so it reads this folder.
    h.app->settings.chartfolders = {no_charts.u8string()};
    if (!wait_scan_collected(ctx, h)) return;
    IM_CHECK_EQ(h.app->last_scan->charts_found, 0);
    h.app->settings.chartfolders = {
        (fs::u8path(corpus::root()) / "common" / "IB24" / "T1").u8string()};
    park_mouse(ctx);
    IM_CHECK(wait_still(ctx));
    IM_CHECK(h.app->library.rows().empty());

    PacingRecorder run(h);
    const std::function<void()> plain = h.hooks.draw_frame;
    std::optional<size_t> scan_frame;  // the scan's place in run.frames
    h.hooks.draw_frame = [&] {
        plain();
        if (scan_frame) return;
        scan_frame = run.frames.size();
        h.app->start_scan();
        const hydra::ui::BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(*h.app);
        if (!jobs.held(JobKind::Scan)) return;
        testwait::wait_until([&] { return jobs.finished(JobKind::Scan); },
                             "the scan inside one frame to end");
    };
    ctx->Yield(4);
    h.hooks.draw_frame = plain;
    // The scan ran and was collected: the open's scan, still in last_scan if
    // start_scan refused, found no charts.
    IM_CHECK(h.app->last_scan.has_value());
    IM_CHECK_GT(h.app->last_scan->charts_found, 0);
    IM_CHECK(scan_frame.has_value());
    IM_CHECK_GT(run.frames.size(), *scan_frame + 1);
    const PacedFrame& started = run.frames[*scan_frame];
    IM_CHECK(!started.busy);  // the case: the decision finds no job working
    IM_CHECK_EQ(started.rows, (size_t)0);
    IM_CHECK(started.decision.draw);
    IM_CHECK_GT(run.frames[*scan_frame + 1].rows, (size_t)0);
}

// The Preview plays: a frame every time. Paused: the loop waits again.
void test_pacing_preview(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_preview(ctx)) return;
    IM_CHECK(wait_until(ctx, [&] { return !h.app->preview->busy(); }, 120));
    park_mouse(ctx);
    IM_CHECK(wait_waiting(ctx));

    ctx->ItemClick("**/Play");
    IM_CHECK(h.app->preview->playing());
    park_mouse(ctx);
    {
        PacingRecorder run(h);
        ctx->Yield(30);
        for (const PacedFrame& f : run.frames) IM_CHECK(f.playing && f.decision.draw);
    }
    ctx->ItemClick("**/Pause");
    IM_CHECK(!h.app->preview->playing());
    park_mouse(ctx);
    IM_CHECK(wait_waiting(ctx));
}

// A Preview load that ends while another tab is shown. Only a drawn Preview
// tab takes it in, so the loop must not stay awake for it: it draws while the
// load's thread works, then waits with the load still uncollected, and showing
// the tab takes that same load in. It fails if a finished, uncollected load
// keeps the loop drawing. The test starts the load itself with the Paths tab
// shown, with what the Preview tab passes, so the tab cannot take the load in
// before it is left.
void test_pacing_hidden_preview_load(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_preview(ctx)) return;
    hydra::ui::PreviewController& pc = *h.app->preview;
    IM_CHECK(wait_until(ctx, [&] { return !pc.busy(); }, 120));
    ctx->ItemClick("##DetailsTabs/Paths");
    ctx->Yield(3);
    park_mouse(ctx);
    if (ctx->IsError()) return;

    pc.close();
    const int loads = pc.full_load_count();
    const hydra::app::Settings& s = h.app->settings;
    pc.open(*h.app->open_song_entry(), s.reading(), s.fill_rule, nullptr, "",
            s.sp_cap, s.rules);
    IM_CHECK_EQ(pc.full_load_count(), loads + 1);
    IM_CHECK(wait_until(ctx, [&] { return !pc.threads_running(); }, 120));
    IM_CHECK(wait_waiting(ctx));
    IM_CHECK(pc.loading());                  // ended, and not taken in
    IM_CHECK(h.app->any_job_running());      // wait-idle still counts it

    ctx->ItemClick("##DetailsTabs/Preview");
    park_mouse(ctx);
    IM_CHECK(wait_until(ctx, [&] { return !pc.busy(); }, 120));
    IM_CHECK_STR_EQ(pc.error().c_str(), "");
    IM_CHECK_EQ(pc.full_load_count(), loads + 1);  // the same load, not a new one
    IM_CHECK(wait_waiting(ctx));
}

// The click's progress box with its dots, then the moving bar the
// dmleaderboards comparison shows while it builds: a frame every time while
// either shows. The bar sits in a window of its own, nothing in the main
// window moves beside it, and a pacer told nothing about jobs keeps drawing
// for it too, so it fails if the picture comparison does not see the bar's
// drawing. Headless, ImGui has no platform backend and draws both windows into
// one viewport, so this does not see a comparison that leaves out the OS
// windows beside the main one (frame_pacing.cpp, append_picture, walks every
// viewport).
void test_pacing_moving_pictures(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    {
        ViewGate gate;
        open_details(ctx, 0);
        if (ctx->IsError()) return;
        park_mouse(ctx);
        IM_CHECK(wait_until(ctx, [&] { return h.app->view_progress_shown(); }, 30));
        PacingRecorder run(h);
        ctx->Yield(30);
        for (const PacedFrame& f : run.frames) IM_CHECK(f.decision.draw);
    }
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    park_mouse(ctx);
    IM_CHECK(wait_waiting(ctx));

    const std::string building = hydra::app::kComparisonBuilding;
    FetchHold hold(h);
    h.app->start_dm_report("1", "Someone");
    IM_CHECK(wait_until(ctx, [&] { return on_screen(h, building); }, kStillWaitSeconds));
    ctx->Yield(5);  // past the window's opening, so the bar alone moves
    PacingRecorder run(h);
    ctx->Yield(30);
    IM_CHECK(!run.frames.empty());
    for (const PacedFrame& f : run.frames) {
        IM_CHECK(f.text.find(building) != std::string::npos);  // still held, so the bar shows
        IM_CHECK(f.decision.draw && f.picture_draws);
    }
}

// The status line: news holds a deadline at the end of its stay, a problem
// holds none.
void test_pacing_status_deadline(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    park_mouse(ctx);
    IM_CHECK(wait_still(ctx));

    h.app->set_status("Saved the thing.");
    ctx->Yield(2);
    IM_CHECK(h.decision.deadline.has_value());
    IM_CHECK_EQ(*h.decision.deadline,
                h.app->library_ui.status_fade(h.app->game_mode()).shown_at + AppState::kStatusFadeSeconds);
    IM_CHECK(wait_still(ctx));  // gone, with no input

    h.app->set_problem("The thing went wrong.");
    ctx->Yield(2);
    IM_CHECK(wait_still(ctx));
    IM_CHECK(on_screen(h, "The thing went wrong."));
}

// The open song's file check, then "Copied!". The copy's time is set as the
// copy sets it, because a copy here would write the system clipboard.
void test_pacing_panel_deadlines(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    park_mouse(ctx);
    const auto file_check = [&] { return h.app->details_ui.file_check.next_due(); };
    IM_CHECK(wait_until(ctx, [&] { return !h.decision.draw && h.decision.deadline == file_check(); },
                        kStillWaitSeconds));

    const double now = ImGui::GetTime();
    h.app->details_ui.copied_at = now;
    // Its deadline comes after the copy's.
    hydra::ui::FileCheckCacheTestDoor::set_checked_at(h.app->details_ui.file_check, now + 1.0);
    ctx->Yield(3);
    IM_CHECK(on_screen(h, "Copied!"));
    IM_CHECK(h.decision.deadline.has_value());
    IM_CHECK_EQ(*h.decision.deadline, now + AppState::kCopiedSeconds);
    IM_CHECK(wait_until(ctx, [&] { return !on_screen(h, "Copied!"); }, kStillWaitSeconds));
}

// Typing in the search box: a search not applied yet holds a deadline at the
// end of its throttle. Once it is applied, the blinking text cursor holds the
// next edge of its blink.
void test_pacing_typing_deadlines(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    ctx->ItemClick("**/##search");
    park_mouse(ctx);
    ctx->Yield(2);
    PacingRecorder run(h);
    // The first key is applied at once, so the second one has to wait.
    ctx->KeyChars("a");
    ctx->Yield();
    ctx->KeyChars("b");
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->search == "ab" && !h.app->library_ui.search_pending;
    }, kStillWaitSeconds));
    ctx->Yield(180);  // longer than two blinks
    size_t pending = 0, on = 0, off = 0;
    for (const PacedFrame& f : run.frames) {
        if (f.search_pending) {
            ++pending;
            IM_CHECK(f.decision.deadline.has_value());
            IM_CHECK_EQ(*f.decision.deadline, f.search_applied_at + AppState::kSearchThrottleSeconds);
            continue;
        }
        // Past the stay after a key, the blink runs from zero.
        if (!f.cursor_anim || *f.cursor_anim <= 0.0) continue;
        const double in_blink = std::fmod(*f.cursor_anim, hydra::ui::kCursorBlinkSeconds);
        const bool shown = in_blink <= hydra::ui::kCursorShownSeconds;
        ++(shown ? on : off);
        const double edge = shown ? hydra::ui::kCursorShownSeconds : hydra::ui::kCursorBlinkSeconds;
        IM_CHECK(f.decision.deadline.has_value());
        IM_CHECK_LT(std::fabs(*f.decision.deadline - (f.now - in_blink + edge)), 1e-4);
    }
    IM_CHECK_GT(pending, (size_t)0);
    IM_CHECK_GT(on, (size_t)0);
    IM_CHECK_GT(off, (size_t)0);
}

// A hovered item with a delayed tooltip: a frame every time until the tooltip
// shows, with the mouse still, and then the loop waits.
void test_pacing_tooltip(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    scan_small_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    park_mouse(ctx);
    IM_CHECK(wait_still(ctx));
    const std::string tip = "Clear search (Esc)";
    PacingRecorder run(h);
    ctx->MouseMove("**/X##clearsearch");
    IM_CHECK(wait_until(ctx, [&] { return on_screen(h, tip); }, kStillWaitSeconds));
    IM_CHECK(wait_waiting(ctx));
    size_t waited = 0;
    for (const PacedFrame& f : run.frames) {
        if (f.text.find(tip) != std::string::npos) break;
        if (!f.hover_waits) continue;
        ++waited;
        IM_CHECK(f.decision.draw);
    }
    IM_CHECK_GT(waited, (size_t)0);
}

}  // namespace

const std::vector<TestEntry>& pacing_tests() {
    static const std::vector<TestEntry> entries = {
        {"pacing-idle-and-batch", test_pacing_idle_and_batch},
        {"pacing-job-inside-one-frame", test_pacing_job_inside_one_frame},
        {"pacing-preview", test_pacing_preview},
        {"pacing-hidden-preview-load", test_pacing_hidden_preview_load},
        {"pacing-moving-pictures", test_pacing_moving_pictures},
        {"pacing-status-deadline", test_pacing_status_deadline},
        {"pacing-panel-deadlines", test_pacing_panel_deadlines},
        {"pacing-typing-deadlines", test_pacing_typing_deadlines},
        {"pacing-tooltip", test_pacing_tooltip},
    };
    return entries;
}

}  // namespace uitest
