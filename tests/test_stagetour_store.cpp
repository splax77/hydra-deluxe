// A store opened for Stage Tour's results stamps and checks every result with
// Stage Tour's results stamp, and a store opened for Clone Hero's with Clone
// Hero's (store/stored_versions.h, ResultsGame; plan 2026-12-12-stage-tour,
// task C2). A store opened for one Stage Tour install stamps its rows with
// that install's stamp, so a game update makes them Stale (StoreResults;
// task S5).
#include "doctest.h"

#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "app/config.h"  // open_store, store_results, GameMode
#include "core/rules.h"  // default_stamp
#include "db_file_util.h"  // scalar_on_file
#include "scoped_game_mode.h"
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

// Two installs of the same game files that Steam numbers as different builds,
// as a game update leaves them. The package and chart versions are any two
// numbers; only the build id differs between the two.
constexpr uint32_t kSomePackageVersion = 7;
constexpr uint32_t kSomeChartVersion = 3;
const std::string kBuildBefore = "1000";
const std::string kBuildAfter = "1001";

// A Stage Tour install's results.
StoreResults some_install() {
    return StoreResults::stage_tour_install(kSomePackageVersion, kSomeChartVersion, kBuildBefore);
}

// The other game's results.
StoreResults other_game(const StoreResults& results) {
    return results.game() == ResultsGame::StageTour ? StoreResults() : some_install();
}

}  // namespace

TEST_CASE("stage tour: a store writes its own game's results stamp and reads the other "
          "game's as Stale") {
    // The two games' stamps must differ, or a row could not say whose it is.
    REQUIRE_FALSE(kStageTourResultsStamp.is_current(kResultsStamp.written));
    REQUIRE_FALSE(kResultsStamp.is_current(kStageTourResultsStamp.written));

    for (const StoreResults& game : {StoreResults(), some_install()}) {
        const std::string own(written_results_stamp(game));
        const std::string other(written_results_stamp(other_game(game)));
        INFO("store for ", own);
        const std::string path = testtemp::temp_path("results_game", ".db");
        remove_db_files(path);

        // A save files the record under this game's stamp, and only that one.
        {
            RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, game);
            store.save(prepare_record("own", at4(), fixture().record));
        }
        CHECK(profiles_stamped(path, own) == 1);
        CHECK(profiles_not_stamped(path, own) == 0);

        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, game);
        // A row with this game's stamp is current: Ready, and on the batch's
        // skip list.
        CHECK(store.lookup_one("own", at4()).status == RecordStatus::Ready);
        CHECK(store.settled_song_ids(at4()).count("own") == 1u);

        // A row with the other game's stamp is from another analysis: Stale
        // for its build, and off the skip list.
        store.save_under_build_for_test(prepare_record("other", at4(), fixture().record), other);
        const RecordLookup got = store.lookup_one("other", at4());
        CHECK(got.status == RecordStatus::Stale);
        CHECK(got.stale_build);
        CHECK_FALSE(got.stale_rules);
        CHECK(store.settled_song_ids(at4()).count("other") == 0u);

        // A save of that chart replaces the other game's row, as a save
        // replaces any row this store cannot read.
        store.save(prepare_record("other", at4(), fixture().record));
        CHECK(store.lookup_one("other", at4()).status == RecordStatus::Ready);

        store.close();
        remove_db_files(path);
    }
}

TEST_CASE("stage tour: a store opened with no game named holds Clone Hero's results") {
    // Every opener that names no game keeps Clone Hero's stamp.
    RecordStore store(":memory:");
    store.save_under_build_for_test(prepare_record("st", at4(), fixture().record),
                                    std::string(kStageTourResultsStamp.written));
    CHECK(store.lookup_one("st", at4()).status == RecordStatus::Stale);
    store.save_under_build_for_test(prepare_record("ch", at4(), fixture().record),
                                    std::string(kResultsStamp.written));
    CHECK(store.lookup_one("ch", at4()).status == RecordStatus::Ready);
}

