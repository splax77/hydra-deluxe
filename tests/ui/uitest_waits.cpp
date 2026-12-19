// The wait limits (uitest_engine.h, "how long a wait may last"): the rule
// that says when a wait has run out, and the waits that ask it, under frames
// made slow on purpose (FrameStall). wait-slow-frames needs the headless
// runner's frame clock, which moves by a fixed step per frame however long
// the frame really took, so it logs a skip and returns in the window run
// (Engine::attached); wait-rule runs in both.

#include <atomic>
#include <chrono>
#include <functional>
#include <thread>
#include <vector>

#include "uitest_harness.h"

namespace uitest {

namespace {

using Clock = std::chrono::steady_clock;

double seconds_since(Clock::time_point from) {
    return std::chrono::duration<double>(Clock::now() - from).count();
}

// Each leg of wait_run_out, called directly. The limit is 5 seconds; "past"
// is 6 and "short" is 1, on whichever clock the case names.
void test_wait_rule(ImGuiTestContext* ctx) {
    constexpr double kLimit = 5.0;
    constexpr double kPast = 6.0;
    constexpr double kShort = 1.0;
    constexpr double kJustNow = 0.01;  // a frame finished a moment ago
    constexpr bool kFramesRun = false;
    constexpr bool kFramesEnded = true;

    // A real-work wait whose real time is past but whose frame time is not
    // has not run out, while frames keep coming.
    IM_CHECK(!wait_run_out(WaitKind::RealWork, kLimit, kPast, kShort, kFramesRun, kJustNow));
    // Frame time past, real time not: the thread still gets its real seconds.
    IM_CHECK(!wait_run_out(WaitKind::RealWork, kLimit, kShort, kPast, kFramesRun, kJustNow));
    // Both past: it has run out.
    IM_CHECK(wait_run_out(WaitKind::RealWork, kLimit, kPast, kPast, kFramesRun, kJustNow));
    // Real time past and frames ended for good: the real clock alone decides.
    IM_CHECK(wait_run_out(WaitKind::RealWork, kLimit, kPast, kShort, kFramesEnded, kJustNow));
    // Real time past and no frame finished for a whole limit: frames have
    // stalled, and the real clock alone decides.
    IM_CHECK(wait_run_out(WaitKind::RealWork, kLimit, kPast, kShort, kFramesRun, kPast));
    // Ended or stalled frames do not end it before its real time is past.
    IM_CHECK(!wait_run_out(WaitKind::RealWork, kLimit, kShort, kShort, kFramesEnded, kJustNow));
    IM_CHECK(!wait_run_out(WaitKind::RealWork, kLimit, kShort, kShort, kFramesRun, kPast));

    // A frame wait runs out on its frame time, whatever the real time.
    IM_CHECK(wait_run_out(WaitKind::Frame, kLimit, kShort, kPast, kFramesRun, kJustNow));
    IM_CHECK(wait_run_out(WaitKind::Frame, kLimit, kPast, kPast, kFramesRun, kJustNow));
    // Real time past does not end a frame wait whose frame time is short.
    IM_CHECK(!wait_run_out(WaitKind::Frame, kLimit, kPast, kShort, kFramesRun, kJustNow));
    IM_CHECK(!wait_run_out(WaitKind::Frame, kLimit, kPast, kShort, kFramesRun, kPast));

    // The real-only control runs out on real time alone.
    IM_CHECK(wait_run_out(WaitKind::RealOnly, kLimit, kPast, kShort, kFramesRun, kJustNow));
    IM_CHECK(!wait_run_out(WaitKind::RealOnly, kLimit, kShort, kPast, kFramesRun, kJustNow));
}

// The forced case: every frame is slow, so the frames a condition needs take
// longer in real time than the limit, while their frame time stays short of
// it. The numbers are this test's own, picked so that holds: one stall is a
// fifth of the limit (shorter than it, so the frames never count as stalled),
// and the condition needs ten frames, so their real time is about twice the
// limit while their frame time, at the headless step of a sixtieth of a
// second, is a third of it. The checks below measure both, so a run that did
// not force the case fails instead of passing.
constexpr double kSlowLimit = 0.5;
constexpr std::chrono::milliseconds kStall{100};
constexpr int kSlowFrames = 10;

// What one wait did under the stall.
struct SlowRun {
    bool held = false;      // what the wait returned
    double real = 0.0;      // real seconds it took
    double frame = 0.0;     // frame-clock seconds it took
    int frames = 0;         // frames that ran during it
};

// Runs `wait` on a condition that holds once kSlowFrames frames have run.
template <class Wait>
SlowRun run_slow(Wait wait) {
    SlowRun r;
    const int first = ImGui::GetFrameCount();
    const double frame_from = ImGui::GetTime();
    const Clock::time_point real_from = Clock::now();
    r.held = wait([first] { return ImGui::GetFrameCount() - first >= kSlowFrames; });
    r.real = seconds_since(real_from);
    r.frame = ImGui::GetTime() - frame_from;
    r.frames = ImGui::GetFrameCount() - first;
    return r;
}

void test_wait_slow_frames(ImGuiTestContext* ctx) {
    static_assert(kStall < std::chrono::duration<double>(kSlowLimit),
                  "one stall must be shorter than the limit");
    Engine& e = engine_of(ctx);
    if (e.attached) {
        // The window run's frame clock is the real clock, so no frame can be
        // slow in real time and short in frame time there: the case this test
        // forces does not exist in that run.
        ctx->LogInfo("skipped: needs the headless runner's fixed frame step");
        return;
    }
    const FrameStall stall(e, kStall);

    // The control: the real-only rule gives up before the frames have run.
    const SlowRun control = run_slow([ctx](const std::function<bool()>& pred) {
        return wait_within(ctx, pred, WaitLimit(WaitKind::RealOnly, kSlowLimit));
    });
    ctx->LogInfo("control: real %.3f s, frame %.3f s, %d frames", control.real, control.frame,
                 control.frames);
    IM_CHECK(!control.held);
    IM_CHECK_LT(control.frames, kSlowFrames);
    IM_CHECK_GT(control.real, kSlowLimit);

    // wait_until (real-work): the frames' real time is past the limit, their
    // frame time is not, and the wait holds.
    const SlowRun real_work = run_slow([ctx](const std::function<bool()>& pred) {
        return wait_until(ctx, pred, kSlowLimit);
    });
    ctx->LogInfo("wait_until: real %.3f s, frame %.3f s, %d frames", real_work.real,
                 real_work.frame, real_work.frames);
    IM_CHECK(real_work.held);
    IM_CHECK_GT(real_work.real, kSlowLimit);
    IM_CHECK_LT(real_work.frame, kSlowLimit);

    // wait_frames_until (frame): the same.
    const SlowRun frame = run_slow([ctx](const std::function<bool()>& pred) {
        return wait_frames_until(ctx, pred, kSlowLimit);
    });
    ctx->LogInfo("wait_frames_until: real %.3f s, frame %.3f s, %d frames", frame.real,
                 frame.frame, frame.frames);
    IM_CHECK(frame.held);
    IM_CHECK_GT(frame.real, kSlowLimit);
    IM_CHECK_LT(frame.frame, kSlowLimit);

    // A job thread held for the test, with the job-thread wait and the same
    // limit, while the test runs the same slow frames before it lets go.
    const auto cap = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::duration<double>(kSlowLimit));
    std::atomic<bool> let_go{false};
    std::atomic<bool> let_out{false};
    std::atomic<bool> timed_out{false};
    std::thread job([&] {
        try {
            job_wait_until([&] { return let_go.load(); }, "the test to let the job go", cap);
            let_out = true;
        } catch (const testwait::WaitTimeout&) {
            timed_out = true;
        }
    });
    const double frame_from = ImGui::GetTime();
    const Clock::time_point real_from = Clock::now();
    for (int i = 0; i < kSlowFrames; ++i) ctx->Yield();
    const double held_real = seconds_since(real_from);
    const double held_frame = ImGui::GetTime() - frame_from;
    let_go = true;
    job.join();  // before any check: a check that fails returns from the test
    ctx->LogInfo("job hold: real %.3f s, frame %.3f s", held_real, held_frame);
    IM_CHECK_GT(held_real, kSlowLimit);
    IM_CHECK_LT(held_frame, kSlowLimit);
    IM_CHECK(!timed_out.load());
    IM_CHECK(let_out.load());
}

// A condition that never holds, with no stall: each wait still ends, and only
// once its clocks have moved by the limit. The limit is this test's own, kept
// short so the test is quick.
void test_wait_gives_up(ImGuiTestContext* ctx) {
    constexpr double kLimit = 0.25;
    const auto never = [] { return false; };

    double frame_from = ImGui::GetTime();
    Clock::time_point real_from = Clock::now();
    IM_CHECK(!wait_until(ctx, never, kLimit));
    double real = seconds_since(real_from);
    double frame = ImGui::GetTime() - frame_from;
    ctx->LogInfo("wait_until gave up: real %.3f s, frame %.3f s", real, frame);
    IM_CHECK_GE(real, kLimit);
    IM_CHECK_GE(frame, kLimit);

    frame_from = ImGui::GetTime();
    real_from = Clock::now();
    IM_CHECK(!wait_frames_until(ctx, never, kLimit));
    real = seconds_since(real_from);
    frame = ImGui::GetTime() - frame_from;
    ctx->LogInfo("wait_frames_until gave up: real %.3f s, frame %.3f s", real, frame);
    IM_CHECK_GE(frame, kLimit);
    // The frame wait ends on its frame time, so it ends within a few frame
    // steps of the limit. A wait that counted real time instead would, on a
    // fast machine, run on to six times the limit in frame time (the headless
    // step is a sixtieth of a second, a frame takes a few milliseconds), and
    // on a slow one end short of the limit; this bound and the one above
    // catch either. The window run's frames are paced by the real clock, so
    // the bound holds only headless.
    if (!engine_of(ctx).attached) IM_CHECK_LT(frame, kLimit + 0.1);
}

}  // namespace

const std::vector<TestEntry>& wait_tests() {
    static const std::vector<TestEntry> entries = {
        {"wait-rule", test_wait_rule},
        {"wait-slow-frames", test_wait_slow_frames},
        {"wait-gives-up", test_wait_gives_up},
    };
    return entries;
}

}  // namespace uitest
