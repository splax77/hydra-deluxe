// Holds the library scan at its start, so a test can look at a scan that has
// read nothing yet. The one home of this hold; tests include it instead of
// writing their own.

#ifndef HYDRA_TESTS_HELD_SCAN_H
#define HYDRA_TESTS_HELD_SCAN_H

#include <atomic>
#include <memory>

#include "scoped_hook.h"
#include "ui/library_jobs.h"
#include "wait_util.h"

// Holds every scan started while it lives at its start, before it reads
// anything, until release(). Declare it after the AppState, as ViewLatch is:
// its destructor lets a held scan go, and the app's destructor joins it.
struct HeldScan {
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);
    const ScopedHook seam{hydra::ui::set_scan_hold_for_test, [open = open] {
                              testwait::wait_until([&open] { return open->load(); },
                                                   "the test to let the scan go on");
                          }};
    ~HeldScan() { release(); }
    void release() { open->store(true); }
};

#endif  // HYDRA_TESTS_HELD_SCAN_H
