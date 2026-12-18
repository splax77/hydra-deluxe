// The tests' door to a Preview activation's stored SP end. A test that builds
// an activation by hand sets the two fields here, and a test of the builder
// reads them back; source and tools never define this struct, so only tests
// reach past sp_window (preview_view.h names it as a friend).
#ifndef HYDRA_TESTS_DOORS_PREVIEW_ACTIVATION_DOOR_H
#define HYDRA_TESTS_DOORS_PREVIEW_ACTIVATION_DOOR_H

#include "app/preview_view.h"

namespace hydra::app {

struct PreviewActivationTestDoor {
    // One field each, writable, for a hand-built activation.
    static bool& has_sp_end(PreviewActivation& a) { return a.has_sp_end; }
    static double& sp_end_ms(PreviewActivation& a) { return a.sp_end_ms; }
    // The same fields, read-only, for an activation the builder made.
    static bool has_sp_end(const PreviewActivation& a) { return a.has_sp_end; }
    static double sp_end_ms(const PreviewActivation& a) { return a.sp_end_ms; }
};

}  // namespace hydra::app

#endif  // HYDRA_TESTS_DOORS_PREVIEW_ACTIVATION_DOOR_H
