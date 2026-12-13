// The app in Stage Tour mode on an install the test writes (stagetour_install.h,
// stagetour_install_folder.h), read through the pass-through decryptor: Scan
// library lists the manifest's songs, the app's analysis stores the record the
// batch owner (app::stage_tour_item_analyzer) makes, a click on a Stage Tour
// row opens its details, and the Preview is handed the install's finder. The
// Path Builder hands its Preview the install it opened the song from. Nothing
// here comes from the game.

#include "doctest.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "load_util.h"  // kTestFillRule

#include "app/analysis.h"
#include "app/config.h"
#include "app/stagetour_song.h"  // open_stage_tour_songs, stage_tour_item_analyzer, set_stage_tour_decrypt_for_test
#include "core/rules.h"          // RulesStamp
#include "core/winstr.h"         // join_folder, os_path
#include "pb_open_util.h"        // scratch_settings
#include "pathbuilder/pb_state.h"
#include "scoped_game_mode.h"
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "stagetour/install.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_install.h"
#include "stagetour_install_folder.h"
#include "store/record_store.h"  // RecordStore
#include "temp_util.h"
#include "ui/app_state.h"
#include "ui/library_jobs.h"  // read_library
#include "ui/preview_controller.h"
#include "wait_util.h"

namespace st = hydra::stagetour;
using hydra::app::GameMode;
using hydra::ui::AppState;

namespace {

// Puts the open mode and the remembered one back to Clone Hero however the
// test ends: both are process-wide.
struct CloneHeroAfter {
    ~CloneHeroAfter() {
        hydra::app::set_game_mode(GameMode::CloneHero);
        hydra::ui::remember_game_mode(GameMode::CloneHero);
    }
};

// A package holding the song "song_a" and a manifest that lists it only.
std::vector<uint8_t> package_listing_song_a(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    return stinstall::package_with_manifest(
        stinstall::manifest_listing({{"song_a", "Snare Song", "Test Band"}}, song_file), {"song_a"}, song_file,
        key_md5);
}

// An app in Stage Tour mode whose install is one the test wrote (the
// PathOverrides install folder),
// read through the pass-through decryptor, with its store open.
struct StageTourApp {
    CloneHeroAfter reset;
    ScratchPaths clone_hero;
    std::string root;
    ScopedPathOverrides stage_tour_paths;
    std::string folder;
    ScopedHook steam_seam;
    ScopedHook decrypt_seam;
    AppState app;

    explicit StageTourApp(const std::string& tag)
        : clone_hero(tag),
          root(testtemp::temp_dir(tag + "_st")),
          stage_tour_paths([this](hydra::app::PathOverrides& o) {
              o.stagetour_db_path = hydra::join_folder(root, "hydra_stagetour.db");
              o.stagetour_ini_path = hydra::join_folder(root, "hydra_stagetour_settings.ini");
              o.stagetour_install_folder = hydra::join_folder(root, "Stage Tour Copy");
          }),
          folder(hydra::app::path_overrides().stagetour_install_folder),
          steam_seam(hydra::ui::set_steam_folder_for_test, hydra::join_folder(root, "No Steam")),
          decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough) {
        stfolder::write_placeholder_install(folder);  // outside any Steam library
        stinstall::write_install(folder, stinstall::snare_song_file(), package_listing_song_a);
        app.wait_store_open();
        switch_to(GameMode::StageTour);
        REQUIRE(app.stage_tour_install().folder == folder);
    }

    // Switches the app to `mode` and waits for its store to open.
    void switch_to(GameMode mode) {
        REQUIRE(app.set_game_mode(mode));
        app.tick(0.0);
        app.wait_store_open();
        REQUIRE(app.store_ready());
    }
    ~StageTourApp() { testtemp::remove_dir(root); }

