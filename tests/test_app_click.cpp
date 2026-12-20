// Tests for ui/app_state: the click's analysis (D87 items 1-3, 9-11, D90),
// the rules file that turns analysis off, and the panel's other state. The
// other AppState tests are split by topic into test_app_settings.cpp,
// test_app_reports.cpp and test_app_library.cpp; the fixtures they share are
// in app_state_fixtures.h.

#include "doctest.h"

// Above windows.h, so no Windows macro reaches the src headers it brings in.
#include "app/song_length.h"  // kSongEndPadMs

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/dm_report.h"  // GeneratedDmReport
#include "app/dynamics_breakdown.h"
#include "app/report.h"  // GeneratedReport
#include "app/user_messages.h"  // settings_off_sentence
#include "app_state_fixtures.h"
#include "audio_chart_fixtures.h"
#include "core/app_version.h"  // running_version, version_text
#include "core/error_kind.h"
#include "core/model.h"
#include "core/winstr.h"
#include "corpus_util.h"
#include "db_file_util.h"  // exec_on_file, scalar_on_file, record_rows_in
#include "display_fixtures.h"  // batch_profile, save_old_build_record
#include "doors/analysis_off_line_door.h"
#include "doors/background_jobs_door.h"
#include "doors/library_row_door.h"
#include "doors/progress_delay_door.h"
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "doors/report_slot_door.h"
#include "doors/song_door.h"
#include "library_fixtures.h"  // library_entry
#include "old_layout_fixture.h"  // v220_layout_sql
#include "parse/song.h"
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "store/chart_fingerprint.h"  // sig_can_show_unchanged
#include "store/record_store.h"
#include "store_file_fixtures.h"  // HeldSaveGroup
#include "temp_util.h"
#include "ui/app_state.h"
#include "ui/library_jobs.h"  // set_view_analyzer_for_test, set_view_before_save_check_for_test
#include "wait_util.h"
#include "ui/library_parts.h"  // analyze_shown_label
#include "ui/report_window.h"  // path_report_input

using hydra::app::Settings;
using hydra::store::ChartLibraryEntry;
using hydra::store::Profile;
using hydra::store::RecordStatus;
using hydra::store::RecordStore;
using hydra::store::RecordStoreTestDoor;
using hydra::ui::AppState;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;
using hydra::ui::ReportOutOfDate;
using hydra::ui::AnalysisOffLineTestDoor;
using hydra::ui::ReportSlotTestDoor;
using hydra::ui::ViewedSong;

namespace {

using testtemp::temp_path;

// Makes every later change to a library row fail, so a click's
// reidentify_chart throws.
void refuse_library_row_updates(const ScratchPaths& paths) {
    hydra::test::exec_on_file(paths.db,
                              "CREATE TRIGGER refuse_reidentify BEFORE UPDATE ON charts"
                              " BEGIN SELECT RAISE(ABORT, 'boom'); END;");
}

// From here on, every record the store writes adds a row to record_writes,
// so a test can tell "stored nothing new" from "wrote the same row again".
// A record has no row id to compare, so the writes are counted instead.
void count_record_writes(const ScratchPaths& paths) {
    hydra::test::exec_on_file(paths.db,
                              "CREATE TABLE record_writes (n INTEGER);"
                              "CREATE TRIGGER count_record_writes AFTER INSERT ON records"
                              " BEGIN INSERT INTO record_writes VALUES (1); END;");
}

int64_t record_writes(const ScratchPaths& paths) {
    return hydra::test::scalar_on_file(paths.db, "SELECT COUNT(*) FROM record_writes");
}

// How many records, and how many kept paths across them, the database holds.
std::pair<int64_t, int64_t> records_and_paths_in(const ScratchPaths& paths) {
    return {hydra::test::record_rows_in(paths.db),
            hydra::test::scalar_on_file(paths.db, "SELECT COUNT(*) FROM record_paths")};
}

// Writes `scanned`'s chart again with one more note, and gives its new hash.
// The added note makes the file longer, so the fingerprint sees the edit by
// its size with no wait for the file time to move; the first REQUIRE asks
// the click's own check that it does.
hydra::store::ChartHash add_note_after_scan(const std::string& tag, const ChartLibraryEntry& scanned) {
    write_corpus_chart(tag, /*extra_note=*/true);
    REQUIRE(hydra::app::chart_changed_since(scanned.notespath, scanned.sig).has_value());
    const hydra::store::ChartHash new_md5 = hydra::app::hash_chart_file(scanned.notespath);
    REQUIRE(new_md5 != scanned.md5);
    return new_md5;
}

}  // namespace

// ---- the click (D87 items 1-3, 9-11) ---------------------------------------

TEST_CASE("clicking a not-analyzed song shows its paths and turns its row Ready") {
    ScratchPaths paths("appstate_click_new");
    const ChartLibraryEntry song = corpus_chart("click_new");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    REQUIRE(row_of(*app, song.md5).status == RecordStatus::NotAnalyzed);

    click(*app, song);

    REQUIRE(app->viewed.ready());
    REQUIRE_FALSE(app->viewed.record->paths.empty());
    CHECK(app->viewed.timing.has_value());
    CHECK(app->viewed.dynamics.has_value());
    // The row reads what the headline reads.
    const hydra::ui::LibraryRow& row = row_of(*app, song.md5);
    CHECK(row.status == RecordStatus::Ready);
    const hydra::store::PathSummary& row_summary = hydra::ui::LibraryRowTestDoor::summary(row);
    REQUIRE(row_summary.has_scored_best_path());
    CHECK(*row_summary.score == app->viewed.record->best_path().totalscore());
    CHECK(app->viewed.summary == row_summary);
}

TEST_CASE("clicking a Ready song shows its paths and stores nothing new") {
    ScratchPaths paths("appstate_click_ready");
    const ChartLibraryEntry song = corpus_chart("click_ready");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    click(*app, song);
    REQUIRE(app->viewed.ready());
    const std::pair<int64_t, int64_t> rows = records_and_paths_in(paths);
    REQUIRE(rows.first == 1);
    REQUIRE(rows.second > 0);
    count_record_writes(paths);

    app->close_details();
    click(*app, song);

    REQUIRE(app->viewed.ready());
    CHECK_FALSE(app->viewed.record->paths.empty());
    CHECK(records_and_paths_in(paths) == rows);
    CHECK(record_writes(paths) == 0);
}

