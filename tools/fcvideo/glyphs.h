// Cutting a box of the picture into glyphs (owner-map row T1): one rectangle
// per drawn character, found from the box's own pixels on this frame. Nothing
// here knows how many characters a number has, how wide one is or how far
// apart they sit, so a score of any length, with or without separators, in any
// font, cuts the same way (the plan's rule R1). It knows nothing about the
// game; it only says where ink is.
#ifndef HYDRA_FCVIDEO_GLYPHS_H
#define HYDRA_FCVIDEO_GLYPHS_H

#include <vector>

#include "decode.h"  // Rect
#include "digits.h"  // Grey

namespace fcvideo {

// How far, in grey levels from 0 to 255, the ink's average must stand from the
// background's average before a box counts as holding anything drawn. A tool
// setting owned by the tool ("Tools own them"), not a fact about the game. Why 64, a quarter of the grey range: the
// shading across a HUD panel's own background (bands, a glow at its edge, a
// border line) moves its grey by a few tens of levels, and text drawn to be
// read stands out by far more. Below the setting the box is treated as blank.
inline constexpr double kDefaultMinInkContrast = 64.0;

// The settings cut_glyphs uses, each with its default, so a caller can pass a
// typed override.
struct GlyphOptions {
    double min_ink_contrast = kDefaultMinInkContrast;
};

// The glyphs' rectangles in `box`'s own pixels, left to right, none sharing a
// column. A box with no ink, or one whose ink does not stand out by
// `min_ink_contrast`, gives an empty list. How a pixel is judged ink, and how
// pieces join into one glyph, is in glyphs.cpp.
std::vector<Rect> cut_glyphs(const Grey& box);
std::vector<Rect> cut_glyphs(const Grey& box, const GlyphOptions& options);

// The part of `box` inside `r`, in its own pixels. The one place the tool cuts
// a rectangle out of a grey picture. A rectangle that is empty or reaches
// outside `box` gives an empty picture.
Grey crop_grey(const Grey& box, const Rect& r);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_GLYPHS_H
