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
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "load_util.h"  // kTestFillRule

#include "app/analysis.h"
#include "app/config.h"
#include "app/stagetour_chart_store.h"  // stage_tour_chart_fingerprint, stage_tour_stored_chart_path
#include "app/stagetour_song.h"  // open_stage_tour_songs, stage_tour_item_analyzer, set_stage_tour_decrypt_for_test
#include "core/rules.h"          // RulesStamp
#include "core/winstr.h"         // join_folder, os_path
#include "doors/background_jobs_door.h"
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
using hydra::ui::BackgroundJobs;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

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
        BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(app);
        REQUIRE(jobs.held(JobKind::Scan));
        for (int i = 0; i < 2000 && !jobs.finished(JobKind::Scan); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        REQUIRE(jobs.finished(JobKind::Scan));
        CHECK(jobs.scan_snapshot().value().errors.empty());
        app.tick_library(0.0);  // reads the rows and lets the job go, as a frame does
    }

    // Starts the library's analysis and waits for it to finish, at most 20 s;
    // a batch still running then fails the test.
    hydra::ui::BatchJob::Snapshot analyze() {
        app.start_batch(false);
        BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(app);
        REQUIRE(jobs.held(JobKind::Batch));
        for (int i = 0; i < 4000 && !jobs.finished(JobKind::Batch); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const hydra::ui::BatchJob::Snapshot snap = jobs.batch_snapshot().value();
        REQUIRE(snap.finished);
        return snap;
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
    CHECK(model.rows()[0].entry.md5.text() == "song_a");
    CHECK(model.rows()[0].title == "Snare Song");
}

TEST_CASE("app stage tour: the app's analysis stores the record the batch owner makes for the song") {
    StageTourApp t("app_st_batch");
    t.scan();
    const hydra::ui::BatchJob::Snapshot snap = t.analyze();
    CHECK(snap.run_error.empty());
    CHECK(snap.failed == 0);
    CHECK(snap.analyzed == 1);

    // The batch owner's analysis of the same song, on the same install, opened
    // as hydra_batch opens it (open_stage_tour_songs).
    const hydra::app::BatchRun run = t.app.settings.batch_run();
    const hydra::app::ScanItem item = t.stored_entry();
    const hydra::app::AnalysisResult expected = hydra::app::stage_tour_item_analyzer(hydra::app::open_stage_tour_songs(
        t.folder, st::Decrypt::PassThrough, t.app.stage_tour_install().build_id))(item, run.settings, {});

    const hydra::ui::BatchJob::SavedRows saved =
        BackgroundJobsTestDoor::jobs(t.app).take_batch_saved_rows();
    REQUIRE(saved.answers.size() == 1);
    CHECK(saved.answers[0].first.text() == "song_a");
    CHECK(saved.answers[0].second.status == hydra::store::RecordStatus::Ready);
    CHECK(saved.answers[0].second.record == hydra::store::record_of(
                                                       hydra::store::ChartHash::from_stage_tour_id("song_a"), expected.record));
}

TEST_CASE("app stage tour: Stage Tour's open reads the same library whichever mode is open while it runs") {
    StageTourApp t("app_st_any_mode");
    t.scan();
    // The library's one song, analysed by the app's own analysis and saved
    // under Stage Tour's profile for these settings.
    const hydra::ui::BatchJob::Snapshot snap = t.analyze();
    REQUIRE(snap.analyzed == 1);
    const hydra::app::Settings settings = t.app.settings;
    // A wrong mode would look for another profile: the two games file these
    // settings' results under different profiles.
    REQUIRE_FALSE(settings.profile(GameMode::StageTour) == settings.profile(GameMode::CloneHero));
    const std::string db = hydra::app::db_path(GameMode::StageTour);
    // The app lets go of Stage Tour's store, so the opens below are the only
    // ones on its file.
    t.switch_to(GameMode::CloneHero);

    // Opens the file as Stage Tour's while `open` is the process-wide mode,
    // and returns its library.
    const auto open_while = [&](GameMode open) {
        const ScopedGameMode scoped(open);
        hydra::ui::StoreOpenJob job(db, GameMode::StageTour,
                                    hydra::core::RulesStamp::of(settings.rules), settings);
        job.start();
        job.wait();
        REQUIRE(job.ok());
        CHECK(job.library_problem().empty());
        return job.take_library();
    };
    const hydra::ui::LibraryModel under_clone_hero = open_while(GameMode::CloneHero);
    const hydra::ui::LibraryModel under_stage_tour = open_while(GameMode::StageTour);

    REQUIRE(under_stage_tour.rows().size() == 1);
    REQUIRE(under_clone_hero.rows().size() == under_stage_tour.rows().size());
    for (size_t i = 0; i < under_stage_tour.rows().size(); ++i) {
        const hydra::ui::LibraryRow& want = under_stage_tour.rows()[i];
        const hydra::ui::LibraryRow& got = under_clone_hero.rows()[i];
        CHECK(want.status == hydra::store::RecordStatus::Ready);
        CHECK(got.entry.md5 == want.entry.md5);
        CHECK(got.status == want.status);
        CHECK(got.bestpath == want.bestpath);
        CHECK(got.summary == want.summary);
    }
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
    // Stage Tour's database, and so the stored charts beside it, in the test's folder.
    const ScopedPathOverrides store_here([&](hydra::app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(first, std::string(hydra::app::database_file_name(GameMode::StageTour)));
    });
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
            hydra::app::open_store(db, hydra::core::RulesStamp::of(settings.rules));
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

// ---- Hydra's store of decrypted charts (app/stagetour_chart_store.h) ----------

namespace {

// One song of a test package: its id, the song file its chart blob holds (its
// audio blob holds the same bytes), the first byte of its chart's salt, and
// whether the manifest lists it.
struct HeldSong {
    std::string id;
    std::vector<uint8_t> chart;
    bool listed = true;
    uint8_t salt = 0x40;
};

// A package holding `songs`, each with a chart blob of its own, stored plain
// for the pass-through decryptor, all naming `key_md5` as their key. Its
// manifest lists the songs marked listed (stinstall::manifest_listing).
std::vector<uint8_t> package_holding(const std::vector<HeldSong>& songs, const stbytes::Bytes16& key_md5) {
    std::vector<stinstall::ListedSong> listed;
    for (const HeldSong& s : songs)
        if (s.listed) listed.push_back({s.id, s.id + " title", "Test Band"});
    const std::string manifest = stinstall::manifest_listing(listed, songs.front().chart);
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = key_md5;
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest.assign(manifest.begin(), manifest.end());
    for (const HeldSong& s : songs) {
        const int32_t length = static_cast<int32_t>(s.chart.size());
        p.songs.push_back({s.id, key_md5, {stbytes::bytes16(s.salt), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    }
    // A blob's position does not change the index's size, so the blobs go
    // one after another right after the index.
    int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    for (size_t i = 0; i < songs.size(); ++i) {
        p.songs[i].chart.position = p.songs[i].audio.position = at;
        at += static_cast<int64_t>(songs[i].chart.size());
    }
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    for (const HeldSong& s : songs) out.insert(out.end(), s.chart.begin(), s.chart.end());
    return out;
}

// A song file of `beats` snares, one per quarter note: a real chart, and a
// different one for each count.
std::vector<uint8_t> snares(int beats) {
    stchart::Chart c;
    for (int beat = 0; beat < beats; ++beat) c.notes[3].push_back({beat * stchart::kUsPerQuarter, stchart::kSnare});
    return stchart::song_file(c);
}

// An install the test writes, read through the pass-through decryptor, with
// Stage Tour's database pointed into the test's own folder, so the store
// folder (app::stage_tour_chart_folder) is there too. Each open lets go of the
// held install first, as a later run of Hydra would start.
struct StoreInstall {
    std::string root;
    ScopedPathOverrides db_here;
    std::string folder;  // the install
    std::string store;   // app::stage_tour_chart_folder() under db_here

    explicit StoreInstall(const std::string& tag)
        : root(fresh_dir(tag)),
          db_here([this](hydra::app::PathOverrides& o) {
              o.stagetour_db_path =
                  hydra::join_folder(root, std::string(hydra::app::database_file_name(GameMode::StageTour)));
          }),
          folder(hydra::join_folder(root, "install")),
          store(hydra::app::stage_tour_chart_folder()) {}
    ~StoreInstall() {
        hydra::app::release_stage_tour_songs();
        testtemp::remove_dir(root);
    }

    static std::string fresh_dir(const std::string& tag) {
        testtemp::remove_dir(testtemp::temp_dir(tag));
        return testtemp::temp_dir(tag);
    }

    // Writes the install's files again, holding `songs`.
    void write(const std::vector<HeldSong>& songs) {
        stinstall::write_install(folder, songs.front().chart,
                                 [&](const std::vector<uint8_t>&, const stbytes::Bytes16& key) {
                                     return package_holding(songs, key);
                                 });
    }

    // A new handle on the install, as a new run of Hydra opens it.
    std::shared_ptr<hydra::app::StageTourSongs> reopen() {
        hydra::app::release_stage_tour_songs();
        return hydra::app::open_stage_tour_songs(folder, st::Decrypt::PassThrough, "1");
    }

    // The store's fingerprint of `id`'s chart as `songs` reads the package,
    // whose chart blob holds `chart` (stored plain, so those are its
    // encrypted bytes).
    static std::string fingerprint(const hydra::app::StageTourSongs& songs, const std::string& id,
                                   const std::vector<uint8_t>& chart) {
        return hydra::app::stage_tour_chart_fingerprint(st::find_package_song(songs.index(), id), st::kPackageVersion,
                                                        chart, st::Decrypt::PassThrough);
    }

    // The path of the stored file under that fingerprint.
    std::string stored_path(const hydra::app::StageTourSongs& songs, const std::string& id,
                            const std::vector<uint8_t>& chart) const {
        return hydra::app::stage_tour_stored_chart_path(store, fingerprint(songs, id, chart));
    }

    // How many files the store folder holds; none when it does not exist.
    size_t stored_files() const {
        size_t n = 0;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(hydra::os_path(store), ec), end; !ec && it != end;
             it.increment(ec))
            if (it->is_regular_file()) ++n;
        return n;
    }
};

bool stored_file_exists(const std::string& path) { return std::filesystem::exists(hydra::os_path(path)); }

}  // namespace

TEST_CASE("app stage tour store: a chart read once is stored, and a later run reads it with no decrypt") {
    StoreInstall t("st_store_once");
    const std::vector<uint8_t> chart = snares(16);
    t.write({{"song_a", chart}});

    const auto first = t.reopen();
    CHECK(first->song_file("song_a") == chart);
    CHECK(first->charts_decrypted() == 1);
    CHECK(stored_file_exists(t.stored_path(*first, "song_a", chart)));

    const auto later = t.reopen();
    REQUIRE(later != first);
    CHECK(later->song_file("song_a") == chart);
    CHECK(later->charts_decrypted() == 0);
    CHECK(later->decryptor_opens() == 0);
}

TEST_CASE("app stage tour store: a read the store holds opens no decryptor") {
    StoreInstall t("st_store_hit");
    const std::vector<uint8_t> chart = snares(16);
    t.write({{"song_a", chart}});
    const auto songs = t.reopen();
    REQUIRE(songs->song_file("song_a") == chart);
    const uint64_t opens = songs->decryptor_opens();
    const uint64_t decrypted = songs->charts_decrypted();

    CHECK(songs->song_file("song_a") == chart);
    CHECK(songs->decryptor_opens() == opens);
    CHECK(songs->charts_decrypted() == decrypted);
}

TEST_CASE("app stage tour store: a chart the package changed is never served from the store") {
    StoreInstall t("st_store_changed");
    t.write({{"song_a", snares(16)}});
    REQUIRE(t.reopen()->song_file("song_a") == snares(16));

    // New chart bytes under the same id.
    t.write({{"song_a", snares(20)}});
    const auto bytes_changed = t.reopen();
    CHECK(bytes_changed->song_file("song_a") == snares(20));
    CHECK(bytes_changed->charts_decrypted() == 1);

    // The same bytes under a new salt in the index.
    t.write({{"song_a", snares(20), true, 0x41}});
    const auto salt_changed = t.reopen();
    CHECK(salt_changed->song_file("song_a") == snares(20));
    CHECK(salt_changed->charts_decrypted() == 1);
}

TEST_CASE("app stage tour store: the first scan decrypts every chart in one open, the hidden song's too") {
    StoreInstall t("st_store_first_scan");
    t.write({{"song_a", snares(16)}, {"song_b", snares(20)}, {"song_c", snares(24), false}});
    const auto songs = t.reopen();

    const hydra::app::StageTourScan scan = songs->scan();
    CHECK(songs->charts_decrypted() == 3);
    CHECK(songs->decryptor_opens() == 1);
    REQUIRE(scan.entries.size() == 2);
    CHECK(scan.entries[0].md5.text() == "song_a");
    CHECK(scan.entries[1].md5.text() == "song_b");
    // The song the game hides was stored too: its read opens no decryptor.
    CHECK(songs->song_file("song_c") == snares(24));
    CHECK(songs->decryptor_opens() == 1);
}

TEST_CASE("app stage tour store: a later scan decrypts only a chart that is new or changed") {
    StoreInstall t("st_store_later_scan");
    t.write({{"song_a", snares(16)}, {"song_b", snares(20)}, {"song_c", snares(24), false}});
    const auto songs = t.reopen();
    songs->scan();
    REQUIRE(songs->charts_decrypted() == 3);

    songs->scan();
    CHECK(songs->charts_decrypted() == 3);
    CHECK(songs->decryptor_opens() == 2);

    // One song's chart changes, as a game update would change it.
    t.write({{"song_a", snares(16)}, {"song_b", snares(28)}, {"song_c", snares(24), false}});
    const auto updated = t.reopen();
    updated->scan();
    CHECK(updated->charts_decrypted() == 1);
    CHECK(updated->decryptor_opens() == 1);
}

TEST_CASE("app stage tour store: nothing of the game's stays open after a read from the store") {
    StoreInstall t("st_store_closed");
    const std::vector<uint8_t> chart = snares(16);
    t.write({{"song_a", chart}});
    REQUIRE(t.reopen()->song_file("song_a") == chart);

    const auto songs = t.reopen();
    REQUIRE(songs->song_file("song_a") == chart);
    REQUIRE(songs->decryptor_opens() == 0);  // served from the store
    CHECK(std::filesystem::remove(hydra::os_path(st::install_files(t.folder).package)));
}

TEST_CASE("app stage tour store: audio is read through the decryptor and never stored") {
    StoreInstall t("st_store_audio");
    const std::vector<uint8_t> chart = snares(16);
    t.write({{"song_a", chart}});  // the audio blob holds the same bytes
    const auto songs = t.reopen();
    const size_t files = t.stored_files();

    CHECK(songs->song_audio("song_a") == chart);
    CHECK(songs->decryptor_opens() == 1);
    CHECK(t.stored_files() == files);
}

TEST_CASE("app stage tour store: a scan removes the stored charts the package no longer holds") {
    StoreInstall t("st_store_removed");
    t.write({{"song_a", snares(16)}, {"song_b", snares(20)}});
    const auto both = t.reopen();
    both->scan();
    const std::string a_path = t.stored_path(*both, "song_a", snares(16));
    const std::string b_path = t.stored_path(*both, "song_b", snares(20));
    REQUIRE(stored_file_exists(a_path));
    REQUIRE(stored_file_exists(b_path));

    // The game drops song_b.
    t.write({{"song_a", snares(16)}});
    t.reopen()->scan();
    CHECK(stored_file_exists(a_path));
    CHECK_FALSE(stored_file_exists(b_path));

    // song_a's chart changes: its old copy goes, and the new one is stored.
    t.write({{"song_a", snares(24)}});
    const auto changed = t.reopen();
    changed->scan();
    CHECK_FALSE(stored_file_exists(a_path));
    CHECK(stored_file_exists(t.stored_path(*changed, "song_a", snares(24))));
}

TEST_CASE("app stage tour store: a missing or cut-short stored chart is decrypted and stored again") {
    StoreInstall t("st_store_damaged");
    const std::vector<uint8_t> chart = snares(16);
    t.write({{"song_a", chart}});
    const auto opened = t.reopen();
    const std::string fingerprint = StoreInstall::fingerprint(*opened, "song_a", chart);
    const std::string path = t.stored_path(*opened, "song_a", chart);
    REQUIRE(opened->song_file("song_a") == chart);
    REQUIRE(stored_file_exists(path));

    // The whole folder deleted.
    std::filesystem::remove_all(hydra::os_path(t.store));
    const auto after_delete = t.reopen();
    CHECK(after_delete->song_file("song_a") == chart);
    CHECK(after_delete->charts_decrypted() == 1);
    CHECK(hydra::app::read_stored_stage_tour_chart(t.store, fingerprint) == chart);

    // The stored file cut short.
    const uintmax_t size = std::filesystem::file_size(hydra::os_path(path));
    std::filesystem::resize_file(hydra::os_path(path), size / 2);
    const auto after_cut = t.reopen();
    CHECK(after_cut->song_file("song_a") == chart);
    CHECK(after_cut->charts_decrypted() == 1);
    CHECK(std::filesystem::file_size(hydra::os_path(path)) == size);
    // The stored file is current again: the next run reads it with no decrypt.
    const auto next = t.reopen();
    CHECK(next->song_file("song_a") == chart);
    CHECK(next->decryptor_opens() == 0);
}

TEST_CASE("app stage tour store: the store folder sits beside Stage Tour's database, wherever that is") {
    const std::string root = testtemp::temp_dir("st_store_folder");
    const std::string db_folder = hydra::join_folder(root, "elsewhere");
    {
        const ScopedPathOverrides moved([&](hydra::app::PathOverrides& o) {
            o.stagetour_db_path = hydra::join_folder(db_folder, "any_name.db");
        });
        const std::string store = hydra::app::stage_tour_chart_folder();
        CHECK(hydra::parent_folder(store) == db_folder);
        CHECK(std::filesystem::path(hydra::os_path(store)).filename().u8string() ==
              hydra::app::kStageTourChartFolderName);

        // A read stores its chart there and nowhere else.
        const std::string install = hydra::join_folder(root, "install");
        const std::vector<uint8_t> chart = snares(16);
        stinstall::write_install(install, chart);
        hydra::app::release_stage_tour_songs();
        CHECK(hydra::app::open_stage_tour_songs(install, st::Decrypt::PassThrough, "1")->song_file("song_a") == chart);
        hydra::app::release_stage_tour_songs();
        size_t stored = 0;
        for (const auto& e : std::filesystem::directory_iterator(hydra::os_path(store))) stored += e.is_regular_file();
        CHECK(stored == 1);
    }
    // With no override the database is beside the exe, and so is the folder.
    {
        const ScopedPathOverrides beside_exe([](hydra::app::PathOverrides& o) { o.stagetour_db_path.clear(); });
        CHECK(hydra::parent_folder(hydra::app::stage_tour_chart_folder()) == hydra::app::exe_dir());
    }
    testtemp::remove_dir(root);
}
