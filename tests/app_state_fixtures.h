// Shared fixtures for the AppState tests, test_app_click.cpp and the files
// split from it: a seeded library with no chart files, real corpus charts to
// click, the frame loop that waits for a click, a latch that holds a click's
// job, a Redo batch run with a test analyzer, and the wait for a path
// report's job. They were one file's
// helpers; they live here once so the split files share them instead of
// copying them.
#ifndef HYDRA_TESTS_APP_STATE_FIXTURES_H
#define HYDRA_TESTS_APP_STATE_FIXTURES_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"

#include "app/analysis.h"
#include "app/config.h"
#include "audio_chart_fixtures.h"
#include "core/winstr.h"
#include "corpus_util.h"
#include "display_fixtures.h"  // save_batch_record
#include "doors/background_jobs_door.h"
#include "doors/open_song_entry_door.h"
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "library_fixtures.h"  // library_entry
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "store/chart_fingerprint.h"  // sig_can_show_unchanged
#include "store/chart_hash.h"
#include "store/record_store.h"
#include "temp_util.h"
#include "ui/app_state.h"
#include "ui/library_jobs.h"  // set_app_batch_analyzer_for_test
#include "wait_util.h"

// ---- a seeded library with no chart files -----------------------------------

// The cap the seeded record is stored at. It is filed under
// hydra::test::batch_profile (a default Settings at this cap), so a change
// to the chart mode or the cap makes it unfindable.
inline constexpr int kSeededCap = 4;

// A library big enough to scroll; entry 0 ("Song hash000") sorts first by
// title, so its row is library_row_at(0).
inline constexpr int kChartCount = 60;

// A library of kChartCount charts, exactly one of which (entry 0) has a
// stored record, under the default chart mode at the default cap. The record
// itself is empty: a current-version row with no paths reads back as Ready
// (see test_store_results.cpp), and these tests only care which row a lookup
// finds.
inline std::unique_ptr<hydra::store::RecordStore> seeded_store(const std::string& db) {
    auto store = hydra::store::RecordStoreTestDoor::open_unique(db);

    std::vector<hydra::store::ChartLibraryEntry> charts;
    for (int i = 0; i < kChartCount; ++i) charts.push_back(library_entry(i));
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(*store, charts);

    hydra::test::save_batch_record(*store, library_entry(0).md5, kSeededCap);
    return store;
}

// An AppState on the scratch store with the seeded chart selected (not
// clicked: its file does not exist).
inline std::unique_ptr<hydra::ui::AppState> app_on(const ScratchPaths& paths) {
    auto app = std::make_unique<hydra::ui::AppState>(hydra::app::Settings{},
                                                     seeded_store(paths.db));
    REQUIRE(app->library_shown_count() == static_cast<size_t>(kChartCount));
    REQUIRE(app->library_row_at(0).entry.md5 == library_entry(0).md5);
    REQUIRE(app->library_row_at(0).status == hydra::store::RecordStatus::Ready);
    hydra::ui::OpenSongEntryTestDoor::replace(*app, library_entry(0));
    return app;
}

// ---- real charts for the click ---------------------------------------------

// The library row a scan would write for the chart file at `notespath`
// (corpus::scanned_entry); these tests need its fingerprint to exist, so the
// chart's folder has a song.ini.
inline hydra::store::ChartLibraryEntry entry_for(const std::string& notespath,
                                                 const std::string& title) {
    hydra::store::ChartLibraryEntry e = corpus::scanned_entry(notespath, title);
    REQUIRE(hydra::store::sig_can_show_unchanged(e.sig));
    return e;
}

// The song.ini every click test writes beside its chart: a folder chart needs
// one to be scanned.
inline void write_click_ini(const std::string& dir) {
    audiochart::write_text_file(dir + "\\song.ini", "[song]\nname = Click\n");
}

