// The handles of the fonts loaded beside the default one, and the UI scale.
// setup_imgui (ui/imgui_setup.cpp) loads the mono font into g_mono_font and the
// break countdown's into g_countdown_font. Which text draws in which font is
// decided by font_for in ui/text_role.h; draw code names a role there instead
// of reading these handles.

#ifndef HYDRA_UI_FONTS_H
#define HYDRA_UI_FONTS_H

#include "imgui.h"

namespace hydra::ui {

inline ImFont* g_mono_font = nullptr;
inline ImFont* g_countdown_font = nullptr;

// The UI scale: the DPI scale of the monitor the window is on. set_ui_scale
// (ui/imgui_setup.h) sets it at start-up and again when the window moves to a
// monitor with another scale. style.ScaleAllSizes() covers ImGui's own
// paddings and style.FontScaleDpi covers text, but neither touches explicit
// pixel values (SetNextItemWidth, ImVec2 sizes, SameLine offsets) — wrap
// those in px() so widths/heights scale with the display. Call px() while
// drawing; a value kept from an earlier frame misses a scale change.
inline float g_ui_scale = 1.0f;
inline float px(float v) { return v * g_ui_scale; }

// A size in rem: one rem is the current font size, as the second mockup's
// `html{font-size:15px}` (line 17) makes it there. A size that must follow the
// user's font size is written with rem(); px() is for sizes that follow only
// the display.
inline float rem(float r) { return r * ImGui::GetFontSize(); }

}  // namespace hydra::ui

#endif  // HYDRA_UI_FONTS_H
