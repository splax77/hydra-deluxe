// The tests' door to an instant's lit-lane pad. A test that checks which
// pad an instant lights reads it here; source and tools never define this
// struct, so only TrackState and tests reach the pad (track_state.h names
// it as a friend).
#ifndef HYDRA_TESTS_DOORS_TRACK_INSTANT_DOOR_H
#define HYDRA_TESTS_DOORS_TRACK_INSTANT_DOOR_H

#include <optional>

#include "render/track_state.h"

namespace hydra::render {

struct TrackInstantTestDoor {
    // The pad as TrackState set it, read-only.
    static const std::optional<Pad>& lane_pad(const TrackInstant& inst) {
        return inst.fill_lane_pad;
    }
};

}  // namespace hydra::render

#endif  // HYDRA_TESTS_DOORS_TRACK_INSTANT_DOOR_H
