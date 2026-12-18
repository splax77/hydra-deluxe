// Tests for ui/background_jobs: the class that holds the window's background
// jobs, asked through its test door while a real AppState runs a real scan of
// the corpus.

#include "doctest.h"

#include <atomic>
#include <memory>
#include <optional>

#include "doors/background_jobs_door.h"
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "scratch_settings.h"
#include "store/record_store.h"
#include "ui/app_state.h"
#include "ui/background_jobs.h"
#include "ui/library_jobs.h"
#include "wait_util.h"

using hydra::store::RecordStore;
using hydra::ui::AppState;
using hydra::ui::BackgroundJobs;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;
using hydra::ui::ScanProgress;
using testwait::wait_until;

namespace {

// Holds every scan built while it lives at its start, before it reads
// anything, until release(). Declare it after the AppState: its destructor
// lets a held scan go, and the app's destructor joins it.
struct HeldScan {
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);
    const ScopedHook seam{hydra::ui::set_scan_hold_for_test, [open = open] {
                              wait_until([&open] { return open->load(); },
                                         "the test to let the scan go on");
                          }};
    ~HeldScan() { release(); }
    void release() { open->store(true); }
};

}  // namespace

// The scan's slot through one life: AppState starts the scan, the job runs,
// ends, and AppState collects it on its next library tick
// (AppState::tick_library). Each answer comes from the class, not the job.
TEST_CASE("BackgroundJobs answers a scan's life from start to collection") {
    ScratchPaths paths("background_jobs_scan");
    AppState app(scratch_settings(), std::make_unique<RecordStore>(paths.db));
    HeldScan hold;
    BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(app);
    REQUIRE_FALSE(jobs.held(JobKind::Scan));

    app.start_scan();

    // Held once the scan starts.
    CHECK(jobs.held(JobKind::Scan));

    // The hold keeps the scan at its start, so it has read no chart yet.
    const std::optional<ScanProgress> before = jobs.scan_snapshot();
    REQUIRE(before.has_value());
    REQUIRE_FALSE(before->finished);
    REQUIRE(jobs.working(JobKind::Scan));

    hold.release();
    wait_until(
        [&] {
            const std::optional<ScanProgress> now = jobs.scan_snapshot();
            return now.has_value() && now->finished;
        },
        "the scan to finish");

    // The snapshot's progress moved: the finished scan read the corpus's
    // charts, which the held one had not.
    const std::optional<ScanProgress> after = jobs.scan_snapshot();
    REQUIRE(after.has_value());
    REQUIRE_FALSE(after->cancelled);
    REQUIRE(after->charts_found > 0);
    CHECK(after->charts_done > before->charts_done);

    // Finished when the scan ends, and no longer working.
    CHECK(jobs.finished(JobKind::Scan));
    CHECK_FALSE(jobs.working(JobKind::Scan));

    // Not held once AppState has collected it.
    app.tick_library(0.0);
    CHECK_FALSE(jobs.held(JobKind::Scan));
}
