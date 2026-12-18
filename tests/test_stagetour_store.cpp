// A store opened for Stage Tour's results stamps and checks every result with
// Stage Tour's results stamp, and a store opened for Clone Hero's with Clone
// Hero's (store/stored_versions.h, ResultsGame; plan 2026-12-12-stage-tour,
// task C2). Nothing about the game's install is part of a stamp, so a game
// update leaves a saved Stage Tour result as it was (StoreResults).
#include "doctest.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "app/config.h"  // open_store, store_results, GameMode
#include "core/rules.h"  // default_stamp
#include "core/winstr.h"  // join_folder
#include "db_file_util.h"  // scalar_on_file
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "scoped_game_mode.h"
#include "stagetour/song_file.h"  // find_user_install
#include "stagetour_install_folder.h"  // write_placeholder_install, write_game_assembly
#include "store/record_store.h"
#include "store/stored_versions.h"  // kResultsStamp, kStageTourResultsStamp, ResultsGame, StoreResults
#include "store_fixtures.h"  // fixture, at4
#include "temp_util.h"

using namespace hydra;
using namespace hydra::store;

using hydra::test::at4;
using hydra::test::fixture;
using hydra::test::scalar_on_file;

namespace {

// Hand-named chart ids the tests save and look up.
const ChartHash kOwn = ChartHash::from_digest_hex("own");
const ChartHash kOther = ChartHash::from_digest_hex("other");
const ChartHash kSt = ChartHash::from_digest_hex("st");
const ChartHash kCh = ChartHash::from_digest_hex("ch");
const ChartHash kSong = ChartHash::from_digest_hex("song");

// The database file at `path` and its side files, gone.
void remove_db_files(const std::string& path) {
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
}

// How many profile rows in the file at `path` carry the results stamp `stamp`,
// and how many carry any other.
int64_t profiles_stamped(const std::string& path, std::string_view stamp) {
    return scalar_on_file(path, "SELECT COUNT(*) FROM profiles WHERE hyversion = '" +
                                    std::string(stamp) + "'");
}
int64_t profiles_not_stamped(const std::string& path, std::string_view stamp) {
    return scalar_on_file(path, "SELECT COUNT(*) FROM profiles WHERE hyversion <> '" +
                                    std::string(stamp) + "'");
}

// How many records in the file at `path` are filed under a profile row
// stamped `stamp`.
int64_t records_stamped(const std::string& path, std::string_view stamp) {
    return scalar_on_file(path,
                          "SELECT COUNT(*) FROM records r JOIN profiles p ON r.profile_id = p.id "
                          "WHERE p.hyversion = '" + std::string(stamp) + "'");
}

// The other game's results.
StoreResults other_game(const StoreResults& results) {
    return results.game() == ResultsGame::StageTour ? StoreResults() : StoreResults::stage_tour();
}

}  // namespace

TEST_CASE("stage tour: a store writes its own game's results stamp and reads the other "
          "game's as Stale") {
    // The two games' stamps must differ, or a row could not say whose it is.
    REQUIRE_FALSE(kStageTourResultsStamp.is_current(kResultsStamp.written));
    REQUIRE_FALSE(kResultsStamp.is_current(kStageTourResultsStamp.written));

    for (const StoreResults& game : {StoreResults(), StoreResults::stage_tour()}) {
        const std::string own(written_results_stamp(game));
        const std::string other(written_results_stamp(other_game(game)));
        INFO("store for ", own);
        const std::string path = testtemp::temp_path("results_game", ".db");
        remove_db_files(path);

        // A save files the record under this game's stamp, and only that one.
        {
            RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, game);
            store.save(prepare_record(kOwn, at4(), fixture().record));
        }
        CHECK(profiles_stamped(path, own) == 1);
        CHECK(profiles_not_stamped(path, own) == 0);

        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, game);
        // A row with this game's stamp is current: Ready, and on the batch's
        // skip list.
        CHECK(store.lookup_one(kOwn, at4()).status == RecordStatus::Ready);
        CHECK(store.settled_song_ids(at4()).count(kOwn) == 1u);

        // A row with the other game's stamp is from another analysis: Stale
        // for its build, and off the skip list.
        store.save_under_build_for_test(prepare_record(kOther, at4(), fixture().record), other);
        const RecordLookup got = store.lookup_one(kOther, at4());
        CHECK(got.status == RecordStatus::Stale);
        CHECK(got.stale_build);
        CHECK_FALSE(got.stale_rules);
        CHECK(store.settled_song_ids(at4()).count(kOther) == 0u);

        // A save of that chart replaces the other game's row, as a save
        // replaces any row this store cannot read.
        store.save(prepare_record(kOther, at4(), fixture().record));
        CHECK(store.lookup_one(kOther, at4()).status == RecordStatus::Ready);

        store.close();
        remove_db_files(path);
    }
}