// D115 question 4: a click that writes a record changes what both reports
// read, so both open reports say the library changed.
TEST_CASE("the click's save marks both open reports out of date") {
    ScratchPaths paths("appstate_click_marks");
    const ChartLibraryEntry song = corpus_chart("click_marks");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    REQUIRE(row_of(*app, song.md5).status == RecordStatus::NotAnalyzed);
    app->path_report.result = std::make_shared<const hydra::app::report::GeneratedReport>();
    app->dm_report.result = std::make_shared<const hydra::app::dm_report::GeneratedDmReport>();
    REQUIRE(app->path_report.out_of_date == ReportOutOfDate::None);
    REQUIRE(app->dm_report.out_of_date == ReportOutOfDate::None);

    click(*app, song);

    REQUIRE(app->viewed.ready());
    CHECK(app->path_report.out_of_date == ReportOutOfDate::Library);
    CHECK(app->dm_report.out_of_date == ReportOutOfDate::Library);
    // No batch finished, so neither strip names a time.
    CHECK_FALSE(ReportSlotTestDoor::batch_finished(app->path_report).has_value());
    CHECK_FALSE(ReportSlotTestDoor::batch_finished(app->dm_report).has_value());
}

// D115 question 1: a file from 2.2.0 to 2.7.0 keeps its old rows as Stale
// records, and the next save of the chart replaces its record.
TEST_CASE("a Stale converted record is replaced on click") {
    ScratchPaths paths("appstate_click_converted");
    const ChartLibraryEntry song = corpus_chart("click_converted");
    Settings settings;
    // Conversion files the old rows as Safe-paths-off rows (add_safe_paths_column).
    settings.safe_paths = false;
    // A user already on this version keeps their Safe paths choice (turn_safe_paths_on_once).
    settings.last_run_version = hydra::core::version_text(hydra::core::running_version());
    const hydra::app::AnalysisResult fresh =
        hydra::app::analyze_chart_file(song.notespath, settings.to_analysis_settings());
    REQUIRE(fresh.record.paths.size() > 1);  // so the converted record lacks some paths
    {
        RecordStore old = RecordStoreTestDoor::open(paths.db);
        RecordStoreTestDoor::rebuild_chart_library(old, {song});
        hydra::test::save_old_build_record(
            old, hydra::store::prepare_record(song.md5, settings.profile(), fresh.record));
    }
    hydra::test::exec_on_file(paths.db, hydra::test::v220_layout_sql().c_str());

    std::unique_ptr<AppState> app = app_with(paths, {song}, settings);  // opening converts the file
    REQUIRE(app->store->lookup_one(song.md5, settings.profile()).status == RecordStatus::Stale);
    REQUIRE(records_and_paths_in(paths) == std::make_pair(int64_t{1}, int64_t{1}));

    click(*app, song);

    REQUIRE(app->viewed.ready());
    const hydra::store::RecordLookup found = app->store->lookup_one(song.md5, settings.profile());
    REQUIRE(found.status == RecordStatus::Ready);
    CHECK(found.record ==
          hydra::store::prepare_record(song.md5, settings.profile(), fresh.record).record);
    CHECK(row_of(*app, song.md5).status == RecordStatus::Ready);
    // The converted record is gone; the chart has the one new record with
    // every path it keeps.
    CHECK(records_and_paths_in(paths) ==
          std::make_pair(int64_t{1}, static_cast<int64_t>(found.record.paths.size())));
}

TEST_CASE("clicking a Stale song turns its row Ready") {
    ScratchPaths paths("appstate_click_stale");
    const ChartLibraryEntry song = corpus_chart("click_stale");
    auto store = RecordStoreTestDoor::open_unique(paths.db);
    RecordStoreTestDoor::rebuild_chart_library(*store, {song});
    const Settings settings;
    const Profile profile = settings.profile();
    hydra::test::save_old_build_record(
        *store,
        hydra::store::prepare_record(
            song.md5, profile,
            hydra::app::analyze_chart_file(song.notespath, settings.to_analysis_settings())
                .record));
    AppState app(settings, std::move(store));
    REQUIRE(row_of(app, song.md5).status == RecordStatus::Stale);

    click(app, song);

    CHECK(app.viewed.ready());
    CHECK(row_of(app, song.md5).status == RecordStatus::Ready);
    CHECK(app.store->lookup_one(song.md5, profile).status == RecordStatus::Ready);
}

// D87 item 3: the click runs the rescan's unchanged test, re-hashes an edited
// chart, moves its library row to the new hash and analyzes the new file.
TEST_CASE("clicking a chart edited since the scan re-identifies it and shows the new file") {
    ScratchPaths paths("appstate_click_edit");
    const ChartLibraryEntry scanned = corpus_chart("click_edit");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    click(*app, scanned);  // its row is saved under the scanned hash
    REQUIRE(app->viewed.ready());
    const Profile profile = app->settings.profile();
    REQUIRE(app->store->lookup_one(scanned.md5, profile).status == RecordStatus::Ready);
    app->close_details();

    // One more note, written after the scan. The mtime has to move for the
    // fingerprint to see it, as it does for a user's edit.
    Sleep(20);
    write_corpus_chart("click_edit", /*extra_note=*/true);
    const hydra::store::ChartHash new_md5 = hydra::app::hash_chart_file(scanned.notespath);
    REQUIRE(new_md5 != scanned.md5);

    click(*app, scanned);

    REQUIRE(app->viewed.ready());
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == new_md5);
    CHECK(row_of(*app, new_md5).status == RecordStatus::Ready);
    CHECK(app->store->lookup_one(scanned.md5, profile).status == RecordStatus::NotAnalyzed);
    CHECK(hydra::test::scalar_on_file(paths.db, "SELECT COUNT(*) FROM records WHERE song_id = '" +
                                                    scanned.md5.text() + "'") == 0);
    // The paths are the new file's.
    const hydra::app::AnalysisResult fresh = hydra::app::analyze_chart_file(
        scanned.notespath, app->settings.to_analysis_settings());
    CHECK(app->viewed.record->best_path().totalscore() == fresh.record.best_path().totalscore());
}

