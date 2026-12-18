// The test door to an activation's squeezed-out chord. Activation::set_sqout
// is its one writer, and it also drops the rows past the chord and appends
// the SqOut entry, throwing when no row with an offset sits on the tick. A
// test that builds its own SqOut entry, or has no row there, or must clear
// the chord again, sets the tick here instead.
#ifndef HYDRA_TESTS_DOORS_ACTIVATION_DOOR_H
#define HYDRA_TESTS_DOORS_ACTIVATION_DOOR_H

#include <cstdint>
#include <optional>

#include "core/model.h"

namespace hydra {

struct ActivationTestDoor {
    // Sets the squeezed-out chord's tick and nothing else; std::nullopt
    // clears it.
    static void set_sqout_tick(Activation& act, std::optional<int64_t> tick) { act.sqout_tick = tick; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_ACTIVATION_DOOR_H
