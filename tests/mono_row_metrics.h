// Widths for the activation-row tests (test_activation_row_layout.cpp,
// test_badge_pill.cpp). Every piece of the row is drawn in the mono font,
// Courier Prime, which the GUI harness measures at 9.6 px a character, on a
// 16 px text line.

#ifndef HYDRA_TESTS_MONO_ROW_METRICS_H
#define HYDRA_TESTS_MONO_ROW_METRICS_H

#include "app/path_view.h"  // longest_activation_badge
#include "ui/details_view.h"  // kMinPathDetailsW

namespace monorow {

constexpr float kMonoChar = 9.6f;
constexpr float kLine = 16.0f;

// The width of `chars` characters in the mono font.
inline float mono(int chars) { return kMonoChar * static_cast<float>(chars); }

// The widest wording a badge can have, in the app's words.
inline float longest_badge_w() {
    return mono(static_cast<int>(hydra::app::longest_activation_badge().size()));
}

inline const float kBars12 = mono(7);  // "12 bars"

// The narrowest details column, less a scrollbar.
inline const float kNarrowRow = hydra::ui::kMinPathDetailsW - 16.0f;

}  // namespace monorow

#endif  // HYDRA_TESTS_MONO_ROW_METRICS_H