// When the library row cannot take the new hash, the click fails loudly and
// saves nothing, so no result sits under a hash no row has.
TEST_CASE("a click whose re-identify fails shows the error and saves nothing") {
    ScratchPaths paths("appstate_click_reidfail");
    const ChartLibraryEntry scanned = corpus_chart("click_reidfail");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    Sleep(20);
    write_corpus_chart("click_reidfail", /*extra_note=*/true);
    const hydra::store::ChartHash new_md5 = hydra::app::hash_chart_file(scanned.notespath);
    REQUIRE(new_md5 != scanned.md5);
    refuse_library_row_updates(paths);

    click(*app, scanned);

    CHECK(app->viewed.state == hydra::ui::ViewedSong::State::Failed);
    CHECK_FALSE(app->viewed.message.empty());
    CHECK_FALSE(app->viewed.record.has_value());
    // The row keeps its old hash, and nothing was saved under either hash.
    CHECK(app->open_song_entry()->md5 == scanned.md5);
    CHECK(hydra::test::record_rows_in(paths.db) == 0);
}

// D96: a chart saved again with the same content has a new size-and-time
// fingerprint but the same hash. The click saves that fingerprint, so the
// next click finds the file unchanged and does not hash it again.
TEST_CASE("clicking a chart touched since the scan saves its new fingerprint") {
    ScratchPaths paths("appstate_click_touch");
    const ChartLibraryEntry scanned = corpus_chart("click_touch");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    // The same bytes written again: the mtime moves, the hash does not.
    Sleep(20);
    write_corpus_chart("click_touch", /*extra_note=*/false);
    REQUIRE(hydra::app::chart_changed_since(scanned.notespath, scanned.sig).has_value());
    REQUIRE(hydra::app::hash_chart_file(scanned.notespath) == scanned.md5);

    click(*app, scanned);

    REQUIRE(app->viewed.ready());
    // The store's row and the selected row hold the fingerprint the file
    // gives now, under the unchanged hash. The library row keeps no
    // fingerprint (LibraryChart); the next click reads the store's.
    const std::vector<ChartLibraryEntry> stored = app->store->list_chart_library(0, -1);
    REQUIRE(stored.size() == 1);
    CHECK(stored[0].md5 == scanned.md5);
    CHECK_FALSE(hydra::app::chart_changed_since(scanned.notespath, stored[0].sig).has_value());
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == scanned.md5);
    CHECK_FALSE(hydra::app::chart_changed_since(scanned.notespath, app->open_song_entry()->sig).has_value());
    // The click's result is saved under the unchanged hash.
    CHECK(row_of(*app, scanned.md5).status == RecordStatus::Ready);
}

// D96: when a touched chart's fingerprint cannot be saved, the click fails
// loudly and saves nothing.
TEST_CASE("a touched chart whose fingerprint save fails shows the error and saves nothing") {
    ScratchPaths paths("appstate_click_touchfail");
    const ChartLibraryEntry scanned = corpus_chart("click_touchfail");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    Sleep(20);
    write_corpus_chart("click_touchfail", /*extra_note=*/false);
    REQUIRE(hydra::app::chart_changed_since(scanned.notespath, scanned.sig).has_value());
    refuse_library_row_updates(paths);

    click(*app, scanned);

    CHECK(app->viewed.state == hydra::ui::ViewedSong::State::Failed);
    CHECK_FALSE(app->viewed.message.empty());
    CHECK_FALSE(app->viewed.record.has_value());
    CHECK(app->open_song_entry()->sig == scanned.sig);
    CHECK(hydra::test::record_rows_in(paths.db) == 0);
}

namespace {

// Deletes the song.ini beside a folder chart, so its files give no fingerprint.
void remove_click_ini(const ChartLibraryEntry& chart) {
    const std::string ini =
        std::filesystem::path(chart.notespath).parent_path().string() + "\\song.ini";
    REQUIRE(std::remove(ini.c_str()) == 0);
    REQUIRE_FALSE(hydra::store::sig_can_show_unchanged(hydra::app::chart_files_sig(chart.notespath)));
}

}  // namespace

// D96 follow-up: a folder chart whose song.ini was deleted after the scan
// gives no fingerprint now, and that one could never show the files unchanged
// on a later click (store::sig_can_show_unchanged). Saving it would buy nothing
// and cost a database write and a library reload on every click.
TEST_CASE("clicking a touched chart that lost its song.ini leaves its library row alone") {
    ScratchPaths paths("appstate_click_noini");
    const ChartLibraryEntry scanned = corpus_chart("click_noini");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    remove_click_ini(scanned);
    REQUIRE(hydra::app::hash_chart_file(scanned.notespath) == scanned.md5);

    click(*app, scanned);

    REQUIRE(app->viewed.ready());
    const std::vector<ChartLibraryEntry> stored = app->store->list_chart_library(0, -1);
    REQUIRE(stored.size() == 1);
    CHECK(stored[0].md5 == scanned.md5);
    CHECK(stored[0].sig == scanned.sig);
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->sig == scanned.sig);
    CHECK(row_of(*app, scanned.md5).status == RecordStatus::Ready);
}

// The other side of the test above: an edited chart still takes its new hash
// when its files give no fingerprint, or its results would sit under a hash
// the file no longer has.
TEST_CASE("clicking an edited chart that lost its song.ini still re-identifies it") {
    ScratchPaths paths("appstate_click_editnoini");
    const ChartLibraryEntry scanned = corpus_chart("click_editnoini");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    write_corpus_chart("click_editnoini", /*extra_note=*/true);
    remove_click_ini(scanned);
    const hydra::store::ChartHash new_md5 = hydra::app::hash_chart_file(scanned.notespath);
    REQUIRE(new_md5 != scanned.md5);

    click(*app, scanned);

    REQUIRE(app->viewed.ready());
    const std::vector<ChartLibraryEntry> stored = app->store->list_chart_library(0, -1);
    REQUIRE(stored.size() == 1);
    CHECK(stored[0].md5 == new_md5);
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == new_md5);
    CHECK(row_of(*app, new_md5).status == RecordStatus::Ready);
}

