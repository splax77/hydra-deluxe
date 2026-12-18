// The test door to a squeeze's stored transfer scale. Production reads it
// only through stored_scale; a test that needs the stored value itself (to
// hash it, or to check a SqOut's own field, which stored_scale does not
// return) reads it here.
#ifndef HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H
#define HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H

#include <optional>

#include "core/model.h"

namespace hydra {

// The door to the squeeze: the one friend of SPSqueeze besides stored_scale.
struct SPSqueezeTestDoor {
    static const std::optional<TransferScale>& transfer(const SPSqueeze& q) { return q.transfer; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H