TEST_CASE("stage tour: a store opened with no game named holds Clone Hero's results") {
    // Every opener that names no game keeps Clone Hero's stamp.
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    store.save_under_build_for_test(prepare_record(kSt, at4(), fixture().record),
                                    std::string(kStageTourResultsStamp.written));
    CHECK(store.lookup_one(kSt, at4()).status == RecordStatus::Stale);
    store.save_under_build_for_test(prepare_record(kCh, at4(), fixture().record),
                                    std::string(kResultsStamp.written));
    CHECK(store.lookup_one(kCh, at4()).status == RecordStatus::Ready);
}

TEST_CASE("stage tour: a Stage Tour store's stamps are Stage Tour's results stamp rule, with nothing "
          "of the install") {
    // What a Stage Tour store writes and accepts is kStageTourResultsStamp's,
    // item by item, with nothing added to or taken from any stamp.
    const StoreResults results = StoreResults::stage_tour();
    CHECK(results.game() == ResultsGame::StageTour);
    CHECK(written_results_stamp(results) == std::string(kStageTourResultsStamp.written));
    CHECK(current_record_version(results) == std::string(kStageTourResultsStamp.written));
    const std::vector<std::string> accepted = accepted_results_stamps(results);
    REQUIRE(accepted.size() == kStageTourResultsStamp.accepted.size());
    for (size_t i = 0; i < accepted.size(); ++i)
        CHECK(accepted[i] == std::string(kStageTourResultsStamp.accepted[i]));
}

TEST_CASE("stage tour: a game update leaves a saved result Ready") {
    const ScopedGameMode stage(app::GameMode::StageTour);
    const std::string scratch = testtemp::temp_dir("stage_tour_game_update");
    testtemp::remove_dir(scratch);
    const std::string folder = join_folder(scratch, "Stage Tour");
    stfolder::write_placeholder_install(folder);  // outside any Steam library
    const stagetour::InstallSearch before = stagetour::find_user_install(folder);
    REQUIRE(before.found());
    const std::string path = testtemp::temp_path("results_game_update", ".db");
    remove_db_files(path);

    // A save with the install as found.
    {
        const auto store = app::open_store(path);
        store->save(prepare_record(kSong, at4(), fixture().record));
    }

    // The game updates: its GameAssembly.dll changes size, so the search
    // finds another build.
    stfolder::write_game_assembly(folder, "the second build, which is longer");
    const stagetour::InstallSearch after = stagetour::find_user_install(folder);
    REQUIRE(after.found());
    REQUIRE(after.build_id != before.build_id);

    // The saved result is still current: Ready, not stale for its build, and
    // on the batch's skip list.
    {
        const auto store = app::open_store(path);
        const RecordLookup got = store->lookup_one(kSong, at4());
        CHECK(got.status == RecordStatus::Ready);
        CHECK_FALSE(got.stale_build);
        CHECK(store->settled_song_ids(at4()).count(kSong) == 1u);
    }

    remove_db_files(path);
    testtemp::remove_dir(scratch);
}