TEST_CASE("clicking A then B in one frame shows B, and A is never shown or saved") {
    ScratchPaths paths("appstate_click_ab");
    const ChartLibraryEntry a = corpus_chart("click_a");
    const ChartLibraryEntry b = corpus_chart("click_b", /*extra_note=*/true);
    REQUIRE(a.md5 != b.md5);
    std::unique_ptr<AppState> app = app_with(paths, {a, b});

    app->select(a, hydra::ui::SelectionSource::Click);
    app->select(b, hydra::ui::SelectionSource::Click);
    settle(*app);

    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == b.md5);
    REQUIRE(app->viewed.ready());
    const Profile profile = app->settings.profile();
    const hydra::store::RecordLookup b_found = app->store->lookup_one(b.md5, profile);
    CHECK(b_found.status == RecordStatus::Ready);
    CHECK(app->store->lookup_one(a.md5, profile).status == RecordStatus::NotAnalyzed);
    CHECK(app->viewed.summary == b_found.record.summary());
}

TEST_CASE("Cancel shows Cancelled and saves nothing; Try again shows the paths") {
    ScratchPaths paths("appstate_click_cancel");
    const ChartLibraryEntry song = corpus_chart("click_cancel");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    const Profile profile = app->settings.profile();

    app->select(song, hydra::ui::SelectionSource::Click);
    app->cancel_view();
    settle(*app);

    CHECK(app->viewed.state == ViewedSong::State::Cancelled);
    CHECK(app->store->lookup_one(song.md5, profile).status == RecordStatus::NotAnalyzed);

    app->start_view();  // the panel's "Try again"
    settle(*app);
    CHECK(app->viewed.ready());
    CHECK(app->store->lookup_one(song.md5, profile).status == RecordStatus::Ready);
}

// D87 item 11: closing the panel cancels the click's analysis; nothing is saved
// for it.
TEST_CASE("closing the panel cancels the click's analysis and saves nothing") {
    ScratchPaths paths("appstate_click_close");
    const ChartLibraryEntry song = corpus_chart("click_close");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    app->select(song, hydra::ui::SelectionSource::Click);
    app->close_details();  // what the X, Escape and a new selection all run
    settle(*app);

    CHECK(app->viewed.state == ViewedSong::State::None);
    CHECK_FALSE(app->view_running());
    CHECK(app->store->lookup_one(song.md5, app->settings.profile()).status ==
          RecordStatus::NotAnalyzed);
}

TEST_CASE("a song whose file is gone shows FileMissing and starts no job") {
    ScratchPaths paths("appstate_click_missing");
    std::unique_ptr<AppState> app = app_on(paths);
    app->select(library_entry(3), hydra::ui::SelectionSource::Click);
    CHECK(app->viewed.state == ViewedSong::State::FileMissing);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::View));
    CHECK_FALSE(app->view_pending);
}

// A click's analysis doesn't lock the analysis settings; only a batch does (D90
// item 2).
TEST_CASE("the settings lock is the batch's alone") {
    ScratchPaths paths("appstate_click_lock");
    const ChartLibraryEntry song = corpus_chart("click_lock");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    app->select(song, hydra::ui::SelectionSource::Click);
    CHECK(app->settings_lock() == AppState::SettingsLock::None);
    settle(*app);
}

// A store that refuses the save: the paths still show, and the status line
// says the save failed in the database's words.
TEST_CASE("a click whose save fails shows the paths and says so") {
    ScratchPaths paths("appstate_click_savefail");
    const ChartLibraryEntry song = corpus_chart("click_savefail");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    hydra::test::exec_on_file(paths.db,
                              "CREATE TRIGGER refuse_records BEFORE INSERT ON records"
                              " BEGIN SELECT RAISE(ABORT, 'boom'); END;");

    click(*app, song);

    CHECK(app->viewed.ready());
    CHECK(app->status_is_problem());
    CHECK(app->status_message() ==
          "Analyzed, but saving failed. Hydra couldn't save to its database (hydra.db). Check "
          "that the disk isn't full and that no other copy of Hydra is running, then try "
          "again.");
}

// ---- the click's worker saves its own result ---------------------------------

namespace {

// One of the click's two save seams: set_view_before_save_check_for_test
// (just before the last cancel check) or set_view_after_save_check_for_test
// (just after it, when the save can no longer be stopped).
using ViewSaveSeam = void (*)(std::function<void()>);

// Holds every click's job built from now on at one of its save seams, until
// release() or kWaitCap, so a test can act while the job waits there.
// Declare it AFTER the AppState: its destructor lets every held job through,
// and the app's destructor joins them. A job copies the seam when it is
// made, with the flags it shares.
struct SaveGate {
    explicit SaveGate(ViewSaveSeam set_seam = hydra::ui::set_view_before_save_check_for_test)
        : seam(set_seam, [open = open, reached = reached] {
              ++*reached;
              testwait::wait_until([&open] { return open->load(); },
                                   "the test to open the save gate");
          }) {}
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<int>> reached = std::make_shared<std::atomic<int>>(0);
    // After open and reached, which it copies.
    const ScopedHook seam;
    ~SaveGate() { release(); }
    void release() { open->store(true); }
    // Fails at once when `app` has no click's job running: only a frame
    // (tick) starts the next one, and no frame runs during this wait.
    void wait_reached(AppState& app) {
        testwait::wait_until_or_gone(
            [this] { return reached->load() >= 1; },
            [&app] { return !BackgroundJobsTestDoor::jobs(app).working(JobKind::View); },
            "the click's job to reach its save",
            "the click's job finished, or none was started, before it reached its save");
    }
};

// Clicks `song`, runs `act` while its job waits at `seam`, then lets the job
// go on and runs frames until it is collected.
void act_at_save_seam(ViewSaveSeam seam, AppState& app, const ChartLibraryEntry& song,
                      const std::function<void()>& act) {
    SaveGate gate(seam);
    app.select(song, hydra::ui::SelectionSource::Click);
    gate.wait_reached(app);
    act();
    gate.release();
    settle(app);
}

// `act` runs while the job waits at the check before its save, so a cancel
// there stops the save.
void act_before_save(AppState& app, const ChartLibraryEntry& song,
                     const std::function<void()>& act) {
    act_at_save_seam(hydra::ui::set_view_before_save_check_for_test, app, song, act);
}

// `act` runs once the job is past its last cancel check, so the save goes
// through whatever `act` does.
void act_during_save(AppState& app, const ChartLibraryEntry& song,
                     const std::function<void()>& act) {
    act_at_save_seam(hydra::ui::set_view_after_save_check_for_test, app, song, act);
}

// Waits, running no frame, until the click's job has finished, so the
// window has not collected it yet.
void wait_view_job_done_uncollected(AppState& app) {
    testwait::wait_until([&] { return BackgroundJobsTestDoor::jobs(app).finished(JobKind::View); },
                         "the click's job to finish");
}

}  // namespace

