// A store opened for Stage Tour's results stamps and checks every result with
// Stage Tour's results stamp, and a store opened for Clone Hero's with Clone
// Hero's (store/stored_versions.h, ResultsGame; plan 2026-12-12-stage-tour,
// task C2). A store opened for one Stage Tour install stamps its rows with
// that install's stamp, so a game update makes them Stale (StoreResults;
// task S5).
//
// The tests at the end are for app/stagetour_chart_store, Hydra's store of
// decrypted Stage Tour charts: one .sng per chart, named by the chart's
// fingerprint (plan 2026-12-13-stage-tour-chart-cache, task T2).
#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app/config.h"  // open_store, store_results, GameMode
#include "app/report_files.h"  // replacing_temp_path
#include "app/stagetour_chart_store.h"
#include "core/rules.h"  // default_stamp
#include "core/winstr.h"  // file_byte_source, read_file_bytes, join_folder, os_path
#include "db_file_util.h"  // scalar_on_file
#include "parse/sng.h"
#include "scoped_game_mode.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_install.h"  // write_install, snare_song_file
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

// ---- the store of decrypted charts (app/stagetour_chart_store) ------------
//
// Each test writes a made-up install (stinstall::write_install), reads its one
// song through the real index reader and the pass-through decryptor, and keeps
// its stored charts in a fresh scratch folder whose name holds a non-ASCII
// letter, as a user's exe folder can.

namespace chart_store {

namespace fs = std::filesystem;

// A fresh scratch folder for one test, removed again when the test ends.
struct Scratch {
    std::string root;
    explicit Scratch(const std::string& tag) : root(testtemp::non_ascii_dir(tag)) {}
    ~Scratch() { testtemp::remove_dir(root); }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    std::string sub(const std::string& name) const { return hydra::join_folder(root, name); }
};

// One song of a written install: the song as the index reader gives it, its
// chart blob's bytes as the package holds them, and its song file as the
// pass-through decrypt gives it.
struct OneSong {
    stagetour::PackageSong song;
    std::vector<uint8_t> encrypted;
    std::vector<uint8_t> song_file;
};

OneSong write_one_song(const std::string& install_folder) {
    stinstall::write_install(install_folder, stinstall::snare_song_file());
    const stagetour::InstallIndex install = stagetour::read_install_index(install_folder);
    REQUIRE(install.index.songs.size() == 1);
    OneSong out;
    out.song = install.index.songs[0];
    {
        const hydra::ByteSource package = hydra::file_byte_source(install.files.package);
        out.encrypted = package.read(static_cast<uint64_t>(out.song.chart.position),
                                     static_cast<size_t>(out.song.chart.cipher_length));
    }
    REQUIRE(out.encrypted.size() == static_cast<size_t>(out.song.chart.cipher_length));
    stagetour::with_package_open(install.files, stagetour::Decrypt::PassThrough,
                                 [&](const hydra::ByteSource&, stagetour::Decryptor& decryptor) {
                                     out.song_file = stagetour::read_song_file(install.index, install.keys,
                                                                               decryptor, out.song.id);
                                 });
    REQUIRE_FALSE(out.song_file.empty());
    return out;
}

std::string fingerprint_of(const stagetour::PackageSong& song, const std::vector<uint8_t>& encrypted,
                           uint32_t package_version = stagetour::kPackageVersion,
                           stagetour::Decrypt decrypt = stagetour::Decrypt::PassThrough) {
    return app::stage_tour_chart_fingerprint(song, package_version, encrypted, decrypt);
}

std::string fingerprint_of(const OneSong& s) { return fingerprint_of(s.song, s.encrypted); }

bool on_disk(const std::string& utf8_path) { return fs::exists(hydra::os_path(utf8_path)); }

}  // namespace chart_store

TEST_CASE("stage tour chart store: a stored song file reads back byte for byte, from a .sng holding it and "
          "the song's id") {
    using namespace chart_store;
    Scratch scratch("ststore_roundtrip");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string fp = fingerprint_of(s);
    REQUIRE_FALSE(on_disk(folder));  // the write makes the folder

    app::store_stage_tour_chart(folder, fp, s.song.id, s.song_file);

    const std::optional<std::vector<uint8_t>> back = app::read_stored_stage_tour_chart(folder, fp);
    REQUIRE(back.has_value());
    CHECK(*back == s.song_file);

    // The stored file is the existing container, read by the existing reader.
    const std::vector<uint8_t> raw = hydra::read_file_bytes(app::stage_tour_stored_chart_path(folder, fp));
    const std::vector<hydra::SngFileEntry> table = hydra::sng_read_file_table(raw);
    REQUIRE(table.size() == 1);
    std::vector<uint8_t> inside;
    REQUIRE(hydra::sng_decode_file_into(raw, table[0], inside));
    CHECK(inside == s.song_file);
    const std::vector<std::pair<std::string, std::string>> pairs = hydra::sng_read_metadata(raw);
    CHECK(std::find(pairs.begin(), pairs.end(), std::make_pair(std::string(app::kStoredSongIdKey), s.song.id)) !=
          pairs.end());
}