// Writes the corpus's first .chart into folder `tag` with a song.ini (a
// folder chart needs one to be scanned). With `extra_note`, one more note
// goes at the top of its Expert drums, so the file hashes differently.
inline std::string write_corpus_chart(const std::string& tag, bool extra_note) {
    const std::string dir = testtemp::temp_dir(tag);
    const std::vector<uint8_t> bytes =
        hydra::read_file_bytes(corpus::first_chart_with_suffix(".chart"));
    std::string text(bytes.begin(), bytes.end());
    if (extra_note) {
        const size_t section = text.find("[ExpertDrums]");
        REQUIRE(section != std::string::npos);
        const size_t open = text.find('\n', text.find('{', section));
        REQUIRE(open != std::string::npos);
        text.insert(open + 1, "  0 = N 4 0\n");
    }
    const std::string notes = dir + "\\notes.chart";
    audiochart::write_text_file(notes, text);
    write_click_ini(dir);
    return notes;
}

// A copy of a corpus chart, as a library row.
inline hydra::store::ChartLibraryEntry corpus_chart(const std::string& tag,
                                                    bool extra_note = false) {
    return entry_for(write_corpus_chart(tag, extra_note), "Click " + tag);
}

// An AppState whose library is exactly `charts`, on the scratch database,
// under `settings`.
inline std::unique_ptr<hydra::ui::AppState> app_with(
    const ScratchPaths& paths, const std::vector<hydra::store::ChartLibraryEntry>& charts,
    hydra::app::Settings settings = {}) {
    auto store = hydra::store::RecordStoreTestDoor::open_unique(paths.db);
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(*store, charts);
    return std::make_unique<hydra::ui::AppState>(std::move(settings), std::move(store));
}

// Runs frames until the click's job, and any request waiting on it, has
// ended and tick() has collected it, as the app's frames would.
inline void settle(hydra::ui::AppState& app) {
    testwait::wait_until(
        [&] {
            app.tick(0.0);
            return app.view_settled();
        },
        "the click's job to end");
}

// Clicks `entry` and waits for its analysis.
inline void click(hydra::ui::AppState& app, const hydra::store::ChartLibraryEntry& entry) {
    app.select(entry, hydra::ui::SelectionSource::Click);
    settle(app);
}

// The library row of chart `md5`, by search for nothing: every row shows.
inline const hydra::ui::LibraryRow& row_of(const hydra::ui::AppState& app,
                                           const hydra::store::ChartHash& md5) {
    for (size_t i = 0; i < app.library_shown_count(); ++i)
        if (app.library_row_at(i).entry.md5 == md5) return app.library_row_at(i);
    FAIL("no library row for " << md5.text());
    throw std::logic_error("unreachable");
}

// The same for a chart id given as text, standing in for a scanned chart
// file's hash, so it is made as the scan makes one: a digest.
inline const hydra::ui::LibraryRow& row_of(const hydra::ui::AppState& app,
                                           const std::string& md5) {
    return row_of(app, hydra::store::ChartHash::from_digest_hex(md5));
}

// ---- a click's job held at a latch -------------------------------------------

// Holds every click's job started from now on inside its analysis until
// release(), the way a slow parse would: the job ignores Cancel while held,
// then stops at its first progress tick if it was cancelled. `entered` counts
// the jobs that reached it. Declare it AFTER the AppState: its destructor lets
// every held job through, and the app's destructor joins them.
struct ViewLatch {
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<int>> entered = std::make_shared<std::atomic<int>>(0);
    // After open and entered, which it copies; cleared after the release below.
    const ScopedHook seam{
        hydra::ui::set_view_analyzer_for_test,
        [open = open, entered = entered](const std::string& path,
                                         const hydra::app::AnalysisSettings& settings,
                                         const std::function<void(float)>& on_progress,
                                         const std::optional<hydra::ChartDrumKeys>&) {
            ++*entered;
            testwait::wait_until([&open] { return open->load(); },
                                 "the test to open the latch");
            on_progress(0.0f);  // throws when the job was cancelled
            return hydra::app::analyze_chart_file(path, settings, on_progress);
        }};
    ~ViewLatch() { release(); }
    void release() { open->store(true); }
    // Waits until `n` jobs have reached the latch. It fails at once when
    // `app` has no song job running: only a frame (tick) starts the next
    // one, and no frame runs during this wait.
    void wait_entered(hydra::ui::AppState& app, int n) {
        testwait::wait_until_or_gone(
            [&] { return entered->load() >= n; },
            [&] {
                return !hydra::ui::BackgroundJobsTestDoor::jobs(app).working(
                    hydra::ui::JobKind::View);
            },
            std::to_string(n) + " jobs to reach the latch",
            "the song's job finished, or none was started, before it reached the latch");
    }
};

