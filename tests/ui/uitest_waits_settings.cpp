// The settings helper's wait (open_settings_panel) under frames made slow on
// purpose (FrameStall). A wait on the helper's condition that counts real
// seconds runs out before the panel's slide has ended; the helper, which
// counts frames, still opens the panel. Headless only, like wait-slow-frames in
// uitest_waits.cpp: it needs the headless runner's frame clock, which moves
// by a fixed step per frame however long the frame really took, so it logs a
// skip and returns in the window run (Engine::attached).

#include <chrono>
#include <vector>

#include "uitest_harness.h"

namespace uitest {

namespace {

using Clock = std::chrono::steady_clock;

// The stall is a share of the helper's own limit, so it follows the limit if
// the limit changes. A quarter lets about four slowed frames pass before the
// limit's real seconds run out, fewer than the slide needs; the control's
// checks below measure that, so a run that did not force the case fails
// instead of passing. One stall is shorter than the limit, as uitest_waits.cpp
// keeps it.
constexpr int kStallsPerLimit = 4;
const std::chrono::milliseconds kSettingsStall =
    std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::duration<double>(kSettingsOpenWaitSeconds / kStallsPerLimit));

void test_settings_open_slow_frames(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (h.attached) {
        // The window run's frame clock is the real clock, so no frame can be
        // slow in real time and short in frame time there: the case this test
        // forces does not exist in that run.
        ctx->LogInfo("skipped: needs the headless runner's fixed frame step");
        return;
    }
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const hydra::ui::LibraryViewState& ui = h.app->library_ui;
    const auto opened = [ctx] { return settings_panel_opened(ctx); };

    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // The control: the click, then the helper's own condition and limit,
    // waited on with the real-only rule (WaitKind::RealOnly). Its real
    // seconds run out while the slide is still short of open.
    {
        const FrameStall stall(h, kSettingsStall);
        ctx->SetRef("//Hydra");
        ctx->ItemClick("###analysissettings");
        const WaitLimit limit(WaitKind::RealOnly, kSettingsOpenWaitSeconds);
        const bool held = wait_within(ctx, opened, limit);
        ctx->LogInfo("control: real %.3f s, frame %.3f s, slide %.3f", limit.real_waited(),
                     limit.frame_waited(), ui.settings_column_slide);
        IM_CHECK(!held);
        // The click landed: the slide was under way, not missing.
        IM_CHECK(ui.settings_column_open);
        IM_CHECK_LT(ui.settings_column_slide, 1.0f);
        IM_CHECK_GT(limit.real_waited(), kSettingsOpenWaitSeconds);
    }

    // Back to closed at full speed, then the real helper under the same stall.
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    const FrameStall stall(h, kSettingsStall);
    const double frame_from = ImGui::GetTime();
    const Clock::time_point real_from = Clock::now();
    ImGuiWindow* column = open_settings_panel(ctx);
    const double real = std::chrono::duration<double>(Clock::now() - real_from).count();
    ctx->LogInfo("open_settings_panel: real %.3f s, frame %.3f s", real,
                 ImGui::GetTime() - frame_from);
    IM_CHECK(column != nullptr);
    // The helper's real time was past its limit too, so it held only because
    // it counts frames.
    IM_CHECK_GT(real, kSettingsOpenWaitSeconds);
}

}  // namespace

const std::vector<TestEntry>& settings_wait_tests() {
    static const std::vector<TestEntry> entries = {
        {"settings-open-slow-frames", test_settings_open_slow_frames},
    };
    return entries;
}

}  // namespace uitest
