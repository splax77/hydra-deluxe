// The test door to a path's stored tied-path count and shared tail. No
// production code reads either outside Path: Path::recount_tied_paths owns
// the count and Path::walk_activations reads the tail. A test that compares
// the stored value itself, or hashes its bytes into a digest, reads it here.
#ifndef HYDRA_TESTS_DOORS_PATH_DOOR_H
#define HYDRA_TESTS_DOORS_PATH_DOOR_H

#include <vector>

#include "core/model.h"

namespace hydra {

struct PathTestDoor {
    // The count as recount_tied_paths last stored it.
    static int tied_count(const Path& p) { return p.tied_count; }
    // The activations a tied variant shares with its parent, as stored.
    static const std::vector<Activation>& variant_tail(const Path& p) { return p.variant_tail; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_PATH_DOOR_H
