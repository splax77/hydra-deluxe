// The Path Builder on a Stage Tour song: the launch's command line
// (app/launch.h) and the builder's open of a song from an install folder and
// Stage Tour's saved library (pathbuilder/pb_state.h), checked against the
// batch's analysis of the same song (app/stagetour_song.h), on an install the
// test writes (stagetour_bytes.h, stagetour_chart_bytes.h) and a database in
// the test's own folder. Nothing here comes from the game.

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "pb_open_util.h"  // scratch_settings, testwait
#include "scoped_game_mode.h"  // ScopedGameMode
#include "scratch_paths.h"  // ScopedPathOverrides
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "stagetour_install.h"
#include "temp_util.h"

#include "app/analysis.h"   // run_batch, plan_batch, save_scan_as_library
#include "app/config.h"     // GameMode
#include "app/game_flag.h"  // kGameFlag, kSongFlag, the games' words
#include "app/launch.h"
#include "app/stagetour_library.h"  // StageTourScan
#include "app/stagetour_song.h"
#include "core/game_rules.h"  // kStageTourRules
#include "core/rules.h"       // RulesStamp
#include "core/winstr.h"
#include "parse/stagetour_chart.h"
#include "pathbuilder/pb_state.h"
#include "search/pather.h"  // analyze_chart
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "store/chart_hash.h"
#include "store/record_store.h"
#include "store/stored_versions.h"  // StoreResults

namespace st = hydra::stagetour;
namespace app = hydra::app;
using hydra::pathbuilder::OpenChart;
using hydra::pathbuilder::PbState;
using hydra::ui::StageTourPlace;

namespace {

using stinstall::snare_song_file;

// A Stage Tour song's id as the library and the store key it: the id the
// package names the song by, kept exactly.
hydra::store::ChartHash stage_tour_id(const char* id) {
    return hydra::store::ChartHash::from_stage_tour_id(id);
}

// A package holding the songs "song_a" and "song_b", both with `song_file` as
// their chart blob, all stored plain for the pass-through decryptor and all
// naming `key_md5` as their key. Its manifest lists "song_a" only, so the game
// does not list "song_b".
std::vector<uint8_t> package_with_songs(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    return stinstall::package_with_manifest(stinstall::manifest_listing({{"song_a", "Snare Song", "Test Band"}}, song_file),
                                            {"song_a", "song_b"}, song_file, key_md5);
}

// The test's install, read undecrypted. Its build id only keys the install
// app::open_stage_tour_songs holds.
StageTourPlace test_install(const std::string& folder) {
    return StageTourPlace{folder, st::Decrypt::PassThrough, "1"};
}

// Opens Stage Tour as the game and points its database (app::db_path) at a file in `folder` for the
// test's scope, with no file there at the start or the end. Declare it before
// anything that opens the file, so it goes last.
struct ScratchStageTourDb {
    std::string path;
    ScopedPathOverrides overrides;
    ScopedGameMode stage_tour{app::GameMode::StageTour};  // the open game the Path Builder reads the database of

    explicit ScratchStageTourDb(const std::string& folder)
        : path(hydra::join_folder(folder, std::string(app::database_file_name(app::GameMode::StageTour)))),
          overrides([this](app::PathOverrides& o) { o.stagetour_db_path = path; }) {
        remove_files();
    }
    ~ScratchStageTourDb() { remove_files(); }

    bool exists() const { return std::filesystem::exists(hydra::os_path(path)); }

private:
    void remove_files() const {
        std::error_code ec;
        for (const char* suffix : {"", "-wal", "-shm"}) std::filesystem::remove(hydra::os_path(path + suffix), ec);
    }
};

// The Stage Tour store on `db`, opened as the batch test opens it: under the
// settings' rules.
std::unique_ptr<hydra::store::RecordStore> open_stage_tour_db(const std::string& db, const app::Settings& settings) {
    return hydra::store::RecordStoreTestDoor::open_unique(db, hydra::core::RulesStamp::of(settings.rules),
                                                          hydra::store::OpenProgressFn{},
                                                          hydra::store::StoreResults::stage_tour());
}

// The install's library scan (StageTourSongs::scan), as Scan library makes it.
std::vector<app::ScanItem> scan_entries(const StageTourPlace& install) {
    return app::open_stage_tour_songs(install.folder, install.decrypt, install.build_id)->scan().entries;
}

// Saves `rows` as the library in `store` (app::save_scan_as_library).
void save_rows_as_library(hydra::store::RecordStore& store, const std::vector<app::ScanItem>& rows) {
    const std::optional<std::string> problem = app::save_scan_as_library(store, rows);
    INFO(problem.value_or(""));
    REQUIRE_FALSE(problem.has_value());
}

// Saves the install's scan as the library in the database at `db`, then
// closes it.
void save_scanned_library(const std::string& db, const app::Settings& settings, const StageTourPlace& install) {
    const std::unique_ptr<hydra::store::RecordStore> store = open_stage_tour_db(db, settings);
    save_rows_as_library(*store, scan_entries(install));
}

// Checks every field of the open's entry against the row the store holds.
void check_entry_is_row(const app::ScanItem& entry, const app::ScanItem& row) {
    CHECK(entry.md5 == row.md5);
    CHECK(entry.title == row.title);
    CHECK(entry.artist == row.artist);
    CHECK(entry.charter == row.charter);
    CHECK(entry.notespath == row.notespath);
    CHECK(entry.rootfolder == row.rootfolder);
    CHECK(entry.sig == row.sig);
    CHECK(entry.album == row.album);
    CHECK(entry.timing == row.timing);
}

}  // namespace

