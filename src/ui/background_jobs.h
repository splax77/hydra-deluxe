// The window's background jobs, held in one place. BackgroundJobs owns each
// job's whole life: it makes and starts a job from the arguments AppState
// passes, parks a running one that a new one replaces, cancels, stops,
// pauses and resumes them, and hands over a finished job's result as plain
// values. It never hands out a job, so no code outside this class and its
// test door can read a job's members. AppState holds one, `jobs_`, and asks
// it; AppState decides what each result means.
//
// The jobs themselves live in library_jobs.h, dm_jobs.h and update_job.h.
// The parked lists are app/parked_jobs.h's holders.

#ifndef HYDRA_UI_BACKGROUND_JOBS_H
#define HYDRA_UI_BACKGROUND_JOBS_H

#include <array>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/config.h"
#include "app/job_base.h"
#include "app/parked_jobs.h"
#include "app/update_release.h"
#include "core/rules.h"
#include "store/record_store.h"
#include "ui/dm_jobs.h"
#include "ui/library_jobs.h"
#include "ui/library_model.h"
#include "ui/preview_load_job.h"  // StageTourPlace
#include "ui/update_job.h"

namespace hydra::ui {

// The ten job slots. Scan is the open library's scan; OtherLibraryScan is the
// startup's scan of the library the window does not have open
// (AppState::start_other_library_scan), which holds a store of its own.
enum class JobKind {
    StoreOpen,
    View,
    Scan,
    OtherLibraryScan,
    Batch,
    Report,
    DmFetch,
    DmReport,
    UpdateCheck,
    UpdateDownload,
};

// A finished open of the library file (StoreOpenJob). The store, the
// library, the notice and the library problem are filled only when `ok`;
// `failure` only when not.
struct StoreOpenResult {
    bool ok = false;
    app::GameMode mode{};
    std::exception_ptr failure;
    std::unique_ptr<store::RecordStore> store;
    LibraryModel library;
    std::string startup_notice;
    std::string library_problem;
};

// A finished click's analysis (ViewJob). `outcome` is the job's own
// (ResultJobBase::outcome) and `cancelled` its cancel flag at collection;
// AppState::update_view_job weighs the two.
struct ViewResult {
    ViewOutcome found;     // ViewJob::take_outcome
    store::ChartHash song_md5;  // the clicked row's hash
    int generation = 0;
    JobOutcome outcome = JobOutcome::Failed;
    bool cancelled = false;
    std::string message;
    std::string error;
    bool analysis_off = false;
    ChartReading reading;  // the reading the job analyzed under
};

// A finished report build (ReportJob or DmReportJob). `result` is set only
// when `outcome` is Done.
template <class Result>
struct ReportOutcome {
    JobOutcome outcome = JobOutcome::Failed;
    std::shared_ptr<const Result> result;
    std::string message;
    std::string error;
};

// A finished update check (UpdateCheckJob). `release` is valid only when `ok`.
struct UpdateCheckResult {
    JobOutcome outcome = JobOutcome::Failed;
    bool ok = false;
    std::string message;
    app::UpdateRelease release;
};

// A finished installer download (UpdateDownloadJob).
struct UpdateDownloadResult {
    JobOutcome outcome = JobOutcome::Failed;
    std::string message;
    std::string error;
    std::string installer_path;
};

struct BackgroundJobsTestDoor;

class BackgroundJobs {
public:
    BackgroundJobs();
    // Out of line, so every job is let go where the job headers are whole.
    ~BackgroundJobs();

    // ---- every slot ----
    // Whether a job is in the slot.
    bool held(JobKind kind) const;
    // Held and done. The scan and the batch answer from their snapshot, the
    // rest from ResultJobBase::finished.
    bool finished(JobKind kind) const;
    // Held and not done: the one spelling of "is it running".
    bool working(JobKind kind) const;
    // Calls the held job's cancel; nothing when none is held.
    void cancel(JobKind kind);
    // Lets the held job go.
    void drop(JobKind kind);

    // A read below of one job's fact needs that job held. With none held it
    // reads as the empty value its comment names, so a caller never reaches
    // an empty slot.

    // ---- the startup open ----
    void start_store_open(std::string db_path, app::GameMode mode, core::RulesStamp rules,
                          const app::Settings& settings);
    // The job's progress, or an empty one.
    StoreOpenProgress store_open_progress() const;
    // The job's own elapsed time; 0 with none held, as an empty progress reads.
    double store_open_elapsed_s() const;
    // Waits for the held job's thread (StoreOpenJob::wait).
    void wait_store_open();
    // The finished job's ok; false with none held.
    bool store_open_ok() const;
    // When finished: the result, and the slot is empty.
    std::optional<StoreOpenResult> take_store_open();

    // ---- the click's analysis ----
    // ViewJob's constructor's arguments, then the Stage Tour place for a
    // Stage Tour click (ViewJob::read_stage_tour).
    void start_view(store::ChartLibraryEntry song, store::Profile profile,
                    app::AnalysisSettings settings, bool analysis_off, int generation,
                    store::RecordStore& store, std::optional<StageTourPlace> stage_tour);
    // The held job's generation; -1 with none held, which no click has
    // (Generation counts from 0).
    int view_generation() const;
    // The held job's is_cancelled; false with none held.
    bool view_cancelled() const;
    // The held job's progress (ViewJob::progress); -1 with none held, the
    // job's own "no report yet".
    float view_progress() const;
    // When finished: the result, and the slot is empty.
    std::optional<ViewResult> take_view();

