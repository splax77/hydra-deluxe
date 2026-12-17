// When a window's frame loop draws again and when it waits. The one answer for
// both programs' loops (src/ui/main.cpp, src/pathbuilder/main.cpp) and for the
// headless GUI runner, which works it out every frame so tests can read it.
//
// Whether anything on screen is changing is read from the picture itself: the
// frame just drawn against the one before it, every ImGui window included, so
// no list of animations has to be kept. A change that has not started yet does
// not show in a picture, so whatever draws one reports its time
// (FrameDeadlines).
//
// Nothing here reads AppState or PbApp. Each fills in a FrameSignals.

#ifndef HYDRA_UI_FRAME_PACING_H
#define HYDRA_UI_FRAME_PACING_H

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

namespace hydra::ui {

// When ImGui's text cursor turns off, and when it turns on again, in seconds
// from the start of one blink: the two thresholds InputTextEx compares
// CursorAnim with (imgui_widgets.cpp, cursor_is_visible). ImGui gives them no
// names.
inline constexpr double kCursorShownSeconds = 0.80;
inline constexpr double kCursorBlinkSeconds = 1.20;

// The times, on ImGui::GetTime()'s clock, at which something on screen changes
// with nothing else happening. Whatever draws a timed thing adds its time on
// each frame it draws it, so a thing that is not drawn holds no deadline.
class FrameDeadlines {
public:
    // Called before each frame is drawn.
    void clear() { nearest_.reset(); }
    void add(double at) {
        if (!nearest_ || at < *nearest_) nearest_ = at;
    }
    std::optional<double> nearest() const { return nearest_; }

private:
    std::optional<double> nearest_;
};

// What the program and its loop know that the picture does not show. Each
// answer comes from its own owner (AppState::frame_signals,
// PbApp::frame_signals); the loop fills in the first two.
struct FrameSignals {
    // Windows handed the program a message since the last decision.
    bool message = false;
    // Nothing the main window draws can be seen (main_window_hidden).
    bool main_hidden = false;
    // A background job is running.
    bool working = false;
    // The Preview is playing.
    bool playing = false;
    // A mode switch waits for jobs that `working` does not count.
    bool switching = false;
    // An installer was started and its end is being watched for.
    bool installing = false;
    // hydra::ui::jobs_started(). A job can start and finish inside one frame,
    // where `working` never shows it; this count still moves.
    uint64_t jobs_started = 0;
    // FrameDeadlines::nearest() after the last frame.
    std::optional<double> deadline;
};

// What the loop does next.
struct FrameDecision {
    // Draw a frame now. False: wait for a message or for wait_ms.
    bool draw = true;
    // The nearest time something changes by itself, ImGui's own included.
    // Set whether or not `draw` is.
    std::optional<double> deadline;
    // How long to wait, in milliseconds rounded up, so the deadline has passed
    // when the wait ends. Empty with no deadline: wait for a message alone.
    // Means nothing while `draw` is true.
    std::optional<uint32_t> wait_ms;
};

// One per frame loop.
class FramePacer {
public:
    // Looks at the frame just drawn. Call it once per frame, after
    // ImGui::Render and after the OS windows beside the main one are updated.
    void frame_drawn();
    // The loop skipped its frame because nothing it draws can be seen. The
    // next frame that can be seen is drawn.
    void frame_skipped_hidden() { was_hidden_ = true; }
    // The time now on ImGui::GetTime()'s clock, which itself stands still
    // between frames.
    double now() const;
    // Draw now, or wait? Call it once per pass of the loop. `now` is now(), or
    // ImGui::GetTime() where frames run on a made-up clock.
    //
    // A frame drawn for any reason but the picture is followed by one more:
    // what a click, a finished job or a passed deadline changed part way
    // through a frame shows in the next one.
    FrameDecision decide(const FrameSignals& signals, double now);

private:
    // Each frame's drawing data, flattened, so two frames compare whole.
    std::vector<unsigned char> picture_;
    std::vector<unsigned char> last_picture_;
    bool picture_changed_ = true;  // nothing drawn yet
    // ImGui holds something back that the next frame moves on.
    bool imgui_pending_ = false;
    // ImGui's own timed things: the blinking text cursor and the layout save.
    FrameDeadlines imgui_deadlines_;
    double frame_time_ = 0.0;  // ImGui::GetTime() in the last frame
    std::chrono::steady_clock::time_point frame_at_ = std::chrono::steady_clock::now();

    // What the last decision saw.
    bool was_busy_ = false;
    bool was_woken_ = true;
    bool was_hidden_ = false;
    uint64_t jobs_seen_ = 0;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_FRAME_PACING_H