TEST_CASE("stage tour: a result saved under an install's stamp reads Stale until a save replaces "
          "it") {
    // A row an earlier Hydra saved with the install's numbers after the stamp:
    // " package <n> chart <n> build <id>".
    const std::string install_stamp =
        std::string(kStageTourResultsStamp.written) + " package 7 chart 3 build 1000";
    const std::string path = testtemp::temp_path("results_old_install_stamp", ".db");
    remove_db_files(path);
    {
        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {},
                          StoreResults::stage_tour());
        store.save_under_build_for_test(prepare_record(kSong, at4(), fixture().record),
                                        install_stamp);
        // Stale for its build, not its rules, and off the batch's skip list.
        const RecordLookup got = store.lookup_one(kSong, at4());
        CHECK(got.status == RecordStatus::Stale);
        CHECK(got.stale_build);
        CHECK_FALSE(got.stale_rules);
        CHECK(store.settled_song_ids(at4()).count(kSong) == 0u);

        // The next save replaces it: the new record is Ready, and the old
        // stamp's record is purged from the file.
        store.save(prepare_record(kSong, at4(), fixture().record));
        CHECK(store.lookup_one(kSong, at4()).status == RecordStatus::Ready);
    }
    CHECK(records_stamped(path, install_stamp) == 0);
    CHECK(records_stamped(path, kStageTourResultsStamp.written) == 1);
    remove_db_files(path);
}

TEST_CASE("stage tour: a Clone Hero store's stamps are Clone Hero's results stamp rule, untouched "
          "by installs") {
    // What a Clone Hero store writes and accepts is kResultsStamp's, the same
    // whether the store names the game or names nothing.
    const StoreResults results;
    CHECK(results.game() == ResultsGame::CloneHero);
    CHECK(written_results_stamp(results) == std::string(kResultsStamp.written));
    CHECK(current_record_version(results) == std::string(kResultsStamp.written));
    const std::vector<std::string> accepted = accepted_results_stamps(results);
    REQUIRE(accepted.size() == kResultsStamp.accepted.size());
    for (size_t i = 0; i < accepted.size(); ++i)
        CHECK(accepted[i] == std::string(kResultsStamp.accepted[i]));
    CHECK(current_record_version() == std::string(kResultsStamp.written));

    // A Stage Tour row is Stale in a Clone Hero store, and a save there
    // purges it like any row the store cannot read.
    const std::string path = testtemp::temp_path("results_install_ch", ".db");
    remove_db_files(path);
    const std::string stage_tour_stamp = std::string(kStageTourResultsStamp.written);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        store.save_under_build_for_test(prepare_record(kSong, at4(), fixture().record),
                                        stage_tour_stamp);
        CHECK(store.lookup_one(kSong, at4()).status == RecordStatus::Stale);
        store.save(prepare_record(kSong, at4(), fixture().record));
        CHECK(store.lookup_one(kSong, at4()).status == RecordStatus::Ready);
    }
    CHECK(records_stamped(path, stage_tour_stamp) == 0);
    CHECK(records_stamped(path, kResultsStamp.written) == 1);
    remove_db_files(path);
}

TEST_CASE("stage tour: the app's store opener takes the game from the open mode") {
    // Keeps the mode open now and puts it back after the loop changes it.
    const ScopedGameMode restore(app::game_mode());
    for (app::GameMode mode : {app::GameMode::CloneHero, app::GameMode::StageTour}) {
        app::set_game_mode(mode);
        const bool stage = mode == app::GameMode::StageTour;
        const StoreResults game = app::store_results(mode);
        CHECK(game.game() == (stage ? ResultsGame::StageTour : ResultsGame::CloneHero));
        const auto store = app::open_store(":memory:", core::default_stamp());
        store->save_under_build_for_test(prepare_record(kOwn, at4(), fixture().record),
                                         written_results_stamp(game));
        CHECK(store->lookup_one(kOwn, at4()).status == RecordStatus::Ready);
        store->save_under_build_for_test(prepare_record(kOther, at4(), fixture().record),
                                         written_results_stamp(other_game(game)));
        CHECK(store->lookup_one(kOther, at4()).status == RecordStatus::Stale);
    }
    // Clone Hero's store opens with the opener's defaults.
    app::set_game_mode(app::GameMode::CloneHero);
    CHECK_NOTHROW(app::open_store(":memory:"));
}