    // ---- the scan ----
    void start_scan(const std::vector<std::string>& folders, store::RecordStore& store);
    void start_scan(StageTourPlace songs, store::RecordStore& store);
    // The held scan's snapshot, read once; none with none held.
    std::optional<ScanProgress> scan_snapshot() const;

    // ---- the other library's scan ----
    // The same two scans into the library file `target` names, which the job
    // opens itself (ScanJob's ScanStoreToOpen constructors).
    void start_other_library_scan(const std::vector<std::string>& folders, ScanStoreToOpen target);
    void start_other_library_scan(StageTourPlace songs, ScanStoreToOpen target);
    // The held job's snapshot, read once; none with none held.
    std::optional<ScanProgress> other_library_scan_snapshot() const;

    // ---- the batch ----
    // Makes the job, hands it the test analyzer
    // (apply_app_batch_analyzer_for_test), makes it a Stage Tour run when a
    // place is given, and starts it.
    void start_batch(app::BatchPlan plan, app::BatchRun run, store::RecordStore& store,
                     std::optional<StageTourPlace> stage_tour);
    // The held batch's snapshot, read once; none with none held.
    std::optional<BatchJob::Snapshot> batch_snapshot() const;
    // Empties the batch's tray (BatchJob::take_saved_rows); an empty tray with
    // none held.
    BatchJob::SavedRows take_batch_saved_rows();
    // The held batch's is_cancelled; false with none held.
    bool batch_cancelled() const;
    // The run the batch was started with; an empty run with none held.
    app::BatchRun batch_run() const;
    // The batch's own three calls; nothing with none held.
    void stop_batch();
    void pause_batch();
    void resume_batch();

    // ---- the two reports ----
    // Parks a working report, then makes the new one and starts it.
    void start_report(store::RecordStore& store, app::BatchRun run);
    // For Report and DmReport: cancels and parks a working job, and says
    // whether it did. Any other kind parks nothing.
    bool park_working(JobKind kind);
    // When finished: the outcome, the result when it is Done, the message and
    // the error, and the slot is empty.
    std::optional<ReportOutcome<app::report::GeneratedReport>> take_report();
    std::optional<ReportOutcome<app::dm_report::GeneratedDmReport>> take_dm_report();
    void start_dm_report(store::RecordStore& store, std::string discord_id, std::string username,
                         store::Profile profile);
    // Cancels the held comparison and parks it.
    void cancel_and_park_dm_report();

    // ---- the leaderboard fetch ----
    void start_dm_fetch();
    // Cancels; parks the job when unfinished, lets it go when finished.
    void cancel_dm_fetch();
    // The finished fetch's answers; false and empty with none held.
    bool dm_fetch_ok() const;
    std::string dm_fetch_message() const;
    std::string dm_fetch_error() const;
    // Moves the fetched users out; empty with none held.
    std::vector<net::DmUser> take_dm_fetch_users();

    // ---- the updater ----
    void start_update_check();
    // When finished: outcome, ok, message and release, and the slot is empty.
    std::optional<UpdateCheckResult> take_update_check();
    void start_update_download(const app::UpdateRelease& release, std::string folder,
                               std::array<uint8_t, 64> public_key, bool reuse);
    // The held download's two progress facts; false and 0 with none held.
    bool update_download_verifying() const;
    uint64_t update_download_received() const;
    // When finished: outcome, message, error and installer path, and the slot
    // is empty.
    std::optional<UpdateDownloadResult> take_update_download();

    // ---- the parked lists ----
    // Sweeps the three parked lists (ParkedJobs::sweep).
    void sweep_parked();
    // For Report, DmReport and DmFetch: whether any parked job is unfinished.
    // False for any other kind, which has no parked list.
    bool parked_unfinished(JobKind kind) const;
    // Lets every parked job of that kind go, waiting for its thread
    // (ParkedJobs::join_all). Nothing for a kind with no parked list.
    void join_parked(JobKind kind);

private:
    friend struct BackgroundJobsTestDoor;

    // The held job in `kind`'s slot, or null.
    JobBase* slot(JobKind kind) const;
    // The same for the seven slots whose job has a finished flag of its own;
    // null for the scan and the batch, which publish theirs in their snapshot.
    ResultJobBase* result_slot(JobKind kind) const;

    // Declared in the order AppState declared them, so they are let go in the
    // same order.
    std::unique_ptr<StoreOpenJob> store_open_job_;
    std::unique_ptr<ViewJob> view_job_;
    std::unique_ptr<ScanJob> scan_job_;
    std::unique_ptr<ScanJob> other_library_scan_job_;
    std::unique_ptr<BatchJob> batch_job_;
    std::unique_ptr<ReportJob> report_job_;
    std::unique_ptr<DmFetchUsersJob> dm_fetch_job_;
    std::unique_ptr<DmReportJob> dm_report_job_;
    ParkedJobs<DmFetchUsersJob> parked_dm_fetches_;
    ParkedJobs<DmReportJob> parked_dm_reports_;
    ParkedJobs<ReportJob> parked_reports_;
    std::unique_ptr<UpdateCheckJob> update_check_job_;
    std::unique_ptr<UpdateDownloadJob> update_download_job_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_BACKGROUND_JOBS_H
