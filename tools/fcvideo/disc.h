// Reading the multiplier disc's colour off the picture.
//
// The colour is written to the readings file as read, as three numbers. What
// a colour means (which multiplier, Star Power or not) is not this file's
// question; it is decided on Hydra's side.
#ifndef HYDRA_FCVIDEO_DISC_H
#define HYDRA_FCVIDEO_DISC_H

#include <array>
#include <optional>

#include "decode.h"  // Rect, Frame

namespace fcvideo {

// The share of the disc box's pixels, brightest first, whose colour is
// averaged, so the colour is the box's brightest ink rather than its
// background. A tool setting for where to sample, not a fact about the game;
// no game fact about how the disc is drawn is assumed.
constexpr double kDiscInkShare = 0.10;

// The mean red, green and blue (0 to 255) of the brightest kDiscInkShare of
// the pixels inside `box`, which is in frame picture coordinates and must lie
// inside frame.crop (RunError says so when it does not). An empty box gives
// nullopt.
std::optional<std::array<double, 3>> read_disc_colour(const Frame& frame, const Rect& box);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_DISC_H