    // Starts Scan library and waits for it to finish, at most 10 s; a scan
    // still running then fails the test.
    void scan() {
        app.start_scan();
        REQUIRE(app.scan_job != nullptr);
        for (int i = 0; i < 2000 && !app.scan_job->snapshot().finished; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        REQUIRE(app.scan_job->snapshot().finished);
        CHECK(app.scan_job->snapshot().errors.empty());
    }

    // The library the store holds now.
    hydra::ui::LibraryModel library() {
        hydra::ui::LibraryModel model;
        CHECK(hydra::ui::read_library(*app.store, app.settings, model).empty());
        return model;
    }

    // The library's one song's whole entry, as the scan wrote it to the store.
    // A library row keeps only part of it (ui::LibraryChart); a click or a
    // batch reads the rest from the store (AppState::select, library_matches).
    hydra::store::ChartLibraryEntry stored_entry() {
        const hydra::ui::LibraryModel model = library();
        REQUIRE(model.rows().size() == 1);
        const std::vector<hydra::store::ChartLibraryEntry> entries =
            app.store->list_chart_library(0, -1);  // -1 = no limit
        REQUIRE(entries.size() == 1);
        CHECK(entries[0].md5 == model.rows()[0].entry.md5);
        return entries[0];
    }
};

}  // namespace

TEST_CASE("app stage tour: Scan library lists the songs the install's manifest lists") {
    StageTourApp t("app_st_scan");
    t.scan();
    const hydra::ui::LibraryModel model = t.library();
    REQUIRE(model.rows().size() == 1);
    CHECK(model.rows()[0].entry.md5 == "song_a");
    CHECK(model.rows()[0].title == "Snare Song");
}