// The window's frame never waits for the click's save: the job waits behind
// the batch's save group, and the panel stays Analyzing until it is done.
TEST_CASE("a click's save does not stop the window while a save group is open") {
    ScratchPaths paths("appstate_click_heldgroup");
    const ChartLibraryEntry song = corpus_chart("click_heldgroup");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    hydra::test::HeldSaveGroup held(*app->store);
    {
        // The job passes the gate and goes on to its save, which waits for
        // the held group.
        SaveGate gate;
        app->select(song, hydra::ui::SelectionSource::Click);
        gate.wait_reached(*app);
    }

    app->tick(0.0);

    CHECK(held.held());  // the frame came back before the group was let go
    CHECK(app->viewed.state == ViewedSong::State::Analyzing);
    held.let_go();
    settle(*app);
    REQUIRE(app->viewed.ready());
    // The row reads what a second app on the same file reads for it.
    const std::unique_ptr<AppState> second = std::make_unique<AppState>(
        Settings{}, RecordStoreTestDoor::open_unique(paths.db));
    CHECK(row_of(*app, song.md5).status == RecordStatus::Ready);
    CHECK(row_of(*app, song.md5).best_label() == row_of(*second, song.md5).best_label());
}

// D87 item 3, on the job's thread: the row takes the new hash first, so
// nothing is ever saved under a hash no library row has.
TEST_CASE("a click's worker writes a changed chart's hash before it saves") {
    ScratchPaths paths("appstate_click_hashfirst");
    const ChartLibraryEntry scanned = corpus_chart("click_hashfirst");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    const Profile profile = app->settings.profile();
    const hydra::store::ChartHash new_md5 = add_note_after_scan("click_hashfirst", scanned);

    {
        SaveGate gate;
        app->select(scanned, hydra::ui::SelectionSource::Click);
        gate.wait_reached(*app);
        // At the check before the save: the row is under the new hash, and
        // nothing is saved under it yet.
        CHECK(app->store->list_chart_library_copies(new_md5).size() == 1);
        CHECK(app->store->list_chart_library_copies(scanned.md5).empty());
        CHECK(app->store->lookup_one(new_md5, profile).status == RecordStatus::NotAnalyzed);
    }
    settle(*app);

    REQUIRE(app->viewed.ready());
    CHECK(app->store->lookup_one(new_md5, profile).status == RecordStatus::Ready);
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == new_md5);  // the panel's entry is the new row
    CHECK(row_of(*app, new_md5).status == RecordStatus::Ready);
}

TEST_CASE("a click cancelled before its save saves nothing") {
    ScratchPaths paths("appstate_click_cancel_presave");
    const ChartLibraryEntry song = corpus_chart("click_cancel_presave");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    act_before_save(*app, song, [&] { app->cancel_view(); });

    CHECK(app->viewed.state == ViewedSong::State::Cancelled);
    CHECK(hydra::test::record_rows_in(paths.db) == 0);
}

TEST_CASE("a click closed before its save saves nothing") {
    ScratchPaths paths("appstate_click_close_presave");
    const ChartLibraryEntry song = corpus_chart("click_close_presave");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    act_before_save(*app, song, [&] { app->close_details(); });

    CHECK_FALSE(app->show_details);
    CHECK(app->viewed.state == ViewedSong::State::None);
    CHECK(hydra::test::record_rows_in(paths.db) == 0);
}

TEST_CASE("a click replaced before its save saves nothing") {
    ScratchPaths paths("appstate_click_replace_presave");
    const ChartLibraryEntry song = corpus_chart("click_replace_presave");
    // Another hash, so the second song's save is not the first one's.
    const ChartLibraryEntry next = corpus_chart("click_replace_presave_next", /*extra_note=*/true);
    REQUIRE(next.md5 != song.md5);
    std::unique_ptr<AppState> app = app_with(paths, {song, next});
    const Profile profile = app->settings.profile();
    const RecordStatus before = app->store->lookup_one(song.md5, profile).status;

    act_before_save(*app, song,
                    [&] { app->select(next, hydra::ui::SelectionSource::Click); });

    REQUIRE(app->viewed.ready());  // the panel shows the second song
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == next.md5);
    CHECK(app->store->lookup_one(song.md5, profile).status == before);
    CHECK(row_of(*app, song.md5).status == before);
}

// The panel drops a result the user let go, but the store holds what the job
// saved, so the row says what the store says.
TEST_CASE("a click whose job was let go after it wrote still gives the row the store's answer") {
    ScratchPaths paths("appstate_click_letgo");
    const ChartLibraryEntry song = corpus_chart("click_letgo");
    const ChartLibraryEntry next = corpus_chart("click_letgo_next", /*extra_note=*/true);
    REQUIRE(next.md5 != song.md5);
    std::unique_ptr<AppState> app = app_with(paths, {song, next});
    const Profile profile = app->settings.profile();
    app->select(song, hydra::ui::SelectionSource::Click);
    wait_view_job_done_uncollected(*app);

    // update_view_job's drop by generation.
    SUBCASE("closed before a frame collects the job") { app->close_details(); }
    // start_view's let-go of a finished job never collected.
    SUBCASE("replaced before a frame collects the job") {
        app->select(next, hydra::ui::SelectionSource::Click);
    }
    settle(*app);

    const hydra::store::RecordLookup found = app->store->lookup_one(song.md5, profile);
    CHECK(found.status == RecordStatus::Ready);  // the job saved it
    CHECK(row_of(*app, song.md5).shows_same_as(found));
}

// ---- a click cancelled, closed or replaced during its save ------------------

namespace {

// The click's save went through, and chart `md5`'s row says what the store,
// read now, says for it.
void check_row_shows_saved(const AppState& app, const hydra::store::ChartHash& md5) {
    const hydra::store::RecordLookup found = app.store->lookup_one(md5, app.settings.profile());
    CHECK(found.status == RecordStatus::Ready);  // the job saved it
    CHECK(row_of(app, md5).shows_same_as(found));
}

}  // namespace