TEST_CASE("pb stagetour: the launch's command line reads back as the song it was written from") {
    const app::PathBuilderSong ch{app::GameMode::CloneHero, "C:/songs/a b/notes.chart"};
    const app::PathBuilderSong stage{app::GameMode::StageTour, "song_a"};
    // A Clone Hero chart file is the line's one argument, as before Stage Tour.
    CHECK(app::path_builder_args(ch) == std::vector<std::string>{ch.chart});
    // A Stage Tour song names its game and its id, in game_flag.h's words.
    const std::vector<std::string> st_args = app::path_builder_args(stage);
    CHECK(st_args == std::vector<std::string>{std::string(app::kGameFlag), std::string(app::kStageTourGameWord),
                                              std::string(app::kSongFlag), stage.chart});
    for (const app::PathBuilderSong& song : {ch, stage}) {
        const app::PathBuilderArgs read = app::read_path_builder_args(app::path_builder_args(song));
        CHECK(read.error.empty());
        CHECK(read.song.has_value());
        if (!read.song.has_value()) continue;
        CHECK(*read.song == song);
    }
    // No arguments open nothing, and say nothing.
    const app::PathBuilderArgs none = app::read_path_builder_args({});
    CHECK_FALSE(none.song.has_value());
    CHECK(none.error.empty());
}

TEST_CASE("pb stagetour: a line naming no game, or a Stage Tour game with no song, opens nothing and says why") {
    const app::PathBuilderArgs other = app::read_path_builder_args({std::string(app::kGameFlag), "guitarhero"});
    CHECK_FALSE(other.song.has_value());
    CHECK(other.error == app::unknown_game_error("guitarhero"));
    const app::PathBuilderArgs no_song =
        app::read_path_builder_args({std::string(app::kGameFlag), std::string(app::kStageTourGameWord)});
    CHECK_FALSE(no_song.song.has_value());
    CHECK(no_song.error.find(std::string(app::kSongFlag)) != std::string::npos);
}

TEST_CASE("pb stagetour: a song from an install opens under Stage Tour's rules, with the analysis its batch makes") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_install");
    const ScratchStageTourDb db(folder);
    const std::vector<uint8_t> song_file = snare_song_file();
    stinstall::write_install(folder, song_file, package_with_songs);
    const hydra::app::Settings settings = scratch_settings();
    save_scanned_library(db.path, settings, test_install(folder));

    PbState s;
    s.open_stage_tour_with(test_install(folder), "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const OpenChart* c = s.chart();
    REQUIRE(c != nullptr);

    // Every chord is the Stage Tour reader's, built under Stage Tour's rules.
    REQUIRE_FALSE(c->song.sequence.empty());
    CHECK(c->song.game_rules == &hydra::kStageTourRules);
    for (const auto& step : c->song.sequence) CHECK(&step.chord.game_rules() == &hydra::kStageTourRules);
    // The entry is the saved library row the scan made: the song's id, and
    // the manifest's names.
    CHECK(c->entry.md5 == stage_tour_id("song_a"));
    CHECK(c->entry.title == "Snare Song");
    CHECK(c->entry.artist == "Test Band");
    CHECK(c->chart_path == "song_a");

    // The record is the one the Stage Tour batch stores for this song: the
    // same file through read_stagetour_chart and analyze_chart, under the
    // same settings.
    const hydra::app::AnalysisSettings run = settings.batch_run().settings;
    const hydra::Song batch_song =
        st::read_stagetour_chart(song_file, run.reading(), run.rules, run.fill_rule).song;
    const hydra::HydraRecord batch = hydra::analyze_chart(batch_song, run, {});
    REQUIRE(c->has_star_power());
    REQUIRE_FALSE(c->record.paths.empty());
    REQUIRE_FALSE(batch.paths.empty());
    CHECK(c->record.best_path().totalscore() == batch.best_path().totalscore());
}

