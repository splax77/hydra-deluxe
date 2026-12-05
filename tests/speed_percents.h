// The song speeds, in percent, the speed-scaling tests load a chart at
// (test_timing.cpp, test_generated_fills.cpp). 100% is the engine's own
// kNormalSpeedPercent (core/model.h).

#ifndef HYDRA_TESTS_SPEED_PERCENTS_H
#define HYDRA_TESTS_SPEED_PERCENTS_H

namespace testspeed {

inline constexpr int kHalfSpeed = 50;
inline constexpr int kDoubleSpeed = 200;

}  // namespace testspeed

#endif  // HYDRA_TESTS_SPEED_PERCENTS_H
