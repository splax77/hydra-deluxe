// A store opened for Stage Tour's results stamps and checks every result with
// Stage Tour's results stamp, and a store opened for Clone Hero's with Clone
// Hero's (store/stored_versions.h, ResultsGame; plan 2026-12-12-stage-tour,
// task C2).
#include "doctest.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

#include "app/config.h"  // open_store, results_game, GameMode
#include "core/rules.h"  // default_stamp
#include "db_file_util.h"  // scalar_on_file
#include "scoped_game_mode.h"
#include "store/record_store.h"
#include "store/stored_versions.h"  // kResultsStamp, kStageTourResultsStamp, ResultsGame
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

// The other game's results.
ResultsGame other_game(ResultsGame game) {
    return game == ResultsGame::StageTour ? ResultsGame::CloneHero : ResultsGame::StageTour;
}

}  // namespace

TEST_CASE("stage tour: a store writes its own game's results stamp and reads the other "
          "game's as Stale") {
    // The two games' stamps must differ, or a row could not say whose it is.
    REQUIRE_FALSE(kStageTourResultsStamp.is_current(kResultsStamp.written));
    REQUIRE_FALSE(kResultsStamp.is_current(kStageTourResultsStamp.written));

    for (ResultsGame game : {ResultsGame::CloneHero, ResultsGame::StageTour}) {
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

TEST_CASE("stage tour: the app's store opener takes the game from the open mode") {
    // Keeps the mode open now and puts it back after the loop changes it.
    const ScopedGameMode restore(app::game_mode());
    for (app::GameMode mode : {app::GameMode::CloneHero, app::GameMode::StageTour}) {
        app::set_game_mode(mode);
        const ResultsGame game = app::results_game();
        CHECK(game == (mode == app::GameMode::StageTour ? ResultsGame::StageTour
                                                        : ResultsGame::CloneHero));
        const auto store = app::open_store(":memory:");
        store->save_under_build_for_test(prepare_record("own", at4(), fixture().record),
                                         std::string(written_results_stamp(game)));
        CHECK(store->lookup_one("own", at4()).status == RecordStatus::Ready);
        store->save_under_build_for_test(
            prepare_record("other", at4(), fixture().record),
            std::string(written_results_stamp(other_game(game))));
        CHECK(store->lookup_one("other", at4()).status == RecordStatus::Stale);
    }
}
