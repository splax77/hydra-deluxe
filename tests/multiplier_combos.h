// A walk over the combos that meets every multiplier step, for tests that
// check an answer at each band of to_multiplier.

#ifndef HYDRA_TESTS_MULTIPLIER_COMBOS_H
#define HYDRA_TESTS_MULTIPLIER_COMBOS_H

#include <limits>
#include <vector>

#include "core/timing.h"

namespace hydra::test {

// Every combo from 0 up to the first one at the top multiplier, so a walk over
// it meets every band of to_multiplier. The top is the multiplier at the
// largest combo an int holds, so the walk ends there at the latest.
inline std::vector<int> combos_through_top_multiplier() {
    const int last = (std::numeric_limits<int>::max)();
    const int top = to_multiplier(last);
    std::vector<int> out;
    for (int combo = 0;; ++combo) {
        out.push_back(combo);
        if (to_multiplier(combo) == top || combo == last) break;
    }
    return out;
}

}  // namespace hydra::test

#endif  // HYDRA_TESTS_MULTIPLIER_COMBOS_H