// A Cancel that comes after the job's last check is too late to stop the
// save: the panel follows the click, and the row follows the store.
TEST_CASE("a click cancelled during its save keeps the panel cancelled and gives the row the store's answer") {
    ScratchPaths paths("appstate_click_cancel_insave");
    const ChartLibraryEntry song = corpus_chart("click_cancel_insave");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    act_during_save(*app, song, [&] { app->cancel_view(); });

    CHECK(app->viewed.state == ViewedSong::State::Cancelled);
    check_row_shows_saved(*app, song.md5);
}

TEST_CASE("a click closed during its save gives the row the store's answer") {
    ScratchPaths paths("appstate_click_close_insave");
    const ChartLibraryEntry song = corpus_chart("click_close_insave");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    act_during_save(*app, song, [&] { app->close_details(); });

    CHECK_FALSE(app->show_details);
    CHECK(app->viewed.state == ViewedSong::State::None);
    check_row_shows_saved(*app, song.md5);
}

TEST_CASE("a click replaced during its save gives the row the store's answer") {
    ScratchPaths paths("appstate_click_replace_insave");
    const ChartLibraryEntry song = corpus_chart("click_replace_insave");
    // Another hash, so the second song's save is not the first one's.
    const ChartLibraryEntry next = corpus_chart("click_replace_insave_next", /*extra_note=*/true);
    REQUIRE(next.md5 != song.md5);
    std::unique_ptr<AppState> app = app_with(paths, {song, next});

    act_during_save(*app, song,
                    [&] { app->select(next, hydra::ui::SelectionSource::Click); });

    REQUIRE(app->viewed.ready());  // the panel shows the second song
    REQUIRE(app->open_song_entry().has_value());
    CHECK(app->open_song_entry()->md5 == next.md5);
    check_row_shows_saved(*app, song.md5);
}

// D87 item 3: the new hash was written before the save, so a click dropped
// after it still brings the library up to the store.
TEST_CASE("a dropped click that wrote a new hash still reloads the library") {
    ScratchPaths paths("appstate_click_rehash_insave");
    const ChartLibraryEntry scanned = corpus_chart("click_rehash_insave");
    std::unique_ptr<AppState> app = app_with(paths, {scanned});
    const hydra::store::ChartHash new_md5 = add_note_after_scan("click_rehash_insave", scanned);

    act_during_save(*app, scanned, [&] { app->close_details(); });

    CHECK(app->viewed.state == ViewedSong::State::None);
    REQUIRE(app->store->list_chart_library_copies(new_md5).size() == 1);
    // row_of fails the test when no library row carries the new hash.
    check_row_shows_saved(*app, new_md5);
}

// D115 question 4, for a click the user let go: its save changed what the
// path report read, so it says the library changed. The report is built from
// one chart's stored result; the window's Cancel on its confirm lists what is
// stored, so no batch analyzes the second chart before its click. (The
// comparison's half needs a leaderboard reply, and no saved real one is
// checked in, so only the path report is checked here.)
TEST_CASE("a dropped click's save marks the path report out of date") {
    ScratchPaths paths("appstate_click_marks_insave");
    const ChartLibraryEntry built_from = corpus_chart("click_marks_insave");
    const ChartLibraryEntry song = corpus_chart("click_marks_insave_dropped", true);
    REQUIRE(built_from.md5 != song.md5);
    std::unique_ptr<AppState> app = app_with(paths, {built_from, song});
    click(*app, built_from);
    REQUIRE(app->viewed.ready());
    app->report_confirm_above = 0;
    app->request_path_report();
    REQUIRE(app->path_report_awaits_confirm());
    REQUIRE_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    app->cancel_path_report();  // the window's Cancel: list what is stored
    finish_path_report(*app);
    REQUIRE(app->path_report.result != nullptr);
    REQUIRE(app->path_report.out_of_date == ReportOutOfDate::None);

    act_during_save(*app, song, [&] { app->close_details(); });

    CHECK(app->viewed.state == ViewedSong::State::None);
    REQUIRE(app->store->lookup_one(song.md5, app->settings.profile()).status ==
            hydra::store::RecordStatus::Ready);  // the dropped click's save landed
    CHECK(app->path_report.out_of_date == ReportOutOfDate::Library);
}

// ---- a failed click (the user's answers 1 and 6, 2026-10-15) ----------------

namespace {

// Every click's analysis throws a copy of `error`, until the guard ends.
template <class Error>
ScopedHook failing_view_analyzer(Error error) {
    return ScopedHook(hydra::ui::set_view_analyzer_for_test,
                      [error](const std::string&, const hydra::app::AnalysisSettings&,
                              const std::function<void(float)>&,
                              const std::optional<hydra::ChartDrumKeys>&) -> hydra::app::AnalysisResult {
                          throw error;
                      });
}

}  // namespace

// A failure the chart's own content causes is the chart's result, as a batch
// stores it; a second click that fails the same way saves nothing.
TEST_CASE("a click on a chart with no notes stores the failure once") {
    ScratchPaths paths("appstate_click_nonotes");
    const ChartLibraryEntry song = corpus_chart("click_nonotes");
    // Before the app, so it outlives the click's job thread (scoped_hook.h).
    const ScopedHook seam =
        failing_view_analyzer(hydra::NoNotesError(hydra::Difficulty::Expert, true));
    std::unique_ptr<AppState> app = app_with(paths, {song});
    const Profile profile = app->settings.profile();

    click(*app, song);

    CHECK(app->viewed.state == ViewedSong::State::Failed);
    CHECK(app->viewed.message == "No Expert Pro Drums notes in this chart.");
    const hydra::store::RecordLookup found = app->store->lookup_one(song.md5, profile);
    CHECK(found.status == RecordStatus::CantAnalyze);
    CHECK(found.failure_kind == hydra::ErrorKind::NoNotes);
    CHECK(found.failure_text == "No Expert Pro Drums notes in this chart.");
    CHECK(row_of(*app, song.md5).status == RecordStatus::CantAnalyze);

    count_record_writes(paths);
    app->close_details();
    click(*app, song);
    CHECK(app->viewed.state == ViewedSong::State::Failed);
    CHECK(record_writes(paths) == 0);
}

// A failure that can pass on a retry is never stored.
TEST_CASE("a click whose song file can't be opened stores nothing") {
    ScratchPaths paths("appstate_click_transient");
    const ChartLibraryEntry song = corpus_chart("click_transient");
    const ScopedHook seam = failing_view_analyzer(
        hydra::KindedError(hydra::ErrorKind::SongFileMissing, "cannot open file: x"));
    std::unique_ptr<AppState> app = app_with(paths, {song});

    click(*app, song);

    CHECK(app->viewed.state == ViewedSong::State::Failed);
    CHECK(app->store->lookup_one(song.md5, app->settings.profile()).status ==
          RecordStatus::NotAnalyzed);
    CHECK(records_and_paths_in(paths) == std::pair<int64_t, int64_t>{0, 0});
}

