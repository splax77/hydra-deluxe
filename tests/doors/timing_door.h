// The test doors to the timing indexes' private readers. MsIndex keeps its
// sub-tick ms-to-tick private, and MeasureIndex its span restarts, so no
// source file can work out a second answer from them; a test that checks the
// raw value itself (an inverse read back, a restart tick, two grids compared
// span by span) reads it here.
#ifndef HYDRA_TESTS_DOORS_TIMING_DOOR_H
#define HYDRA_TESTS_DOORS_TIMING_DOOR_H

#include <cstdint>

#include "core/timing.h"

namespace hydra {

// The door to MsIndex: one of its two friends, beside SongTiming.
struct MsIndexTestDoor {
    // The unrounded tick at a played time, MsIndex::tick_at_ms.
    static double tick_at_ms(const MsIndex& ms, double at_ms) { return ms.tick_at_ms(at_ms); }
};

// The door to MeasureIndex: its one friend.
struct MeasureIndexTestDoor {
    // The tick span i restarts on, MeasureIndex::restart_at.
    static int64_t restart_at(const MeasureIndex& mi, int i) { return mi.restart_at(i); }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_TIMING_DOOR_H
