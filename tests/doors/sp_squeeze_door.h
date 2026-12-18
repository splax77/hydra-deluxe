// The test door to a squeeze's stored transfer scale and to an activation's
// SqIn scale list. Production reads a squeeze's scale only through
// stored_scale and a SqIn scale only through ActTransferScales::sqin; a test
// that needs the stored value itself (to hash it, or to check a SqIn scale
// list it has no activation for) reads it here.
#ifndef HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H
#define HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H

#include <optional>
#include <vector>

#include "core/model.h"
#include "core/squeeze_rating.h"

namespace hydra {

// The door to the squeeze: the one friend of SPSqueeze besides stored_scale.
struct SPSqueezeTestDoor {
    static const std::optional<TransferScale>& transfer(const SPSqueeze& q) { return q.transfer; }
};

// The door to the SqIn scale list: the one friend of ActTransferScales
// besides its two writers.
struct ActTransferScalesTestDoor {
    static const std::vector<TransferScale>& sqins(const ActTransferScales& s) { return s.sqins; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SP_SQUEEZE_DOOR_H
