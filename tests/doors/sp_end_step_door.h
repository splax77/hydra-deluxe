// The test door to an SP end step's kind. SpEndStep answers "why did the end
// move here" only through its predicates; a test that needs the kind itself
// (to print it, hash its byte or compare a list of them) reads it here.
#ifndef HYDRA_TESTS_DOORS_SP_END_STEP_DOOR_H
#define HYDRA_TESTS_DOORS_SP_END_STEP_DOOR_H

#include "core/model.h"

namespace hydra {

// The door to the kind class itself: the one friend of SpEndStepKind.
struct SpEndStepKindTestDoor {
    static SpEndKind kind(const SpEndStepKind& k) { return k.kind_; }
};

// The door to the step: the one friend of SpEndStep. It hands the step's kind
// class on to SpEndStepKindTestDoor.
struct SpEndStepTestDoor {
    static SpEndKind kind(const SpEndStep& step) { return SpEndStepKindTestDoor::kind(step.kind_); }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SP_END_STEP_DOOR_H