TEST_CASE("stage tour chart store: changing any one input to the chart's decrypt changes its fingerprint") {
    using namespace chart_store;
    Scratch scratch("ststore_inputs");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string base = fingerprint_of(s);
    stagetour::PackageSong song = s.song;
    std::vector<uint8_t> encrypted = s.encrypted;

    SUBCASE("the song's id") {
        song.id += "_b";
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("the package version") {
        CHECK(fingerprint_of(song, encrypted, stagetour::kPackageVersion + 1) != base);
    }
    SUBCASE("the key asset's MD5") {
        song.key_asset_md5[0] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("the chart's salt") {
        song.chart.salt[15] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("one encrypted byte") {
        encrypted[encrypted.size() / 2] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("how the chart is decrypted") {
        CHECK(fingerprint_of(song, encrypted, stagetour::kPackageVersion, stagetour::Decrypt::Dll) != base);
    }
}

TEST_CASE("stage tour chart store: moving the chart in the package keeps its fingerprint") {
    using namespace chart_store;
    Scratch scratch("ststore_position");
    const OneSong s = write_one_song(scratch.sub("install"));
    stagetour::PackageSong moved = s.song;
    moved.chart.position += 4096;
    CHECK(fingerprint_of(moved, s.encrypted) == fingerprint_of(s));
}

TEST_CASE("stage tour chart store: a stored file cut short, or left under the temporary name, reads as nothing") {
    using namespace chart_store;
    Scratch scratch("ststore_unreadable");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string fp = fingerprint_of(s);
    app::store_stage_tour_chart(folder, fp, s.song.id, s.song_file);
    const std::string path = app::stage_tour_stored_chart_path(folder, fp);
    const std::vector<uint8_t> whole = hydra::read_file_bytes(path);
    REQUIRE(app::read_stored_stage_tour_chart(folder, fp).has_value());

    SUBCASE("cut short by its last byte") {
        testtemp::write_bytes(path, std::vector<uint8_t>(whole.begin(), whole.end() - 1));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
    SUBCASE("cut short inside its header") {
        testtemp::write_bytes(path, std::vector<uint8_t>(whole.begin(), whole.begin() + hydra::kSngMetadataOffset));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
    SUBCASE("left under the temporary name") {
        const fs::path temp = app::replacing_temp_path(fs::u8path(path));
        testtemp::write_bytes(temp.u8string(), whole);
        REQUIRE(fs::remove(hydra::os_path(path)));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
}

TEST_CASE("stage tour chart store: a read from a folder that does not exist returns nothing") {
    using namespace chart_store;
    Scratch scratch("ststore_nofolder");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("never_made");
    std::optional<std::vector<uint8_t>> got;
    CHECK_NOTHROW(got = app::read_stored_stage_tour_chart(folder, fingerprint_of(s)));
    CHECK_FALSE(got.has_value());
    CHECK_FALSE(on_disk(folder));
}

TEST_CASE("stage tour chart store: the clean-up removes stored charts not in the set and leaves other files "
          "alone") {
    using namespace chart_store;
    Scratch scratch("ststore_cleanup");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string kept = fingerprint_of(s);
    stagetour::PackageSong changed = s.song;
    changed.chart.salt[0] ^= 1;
    const std::string gone = fingerprint_of(changed, s.encrypted);
    REQUIRE(gone != kept);

    app::store_stage_tour_chart(folder, kept, s.song.id, s.song_file);
    app::store_stage_tour_chart(folder, gone, s.song.id, s.song_file);
    const std::string gone_path = app::stage_tour_stored_chart_path(folder, gone);
    // A file left under the temporary name by a write that stopped.
    const std::string gone_temp = app::replacing_temp_path(fs::u8path(gone_path)).u8string();
    testtemp::write_bytes(gone_temp, hydra::read_file_bytes(gone_path));
    // A file of another kind, even one whose name starts with a fingerprint.
    const std::string other = hydra::join_folder(folder, gone + ".txt");
    testtemp::write_bytes(other, testtemp::bytes_of("not a stored chart"));

    const size_t removed = app::remove_stale_stage_tour_charts(folder, {kept});

    CHECK(removed == 2);
    CHECK_FALSE(on_disk(gone_path));
    CHECK_FALSE(on_disk(gone_temp));
    CHECK(on_disk(other));
    const std::optional<std::vector<uint8_t>> back = app::read_stored_stage_tour_chart(folder, kept);
    REQUIRE(back.has_value());
    CHECK(*back == s.song_file);
}