// ---- the Dynamics count ----------------------------------------------------

// The click's count is the Dynamics count's own parse's (load_dynamics_song).
// With 2x Bass off the analysis drops the 2x kicks, so the count parses
// again: the 2x kick row reads the same with 2x Bass on and off.
TEST_CASE("the click's Dynamics count keeps the 2x kicks with 2x Bass off") {
    ScratchPaths paths("appstate_click_dyn");
    const std::string dir = testtemp::temp_dir("click_dyn");
    audiochart::copy_file_utf8(corpus::root() +
                                   "/common/IB24/T3/Alpha Wolf - Acid Romance/notes.mid",
                               dir + "\\notes.mid");
    write_click_ini(dir);
    const ChartLibraryEntry song = entry_for(dir + "\\notes.mid", "Click dyn");

    std::map<bool, int> kick2x_by_bass2x;
    for (const bool bass2x : {true, false}) {
        CAPTURE(bass2x);
        std::unique_ptr<AppState> app = app_with(paths, {song});
        app->settings.view_bass2x = bass2x;
        app->commit_settings();
        click(*app, song);
        CHECK(app->viewed.ready());
        CHECK(app->viewed.dynamics.has_value());
        if (!app->viewed.dynamics.has_value()) continue;
        kick2x_by_bass2x[bass2x] =
            app->viewed.dynamics->row(hydra::app::DynamicsRow::Kick2x).normal;
        const hydra::app::AnalysisSettings as = app->settings.to_analysis_settings();
        CHECK(*app->viewed.dynamics ==
              hydra::app::count_dynamics(hydra::app::load_dynamics_song(
                  song.notespath, as.reading(), as.fill_rule)));
    }
    // This chart has 2x kicks, so the row counts some, and 2x Bass off does
    // not drop them from the count.
    CHECK(kick2x_by_bass2x[true] > 0);
    CHECK(kick2x_by_bass2x[false] == kick2x_by_bass2x[true]);
}

// ---- broken rules (D87 item 9) ---------------------------------------------

TEST_CASE("a bad hydra_rules.ini names the key and keeps analysis off") {
    ScratchPaths paths("appstate_badrules");
    {
        std::ofstream f(paths.rules);
        f << "max_tied_paths = 0\n";
    }
    const ChartLibraryEntry song = corpus_chart("click_badrules");
    {
        RecordStore store = RecordStoreTestDoor::open(paths.db);
        RecordStoreTestDoor::rebuild_chart_library(store, {song});
    }

    // The startup constructor: settings INI, rules file and database from
    // the (scratch) paths, exactly as Hydra.exe starts.
    AppState app;
    app.wait_store_open();
    CHECK(app.rules_error.find("max_tied_paths") != std::string::npos);
    CHECK_FALSE(app.analysis_off_lines().empty());
    // The path report window is given the same lines the toolbar draws.
    const hydra::ui::PathReportInput window = hydra::ui::path_report_input(app);
    REQUIRE(window.analysis_off.size() == 1);
    CHECK(std::string(AnalysisOffLineTestDoor::sentence(window.analysis_off[0])) == hydra::app::kAnalysisOffSentence);
    CHECK(AnalysisOffLineTestDoor::error(window.analysis_off[0]) == app.rules_error);

    // A click analyzes nothing, but the Dynamics count needs only the parse,
    // so it still shows.
    click(app, song);
    CHECK(app.viewed.state == ViewedSong::State::AnalysisOff);
    CHECK_FALSE(app.viewed.record.has_value());
    CHECK(app.viewed.dynamics.has_value());
    CHECK(hydra::test::record_rows_in(paths.db) == 0);
    app.start_batch(false);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Batch));
}

// D276 item 1: a refused settings file opens Hydra on its defaults with
// analysis off, and nothing ever writes the file.
TEST_CASE("a bad hydra_settings.ini keeps analysis off and saves nothing") {
    ScratchPaths paths("appstate_badsettings");
    const std::string bad = "chartfolder=C:\\Songs\nsp_cap=abc\n";
    {
        std::ofstream f(paths.ini, std::ios::binary);
        f << bad;
    }
    seeded_store(paths.db).reset();

    {
        AppState app;
        app.wait_store_open();
        CHECK(app.settings_error.find(paths.ini) != std::string::npos);
        CHECK(app.settings_error.find("sp_cap = \"abc\"") != std::string::npos);
        CHECK(app.rules_error.empty());
        CHECK_FALSE(app.analysis_off_lines().empty());
        CHECK_FALSE(app.can_analyze());
        // The screens' lines: the settings file's sentence over its error.
        const std::vector<hydra::ui::AnalysisOffLine> off = app.analysis_off_lines();
        REQUIRE(off.size() == 1);
        CHECK(std::string(AnalysisOffLineTestDoor::sentence(off[0])) == hydra::app::settings_off_sentence());
        CHECK(AnalysisOffLineTestDoor::error(off[0]) == app.settings_error);
        // With only the settings file bad, the path report window still gets
        // a reason, the same line.
        const hydra::ui::PathReportInput window = hydra::ui::path_report_input(app);
        REQUIRE(window.analysis_off.size() == 1);
        CHECK(std::string(AnalysisOffLineTestDoor::sentence(window.analysis_off[0])) == hydra::app::settings_off_sentence());
        CHECK(AnalysisOffLineTestDoor::error(window.analysis_off[0]) == app.settings_error);
        // The defaults, not the file's lines before the bad one.
        CHECK(app.settings.chartfolders.empty());

        app.start_batch(false);
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Batch));
        // A folder added for the session still starts no scan: a scan
        // rewrites the saved library.
        app.settings.chartfolders = {std::filesystem::u8path(paths.db).parent_path().u8string()};
        CHECK_FALSE(app.can_scan());
        app.start_scan();
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));

        // A settings edit, committed, then another flushed, leaves the file
        // as it was.
        app.settings.view_prodrums = !app.settings.view_prodrums;
        app.commit_settings();
        CHECK(corpus::read_bytes(paths.ini) == bad);
        app.settings.view_prodrums = !app.settings.view_prodrums;
        app.edit_settings();
        app.flush_settings();
        CHECK(corpus::read_bytes(paths.ini) == bad);
    }
    // The destructor's flush writes nothing either.
    CHECK(corpus::read_bytes(paths.ini) == bad);
}