// ---- a Redo batch with a test analyzer -------------------------------------

// Starts a Redo batch with a test analyzer, and removes it from the global
// seam at once so no later batch inherits it.
inline void start_redo_batch(hydra::ui::AppState& app, hydra::app::ChartAnalyzer analyzer) {
    {
        const ScopedHook seam(hydra::ui::set_app_batch_analyzer_for_test, std::move(analyzer), 1);
        app.start_batch(true);
    }
    REQUIRE(hydra::ui::BackgroundJobsTestDoor::jobs(app).held(hydra::ui::JobKind::Batch));
}

// Waits until the batch has finished (however it ends).
inline void wait_batch_finished(hydra::ui::AppState& app) {
    testwait::wait_until(
        [&] {
            return hydra::ui::BackgroundJobsTestDoor::jobs(app).finished(hydra::ui::JobKind::Batch);
        },
                         "the batch to finish");
}

// Whether chart `md5` has no Ready record under `profile`, or has the empty
// one save_batch_record files. Any other Ready record in these tests came from
// the engine (a click's ViewJob), so a batch files it again by running the
// engine itself.
inline bool stored_record_is_empty(hydra::ui::AppState& app, const hydra::store::ChartHash& md5,
                                   const hydra::store::Profile& profile) {
    const hydra::store::RecordLookup stored = app.store->lookup_one(md5, profile);
    if (stored.status != hydra::store::RecordStatus::Ready) return true;
    return stored.record == hydra::store::record_of(stored.record.song_id,
                                                    hydra::test::empty_analysis_under(profile));
}

// Runs a Redo batch over the one chart `search` finds and waits for it to
// end. The batch files the chart's stored record again: the empty analysis
// when the stored record is empty or missing (these charts may have no file),
// and otherwise the engine's own analysis under the batch's settings, as a
// real batch does. The batch stores it itself, so the window learns of it
// from the batch (BatchJob's tray). Redo, so the batch does not skip a chart
// with a result.
inline void run_redo_batch_over(hydra::ui::AppState& app, const std::string& search) {
    app.set_search(search);
    REQUIRE(app.library_shown_count() == 1);
    const hydra::store::Profile profile = app.settings.profile();
    const bool empty = stored_record_is_empty(app, app.library_row_at(0).entry.md5, profile);
    const hydra::HydraRecord empty_analysis = hydra::test::empty_analysis_under(profile);
    start_redo_batch(app, [empty, empty_analysis](const std::string& path,
                                                  const hydra::app::AnalysisSettings& settings,
                                                  const std::function<void(float)>& on_progress,
                                         const std::optional<hydra::ChartDrumKeys>&) {
        if (!empty) return hydra::app::analyze_chart_file(path, settings, on_progress);
        return hydra::app::AnalysisResult{empty_analysis, hydra::Song(192)};
    });
    wait_batch_finished(app);
}

// Waits for the path report's job, then collects it as the app's frame does.
inline void finish_path_report(hydra::ui::AppState& app) {
    hydra::ui::BackgroundJobs& jobs = hydra::ui::BackgroundJobsTestDoor::jobs(app);
    REQUIRE(jobs.held(hydra::ui::JobKind::Report));
    testwait::wait_until([&] { return jobs.finished(hydra::ui::JobKind::Report); },
                         "the path report's job to finish");
    app.update_background_jobs();
    REQUIRE_FALSE(jobs.held(hydra::ui::JobKind::Report));
}

// Presses the batch's Stop and waits for the batch to end.
inline void stop_batch(hydra::ui::AppState& app) {
    hydra::ui::BackgroundJobsTestDoor::jobs(app).stop_batch();
    wait_batch_finished(app);
}

#endif  // HYDRA_TESTS_APP_STATE_FIXTURES_H
