// Draw or wait (frame_pacing.h).

#include "ui/frame_pacing.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <type_traits>

namespace hydra::ui {

namespace {

void append_bytes(std::vector<unsigned char>& out, const void* data, size_t size) {
    if (size == 0) return;
    const auto* bytes = static_cast<const unsigned char*>(data);
    out.insert(out.end(), bytes, bytes + size);
}

// One plain value, never a struct: the padding inside a struct can differ
// between two frames that look the same.
template <class T>
void append_value(std::vector<unsigned char>& out, const T& value) {
    static_assert(std::is_scalar_v<T>);
    append_bytes(out, &value, sizeof(value));
}

void append_point(std::vector<unsigned char>& out, const ImVec2& p) {
    append_value(out, p.x);
    append_value(out, p.y);
}

template <class T>
void append_list(std::vector<unsigned char>& out, const ImVector<T>& list) {
    append_value(out, list.Size);
    append_bytes(out, list.Data, static_cast<size_t>(list.Size) * sizeof(T));
}

void append_draw_list(std::vector<unsigned char>& out, const ImDrawList& list) {
    // An ImDrawVert is two points and a colour, and an index is one integer,
    // so neither list holds padding.
    static_assert(sizeof(ImDrawVert) == 2 * sizeof(ImVec2) + sizeof(ImU32));
    append_list(out, list.VtxBuffer);
    append_list(out, list.IdxBuffer);
    append_value(out, list.CmdBuffer.Size);
    for (const ImDrawCmd& cmd : list.CmdBuffer) {
        append_value(out, cmd.ClipRect.x);
        append_value(out, cmd.ClipRect.y);
        append_value(out, cmd.ClipRect.z);
        append_value(out, cmd.ClipRect.w);
        append_value(out, cmd.TexRef._TexData);
        append_value(out, cmd.TexRef._TexID);
        append_value(out, cmd.VtxOffset);
        append_value(out, cmd.IdxOffset);
        append_value(out, cmd.ElemCount);
        append_value(out, cmd.UserCallback);
        append_value(out, cmd.UserCallbackData);
    }
}

// Every window ImGui drew: the main one and each OS window beside it (the
// report windows, and a popup past the main window's edge).
void append_picture(std::vector<unsigned char>& out) {
    for (const ImGuiViewport* viewport : ImGui::GetPlatformIO().Viewports) {
        append_value(out, viewport->ID);
        append_point(out, viewport->Pos);
        append_point(out, viewport->Size);
        const ImDrawData* drawn = viewport->DrawData;
        append_value(out, drawn != nullptr);
        if (!drawn) continue;
        append_point(out, drawn->DisplayPos);
        append_point(out, drawn->DisplaySize);
        append_value(out, drawn->CmdLists.Size);
        for (const ImDrawList* list : drawn->CmdLists) append_draw_list(out, *list);
    }
}

// A mouse button or a key is down. ImGui repeats a held button or key on its
// own clock (an InputInt's + and -), and Windows sends nothing while a mouse
// button is held still.
bool input_held(const ImGuiContext& g) {
    if (ImGui::IsAnyMouseDown()) return true;
    return std::any_of(std::begin(g.IO.KeysData), std::end(g.IO.KeysData),
                       [](const ImGuiKeyData& key) { return key.Down; });
}

// A hovered item's tooltip waits out its delay. ImGui notes that the mouse
// has rested on the item (HoverItemUnlockedStationaryId) one frame after the
// stationary timer passes its delay, so the note is asked for too.
bool hover_pending(const ImGuiContext& g) {
    return g.HoverItemDelayId != 0 &&
           (g.HoverItemDelayTimer < g.Style.HoverDelayNormal ||
            g.MouseStationaryTimer < g.Style.HoverStationaryDelay ||
            g.HoverItemUnlockedStationaryId != g.HoverItemDelayId);
}

// A window that has just opened (a tooltip, a popup) is measured on a frame
// that leaves it out of the picture. A child window is left out: ImGui keeps
// one that is scrolled out of sight hidden for good.
bool window_being_measured(const ImGuiContext& g) {
    return std::any_of(g.Windows.begin(), g.Windows.end(), [](const ImGuiWindow* w) {
        return w->Active && !(w->Flags & ImGuiWindowFlags_ChildWindow) &&
               w->HiddenFramesCannotSkipItems > 0;
    });
}

// Windows moved, resized or asked to close one of ImGui's own OS windows
// while the loop itself was working on it (a report window being maximized),
// so no message says so. ImGui takes it in at the start of the next frame.
bool window_request_pending() {
    const ImVector<ImGuiViewport*>& viewports = ImGui::GetPlatformIO().Viewports;
    return std::any_of(viewports.begin(), viewports.end(), [](const ImGuiViewport* v) {
        return v->PlatformRequestMove || v->PlatformRequestResize || v->PlatformRequestClose;
    });
}

// When the active text box's cursor next turns on or off.
std::optional<double> cursor_edge(const ImGuiContext& g) {
    if (!g.IO.ConfigInputTextCursorBlink) return std::nullopt;
    const ImGuiInputTextState* state = ImGui::GetInputTextState(g.ActiveId);
    if (!state) return std::nullopt;
    // Below zero the cursor stays on: ImGui starts it there after each key.
    const double at = state->CursorAnim;
    const double in_blink = at <= 0.0 ? at : std::fmod(at, kCursorBlinkSeconds);
    const double edge = in_blink <= kCursorShownSeconds ? kCursorShownSeconds : kCursorBlinkSeconds;
    return g.Time + (edge - in_blink);
}

// When ImGui writes its changed layout to its ini file, which it does from a
// frame, once this timer runs out.
std::optional<double> layout_save(const ImGuiContext& g) {
    if (!g.IO.IniFilename || !g.SettingsLoaded || g.SettingsDirtyTimer <= 0.0f) return std::nullopt;
    return g.Time + g.SettingsDirtyTimer;
}

}  // namespace

void FramePacer::frame_drawn() {
    picture_.clear();  // keeps its memory
    append_picture(picture_);
    picture_changed_ = picture_ != last_picture_;
    picture_.swap(last_picture_);

    const ImGuiContext& g = *ImGui::GetCurrentContext();
    // Input ImGui has not taken in yet: it spreads a quick press and release
    // over two frames.
    imgui_pending_ = !g.InputEventsQueue.empty() || input_held(g) || hover_pending(g) ||
                     window_being_measured(g) || window_request_pending();
    imgui_deadlines_.clear();
    if (const std::optional<double> at = cursor_edge(g)) imgui_deadlines_.add(*at);
    if (const std::optional<double> at = layout_save(g)) imgui_deadlines_.add(*at);

    frame_time_ = ImGui::GetTime();
    frame_at_ = std::chrono::steady_clock::now();
}

double FramePacer::now() const {
    return frame_time_ +
           std::chrono::duration<double>(std::chrono::steady_clock::now() - frame_at_).count();
}

FrameDecision FramePacer::decide(const FrameSignals& signals, double at) {
    FrameDeadlines all = imgui_deadlines_;
    if (signals.deadline) all.add(*signals.deadline);

    FrameDecision d;
    d.deadline = all.nearest();

    const bool busy = signals.working || signals.playing || signals.switching || signals.installing;
    const bool job_started = signals.jobs_started != jobs_seen_;
    const bool uncovered = was_hidden_ && !signals.main_hidden;
    const bool due = d.deadline && *d.deadline <= at;
    // A job's own flag says finished before any frame has collected it, so the
    // frame after a busy decision is drawn for the job too.
    const bool happened = signals.message || busy || was_busy_ || job_started || uncovered ||
                          imgui_pending_;
    const bool woken = happened || due;
    d.draw = woken || was_woken_ || picture_changed_;

    if (happened || !quiet_from_) {
        quiet_from_ = at;
        memory_returned_ = false;
    }
    std::optional<double> wake = d.deadline;
    if (!d.draw && signals.return_memory_after && !memory_returned_) {
        const double return_at = *quiet_from_ + *signals.return_memory_after;
        if (return_at <= at) {
            d.return_memory = true;
            memory_returned_ = true;
        } else if (!wake || return_at < *wake) {
            wake = return_at;
        }
    }
    if (!d.draw && wake) {
        const double left_ms = std::ceil((*wake - at) * 1000.0);
        // A signed 32-bit count of milliseconds is 24 days, past any time
        // here, and stays clear of Windows' "forever" (INFINITE).
        d.wait_ms = static_cast<uint32_t>(
            std::min(left_ms, static_cast<double>(std::numeric_limits<int32_t>::max())));
    }

    was_busy_ = busy;
    was_woken_ = woken;
    was_hidden_ = signals.main_hidden;
    jobs_seen_ = signals.jobs_started;
    return d;
}

}  // namespace hydra::ui