TEST_CASE("pb stagetour: a batch run over the install stores the record the Path Builder opens the song with") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_batch");
    const ScratchStageTourDb db_file(folder);
    stinstall::write_install(folder, snare_song_file(), package_with_songs);
    const app::Settings settings = scratch_settings();
    const app::BatchRun run = settings.batch_run();
    const StageTourPlace install = test_install(folder);

    // The batch's route: the install opened by app::open_stage_tour_songs, its
    // scan, a plan over the listed song, and run_batch with
    // app::stage_tour_item_analyzer, as hydra_batch runs it, into Stage Tour's
    // database, which the Path Builder reads the song's row from. The store
    // closes before the Path Builder opens the song.
    hydra::store::RecordLookup stored;
    std::string failure;  // the batch's sentence for a failed song, shown if the check fails
    {
        std::shared_ptr<app::StageTourSongs> songs =
            app::open_stage_tour_songs(install.folder, install.decrypt, install.build_id);
        const app::StageTourScan scan = songs->scan();
        const app::ScanItem* listed = app::find_listed_song(scan.entries, "song_a");
        REQUIRE(listed != nullptr);
        // "song_b" is in the package, but the manifest does not list it.
        CHECK(app::find_listed_song(scan.entries, "song_b") == nullptr);

        hydra::store::RecordStore db = hydra::store::RecordStoreTestDoor::open(
            db_file.path, hydra::core::RulesStamp::of(settings.rules), {},
            hydra::store::StoreResults::stage_tour());
        REQUIRE_FALSE(app::save_scan_as_library(db, scan.entries).has_value());
        app::BatchCallbacks callbacks;
        callbacks.on_error = [&](const std::string&, const std::string& sentence, const std::string&) {
            failure = sentence;
        };
        callbacks.analyze_item = app::stage_tour_item_analyzer(std::move(songs));
        app::run_batch(app::plan_batch({*listed}, {}), run, db, 1, app::BatchItems::StoredLibrary,
                       callbacks);
        stored = db.lookup_one(stage_tour_id("song_a"), run.profile);
    }
    INFO(failure);
    REQUIRE(stored.status == hydra::store::RecordStatus::Ready);

    // The Path Builder's open of the same song, under the same settings.
    PbState s;
    s.open_stage_tour_with(install, "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const OpenChart* c = s.chart();
    REQUIRE(c != nullptr);

    // The open's record, filed as a store files it, is the row the batch stored.
    CHECK(hydra::store::prepare_record(stage_tour_id("song_a"), run.profile, c->record).record ==
          stored.record);
}

TEST_CASE("pb stagetour: the open's entry is the song's saved library row") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_row");
    const ScratchStageTourDb db(folder);
    stinstall::write_install(folder, snare_song_file(), package_with_songs);
    const StageTourPlace install = test_install(folder);
    const app::Settings settings = scratch_settings();

    // The saved row differs from the manifest in every name, so an entry the
    // open took from a scan of the manifest would not match it.
    std::vector<app::ScanItem> rows = scan_entries(install);
    REQUIRE(rows.size() == 1);
    REQUIRE(rows[0].md5 == stage_tour_id("song_a"));
    rows[0].title = "Saved Title";
    rows[0].artist = "Saved Artist";
    rows[0].charter = "Saved Charter";
    rows[0].album = "Saved Album";
    std::vector<app::ScanItem> saved;
    {
        const std::unique_ptr<hydra::store::RecordStore> store = open_stage_tour_db(db.path, settings);
        save_rows_as_library(*store, rows);
        saved = store->list_chart_library_copies(stage_tour_id("song_a"));
    }
    REQUIRE(saved.size() == 1);
    REQUIRE(saved[0].title == "Saved Title");

    PbState s;
    s.open_stage_tour_with(install, "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const OpenChart* c = s.chart();
    REQUIRE(c != nullptr);
    // The chart is the song's: its notes are read.
    CHECK_FALSE(c->song.sequence.empty());
    check_entry_is_row(c->entry, saved[0]);
}

