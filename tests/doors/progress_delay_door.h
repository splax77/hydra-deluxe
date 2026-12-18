// The tests' way into ProgressDelay (ui/app_state.h): the delay's length,
// for tests that wait past it. ProgressDelay names this struct as its
// friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_PROGRESS_DELAY_DOOR_H
#define HYDRA_TESTS_DOORS_PROGRESS_DELAY_DOOR_H

#include "ui/app_state.h"

namespace hydra::ui {

struct ProgressDelayTestDoor {
    static constexpr double seconds() { return ProgressDelay::kViewProgressDelaySeconds; }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_PROGRESS_DELAY_DOOR_H
