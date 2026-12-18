// The tests' door to the highway's far-end figure. A test that checks
// far_time against the figure, or picks an input from it, reads it here;
// source and tools never define this struct, so only tests reach past
// far_time (preview_config.h names it as a friend).
#ifndef HYDRA_TESTS_DOORS_FAR_END_DOOR_H
#define HYDRA_TESTS_DOORS_FAR_END_DOOR_H

#include "render/preview_config.h"

namespace hydra::render {

struct FarEndTestDoor {
    // The figure as the loader stored it, read-only.
    static float secs_future(const FarEnd& far_end) { return far_end.secs_future_; }
};

}  // namespace hydra::render

#endif  // HYDRA_TESTS_DOORS_FAR_END_DOOR_H
