// The test door to the .srb header's size (SrbHeader in src/parse/srb.h).
// Only tests include it: a test that builds a container by hand, or inflates
// stream 1 itself, asks here where the header ends.

#ifndef HYDRA_TESTS_DOORS_SRB_HEADER_DOOR_H
#define HYDRA_TESTS_DOORS_SRB_HEADER_DOOR_H

#include <cstddef>

#include "parse/srb.h"

namespace hydra {

struct SrbHeaderTestDoor {
    // SrbHeader::size: the header's length in bytes, where stream 1 starts.
    static size_t size() { return SrbHeader::size(); }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SRB_HEADER_DOOR_H
