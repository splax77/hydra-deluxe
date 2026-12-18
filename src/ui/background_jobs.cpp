#include "ui/background_jobs.h"

#include <utility>

namespace hydra::ui {

BackgroundJobs::BackgroundJobs() = default;

BackgroundJobs::~BackgroundJobs() = default;

// ---- every slot ------------------------------------------------------------

ResultJobBase* BackgroundJobs::result_slot(JobKind kind) const {
    switch (kind) {
        case JobKind::StoreOpen: return store_open_job_.get();
        case JobKind::View: return view_job_.get();
        case JobKind::Report: return report_job_.get();
        case JobKind::DmFetch: return dm_fetch_job_.get();
        case JobKind::DmReport: return dm_report_job_.get();
        case JobKind::UpdateCheck: return update_check_job_.get();
        case JobKind::UpdateDownload: return update_download_job_.get();
        case JobKind::Scan:
        case JobKind::OtherLibraryScan:
        case JobKind::Batch: return nullptr;
    }
    return nullptr;
}

JobBase* BackgroundJobs::slot(JobKind kind) const {
    switch (kind) {
        case JobKind::Scan: return scan_job_.get();
        case JobKind::OtherLibraryScan: return other_library_scan_job_.get();
        case JobKind::Batch: return batch_job_.get();
        case JobKind::StoreOpen:
        case JobKind::View:
        case JobKind::Report:
        case JobKind::DmFetch:
        case JobKind::DmReport:
        case JobKind::UpdateCheck:
        case JobKind::UpdateDownload: return result_slot(kind);
    }
    return nullptr;
}

bool BackgroundJobs::held(JobKind kind) const { return slot(kind) != nullptr; }

bool BackgroundJobs::finished(JobKind kind) const {
    switch (kind) {
        case JobKind::Scan: return scan_job_ && scan_job_->snapshot().finished;
        case JobKind::OtherLibraryScan:
            return other_library_scan_job_ && other_library_scan_job_->snapshot().finished;
        case JobKind::Batch: return batch_job_ && batch_job_->snapshot().finished;
        case JobKind::StoreOpen:
        case JobKind::View:
        case JobKind::Report:
        case JobKind::DmFetch:
        case JobKind::DmReport:
        case JobKind::UpdateCheck:
        case JobKind::UpdateDownload: {
            const ResultJobBase* job = result_slot(kind);
            return job && job->finished();
        }
    }
    return false;
}

bool BackgroundJobs::working(JobKind kind) const { return held(kind) && !finished(kind); }

void BackgroundJobs::cancel(JobKind kind) {
    if (JobBase* job = slot(kind)) job->cancel();
}

void BackgroundJobs::drop(JobKind kind) {
    switch (kind) {
        case JobKind::StoreOpen: store_open_job_.reset(); return;
        case JobKind::View: view_job_.reset(); return;
        case JobKind::Scan: scan_job_.reset(); return;
        case JobKind::OtherLibraryScan: other_library_scan_job_.reset(); return;
        case JobKind::Batch: batch_job_.reset(); return;
        case JobKind::Report: report_job_.reset(); return;
        case JobKind::DmFetch: dm_fetch_job_.reset(); return;
        case JobKind::DmReport: dm_report_job_.reset(); return;
        case JobKind::UpdateCheck: update_check_job_.reset(); return;
        case JobKind::UpdateDownload: update_download_job_.reset(); return;
    }
}

// ---- the startup open ------------------------------------------------------

void BackgroundJobs::start_store_open(std::string db_path, app::GameMode mode,
                                      core::RulesStamp rules, const app::Settings& settings) {
    store_open_job_ = std::make_unique<StoreOpenJob>(std::move(db_path), mode, rules, settings);
    store_open_job_->start();
}

StoreOpenProgress BackgroundJobs::store_open_progress() const {
    return store_open_job_ ? store_open_job_->progress() : StoreOpenProgress{};
}

double BackgroundJobs::store_open_elapsed_s() const {
    return store_open_job_ ? store_open_job_->elapsed_s() : StoreOpenProgress{}.elapsed_s;
}

void BackgroundJobs::wait_store_open() {
    if (store_open_job_) store_open_job_->wait();
}

bool BackgroundJobs::store_open_ok() const { return store_open_job_ && store_open_job_->ok(); }

std::optional<StoreOpenResult> BackgroundJobs::take_store_open() {
    if (!finished(JobKind::StoreOpen)) return std::nullopt;
    const std::unique_ptr<StoreOpenJob> job = std::move(store_open_job_);
    // Built in place: the result holds the store, so it moves and never copies.
    std::optional<StoreOpenResult> out(std::in_place);
    StoreOpenResult& r = *out;
    r.ok = job->ok();
    r.mode = job->mode();
    if (!r.ok) {
        r.failure = job->failure();
        return out;
    }
    r.store = job->take_store();
    r.library = job->take_library();
    r.startup_notice = job->startup_notice();
    r.library_problem = job->library_problem();
    return out;
}

// ---- the click's analysis --------------------------------------------------

void BackgroundJobs::start_view(store::ChartLibraryEntry song, store::Profile profile,
                                app::AnalysisSettings settings, bool analysis_off, int generation,
                                store::RecordStore& store,
                                std::optional<StageTourPlace> stage_tour) {
    view_job_ = std::make_unique<ViewJob>(std::move(song), std::move(profile), std::move(settings),
                                          analysis_off, generation, store);
    if (stage_tour) view_job_->read_stage_tour(std::move(*stage_tour));
    view_job_->start();
}

int BackgroundJobs::view_generation() const { return view_job_ ? view_job_->generation() : -1; }

bool BackgroundJobs::view_cancelled() const { return view_job_ && view_job_->is_cancelled(); }

float BackgroundJobs::view_progress() const { return view_job_ ? view_job_->progress() : -1.0f; }

std::optional<ViewResult> BackgroundJobs::take_view() {
    if (!finished(JobKind::View)) return std::nullopt;
    const std::unique_ptr<ViewJob> job = std::move(view_job_);
    std::optional<ViewResult> out(std::in_place);
    ViewResult& r = *out;
    r.found = job->take_outcome();
    r.song_md5 = job->song().md5;
    r.generation = job->generation();
    r.outcome = job->outcome();
    r.cancelled = job->is_cancelled();
    r.message = job->message();
    r.error = job->error();
    r.analysis_off = job->analysis_off();
    r.reading = job->settings().reading();
    return out;
}

// ---- the scan --------------------------------------------------------------

void BackgroundJobs::start_scan(const std::vector<std::string>& folders, store::RecordStore& store) {
    scan_job_ = std::make_unique<ScanJob>(folders, store);
    scan_job_->start();
}

void BackgroundJobs::start_scan(StageTourPlace songs, store::RecordStore& store) {
    scan_job_ = std::make_unique<ScanJob>(std::move(songs), store);
    scan_job_->start();
}

std::optional<ScanProgress> BackgroundJobs::scan_snapshot() const {
    if (!scan_job_) return std::nullopt;
    return scan_job_->snapshot();
}

// ---- the other library's scan ------------------------------------------------

void BackgroundJobs::start_other_library_scan(const std::vector<std::string>& folders,
                                              ScanStoreToOpen target) {
    other_library_scan_job_ = std::make_unique<ScanJob>(folders, std::move(target));
    other_library_scan_job_->start();
}

void BackgroundJobs::start_other_library_scan(StageTourPlace songs, ScanStoreToOpen target) {
    other_library_scan_job_ = std::make_unique<ScanJob>(std::move(songs), std::move(target));
    other_library_scan_job_->start();
}

std::optional<ScanProgress> BackgroundJobs::other_library_scan_snapshot() const {
    if (!other_library_scan_job_) return std::nullopt;
    return other_library_scan_job_->snapshot();
}

// ---- the batch -------------------------------------------------------------

void BackgroundJobs::start_batch(app::BatchPlan plan, app::BatchRun run, store::RecordStore& store,
                                 std::optional<StageTourPlace> stage_tour) {
    batch_job_ = std::make_unique<BatchJob>(std::move(plan), std::move(run), store);
    apply_app_batch_analyzer_for_test(*batch_job_);
    if (stage_tour) batch_job_->read_stage_tour(std::move(*stage_tour));
    batch_job_->start();
}

std::optional<BatchJob::Snapshot> BackgroundJobs::batch_snapshot() const {
    if (!batch_job_) return std::nullopt;
    return batch_job_->snapshot();
}

BatchJob::SavedRows BackgroundJobs::take_batch_saved_rows() {
    return batch_job_ ? batch_job_->take_saved_rows() : BatchJob::SavedRows{};
}

bool BackgroundJobs::batch_cancelled() const { return batch_job_ && batch_job_->is_cancelled(); }

app::BatchRun BackgroundJobs::batch_run() const {
    return batch_job_ ? batch_job_->batch_run() : app::BatchRun{};
}

void BackgroundJobs::stop_batch() {
    if (batch_job_) batch_job_->stop();
}

void BackgroundJobs::pause_batch() {
    if (batch_job_) batch_job_->pause();
}

void BackgroundJobs::resume_batch() {
    if (batch_job_) batch_job_->resume();
}

// ---- the two reports -------------------------------------------------------

namespace {

// A finished report job's answers, read once it has finished.
template <class Result, class Job>
ReportOutcome<Result> report_outcome(const Job& job) {
    ReportOutcome<Result> r;
    r.outcome = job.outcome();
    if (r.outcome == JobOutcome::Done) r.result = job.result();
    r.message = job.message();
    r.error = job.error();
    return r;
}

}  // namespace

void BackgroundJobs::start_report(store::RecordStore& store, app::BatchRun run) {
    park_working(JobKind::Report);
    report_job_ = std::make_unique<ReportJob>(store, std::move(run));
    report_job_->start();
}

bool BackgroundJobs::park_working(JobKind kind) {
    if (!working(kind)) return false;
    switch (kind) {
        case JobKind::Report:
            report_job_->cancel();
            parked_reports_.park(std::move(report_job_));
            return true;
        case JobKind::DmReport:
            dm_report_job_->cancel();
            parked_dm_reports_.park(std::move(dm_report_job_));
            return true;
        case JobKind::StoreOpen:
        case JobKind::View:
        case JobKind::Scan:
        case JobKind::Batch:
        case JobKind::DmFetch:
        case JobKind::UpdateCheck:
        case JobKind::UpdateDownload: return false;
    }
    return false;
}

std::optional<ReportOutcome<app::report::GeneratedReport>> BackgroundJobs::take_report() {
    if (!finished(JobKind::Report)) return std::nullopt;
    const std::unique_ptr<ReportJob> job = std::move(report_job_);
    return report_outcome<app::report::GeneratedReport>(*job);
}

std::optional<ReportOutcome<app::dm_report::GeneratedDmReport>> BackgroundJobs::take_dm_report() {
    if (!finished(JobKind::DmReport)) return std::nullopt;
    const std::unique_ptr<DmReportJob> job = std::move(dm_report_job_);
    return report_outcome<app::dm_report::GeneratedDmReport>(*job);
}

void BackgroundJobs::start_dm_report(store::RecordStore& store, std::string discord_id,
                                     std::string username, store::Profile profile) {
    dm_report_job_ = std::make_unique<DmReportJob>(store, std::move(discord_id), std::move(username),
                                                   std::move(profile));
    dm_report_job_->start();
}

void BackgroundJobs::cancel_and_park_dm_report() {
    if (!dm_report_job_) return;
    dm_report_job_->cancel();
    parked_dm_reports_.park(std::move(dm_report_job_));
}

// ---- the leaderboard fetch -------------------------------------------------

void BackgroundJobs::start_dm_fetch() {
    dm_fetch_job_ = std::make_unique<DmFetchUsersJob>();
    dm_fetch_job_->start();
}

void BackgroundJobs::cancel_dm_fetch() {
    if (!dm_fetch_job_) return;
    dm_fetch_job_->cancel();
    if (!dm_fetch_job_->finished()) parked_dm_fetches_.park(std::move(dm_fetch_job_));
    dm_fetch_job_.reset();
}

bool BackgroundJobs::dm_fetch_ok() const { return dm_fetch_job_ && dm_fetch_job_->ok(); }

std::string BackgroundJobs::dm_fetch_message() const {
    return dm_fetch_job_ ? dm_fetch_job_->message() : std::string();
}

std::string BackgroundJobs::dm_fetch_error() const {
    return dm_fetch_job_ ? dm_fetch_job_->error() : std::string();
}

std::vector<net::DmUser> BackgroundJobs::take_dm_fetch_users() {
    if (!dm_fetch_job_) return {};
    return std::move(dm_fetch_job_->users());
}

// ---- the updater -----------------------------------------------------------

void BackgroundJobs::start_update_check() {
    update_check_job_ = std::make_unique<UpdateCheckJob>();
    update_check_job_->start();
}

std::optional<UpdateCheckResult> BackgroundJobs::take_update_check() {
    if (!finished(JobKind::UpdateCheck)) return std::nullopt;
    const std::unique_ptr<UpdateCheckJob> job = std::move(update_check_job_);
    UpdateCheckResult r;
    r.outcome = job->outcome();
    r.ok = job->ok();
    r.message = job->message();
    if (r.ok) r.release = job->release();
    return r;
}

void BackgroundJobs::start_update_download(const app::UpdateRelease& release, std::string folder,
                                           std::array<uint8_t, 64> public_key, bool reuse) {
    update_download_job_ =
        std::make_unique<UpdateDownloadJob>(release, std::move(folder), public_key, reuse);
    update_download_job_->start();
}

bool BackgroundJobs::update_download_verifying() const {
    return update_download_job_ && update_download_job_->verifying();
}

uint64_t BackgroundJobs::update_download_received() const {
    return update_download_job_ ? update_download_job_->received() : 0;
}

std::optional<UpdateDownloadResult> BackgroundJobs::take_update_download() {
    if (!finished(JobKind::UpdateDownload)) return std::nullopt;
    const std::unique_ptr<UpdateDownloadJob> job = std::move(update_download_job_);
    UpdateDownloadResult r;
    r.outcome = job->outcome();
    r.message = job->message();
    r.error = job->error();
    r.installer_path = job->installer_path();
    return r;
}

// ---- the parked lists ------------------------------------------------------

void BackgroundJobs::sweep_parked() {
    parked_reports_.sweep();
    parked_dm_fetches_.sweep();
    parked_dm_reports_.sweep();
}

bool BackgroundJobs::parked_unfinished(JobKind kind) const {
    switch (kind) {
        case JobKind::Report: return parked_reports_.any_unfinished();
        case JobKind::DmReport: return parked_dm_reports_.any_unfinished();
        case JobKind::DmFetch: return parked_dm_fetches_.any_unfinished();
        case JobKind::StoreOpen:
        case JobKind::View:
        case JobKind::Scan:
        case JobKind::Batch:
        case JobKind::UpdateCheck:
        case JobKind::UpdateDownload: return false;
    }
    return false;
}

void BackgroundJobs::join_parked(JobKind kind) {
    switch (kind) {
        case JobKind::Report: parked_reports_.join_all(); return;
        case JobKind::DmReport: parked_dm_reports_.join_all(); return;
        case JobKind::DmFetch: parked_dm_fetches_.join_all(); return;
        case JobKind::StoreOpen:
        case JobKind::View:
        case JobKind::Scan:
        case JobKind::Batch:
        case JobKind::UpdateCheck:
        case JobKind::UpdateDownload: return;
    }
}

}  // namespace hydra::ui