TEST_CASE("no hydra_rules.ini leaves analysis on") {
    ScratchPaths paths("appstate_norules");
    seeded_store(paths.db).reset();
    AppState app;
    app.wait_store_open();
    CHECK(app.rules_error.empty());
    CHECK(app.analysis_off_lines().empty());
}

TEST_CASE("under a bad hydra_rules.ini no stored record reads Ready") {
    ScratchPaths paths("appstate_badrules_stale");
    seeded_store(paths.db).reset();
    const hydra::store::ChartHash seeded = library_entry(0).md5;
    const Profile profile = hydra::test::batch_profile(kSeededCap);

    // Good (absent) rules file: the seeded record, written under the
    // default rules, is Ready.
    {
        AppState good;
        good.wait_store_open();
        CHECK(good.store->lookup_one(seeded, profile).status == RecordStatus::Ready);
    }

    // Bad file: the store is gated on RulesStamp::none(), so the same
    // record reads Stale. Nothing is shown as Ready under rules the user
    // did not choose.
    {
        std::ofstream f(paths.rules);
        f << "max_tied_paths = 0\n";
    }
    AppState bad;
    bad.wait_store_open();
    REQUIRE_FALSE(bad.analysis_off_lines().empty());
    CHECK(bad.store->lookup_one(seeded, profile).status == RecordStatus::Stale);
}

// ---- the song's length comes from the click --------------------------------

// This chart has no end event, so the length is song.ini's, not the audio's
// (D75; song_length_ms owns the rule): junk bytes under the audio's name change
// nothing.
TEST_CASE("the click reads a chart's stated length") {
    ScratchPaths paths("appstate_length");
    const std::string notes = audiochart::short_chart_with_long_audio("click_length");
    const std::string folder = notes.substr(0, notes.rfind('\\'));
    // The chart has no Offset and the song.ini no delay, so the stated length
    // is already in chart time.
    const int stated_ms = 4321;
    audiochart::write_text_file(folder + "\\song.ini",
                                "[song]\nsong_length = " + std::to_string(stated_ms) + "\n");
    audiochart::write_text_file(folder + "\\song.ogg", "not audio at all");
    const ChartLibraryEntry song = entry_for(notes, "Click length");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    click(*app, song);

    REQUIRE(app->viewed.ready());
    REQUIRE(app->viewed.song_length_ms.has_value());
    CHECK(*app->viewed.song_length_ms ==
          doctest::Approx(static_cast<double>(stated_ms) + hydra::app::kSongEndPadMs));
}

// A chart that states no length and has no end event reads its last note,
// with no audio file at all (D255).
TEST_CASE("a chart with no stated length and no audio reads its last note") {
    ScratchPaths paths("appstate_noaudio");
    const std::string notes = audiochart::short_chart_with_long_audio("click_noaudio");
    const std::string folder = notes.substr(0, notes.rfind('\\'));
    REQUIRE(std::remove((folder + "\\song.ogg").c_str()) == 0);
    write_click_ini(folder);
    const ChartLibraryEntry song = entry_for(notes, "Click no audio");
    std::unique_ptr<AppState> app = app_with(paths, {song});

    click(*app, song);

    // The last note's time, read from the chart as the parser reads it.
    const hydra::Song& parsed = corpus::song(notes, hydra::ChartReading{});
    const std::optional<int64_t>& last_note_end = hydra::SongTestDoor::last_note_end_tick(parsed);
    REQUIRE(last_note_end.has_value());
    const double last_note_ms = parsed.timecode(*last_note_end).ms();

    REQUIRE(app->viewed.ready());
    REQUIRE(app->viewed.song_length_ms.has_value());
    CHECK(*app->viewed.song_length_ms ==
          doctest::Approx(last_note_ms + hydra::app::kSongEndPadMs));
}

// ---- the panel's other state -----------------------------------------------

// The "Song file not found" check asks the disk when the window opens and
// then every two seconds, not on every frame.
TEST_CASE("the chart-file check runs on open and then every two seconds") {
    ScratchPaths paths("appstate_fileok");
    std::unique_ptr<AppState> app = app_on(paths);
    const std::string chart = temp_path("fileok_chart", ".chart");
    { std::ofstream f(chart); f << "[Song]\n"; }
    hydra::ui::OpenSongEntryTestDoor::entry(*app)->notespath = chart;

    CHECK(app->selected_file_ok(10.0));        // first look
    std::remove(chart.c_str());
    CHECK(app->selected_file_ok(11.0));        // one second later: not asked again
    CHECK_FALSE(app->selected_file_ok(12.5));  // two seconds on: asked, and gone

    { std::ofstream f(chart); f << "[Song]\n"; }
    app->close_details();                      // the next open looks at once
    CHECK(app->selected_file_ok(12.6));
    std::remove(chart.c_str());
}

// The short UI timings the user confirmed (D48, Q33; D87 item 6): how long
// "Copied!" stays, how often typing re-filters the library, how often a
// running batch refreshes its results, and how long a click runs before its
// progress box shows.
TEST_CASE("UI timings: Copied!, search re-filter, batch refresh and the progress box delay") {
    CHECK(AppState::kCopiedSeconds == 2.0);
    CHECK(AppState::kSearchThrottleSeconds == 0.15);
    CHECK(AppState::kBatchRefreshSeconds == 1.0);
    CHECK(AppState::kFileCheckSeconds == 2.0);    // D48 Q33, the one file-check interval
    CHECK(AppState::kStatusFadeSeconds == 6.0);   // D273 item 1, the status fade
    CHECK(hydra::ui::ProgressDelayTestDoor::seconds() == 0.15);  // D87 item 6
}

// Finding 290: the batch button's narrowed label is built once; the button,
// its width sample and the GUI tests call it.
TEST_CASE("the toolbar's narrowed label comes from one function") {
    CHECK(hydra::ui::detail::analyze_shown_label(1) == "Analyze shown (1)...");
    CHECK(hydra::ui::detail::analyze_shown_label(1234) == "Analyze shown (1,234)...");
}
