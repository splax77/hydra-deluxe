// The tests' one way to the background jobs. AppState and BackgroundJobs each
// name this struct a friend, so a test reaches AppState's `jobs_` and the
// jobs it holds through these functions. Only tests include this file.
//
// A file in tests/ includes it as "doors/background_jobs_door.h"; a file in
// tests/ui/ as "../doors/background_jobs_door.h", because tests/ is not on
// the GUI runner's include path.

#ifndef HYDRA_TESTS_DOORS_BACKGROUND_JOBS_DOOR_H
#define HYDRA_TESTS_DOORS_BACKGROUND_JOBS_DOOR_H

#include <memory>
#include <utility>

#include "app/parked_jobs.h"
#include "ui/app_state.h"
#include "ui/background_jobs.h"
#include "ui/dm_jobs.h"
#include "ui/library_jobs.h"
#include "ui/update_job.h"

namespace hydra::ui {

struct BackgroundJobsTestDoor {
    // The class itself, for its public questions.
    static BackgroundJobs& jobs(AppState& app) { return app.jobs_; }

    // Each slot's own pointer, so a test can still write ->, .get() and
    // .reset() on it.
    static std::unique_ptr<StoreOpenJob>& store_open_job(AppState& app) {
        return jobs(app).store_open_job_;
    }
    static std::unique_ptr<ViewJob>& view_job(AppState& app) { return jobs(app).view_job_; }
    static std::unique_ptr<ScanJob>& scan_job(AppState& app) { return jobs(app).scan_job_; }
    static std::unique_ptr<BatchJob>& batch_job(AppState& app) { return jobs(app).batch_job_; }
    static std::unique_ptr<ReportJob>& report_job(AppState& app) { return jobs(app).report_job_; }
    static std::unique_ptr<DmFetchUsersJob>& dm_fetch_job(AppState& app) {
        return jobs(app).dm_fetch_job_;
    }
    static std::unique_ptr<DmReportJob>& dm_report_job(AppState& app) {
        return jobs(app).dm_report_job_;
    }
    static std::unique_ptr<UpdateCheckJob>& update_check_job(AppState& app) {
        return jobs(app).update_check_job_;
    }
    static std::unique_ptr<UpdateDownloadJob>& update_download_job(AppState& app) {
        return jobs(app).update_download_job_;
    }

    // Two of the parked lists.
    static ParkedJobs<ReportJob>& parked_reports(AppState& app) { return jobs(app).parked_reports_; }
    static ParkedJobs<DmReportJob>& parked_dm_reports(AppState& app) {
        return jobs(app).parked_dm_reports_;
    }

    // Moves the report job out of its slot.
    static std::unique_ptr<ReportJob> take_report(AppState& app) {
        return std::move(jobs(app).report_job_);
    }
    // Puts a comparison job in its slot.
    static void set_dm_report(AppState& app, std::unique_ptr<DmReportJob> job) {
        jobs(app).dm_report_job_ = std::move(job);
    }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_BACKGROUND_JOBS_DOOR_H