TEST_CASE("pb stagetour: the open reads no manifest, so a manifest that cannot be read does not stop it") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_no_manifest");
    const ScratchStageTourDb db(folder);
    const std::vector<uint8_t> song_file = snare_song_file();
    stinstall::write_install(folder, song_file, package_with_songs);
    const StageTourPlace install = test_install(folder);
    const app::Settings settings = scratch_settings();
    save_scanned_library(db.path, settings, install);

    // The same songs, behind a manifest that is not JSON. The held install
    // read the old package's index, so it is let go and read again.
    stinstall::write_install(folder, song_file, [](const std::vector<uint8_t>& song, const stbytes::Bytes16& key) {
        return stinstall::package_with_manifest("this manifest is not JSON", {"song_a", "song_b"}, song, key);
    });
    app::release_stage_tour_songs();
    // A read of the manifest now fails: the library scan cannot list the songs.
    CHECK_THROWS(scan_entries(install));

    PbState s;
    s.open_stage_tour_with(install, "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const OpenChart* c = s.chart();
    REQUIRE(c != nullptr);
    CHECK_FALSE(c->song.sequence.empty());
    CHECK(c->entry.md5 == stage_tour_id("song_a"));
    CHECK(c->entry.title == "Snare Song");
    app::release_stage_tour_songs();
}

TEST_CASE("pb stagetour: after a library scan, the open of a listed song opens no decryptor") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_stored");
    const ScratchStageTourDb db(folder);  // the stored charts go beside it, in the test's folder
    stinstall::write_install(folder, snare_song_file(), package_with_songs);
    const StageTourPlace install = test_install(folder);
    const app::Settings settings = scratch_settings();

    // The scan stores the charts, and its entries are saved as the library,
    // as Scan library does.
    app::release_stage_tour_songs();
    const std::shared_ptr<app::StageTourSongs> songs =
        app::open_stage_tour_songs(install.folder, install.decrypt, install.build_id);
    {
        const std::unique_ptr<hydra::store::RecordStore> store = open_stage_tour_db(db.path, settings);
        save_rows_as_library(*store, songs->scan().entries);
    }
    const uint64_t opens = songs->decryptor_opens();

    PbState s;
    s.open_stage_tour_with(install, "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    REQUIRE(s.chart() != nullptr);
    CHECK_FALSE(s.chart()->song.sequence.empty());
    // The open read through the same held install, and opened no decryptor.
    REQUIRE(app::open_stage_tour_songs(install.folder, install.decrypt, install.build_id) == songs);
    CHECK(songs->decryptor_opens() == opens);
    app::release_stage_tour_songs();
}

TEST_CASE("pb stagetour: with no database file the open is refused by the song's id and makes no file") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_no_db");
    const ScratchStageTourDb db(folder);
    stinstall::write_install(folder, snare_song_file(), package_with_songs);
    const app::Settings settings = scratch_settings();
    REQUIRE_FALSE(db.exists());

    PbState s;
    s.open_stage_tour_with(test_install(folder), "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    CHECK(s.chart() == nullptr);
    // The window's message (pb_window.cpp's warning_line) is the refusal's own
    // sentence naming the id, and no details line repeats it.
    CHECK(s.error() == app::unscanned_song_sentence("song_a"));
    CHECK(s.error().find("\"song_a\"") != std::string::npos);
    CHECK(s.error_detail().empty());
    CHECK_FALSE(db.exists());
}

TEST_CASE("pb stagetour: a song with no saved row is refused by its id, while Hydra holds the database open") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_unlisted");
    const ScratchStageTourDb db(folder);
    stinstall::write_install(folder, snare_song_file(), package_with_songs);
    const StageTourPlace install = test_install(folder);
    const app::Settings settings = scratch_settings();

    // Hydra keeps its store open while the Path Builder runs; this one stays
    // open on the same file through both opens below.
    const std::unique_ptr<hydra::store::RecordStore> held = open_stage_tour_db(db.path, settings);
    save_rows_as_library(*held, scan_entries(install));
    // "song_b" is in the package, but the manifest does not list it, so the
    // saved library has no row for it.
    REQUIRE(held->list_chart_library_copies(stage_tour_id("song_b")).empty());

    PbState s;
    s.open_stage_tour_with(install, "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's open of the saved song to finish");
    REQUIRE(s.error().empty());
    REQUIRE(s.chart() != nullptr);

    s.open_stage_tour_with(install, "song_b", settings);
    testwait::poll_until_idle(s, "the Path Builder's open of the song with no row to finish");
    // The saved song stays open.
    REQUIRE(s.chart() != nullptr);
    CHECK(s.chart()->entry.md5 == stage_tour_id("song_a"));
    CHECK(s.error() == app::unscanned_song_sentence("song_b"));
    CHECK(s.error().find("\"song_b\"") != std::string::npos);
    CHECK(s.error_detail().empty());
}