TEST_CASE("stage tour: a store opened for an install reads its own rows as Ready, and a game "
          "update makes them Stale until a save replaces them") {
    const StoreResults before =
        StoreResults::stage_tour_install(kSomePackageVersion, kSomeChartVersion, kBuildBefore);
    const StoreResults after =
        StoreResults::stage_tour_install(kSomePackageVersion, kSomeChartVersion, kBuildAfter);
    const std::string before_stamp =
        stage_tour_install_stamp(kSomePackageVersion, kSomeChartVersion, kBuildBefore);
    const std::string after_stamp =
        stage_tour_install_stamp(kSomePackageVersion, kSomeChartVersion, kBuildAfter);
    // The stamp names the install: it is neither the bare Stage Tour stamp nor
    // the other build's.
    REQUIRE(before_stamp != std::string(kStageTourResultsStamp.written));
    REQUIRE(before_stamp != after_stamp);

    const std::string path = testtemp::temp_path("results_install", ".db");
    remove_db_files(path);

    // A save under the first build files the record under that install's
    // stamp, and only that one.
    {
        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, before);
        store.save(prepare_record("song", at4(), fixture().record));
    }
    CHECK(profiles_stamped(path, before_stamp) == 1);
    CHECK(profiles_not_stamped(path, before_stamp) == 0);

    // Opened again for the same install, the row is current.
    {
        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, before);
        CHECK(store.lookup_one("song", at4()).status == RecordStatus::Ready);
        CHECK(store.settled_song_ids(at4()).count("song") == 1u);
    }

    // Opened for the updated install, the same row is from another build:
    // Stale for its build, not its rules, and off the batch's skip list.
    {
        RecordStore store(path, OldFilePolicy::Refuse, core::default_stamp(), {}, after);
        const RecordLookup got = store.lookup_one("song", at4());
        CHECK(got.status == RecordStatus::Stale);
        CHECK(got.stale_build);
        CHECK_FALSE(got.stale_rules);
        CHECK(store.settled_song_ids(at4()).count("song") == 0u);

        // The next save replaces it: the new record is Ready, and the old
        // build's record is purged from the file.
        store.save(prepare_record("song", at4(), fixture().record));
        CHECK(store.lookup_one("song", at4()).status == RecordStatus::Ready);
    }
    CHECK(records_stamped(path, before_stamp) == 0);
    CHECK(records_stamped(path, after_stamp) == 1);

    remove_db_files(path);
}

TEST_CASE("stage tour: an install's store needs a build id") {
    CHECK_THROWS_AS(StoreResults::stage_tour_install(kSomePackageVersion, kSomeChartVersion, ""),
                    std::invalid_argument);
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

    // A Stage Tour install's row is Stale in a Clone Hero store, and a save
    // there purges it like any row the store cannot read.
    const std::string path = testtemp::temp_path("results_install_ch", ".db");
    remove_db_files(path);
    const std::string install_stamp =
        stage_tour_install_stamp(kSomePackageVersion, kSomeChartVersion, kBuildBefore);
    {
        RecordStore store(path);
        store.save_under_build_for_test(prepare_record("song", at4(), fixture().record),
                                        install_stamp);
        CHECK(store.lookup_one("song", at4()).status == RecordStatus::Stale);
        store.save(prepare_record("song", at4(), fixture().record));
        CHECK(store.lookup_one("song", at4()).status == RecordStatus::Ready);
    }
    CHECK(records_stamped(path, install_stamp) == 0);
    CHECK(records_stamped(path, kResultsStamp.written) == 1);
    remove_db_files(path);
}

TEST_CASE("stage tour: the app's store opener takes the game from the open mode, and Stage Tour's "
          "needs its install's build id") {
    // Keeps the mode open now and puts it back after the loop changes it.
    const ScopedGameMode restore(app::game_mode());
    for (app::GameMode mode : {app::GameMode::CloneHero, app::GameMode::StageTour}) {
        app::set_game_mode(mode);
        const bool stage = mode == app::GameMode::StageTour;
        const StoreResults game = app::store_results(mode, kBuildBefore);
        CHECK(game.game() == (stage ? ResultsGame::StageTour : ResultsGame::CloneHero));
        const auto store =
            app::open_store(":memory:", core::default_stamp(), kBuildBefore);
        store->save_under_build_for_test(prepare_record("own", at4(), fixture().record),
                                         written_results_stamp(game));
        CHECK(store->lookup_one("own", at4()).status == RecordStatus::Ready);
        store->save_under_build_for_test(prepare_record("other", at4(), fixture().record),
                                         written_results_stamp(other_game(game)));
        CHECK(store->lookup_one("other", at4()).status == RecordStatus::Stale);
    }
    // Clone Hero's store takes no build id; a Stage Tour store with none is
    // refused, so no Stage Tour store holds the bare Stage Tour stamp.
    app::set_game_mode(app::GameMode::CloneHero);
    CHECK_NOTHROW(app::open_store(":memory:"));
    app::set_game_mode(app::GameMode::StageTour);
    CHECK_THROWS_AS(app::open_store(":memory:"), std::invalid_argument);
    CHECK_THROWS_AS(app::store_results(app::GameMode::StageTour), std::invalid_argument);
}
