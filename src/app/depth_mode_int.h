// The score range's mode as an integer: the one crossing between DepthMode
// (search/engine.h) and the 0/1 the settings file, the settings panel's combo
// and the store's lens hold. Everything else carries the mode as DepthMode,
// so an integer never passes for it (tests/test_depth_mode.cpp asserts it).

#ifndef HYDRA_APP_DEPTH_MODE_INT_H
#define HYDRA_APP_DEPTH_MODE_INT_H

#include "search/engine.h"  // DepthMode

namespace hydra {

// The integer that stands for `mode`: 1 for points, 0 for scores.
inline int depth_mode_int(DepthMode mode) { return mode == DepthMode::Points ? 1 : 0; }

// depth_mode_int read backwards: 1 is points, any other integer scores.
inline DepthMode depth_mode_from_int(int value) {
    return value == 1 ? DepthMode::Points : DepthMode::Scores;
}

}  // namespace hydra

#endif  // HYDRA_APP_DEPTH_MODE_INT_H