TEST_CASE("app stage tour: the app's analysis stores the record the batch owner makes for the song") {
    StageTourApp t("app_st_batch");
    t.scan();
    t.app.start_batch(false);
    REQUIRE(t.app.batch_job != nullptr);
    for (int i = 0; i < 4000 && !t.app.batch_job->snapshot().finished; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const hydra::ui::BatchJob::Snapshot snap = t.app.batch_job->snapshot();
    REQUIRE(snap.finished);
    CHECK(snap.run_error.empty());
    CHECK(snap.failed == 0);
    CHECK(snap.analyzed == 1);

    // The batch owner's analysis of the same song, on the same install, opened
    // as hydra_batch opens it (open_stage_tour_songs).
    const hydra::app::BatchRun run = t.app.settings.batch_run();
    const hydra::app::ScanItem item = t.stored_entry();
    const hydra::app::AnalysisResult expected = hydra::app::stage_tour_item_analyzer(hydra::app::open_stage_tour_songs(
        t.folder, st::Decrypt::PassThrough, t.app.stage_tour_install().build_id))(item, run.settings, {});

    const hydra::ui::BatchJob::SavedRows saved = t.app.batch_job->take_saved_rows();
    REQUIRE(saved.answers.size() == 1);
    CHECK(saved.answers[0].first == "song_a");
    CHECK(saved.answers[0].second.status == hydra::store::RecordStatus::Ready);
    CHECK(saved.answers[0].second.record == hydra::store::record_of("song_a", expected.record));
}

TEST_CASE("app stage tour: a click on a Stage Tour row opens its details, and the Preview gets the install") {
    StageTourApp t("app_st_click");
    // The Preview made before the install changes is handed the new one.
    t.app.preview = std::make_unique<hydra::ui::PreviewController>(nullptr, nullptr);
    t.switch_to(GameMode::CloneHero);
    t.switch_to(GameMode::StageTour);
    t.scan();
    const hydra::store::ChartLibraryEntry entry = t.stored_entry();
    CHECK(entry.notespath.empty());

    t.app.select(entry, hydra::ui::SelectionSource::Elsewhere);
    CHECK(t.app.viewed.state != hydra::ui::ViewedSong::State::FileMissing);
    CHECK(t.app.selected_file_ok(0.0));
    for (int i = 0; i < 4000 && t.app.viewed.state == hydra::ui::ViewedSong::State::Analyzing; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        t.app.tick(0.0);
    }
    REQUIRE(t.app.viewed.state == hydra::ui::ViewedSong::State::Ready);
    REQUIRE(t.app.viewed.record.has_value());
    // Stage Tour pays no dynamics, so the click counts none and says nothing.
    CHECK_FALSE(t.app.viewed.dynamics.has_value());
    CHECK(t.app.viewed.dynamics_message.empty());

    // The app's finder names the install it found, and the Preview it holds
    // reads the song from there.
    const hydra::ui::StageTourFinder finder = t.app.stage_tour_finder();
    REQUIRE(finder);
    CHECK(finder().folder == t.folder);
    CHECK(finder().decrypt == st::Decrypt::PassThrough);
    hydra::ChartReading expert;
    expert.difficulty = hydra::Difficulty::Expert;
    t.app.preview->open(entry, expert, hydra::kTestFillRule, nullptr, "", 4);
    testwait::poll_until_idle(*t.app.preview, "the Stage Tour song's Preview to load");
    CHECK_FALSE(t.app.preview->has_error());
    CHECK_FALSE(t.app.preview->scene().notes.empty());
}

TEST_CASE("app stage tour: an install is opened once, and another build id opens anew") {
    using Decrypt = st::Decrypt;
    hydra::app::release_stage_tour_songs();  // whatever an earlier test left held
    const std::string first = testtemp::temp_dir("st_songs_once");
    const std::vector<uint8_t> first_song = stinstall::snare_song_file();
    stinstall::write_install(first, first_song, package_listing_song_a);

    const std::shared_ptr<hydra::app::StageTourSongs> opened =
        hydra::app::open_stage_tour_songs(first, Decrypt::PassThrough, "1");
    // The key-asset file an open reads whole is gone, so only an install
    // already held can still read a song.
    REQUIRE(std::filesystem::remove(
        hydra::os_path(hydra::join_folder(st::install_files(first).data_folder, "resources.assets"))));
    const std::shared_ptr<hydra::app::StageTourSongs> again =
        hydra::app::open_stage_tour_songs(first, Decrypt::PassThrough, "1");
    CHECK(again == opened);
    CHECK(again->song_file("song_a") == first_song);
    // Between reads the handle holds no game file open, so the package can go.
    CHECK(std::filesystem::remove(hydra::os_path(st::install_files(first).package)));

    // A second install, under another build id, with another song file.
    const std::string second = testtemp::temp_dir("st_songs_second");
    stchart::Chart one_note;
    one_note.notes[3].push_back({0, stchart::kSnare});
    const std::vector<uint8_t> second_song = stchart::song_file(one_note);
    REQUIRE(second_song != first_song);
    stinstall::write_install(second, second_song, package_listing_song_a);
    const std::shared_ptr<hydra::app::StageTourSongs> other =
        hydra::app::open_stage_tour_songs(second, Decrypt::PassThrough, "2");
    CHECK(other != opened);
    CHECK(other->song_file("song_a") == second_song);

    hydra::app::release_stage_tour_songs();
    testtemp::remove_dir(first);
    testtemp::remove_dir(second);
}

TEST_CASE("app stage tour: the Path Builder hands its Preview the install it opened the song from") {
    const std::string folder = testtemp::temp_dir("pb_st_finder");
    stinstall::write_install(folder, stinstall::snare_song_file(), package_listing_song_a);
    // The Path Builder takes the song from Stage Tour's saved library, so the
    // install's scan is saved first, in a database of the test's own.
    const std::string db = hydra::join_folder(folder, "hydra_stagetour.db");
    const ScopedPathOverrides db_paths([&](hydra::app::PathOverrides& o) { o.stagetour_db_path = db; });
    const ScopedGameMode stage_tour(GameMode::StageTour);
    const hydra::app::Settings settings = scratch_settings();
    {
        const std::unique_ptr<hydra::store::RecordStore> library =
            hydra::app::open_store(db, hydra::core::RulesStamp::of(settings.rules), "1");
        const auto scanned =
            hydra::app::open_stage_tour_songs(folder, st::Decrypt::PassThrough, "1")->scan().entries;
        REQUIRE_FALSE(hydra::app::save_scan_as_library(*library, scanned).has_value());
    }
    hydra::pathbuilder::PbState s;
    CHECK_FALSE(s.stage_tour_finder());  // nothing open
    s.open_stage_tour_with(hydra::ui::StageTourPlace{folder, st::Decrypt::PassThrough, "1"},
                           "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const hydra::ui::StageTourFinder finder = s.stage_tour_finder();
    REQUIRE(finder);
    CHECK(finder().folder == folder);
    CHECK(finder().decrypt == st::Decrypt::PassThrough);
    testtemp::remove_dir(folder);
}
