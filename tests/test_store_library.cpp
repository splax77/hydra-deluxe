// Tests for the library table in store/record_store.{h,cpp}: a scan rebuilds
// it whole or not at all, a result takes its names from it, a song-list stamp
// left in the file changes none of its reads, a chart the scan no longer lists
// loses its stored rows, a chart list read reports its rows and can be
// stopped, and both read orders (LibraryOrder) give the rows they promise.

#include "doctest.h"

#include <sqlite3.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "app/analysis.h"  // discover_charts, hash_chart_file
#include "audio_chart_fixtures.h"  // copy_file_utf8, write_text_file
#include "core/error_kind.h"  // Cancelled
#include "core/model.h"
#include "db_file_util.h"  // exec_on_file, scalar_on_file
#include "display_fixtures.h"  // save_old_build_record, other_rules_record
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "library_fixtures.h"  // library_row
#include "record_fixtures.h"
#include "store/chart_index.h"
#include "store/record_store.h"
#include "store_file_fixtures.h"  // StoreFile, HeldSaveGroup
#include "store_fixtures.h"  // at_cap, at4, fixture, fixture_chart, store_fixture_settings
#include "temp_util.h"
#include "wait_util.h"  // wait_until, WaitTimeout, kWaitCap

using namespace hydra;
using namespace hydra::store;

using hydra::test::HeldSaveGroup;
using hydra::test::StoreFile;
using hydra::test::at4;
using hydra::test::at_cap;
using hydra::test::exec_on_file;
// One integer straight out of a database file: how these tests look at a
// table without the store growing an accessor for it.
using hydra::test::scalar_on_file;

namespace {

// How many copies the library lists of each chart it lists, by song id, as
// the store's chart index reads them.
std::map<ChartHash, int> listed_copies(RecordStore& store) {
    const ChartIndex index = store.chart_index();
    std::map<ChartHash, int> out;
    for (const ChartHash& id : index.song_ids()) out[id] = index.copies(id);
    return out;
}

// The title, artist, charter and album of the library row that names chart
// `id`.
struct ChartNames {
    std::string title, artist, charter, album;
};
ChartNames names_of(RecordStore& store, const ChartHash& id) {
    const ChartIndex index = store.chart_index();
    const ChartLibraryEntry* naming = index.naming(id);
    REQUIRE(naming != nullptr);
    return ChartNames{naming->title, naming->artist, naming->charter, naming->album};
}

// The library rows the real scan (app::discover_charts) writes for the
// corpus, scanned once per run: each row a rescan could match
// (sig_can_show_unchanged), the first row of each md5 only.
const std::vector<ChartLibraryEntry>& scanned_corpus() {
    static const std::vector<ChartLibraryEntry> rows = [] {
        std::pair<std::vector<ChartLibraryEntry>, std::vector<std::string>> scan =
            hydra::app::discover_charts({corpus::root()});
        if (!scan.second.empty())
            throw std::runtime_error("corpus scan error: " + scan.second.front());
        std::vector<ChartLibraryEntry> out;
        std::set<ChartHash> md5s;
        for (ChartLibraryEntry& e : scan.first)
            if (sig_can_show_unchanged(e.sig) && md5s.insert(e.md5).second)
                out.push_back(std::move(e));
        return out;
    }();
    return rows;
}

// The first `n` rows of scanned_corpus: `n` different charts.
std::vector<ChartLibraryEntry> different_corpus_rows(size_t n) {
    const std::vector<ChartLibraryEntry>& all = scanned_corpus();
    REQUIRE(all.size() >= n);
    return std::vector<ChartLibraryEntry>(all.begin(),
                                          all.begin() + static_cast<std::ptrdiff_t>(n));
}

// The first scanned_corpus row of a chart other than `md5`.
ChartLibraryEntry corpus_row_other_than(const ChartHash& md5) {
    for (const ChartLibraryEntry& e : scanned_corpus())
        if (e.md5 != md5) return e;
    FAIL("the corpus scan lists no chart but " << md5.text());
    return ChartLibraryEntry{};
}

// The folder that holds the chart file `notespath`.
std::string folder_of(const std::string& notespath) {
    const size_t slash = notespath.find_last_of("\\/");
    REQUIRE(slash != std::string::npos);
    return notespath.substr(0, slash);
}

// Writes a song.ini into `dir` that names its chart `names`, as a chart
// editor saves one.
void write_song_ini(const std::string& dir, const ChartNames& names) {
    audiochart::write_text_file(dir + "\\song.ini",
                                "[song]\nname = " + names.title + "\nartist = " + names.artist +
                                    "\ncharter = " + names.charter + "\nalbum = " + names.album +
                                    "\n");
}

// One song folder of a scratch charts folder: the folder's name, the corpus
// chart file copied into it, and the names its song.ini gives.
struct SongFolder {
    std::string folder;
    std::string chart;
    ChartNames names;
};

// Writes each of `songs` under the scratch folder testtemp::temp_dir(tag),
// emptied first: its corpus chart file, copied byte for byte under its own
// file name, and its song.ini. Returns the scratch folder.
std::string write_song_folders(const std::string& tag, const std::vector<SongFolder>& songs) {
    const std::string root = testtemp::temp_dir(tag);
    testtemp::remove_dir(root);
    for (const SongFolder& song : songs) {
        const std::string dir = root + "\\" + song.folder;
        std::filesystem::create_directories(hydra::os_path(dir));
        audiochart::copy_file_utf8(song.chart,
                                   dir + song.chart.substr(folder_of(song.chart).size()));
        write_song_ini(dir, song.names);
    }
    return root;
}

// The library rows the real scan writes for the charts folder `root`, in the
// order it lists them. Fails when the scan reports an error.
std::vector<ChartLibraryEntry> scan_folder(const std::string& root) {
    std::pair<std::vector<ChartLibraryEntry>, std::vector<std::string>> scan =
        hydra::app::discover_charts({root});
    const std::string first_error = scan.second.empty() ? std::string() : scan.second.front();
    INFO(first_error);
    REQUIRE(scan.second.empty());
    return scan.first;
}

// The first of `rows` that lists chart `md5`: the copy the scan listed first.
const ChartLibraryEntry& first_listed(const std::vector<ChartLibraryEntry>& rows,
                                      const ChartHash& md5) {
    for (const ChartLibraryEntry& e : rows)
        if (e.md5 == md5) return e;
    FAIL("the scan lists no copy of " << md5.text());
    return rows.front();
}

}  // namespace

TEST_CASE("a library entry filled by position keeps its first seven fields in place") {
    // Tests and fixtures (test_cli.cpp, dm_fixture.h) fill the entry by
    // position with seven strings. A field added among them would shift the
    // path, root folder and fingerprint into the wrong slots with no compile
    // error, so a new field goes after these seven. An entry filled that way
    // from a real scan's row must work in the store as the row itself does:
    // the rescan cache finds it by its path with its fingerprint, and the
    // library names the chart by its title.
    const ChartLibraryEntry& scanned = scanned_corpus().front();
    const ChartLibraryEntry e{scanned.md5, scanned.title, scanned.artist, scanned.charter,
                              scanned.notespath, scanned.rootfolder, scanned.sig};
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(store, {e});
    const ChartLibraryCache cache = store.chart_library_cache();
    REQUIRE(cache.count(scanned.notespath) == 1);
    CHECK(cache.at(scanned.notespath).md5 == scanned.md5);
    CHECK(cache.at(scanned.notespath).sig == scanned.sig);
    CHECK(cache.at(scanned.notespath).rootfolder == scanned.rootfolder);
    CHECK(names_of(store, scanned.md5).title == scanned.title);
    CHECK(names_of(store, scanned.md5).artist == scanned.artist);
    CHECK(names_of(store, scanned.md5).charter == scanned.charter);
}

TEST_CASE("a failed library rebuild keeps the previous scan") {
    // The rebuild's transaction opens before anything changes, so an insert
    // that fails leaves the library and its rescan cache as they were. A
    // trigger that refuses one chart's md5 makes an insert fail partway. The
    // rows are the corpus scan's.
    const std::vector<ChartLibraryEntry> rows = different_corpus_rows(4);
    const std::string path = testtemp::temp_path("rebuild_fail", ".db");
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {rows[0], rows[1]});
    }
    const std::string trigger = "CREATE TRIGGER refuse_one BEFORE INSERT ON charts WHEN NEW.md5 = '" +
                                rows[3].md5.text() + "' BEGIN SELECT RAISE(ABORT, 'refused'); END;";
    exec_on_file(path, trigger.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        CHECK_THROWS(RecordStoreTestDoor::rebuild_chart_library(store, {rows[2], rows[3]}));
        CHECK(store.chart_library_count() == 2);
        const ChartLibraryCache cache = store.chart_library_cache();
        CHECK(cache.size() == 2);
        CHECK(cache.count(rows[0].notespath) == 1);
        CHECK(cache.count(rows[1].notespath) == 1);
        // No transaction was left open: the next rebuild goes through.
        RecordStoreTestDoor::rebuild_chart_library(store, {rows[2]});
        CHECK(store.chart_library_count() == 1);
    }
    std::remove(path.c_str());
}

TEST_CASE("a result's names follow the latest scan") {
    // Library names win in the reports, so a scan brings a fixed song.ini in:
    // a result's names come from the library (ChartIndex), and a rescan after
    // song.ini changed renames it. Two folders hold copies of one corpus
    // chart; the real scan reads them, and the chart's record is the
    // engine's analysis of it.
    const std::string root = write_song_folders(
        "names_follow_scan",
        {SongFolder{"first", hydra::test::fixture_chart(),
                    ChartNames{"Scanned Title", "Scanned Artist", "Scanned Charter",
                               "Scanned Album"}},
         SongFolder{"second", hydra::test::fixture_chart(),
                    ChartNames{"Second Copy", "Second Artist", "Second Charter",
                               "Second Album"}}});
    const std::vector<ChartLibraryEntry> scanned = scan_folder(root);
    REQUIRE(scanned.size() == 2);
    const ChartHash id = scanned[0].md5;
    REQUIRE(scanned[1].md5 == id);  // one chart, two copies
    REQUIRE(scanned[0].title != scanned[1].title);
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(store, scanned);
    store.save(prepare_record(id, at4(), hydra::test::fixture().record));
    // The first copy the scan listed names it.
    CHECK(names_of(store, id).title == scanned[0].title);
    CHECK(names_of(store, id).album == scanned[0].album);

    // The naming copy's song.ini changes, and the next scan reads it.
    write_song_ini(folder_of(scanned[0].notespath),
                   ChartNames{"New Title", "New Artist", "New Charter", "New Album"});
    const std::vector<ChartLibraryEntry> rescanned = scan_folder(root);
    REQUIRE(rescanned.size() == 2);
    REQUIRE(rescanned[0].notespath == scanned[0].notespath);
    REQUIRE(rescanned[0].title != scanned[0].title);
    RecordStoreTestDoor::rebuild_chart_library(store, rescanned);
    CHECK(names_of(store, id).title == rescanned[0].title);
    CHECK(names_of(store, id).artist == rescanned[0].artist);
    CHECK(names_of(store, id).charter == rescanned[0].charter);
    CHECK(names_of(store, id).album == rescanned[0].album);
    // The rescans kept the chart's record.
    CHECK(store.lookup_one(id, at4()).status == RecordStatus::Ready);

    // A chart the scan found but nobody analyzed has no result to count.
    RecordStoreTestDoor::rebuild_chart_library(store,
                                               {rescanned[0], corpus_row_other_than(id)});
    CHECK(RecordStoreTestDoor::record_count(store) == 1);
    testtemp::remove_dir(root);
}

// ---- store speed (2026-09-26 audit, Task 9) --------------------------------

TEST_CASE("the library table's md5 index exists") {
    // D76: the scan's purge and list_chart_library_copies find a chart's
    // library rows by md5; without the index each lookup read the whole
    // library table. The index's name is the store's own (no header gives
    // it), so the check asks SQLite for any index on the library table whose
    // first column is md5, the column those lookups search.
    const std::string path = testtemp::temp_path("md5_index", ".db");
    std::remove(path.c_str());
    { RecordStore store = RecordStoreTestDoor::open(path); }
    CHECK(scalar_on_file(path, "SELECT COUNT(*) FROM pragma_index_list('charts') AS l,"
                               " pragma_index_info(l.name) AS i"
                               " WHERE i.seqno = 0 AND i.name = 'md5'") >= 1);
    std::remove(path.c_str());
}

// ---- library summaries (interface redesign, Task 7) ------------------------

TEST_CASE("the scan's first copy names a chart whatever copy was analyzed") {
    // D51 call 10 (finding 63): one rule names a chart the scan found twice,
    // the first copy it listed. Every chart takes its names from the library
    // (ChartIndex), a single copy included. Two corpus charts, the first in
    // two folders, are read by the real scan and analyzed by the engine.
    const std::vector<corpus::ChartWithPaths> charts =
        corpus::charts_with_paths(hydra::test::store_fixture_settings(), 2);
    REQUIRE(charts.size() == 2);
    const ChartHash twice = hydra::app::hash_chart_file(charts[0].chart);
    const ChartHash once = hydra::app::hash_chart_file(charts[1].chart);
    REQUIRE(twice != once);
    const std::string root = write_song_folders(
        "first_copy_names",
        {SongFolder{"copy_a", charts[0].chart,
                    ChartNames{"Scanned Title", "Artist", "Charter", "Album"}},
         SongFolder{"copy_b", charts[0].chart,
                    ChartNames{"Second Copy", "Artist", "Charter", "Album"}},
         SongFolder{"single", charts[1].chart,
                    ChartNames{"Single Copy", "Artist", "Charter", "Album"}}});
    const std::vector<ChartLibraryEntry> scanned = scan_folder(root);
    REQUIRE(scanned.size() == 3);
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(store, scanned);
    REQUIRE(listed_copies(store) == std::map<ChartHash, int>{{twice, 2}, {once, 1}});

    store.save(prepare_record(twice, at4(), charts[0].result.record));
    store.save(prepare_record(once, at4(), charts[1].result.record));
    std::map<ChartHash, std::string> names;
    for (const auto& [id, status] : store.settled_song_ids(at4()))
        if (status == RecordStatus::Ready) names[id] = names_of(store, id).title;
    CHECK(names == std::map<ChartHash, std::string>{{twice, first_listed(scanned, twice).title},
                                                    {once, first_listed(scanned, once).title}});
    testtemp::remove_dir(root);
}

// ---- charts the library no longer lists (D87 items 3 and 4, task storage-T1) --

namespace {

// How many records one chart holds, read straight out of the file.
int64_t results_of(const std::string& path, const ChartHash& hash) {
    return scalar_on_file(path,
                          "SELECT COUNT(*) FROM records WHERE song_id = '" + hash.text() + "'");
}

// The engine's record of the corpus chart `row` lists, at `cap` bars under
// `rules`, as corpus::analyzed reads it once per run.
const HydraRecord& analysis_of(const ChartLibraryEntry& row, int cap = 4,
                               const core::Rules& rules = core::default_rules()) {
    return corpus::analyzed(row.notespath,
                            hydra::test::store_fixture_settings(cap, std::nullopt,
                                                                FillDeadlineRule::Ch11, rules));
}

// The first `n` scanned_corpus rows whose charts the engine analyzes to at
// least one path at 4 bars: `n` different charts a click could save.
std::vector<ChartLibraryEntry> analyzable_corpus_rows(size_t n) {
    std::vector<ChartLibraryEntry> out;
    for (const ChartLibraryEntry& e : scanned_corpus()) {
        if (out.size() == n) break;
        try {
            if (!analysis_of(e).paths.empty()) out.push_back(e);
        } catch (const std::exception&) {
            // A chart with no notes for the fixture's chart mode saves nothing.
        }
    }
    REQUIRE(out.size() == n);
    return out;
}

// The chart `row` lists, analyzed by the engine and saved as the click saves
// it, under chart mode `mode`.
void save_chart(RecordStore& store, const ChartLibraryEntry& row,
                const std::string& mode = "mode") {
    store.save(prepare_record(row.md5, at4(mode), analysis_of(row)));
}

// The library rows the real scan writes for the fixture's chart copied into
// two song folders: one chart, two copies, in the scan's order.
std::vector<ChartLibraryEntry> two_copies(const std::string& tag) {
    const std::string root = write_song_folders(
        tag, {SongFolder{"copy_a", hydra::test::fixture_chart(),
                         ChartNames{"Song", "Artist", "Charter", "Album"}},
              SongFolder{"copy_b", hydra::test::fixture_chart(),
                         ChartNames{"Song Copy", "Artist", "Charter", "Album"}}});
    std::vector<ChartLibraryEntry> rows = scan_folder(root);
    testtemp::remove_dir(root);
    REQUIRE(rows.size() == 2);
    REQUIRE(rows[0].md5 == rows[1].md5);
    REQUIRE(rows[0].notespath != rows[1].notespath);
    return rows;
}

// The fixture's chart, the one two_copies lists, saved as the click saves
// it: the engine's record of it at 4 bars.
void save_fixture_chart(RecordStore& store, const ChartHash& md5) {
    store.save(prepare_record(md5, at4(), hydra::test::fixture().record));
}

// A fresh store file at `path` whose library lists rows `a` and `b`, each
// chart saved once as the click saves it.
void store_two_saved_charts(const std::string& path, const ChartLibraryEntry& a,
                            const ChartLibraryEntry& b) {
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a, b});
        save_chart(store, a);
        save_chart(store, b);
    }
    REQUIRE(results_of(path, a.md5) == 1);
    REQUIRE(results_of(path, b.md5) == 1);
}

}  // namespace

// The rows are the corpus scan's and the records the engine's analyses of
// those charts.

TEST_CASE("a scan that drops a chart deletes its stored rows") {
    const std::vector<ChartLibraryEntry> rows = analyzable_corpus_rows(2);
    const ChartLibraryEntry& a = rows[0];
    const ChartLibraryEntry& b = rows[1];
    const std::string path = testtemp::temp_path("scan_drops_chart", ".db");
    store_two_saved_charts(path, a, b);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a});
    }
    CHECK(results_of(path, b.md5) == 0);
    CHECK(results_of(path, a.md5) == 1);
    std::remove(path.c_str());
}

TEST_CASE("a chart with two library copies keeps its rows when one copy leaves") {
    const std::vector<ChartLibraryEntry> copies = two_copies("scan_drops_copy_charts");
    const ChartHash id = copies[0].md5;
    const std::string path = testtemp::temp_path("scan_drops_copy", ".db");
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, copies);
        save_fixture_chart(store, id);
    }
    REQUIRE(results_of(path, id) == 1);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {copies[1]});
        CHECK(listed_copies(store) == std::map<ChartHash, int>{{id, 1}});
    }
    CHECK(results_of(path, id) == 1);
    std::remove(path.c_str());
}

TEST_CASE("a library chart keeps its rows for other chart modes, including Stale ones") {
    const std::vector<ChartLibraryEntry> rows = analyzable_corpus_rows(2);
    const ChartLibraryEntry& a = rows[0];
    const ChartLibraryEntry& b = rows[1];
    const std::string path = testtemp::temp_path("scan_keeps_modes", ".db");
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a, b});
        const Profile rules = ProfileTestDoor::make("rules", CapQuery::at(8), Lens{});
        const Profile build = ProfileTestDoor::make("build", CapQuery::at(8), Lens{});
        save_chart(store, a, "mode");
        save_chart(store, a, "other mode");
        save_chart(store, b);
        // The engine's analysis under rules other than the defaults, which
        // this store runs.
        store.save(prepare_record(a.md5, rules, analysis_of(a, 8, test::other_rules())));
        // A save purges the chart's records from other builds (RecordStore::save
        // says which), so the other build's record is the chart's last save.
        test::save_old_build_record(store, prepare_record(a.md5, build, analysis_of(a, 8)));
        REQUIRE(store.lookup_one(a.md5, rules).status == RecordStatus::Stale);
        REQUIRE(store.lookup_one(a.md5, rules).stale_rules);
        REQUIRE(store.lookup_one(a.md5, build).status == RecordStatus::Stale);
        REQUIRE(store.lookup_one(a.md5, build).stale_build);
    }
    REQUIRE(results_of(path, a.md5) == 4);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a});
    }
    CHECK(results_of(path, a.md5) == 4);
    CHECK(results_of(path, b.md5) == 0);
    std::remove(path.c_str());
}

TEST_CASE("reidentify_chart moves the library row to the new md5 and deletes the old md5's rows") {
    // Chart a's file now holds chart c: reidentify_chart takes c's md5 and
    // fingerprint, as a click that finds the file changed passes them.
    const std::vector<ChartLibraryEntry> rows = analyzable_corpus_rows(3);
    const ChartLibraryEntry& a = rows[0];
    const ChartLibraryEntry& b = rows[1];
    const ChartLibraryEntry& c = rows[2];
    const std::string path = testtemp::temp_path("reidentify_moves", ".db");
    store_two_saved_charts(path, a, b);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        store.reidentify_chart(a.notespath, c.md5, c.sig);
        CHECK(listed_copies(store) == std::map<ChartHash, int>{{c.md5, 1}, {b.md5, 1}});
        const ChartLibraryCache cache = store.chart_library_cache();
        REQUIRE(cache.count(a.notespath) == 1);
        CHECK(cache.at(a.notespath).md5 == c.md5);
        CHECK(cache.at(a.notespath).sig == c.sig);
    }
    CHECK(results_of(path, a.md5) == 0);
    CHECK(results_of(path, b.md5) == 1);
    std::remove(path.c_str());
}

TEST_CASE("reidentify_chart empties the row's drum keys and song.ini path") {
    // The keys and path were read from the files before they changed; with
    // the new fingerprint stored, keeping them would let a batch trust them.
    const std::vector<ChartLibraryEntry> rows = analyzable_corpus_rows(2);
    ChartLibraryEntry a = rows[0];
    a.drum_keys = hydra::ChartDrumKeys{true, false};
    a.ini_path = a.notespath + ".song.ini";
    const ChartLibraryEntry& c = rows[1];
    const std::string path = testtemp::temp_path("reidentify_clears_keys", ".db");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a});
        const ChartLibraryCache before = store.chart_library_cache();
        REQUIRE(before.count(a.notespath) == 1);
        REQUIRE(before.at(a.notespath).drum_keys);
        REQUIRE(before.at(a.notespath).ini_path == a.ini_path);

        store.reidentify_chart(a.notespath, c.md5, c.sig);
        const ChartLibraryCache after = store.chart_library_cache();
        REQUIRE(after.count(a.notespath) == 1);
        CHECK(after.at(a.notespath).md5 == c.md5);
        CHECK(after.at(a.notespath).sig == c.sig);
        CHECK_FALSE(after.at(a.notespath).drum_keys);
        CHECK(after.at(a.notespath).ini_path.empty());
    }
    std::remove(path.c_str());
}

TEST_CASE("reidentify_chart keeps the old md5's rows while another library row has it") {
    const std::vector<ChartLibraryEntry> copies = two_copies("reidentify_keeps_charts");
    const ChartHash id = copies[0].md5;
    const ChartLibraryEntry other = corpus_row_other_than(id);
    const std::string path = testtemp::temp_path("reidentify_keeps", ".db");
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, copies);
        save_fixture_chart(store, id);
    }
    REQUIRE(results_of(path, id) == 1);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        store.reidentify_chart(copies[1].notespath, other.md5, other.sig);
        CHECK(listed_copies(store) == std::map<ChartHash, int>{{id, 1}, {other.md5, 1}});
    }
    CHECK(results_of(path, id) == 1);
    std::remove(path.c_str());
}

TEST_CASE("a scan that fails partway through its deletes keeps the dropped chart's rows") {
    // The deletes run inside the scan's own transaction. A trigger that
    // refuses the records delete fails it after the library rows changed.
    const std::vector<ChartLibraryEntry> rows = analyzable_corpus_rows(2);
    const ChartLibraryEntry& a = rows[0];
    const ChartLibraryEntry& b = rows[1];
    const std::string path = testtemp::temp_path("scan_delete_fails", ".db");
    std::remove(path.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(store, {a, b});
        save_chart(store, a);
        save_chart(store, b);
    }
    REQUIRE(results_of(path, b.md5) == 1);
    exec_on_file(path,
                 "CREATE TRIGGER refuse_result_delete BEFORE DELETE ON records"
                 " BEGIN SELECT RAISE(ABORT, 'boom'); END;");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        CHECK_THROWS(RecordStoreTestDoor::rebuild_chart_library(store, {a}));
        CHECK(store.chart_library_count() == 2);
    }
    CHECK(results_of(path, b.md5) == 1);
    std::remove(path.c_str());
}

namespace {

// The md5s of `rows`, in the order they came.
std::vector<std::string> md5s_of(const std::vector<ChartLibraryEntry>& rows) {
    std::vector<std::string> out;
    for (const ChartLibraryEntry& e : rows) out.push_back(e.md5.text());
    return out;
}

}  // namespace

TEST_CASE("store: the chart list reports each row it reads") {
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(
        store, {library_row("d", "D"), library_row("b", "B"), library_row("a", "A"),
                library_row("c", "C")});
    const std::vector<ChartLibraryEntry> plain = store.list_chart_library(0, -1);

    std::vector<int64_t> reported;
    const std::vector<ChartLibraryEntry> counted =
        store.list_chart_library(0, -1, [&](int64_t rows_read) {
            reported.push_back(rows_read);
            return true;
        });
    CHECK(reported == std::vector<int64_t>{1, 2, 3, 4});
    CHECK(static_cast<int64_t>(counted.size()) == store.chart_library_count());
    // The count changes nothing about the rows or their order.
    CHECK(md5s_of(counted) == md5s_of(plain));
    CHECK(md5s_of(plain) == std::vector<std::string>{"a", "b", "c", "d"});
}

TEST_CASE("store: a chart list read that is told to stop stops") {
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(
        store, {library_row("a", "A"), library_row("b", "B"), library_row("c", "C"),
                library_row("d", "D")});

    std::vector<int64_t> reported;
    bool cancelled = false;
    try {
        store.list_chart_library(0, -1, [&](int64_t rows_read) {
            reported.push_back(rows_read);
            return rows_read < 2;
        });
    } catch (const Cancelled& e) {
        cancelled = e.kind() == ErrorKind::Cancelled;
    }
    CHECK(cancelled);
    CHECK(reported == std::vector<int64_t>{1, 2});
    // The stopped read left the store able to answer the next one.
    CHECK(store.list_chart_library(0, -1).size() == 4);
    CHECK(store.chart_library_count() == 4);
}

namespace {

// The md5s of `rows`, sorted: which rows came, whatever their order.
std::vector<std::string> md5_set_of(const std::vector<ChartLibraryEntry>& rows) {
    std::vector<std::string> out = md5s_of(rows);
    std::sort(out.begin(), out.end());
    return out;
}

// A library entry's drum keys as (five_lane_drums, pro_drums), or none when
// the entry holds no keys.
std::optional<std::pair<bool, bool>> keys_of(const ChartLibraryEntry& e) {
    if (!e.drum_keys) return std::nullopt;
    return std::make_pair(e.drum_keys->five_lane_drums, e.drum_keys->pro_drums);
}

// Checks two reads of one row gave the same row, field for field.
void check_same_entry(const ChartLibraryEntry& n, const ChartLibraryEntry& e) {
    CHECK(n.title == e.title);
    CHECK(n.artist == e.artist);
    CHECK(n.charter == e.charter);
    CHECK(n.album == e.album);
    CHECK(n.notespath == e.notespath);
    CHECK(n.rootfolder == e.rootfolder);
    CHECK(n.sig == e.sig);
    CHECK(n.timing == e.timing);
    CHECK(keys_of(n) == keys_of(e));
    CHECK(n.ini_path == e.ini_path);
}

}  // namespace

TEST_CASE("store: the unsorted chart list read returns the rows the read by name does") {
    // The rows are the corpus scan's.
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(store, different_corpus_rows(4));
    const std::vector<ChartLibraryEntry> by_name = store.list_chart_library(0, -1);

    std::vector<int64_t> reported;
    const std::vector<ChartLibraryEntry> unsorted = store.list_chart_library(
        0, -1,
        [&](int64_t rows_read) {
            reported.push_back(rows_read);
            return true;
        },
        LibraryOrder::Unsorted);
    CHECK(reported == std::vector<int64_t>{1, 2, 3, 4});
    CHECK(md5_set_of(unsorted) == md5_set_of(by_name));
    // The same rows, field for field, whichever order read them.
    for (const ChartLibraryEntry& e : unsorted) {
        CAPTURE(e.md5.text());
        bool found = false;
        for (const ChartLibraryEntry& n : by_name) {
            if (n.md5 != e.md5) continue;
            found = true;
            check_same_entry(n, e);
        }
        CHECK(found);
    }
}

TEST_CASE("store: an unsorted chart list read that is told to stop stops") {
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(
        store, {library_row("a", "A"), library_row("b", "B"), library_row("c", "C"),
                library_row("d", "D")});

    std::vector<int64_t> reported;
    bool cancelled = false;
    try {
        store.list_chart_library(
            0, -1,
            [&](int64_t rows_read) {
                reported.push_back(rows_read);
                return rows_read < 2;
            },
            LibraryOrder::Unsorted);
    } catch (const Cancelled& e) {
        cancelled = e.kind() == ErrorKind::Cancelled;
    }
    CHECK(cancelled);
    CHECK(reported == std::vector<int64_t>{1, 2});
    CHECK(store.list_chart_library(0, -1, {}, LibraryOrder::Unsorted).size() == 4);
    CHECK(store.chart_library_count() == 4);
}

namespace {

// A library file with more rows than kLibraryOpenThreads, so the whole
// unsorted read of it reads on every thread. A ":memory:" store reads on one
// connection, since no other connection can open it.
constexpr int kThreadedRows = 40;
static_assert(kThreadedRows > static_cast<int>(kLibraryOpenThreads),
              "every thread needs a share of the rows");

// The library is the corpus scan's rows for kThreadedRows different charts.
std::string threaded_library_file(const char* name) {
    const std::string path = testtemp::temp_path(name, ".db");
    std::remove(path.c_str());
    RecordStore store = RecordStoreTestDoor::open(path);
    RecordStoreTestDoor::rebuild_chart_library(
        store, different_corpus_rows(static_cast<size_t>(kThreadedRows)));
    return path;
}

}  // namespace

TEST_CASE("store: the chart list read on threads returns the rows the one-connection read does") {
    const std::string path = threaded_library_file("threaded_rows");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        // The read by name stays on the store's one connection.
        const std::vector<ChartLibraryEntry> one = store.list_chart_library(0, -1);
        const std::vector<ChartLibraryEntry> threaded =
            store.list_chart_library(0, -1, {}, LibraryOrder::Unsorted);
        REQUIRE(one.size() == static_cast<size_t>(kThreadedRows));
        CHECK(md5_set_of(threaded) == md5_set_of(one));
        // The same rows, field for field.
        for (const ChartLibraryEntry& e : threaded) {
            CAPTURE(e.md5.text());
            int found = 0;
            for (const ChartLibraryEntry& n : one) {
                if (n.md5 != e.md5) continue;
                ++found;
                check_same_entry(n, e);
            }
            CHECK(found == 1);
        }
    }
    std::remove(path.c_str());
}

TEST_CASE("store: the chart list read on threads counts up to the row count once") {
    const std::string path = threaded_library_file("threaded_count");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        std::vector<int64_t> reported;
        const std::vector<ChartLibraryEntry> rows = store.list_chart_library(
            0, -1,
            [&](int64_t rows_read) {
                reported.push_back(rows_read);
                return true;
            },
            LibraryOrder::Unsorted);
        CHECK(rows.size() == static_cast<size_t>(kThreadedRows));
        // Every count from 1 to the row count, once each and in order, as
        // the one-connection read reports them.
        std::vector<int64_t> every_row;
        for (int64_t i = 1; i <= store.chart_library_count(); ++i) every_row.push_back(i);
        CHECK(reported == every_row);
    }
    std::remove(path.c_str());
}

TEST_CASE("store: a chart list read on threads that is told to stop stops every thread") {
    const std::string path = threaded_library_file("threaded_stop");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        std::vector<int64_t> reported;
        bool cancelled = false;
        try {
            store.list_chart_library(
                0, -1,
                [&](int64_t rows_read) {
                    reported.push_back(rows_read);
                    return false;  // stop at the first report
                },
                LibraryOrder::Unsorted);
        } catch (const Cancelled& e) {
            cancelled = e.kind() == ErrorKind::Cancelled;
        }
        CHECK(cancelled);
        CHECK(reported.size() == 1);
        // The store answers the next calls.
        CHECK(store.chart_library_count() == kThreadedRows);
        CHECK(store.list_chart_library(0, -1, {}, LibraryOrder::Unsorted).size() ==
              static_cast<size_t>(kThreadedRows));
    }
    std::remove(path.c_str());
}

TEST_CASE("store: a chart list read on threads stops at whichever count asks") {
    const std::string path = threaded_library_file("threaded_stop_mid");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        // A stop at the second count, a middle one and the last one each end
        // the read as a cancel, with every count up to the stop told and
        // none past it.
        for (int64_t stop_at : {int64_t{2}, int64_t{kThreadedRows / 2}, int64_t{kThreadedRows}}) {
            CAPTURE(stop_at);
            std::vector<int64_t> reported;
            bool cancelled = false;
            try {
                store.list_chart_library(
                    0, -1,
                    [&](int64_t rows_read) {
                        reported.push_back(rows_read);
                        return rows_read < stop_at;
                    },
                    LibraryOrder::Unsorted);
            } catch (const Cancelled& e) {
                cancelled = e.kind() == ErrorKind::Cancelled;
            }
            CHECK(cancelled);
            std::vector<int64_t> up_to_stop;
            for (int64_t i = 1; i <= stop_at; ++i) up_to_stop.push_back(i);
            CHECK(reported == up_to_stop);
        }
    }
    std::remove(path.c_str());
}

TEST_CASE("store: a chart list read on threads whose connection fails to open fails whole") {
    const std::string path = threaded_library_file("threaded_open_fails");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        store.fail_chart_list_reader_open_for_test(2);
        std::vector<int64_t> reported;
        std::vector<ChartLibraryEntry> rows;
        bool failed_read = false;
        try {
            rows = store.list_chart_library(
                0, -1,
                [&](int64_t rows_read) {
                    reported.push_back(rows_read);
                    return true;
                },
                LibraryOrder::Unsorted);
        } catch (const KindedError& e) {
            failed_read = e.kind() == ErrorKind::DatabaseRead;
        }
        // The store's plain failed read, with no rows: nothing was read and
        // nothing was counted.
        CHECK(failed_read);
        CHECK(rows.empty());
        CHECK(reported.empty());
        // The forced failure was for one read only; the next one reads it all.
        CHECK(store.list_chart_library(0, -1, {}, LibraryOrder::Unsorted).size() ==
              static_cast<size_t>(kThreadedRows));
    }
    std::remove(path.c_str());
}

namespace {

// Stands in for SQLite's "win32-longpath" layer (open_sqlite in
// record_store.cpp opens every connection through it) while it lives, and
// refuses each main database file opened meanwhile its first kRefusedLocks
// shared-lock requests with SQLITE_BUSY, the answer SQLite's own layer gives
// while another connection holds a lock that keeps new readers out
// (https://www.sqlite.org/wal.html, "Sometimes Queries Return SQLITE_BUSY In
// WAL Mode"). A shared lock is what a new connection's first read asks for
// before it reads anything. The refusal is counted, not timed, so every run
// meets it. Another connection really holding such a lock cannot be set up
// here: an exclusive-mode connection needs an exclusive lock on the file,
// and the store's own connection, open through the whole read, keeps a
// shared lock on it as every WAL connection does, so that connection's own
// first read would fail instead.
class LockedForNewReaders {
public:
    static constexpr int kRefusedLocks = 2;

    LockedForNewReaders() {
        real_ = sqlite3_vfs_find(kName);
        REQUIRE(real_ != nullptr);
        vfs_ = *real_;
        vfs_.szOsFile = static_cast<int>(sizeof(File)) + real_->szOsFile;
        // pAppData stays the real layer's: its own calls, handed this VFS,
        // read it.
        vfs_.xOpen = &open;
        // One VFS per name: the real one leaves while this one stands in. A
        // failure here throws out of the constructor, where the destructor
        // does not run, so the real layer goes back first.
        const int left = sqlite3_vfs_unregister(real_);
        const int stood = left == SQLITE_OK ? sqlite3_vfs_register(&vfs_, 0) : left;
        if (stood != SQLITE_OK && left == SQLITE_OK) sqlite3_vfs_register(real_, 0);
        REQUIRE(stood == SQLITE_OK);
        active_ = this;
    }
    ~LockedForNewReaders() {
        sqlite3_vfs_unregister(&vfs_);
        sqlite3_vfs_register(real_, 0);
        active_ = nullptr;
    }
    LockedForNewReaders(const LockedForNewReaders&) = delete;
    LockedForNewReaders& operator=(const LockedForNewReaders&) = delete;

    // Shared-lock requests refused so far, over every file.
    int refused() const { return refused_.load(); }

private:
    static constexpr const char* kName = "win32-longpath";

    // The real layer's file sits right after this one, in the same block.
    struct File {
        sqlite3_file base;
        sqlite3_file* real;
        LockedForNewReaders* owner;
        int refusals_left;
    };

    static sqlite3_file* real_of(sqlite3_file* f) { return reinterpret_cast<File*>(f)->real; }

    static int open(sqlite3_vfs* vfs, const char* name, sqlite3_file* file, int flags,
                    int* out_flags) {
        (void)vfs;
        LockedForNewReaders* self = active_;
        File* f = reinterpret_cast<File*>(file);
        f->real = reinterpret_cast<sqlite3_file*>(f + 1);
        f->owner = self;
        f->refusals_left = (flags & SQLITE_OPEN_MAIN_DB) ? kRefusedLocks : 0;
        const int rc = self->real_->xOpen(self->real_, name, f->real, flags, out_flags);
        // SQLite closes a file whose methods are set, even after a failed open.
        f->base.pMethods = f->real->pMethods ? &kMethods : nullptr;
        return rc;
    }

    static int lock(sqlite3_file* file, int level) {
        File* f = reinterpret_cast<File*>(file);
        if (level == SQLITE_LOCK_SHARED && f->refusals_left > 0) {
            --f->refusals_left;
            f->owner->refused_.fetch_add(1);
            return SQLITE_BUSY;
        }
        return f->real->pMethods->xLock(f->real, level);
    }

    // Every other call goes straight to the real layer's file.
    static int close(sqlite3_file* f) { return real_of(f)->pMethods->xClose(real_of(f)); }
    static int read(sqlite3_file* f, void* p, int n, sqlite3_int64 at) {
        return real_of(f)->pMethods->xRead(real_of(f), p, n, at);
    }
    static int write(sqlite3_file* f, const void* p, int n, sqlite3_int64 at) {
        return real_of(f)->pMethods->xWrite(real_of(f), p, n, at);
    }
    static int truncate(sqlite3_file* f, sqlite3_int64 size) {
        return real_of(f)->pMethods->xTruncate(real_of(f), size);
    }
    static int sync(sqlite3_file* f, int flags) {
        return real_of(f)->pMethods->xSync(real_of(f), flags);
    }
    static int file_size(sqlite3_file* f, sqlite3_int64* size) {
        return real_of(f)->pMethods->xFileSize(real_of(f), size);
    }
    static int unlock(sqlite3_file* f, int level) {
        return real_of(f)->pMethods->xUnlock(real_of(f), level);
    }
    static int check_reserved(sqlite3_file* f, int* out) {
        return real_of(f)->pMethods->xCheckReservedLock(real_of(f), out);
    }
    static int file_control(sqlite3_file* f, int op, void* arg) {
        return real_of(f)->pMethods->xFileControl(real_of(f), op, arg);
    }
    static int sector_size(sqlite3_file* f) {
        return real_of(f)->pMethods->xSectorSize(real_of(f));
    }
    static int device_characteristics(sqlite3_file* f) {
        return real_of(f)->pMethods->xDeviceCharacteristics(real_of(f));
    }
    static int shm_map(sqlite3_file* f, int region, int size, int extend, void volatile** pp) {
        return real_of(f)->pMethods->xShmMap(real_of(f), region, size, extend, pp);
    }
    static int shm_lock(sqlite3_file* f, int offset, int n, int flags) {
        return real_of(f)->pMethods->xShmLock(real_of(f), offset, n, flags);
    }
    static void shm_barrier(sqlite3_file* f) { real_of(f)->pMethods->xShmBarrier(real_of(f)); }
    static int shm_unmap(sqlite3_file* f, int delete_flag) {
        return real_of(f)->pMethods->xShmUnmap(real_of(f), delete_flag);
    }
    static int fetch(sqlite3_file* f, sqlite3_int64 at, int n, void** pp) {
        return real_of(f)->pMethods->xFetch(real_of(f), at, n, pp);
    }
    static int unfetch(sqlite3_file* f, sqlite3_int64 at, void* p) {
        return real_of(f)->pMethods->xUnfetch(real_of(f), at, p);
    }

    // Version 3, as SQLite's Windows layer is: the shared-memory calls WAL
    // needs and the memory-mapped reads.
    static constexpr sqlite3_io_methods kMethods = {
        3,           &close,         &read,          &write,     &truncate,
        &sync,       &file_size,     &lock,          &unlock,    &check_reserved,
        &file_control, &sector_size, &device_characteristics, &shm_map, &shm_lock,
        &shm_barrier, &shm_unmap,    &fetch,         &unfetch,
    };

    // The one standing in now; files opened through it count their refusals
    // on it.
    static inline LockedForNewReaders* active_ = nullptr;
    sqlite3_vfs* real_ = nullptr;
    sqlite3_vfs vfs_{};
    std::atomic<int> refused_{0};
};

}  // namespace

TEST_CASE("store: a chart list read on threads waits out a lock on its connections' first reads") {
    const std::string path = threaded_library_file("threaded_locked");
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        const std::vector<ChartLibraryEntry> one = store.list_chart_library(0, -1);
        REQUIRE(one.size() == static_cast<size_t>(kThreadedRows));
        std::vector<ChartLibraryEntry> threaded;
        int refused = 0;
        {
            const LockedForNewReaders locked;
            REQUIRE_NOTHROW(threaded = store.list_chart_library(0, -1, {}, LibraryOrder::Unsorted));
            refused = locked.refused();
        }
        // Every reader connection met the lock, and the read still returned
        // every row.
        CHECK(refused ==
              static_cast<int>(kLibraryOpenThreads) * LockedForNewReaders::kRefusedLocks);
        CHECK(md5_set_of(threaded) == md5_set_of(one));
    }
    std::remove(path.c_str());
}

TEST_CASE("store: rows read by name compare byte for byte, and one name keeps scan order") {
    // Four copies of one corpus chart and one other corpus chart, read by
    // the real scan from two charts folders. "Song" twice, the scan reaching
    // the later path first: the walk (walk_folders in app/analysis.cpp) seeds
    // a stack with the roots in the order given and pops from its top, so it
    // walks the last root first, and the later root is given last. "song"
    // (lowercase sorts after every uppercase letter byte for byte) and "Alpha".
    const std::string chart = hydra::test::fixture_chart();
    const ChartHash id = hydra::app::hash_chart_file(chart);
    const std::string other_chart = corpus_row_other_than(id).notespath;
    const std::string late_root = write_song_folders(
        "byte_order_z", {SongFolder{"z_song", chart, ChartNames{"Song", "A", "C", "Al"}}});
    const std::string early_root = write_song_folders(
        "byte_order_a",
        {SongFolder{"a_song", chart, ChartNames{"Song", "A", "C", "Al"}},
         SongFolder{"l_song", chart, ChartNames{"song", "A", "C", "Al"}},
         SongFolder{"q_alpha", chart, ChartNames{"Alpha", "A", "C", "Al"}},
         SongFolder{"o_other", other_chart, ChartNames{"Other", "A", "C", "Al"}}});
    REQUIRE(late_root > early_root);
    std::pair<std::vector<ChartLibraryEntry>, std::vector<std::string>> scan =
        hydra::app::discover_charts({early_root, late_root});
    REQUIRE(scan.second.empty());
    REQUIRE(scan.first.size() == 5);
    // The chart file the scan found in song folder `folder`.
    const auto path_in = [&](const std::string& folder) {
        for (const ChartLibraryEntry& e : scan.first) {
            const std::string dir = folder_of(e.notespath);
            if (dir.substr(dir.find_last_of("\\/") + 1) == folder) return e.notespath;
        }
        FAIL("the scan found no chart in " << folder);
        return std::string();
    };
    REQUIRE(scan.first.front().notespath == path_in("z_song"));
    RecordStore store = RecordStoreTestDoor::open(":memory:");
    RecordStoreTestDoor::rebuild_chart_library(store, scan.first);

    std::vector<std::string> copies;
    for (const ChartLibraryEntry& e : store.list_chart_library_copies(id))
        copies.push_back(e.notespath);
    CHECK(copies == std::vector<std::string>{path_in("q_alpha"), path_in("z_song"),
                                             path_in("a_song"), path_in("l_song")});
    std::vector<std::string> listed;
    for (const ChartLibraryEntry& e : store.list_chart_library(0, -1)) listed.push_back(e.notespath);
    CHECK(listed == std::vector<std::string>{path_in("q_alpha"), path_in("o_other"),
                                             path_in("z_song"), path_in("a_song"),
                                             path_in("l_song")});
    testtemp::remove_dir(late_root);
    testtemp::remove_dir(early_root);
}

// ---- the chart list read on the store's reader (StoreReader) ----------------

namespace {

// Checks two reads of the chart list gave the same rows in the same order,
// field for field.
void check_same_list(const std::vector<ChartLibraryEntry>& got,
                     const std::vector<ChartLibraryEntry>& want) {
    REQUIRE(got.size() == want.size());
    CHECK(md5s_of(got) == md5s_of(want));
    for (size_t i = 0; i < got.size(); ++i) {
        CAPTURE(want[i].md5.text());
        CHECK(got[i].md5 == want[i].md5);
        check_same_entry(got[i], want[i]);
    }
}

// A library the real scan wrote: the fixture's chart in two song folders
// (two_copies) and one other corpus chart. Every row carries the timing the
// scan read, so every read back shows it.
struct TimedLibrary {
    std::vector<ChartLibraryEntry> rows;
    ChartHash twice;  // the md5 of the chart in two folders
};
const TimedLibrary& timed_library() {
    static const TimedLibrary library = [] {
        TimedLibrary out;
        out.rows = two_copies("timed_library");
        out.twice = out.rows.front().md5;
        out.rows.push_back(corpus_row_other_than(out.twice));
        return out;
    }();
    return library;
}

// Gives the store file `path` the song-list stamp row an older build wrote,
// holding `value`. Builds that kept that stamp wrote it as the meta row
// chart_meta_version; this build neither writes nor reads it, so whatever it
// holds must change nothing a read gives back.
void write_leftover_chart_stamp(const std::string& path, const std::string& value) {
    const std::string sql =
        "INSERT OR REPLACE INTO meta (key, value) VALUES ('chart_meta_version', '" + value + "')";
    exec_on_file(path, sql.c_str());
}

// Values a leftover stamp row may hold: numbers above and below one another,
// and text that is no number.
const std::vector<std::string>& leftover_chart_stamps() {
    static const std::vector<std::string> values = {"7", "6", "1", "not a number"};
    return values;
}

}  // namespace

TEST_CASE("the reader lists a chart's copies as the writer does") {
    StoreFile file("reader_copies");
    RecordStore store = RecordStoreTestDoor::open(file.path);
    RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);

    const std::vector<ChartLibraryEntry> want = store.list_chart_library_copies(timed_library().twice);
    REQUIRE(want.size() == 2);
    check_same_list(store.reader().list_chart_library_copies(timed_library().twice), want);
}

TEST_CASE("the reader lists the library by name as the writer does") {
    StoreFile file("reader_by_name");
    {
        RecordStore store = RecordStoreTestDoor::open(file.path);
        RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
        const std::vector<ChartLibraryEntry> want = store.list_chart_library(0, -1);
        REQUIRE(want.size() == 3);
        check_same_list(store.reader().list_chart_library(0, -1), want);
        // The whole list unsorted reads on the reader's one connection, and
        // gives the same rows.
        const std::vector<ChartLibraryEntry> unsorted =
            store.reader().list_chart_library(0, -1, {}, LibraryOrder::Unsorted);
        CHECK(md5_set_of(unsorted) == md5_set_of(want));
    }
    // Whatever song-list stamp an older build left in the file, the writer's
    // rows and the reader's carry the timing the scan stored.
    for (const std::string& value : leftover_chart_stamps()) {
        CAPTURE(value);
        write_leftover_chart_stamp(file.path, value);
        RecordStore store = RecordStoreTestDoor::open(file.path);
        const std::vector<ChartLibraryEntry> want = store.list_chart_library(0, -1);
        REQUIRE(want.size() == timed_library().rows.size());
        for (const ChartLibraryEntry& scanned : timed_library().rows) {
            CAPTURE(scanned.notespath);
            const auto it = std::find_if(want.begin(), want.end(), [&](const ChartLibraryEntry& e) {
                return e.notespath == scanned.notespath;
            });
            REQUIRE(it != want.end());
            REQUIRE(it->timing.has_value());
            CHECK(it->timing == scanned.timing);
        }
        check_same_list(store.reader().list_chart_library(0, -1), want);
        check_same_list(store.reader().list_chart_library_copies(timed_library().twice),
                        store.list_chart_library_copies(timed_library().twice));
    }
}

namespace {

// Three corpus charts from three different folders, as a scan saves them,
// each given song.ini facts of its own: drum keys (true, false) and its
// folder's song.ini path, keys (false, true) and its own folder's path, and
// no keys and no path. The values are uneven so a swapped slot, a missing
// value read as false, or a path on the wrong row each shows.
std::vector<ChartLibraryEntry> rows_with_song_ini_facts() {
    std::vector<ChartLibraryEntry> rows;
    std::set<std::string> folders;
    for (const ChartLibraryEntry& e : scanned_corpus()) {
        if (!folders.insert(folder_of(e.notespath)).second) continue;
        rows.push_back(e);
        if (rows.size() == 3) break;
    }
    REQUIRE(rows.size() == 3);
    rows[0].drum_keys = ChartDrumKeys{true, false};
    rows[0].ini_path = folder_of(rows[0].notespath) + "\\song.ini";
    rows[1].drum_keys = ChartDrumKeys{false, true};
    rows[1].ini_path = folder_of(rows[1].notespath) + "\\song.ini";
    rows[2].drum_keys.reset();
    rows[2].ini_path.clear();
    return rows;
}

// The entry in `got` at `notespath`. Fails the test when there is none.
const ChartLibraryEntry& entry_at(const std::vector<ChartLibraryEntry>& got,
                                  const std::string& notespath) {
    const auto it = std::find_if(got.begin(), got.end(), [&](const ChartLibraryEntry& e) {
        return e.notespath == notespath;
    });
    REQUIRE(it != got.end());
    return *it;
}

// The rescan cache's entries, in no order.
std::vector<ChartLibraryEntry> cache_entries(RecordStore& store) {
    std::vector<ChartLibraryEntry> out;
    for (const auto& kv : store.chart_library_cache()) out.push_back(kv.second);
    return out;
}

// Opens the store at `path` and reads its library three ways: the writer's
// list, the reader's list and the rescan cache. Each read must hold exactly
// `rows`'s count, and `check` gets each of `rows` beside the read's entry at
// that row's notespath.
void check_each_library_read(
    const std::string& path, const std::vector<ChartLibraryEntry>& rows,
    const std::function<void(const ChartLibraryEntry& e, const ChartLibraryEntry& want)>& check) {
    RecordStore store = RecordStoreTestDoor::open(path);
    const std::vector<std::vector<ChartLibraryEntry>> reads = {
        store.list_chart_library(0, -1), store.reader().list_chart_library(0, -1),
        cache_entries(store)};
    for (const std::vector<ChartLibraryEntry>& got : reads) {
        REQUIRE(got.size() == rows.size());
        for (const ChartLibraryEntry& want : rows) {
            CAPTURE(want.notespath);
            check(entry_at(got, want.notespath), want);
        }
    }
}

// The entry `e` holds `want`'s drum keys and song.ini path.
void check_song_ini_facts(const ChartLibraryEntry& e, const ChartLibraryEntry& want) {
    CHECK(e.drum_keys.has_value() == want.drum_keys.has_value());
    CHECK(keys_of(e) == keys_of(want));
    CHECK(e.ini_path == want.ini_path);
}

}  // namespace

TEST_CASE("the library keeps each chart's drum keys and song.ini path") {
    const std::vector<ChartLibraryEntry> rows = rows_with_song_ini_facts();
    StoreFile file("song_ini_round_trip");
    {
        RecordStore store = RecordStoreTestDoor::open(file.path);
        RecordStoreTestDoor::rebuild_chart_library(store, rows);
    }
    // Read back from the file by a new open: the writer's list, the
    // reader's list and the rescan cache each give every row its own values.
    check_each_library_read(file.path, rows, check_song_ini_facts);
}

TEST_CASE("a leftover song-list stamp changes no library row and no rescan cache entry") {
    // Rows with the song.ini facts set, then each stamp value an older build
    // may have left in the file.
    const std::vector<ChartLibraryEntry> rows = rows_with_song_ini_facts();
    StoreFile file("song_ini_leftover_stamp");
    {
        RecordStore store = RecordStoreTestDoor::open(file.path);
        RecordStoreTestDoor::rebuild_chart_library(store, rows);
    }
    for (const std::string& value : leftover_chart_stamps()) {
        CAPTURE(value);
        write_leftover_chart_stamp(file.path, value);
        check_each_library_read(file.path, rows,
                                [](const ChartLibraryEntry& e, const ChartLibraryEntry& want) {
                                    CHECK(e.timing == want.timing);
                                    check_song_ini_facts(e, want);
                                });
    }
}

TEST_CASE("a reader's chart list does not wait while a save group is open") {
    StoreFile file("reader_list_no_wait");
    RecordStore store = RecordStoreTestDoor::open(file.path);
    RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
    const std::vector<ChartLibraryEntry> want_list = store.list_chart_library(0, -1);
    const std::vector<ChartLibraryEntry> want_copies =
        store.list_chart_library_copies(timed_library().twice);

    HeldSaveGroup group(store);
    const std::vector<ChartLibraryEntry> list = store.reader().list_chart_library(0, -1);
    const std::vector<ChartLibraryEntry> copies =
        store.reader().list_chart_library_copies(timed_library().twice);
    const bool returned_while_held = group.held();
    group.let_go();
    CHECK(returned_while_held);
    check_same_list(list, want_list);
    check_same_list(copies, want_copies);
}

TEST_CASE("a reader sees a rescan once it is saved") {
    StoreFile file("reader_rescan");
    RecordStore store = RecordStoreTestDoor::open(file.path);
    RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
    const std::vector<ChartLibraryEntry> before = store.reader().list_chart_library(0, -1);

    // The rescan finds the chart in two folders gone and another corpus
    // chart added; the library's other chart stays.
    const ChartLibraryEntry& stays = timed_library().rows.back();
    ChartLibraryEntry added;
    for (const ChartLibraryEntry& e : scanned_corpus())
        if (e.md5 != timed_library().twice && e.md5 != stays.md5) {
            added = e;
            break;
        }
    REQUIRE_FALSE(added.md5.empty());
    RecordStoreTestDoor::rebuild_chart_library(store, {added, stays});
    const std::vector<ChartLibraryEntry> want = store.list_chart_library(0, -1);
    REQUIRE(md5s_of(want) != md5s_of(before));
    check_same_list(store.reader().list_chart_library(0, -1), want);
    check_same_list(store.reader().list_chart_library_copies(added.md5),
                    store.list_chart_library_copies(added.md5));
}

// ---- the chart index read on the store's reader (StoreReader) ---------------

namespace {

// Checks two chart indexes list the same song ids in the same order, with the
// same copies and the same naming row for each.
void check_same_index(const ChartIndex& got, const ChartIndex& want) {
    CHECK(got.song_ids() == want.song_ids());
    for (const ChartHash& id : want.song_ids()) {
        CAPTURE(id.text());
        CHECK(got.lists(id));
        CHECK(got.copies(id) == want.copies(id));
        const ChartLibraryEntry* got_name = got.naming(id);
        const ChartLibraryEntry* want_name = want.naming(id);
        CHECK((got_name != nullptr) == (want_name != nullptr));
        if ((got_name != nullptr) != (want_name != nullptr)) continue;
        if (!want_name) continue;
        CHECK(got_name->md5 == want_name->md5);
        check_same_entry(*got_name, *want_name);
    }
}

}  // namespace

TEST_CASE("the reader builds the chart index the writer builds") {
    StoreFile file("reader_chart_index");
    {
        RecordStore store = RecordStoreTestDoor::open(file.path);
        RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
        const ChartIndex want = store.chart_index();
        // The chart in two folders is listed once, with two copies.
        REQUIRE(want.song_ids().size() == 2);
        REQUIRE(want.copies(timed_library().twice) == 2);
        REQUIRE(want.naming(timed_library().twice) != nullptr);
        check_same_index(store.reader().chart_index(), want);
    }
    // Whatever song-list stamp an older build left in the file, the naming
    // row carries the timing the scan stored, for the writer and the reader.
    for (const std::string& value : leftover_chart_stamps()) {
        CAPTURE(value);
        write_leftover_chart_stamp(file.path, value);
        RecordStore store = RecordStoreTestDoor::open(file.path);
        const ChartIndex want = store.chart_index();
        const ChartLibraryEntry* naming = want.naming(timed_library().twice);
        REQUIRE(naming != nullptr);
        const auto scanned = std::find_if(
            timed_library().rows.begin(), timed_library().rows.end(),
            [&](const ChartLibraryEntry& e) { return e.notespath == naming->notespath; });
        REQUIRE(scanned != timed_library().rows.end());
        REQUIRE(naming->timing.has_value());
        CHECK(naming->timing == scanned->timing);
        check_same_index(store.reader().chart_index(), want);
    }
}

TEST_CASE("a reader's chart index does not wait while a save group is open") {
    StoreFile file("reader_index_no_wait");
    RecordStore store = RecordStoreTestDoor::open(file.path);
    RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
    const ChartIndex want = store.chart_index();
    const int64_t want_count = store.chart_library_count();

    HeldSaveGroup group(store);
    const ChartIndex got = store.reader().chart_index();
    const int64_t got_count = store.reader().chart_library_count();
    const bool returned_while_held = group.held();
    group.let_go();
    CHECK(returned_while_held);
    check_same_index(got, want);
    CHECK(got_count == want_count);
}

// ---- the chart list read on a reader of the caller's own (OwnReader) --------

TEST_CASE("an own reader lists and indexes the library as the writer does") {
    StoreFile file("own_reader_library");
    RecordStore store = RecordStoreTestDoor::open(file.path);
    RecordStoreTestDoor::rebuild_chart_library(store, timed_library().rows);
    const std::unique_ptr<OwnReader> reader = store.open_own_reader();

    const std::vector<ChartLibraryEntry> want_list = store.list_chart_library(0, -1);
    const std::vector<ChartLibraryEntry> want_copies =
        store.list_chart_library_copies(timed_library().twice);
    const ChartIndex want_index = store.chart_index();
    REQUIRE(want_copies.size() == 2);
    check_same_list(reader->reads().list_chart_library(0, -1), want_list);
    check_same_list(reader->reads().list_chart_library_copies(timed_library().twice), want_copies);
    check_same_index(reader->reads().chart_index(), want_index);
    CHECK(reader->reads().chart_library_count() == store.chart_library_count());

    // Under a hold the same reads give the same rows.
    const OwnReader::Hold hold = reader->hold();
    check_same_list(reader->reads().list_chart_library(0, -1), want_list);
    check_same_list(reader->reads().list_chart_library_copies(timed_library().twice), want_copies);
    check_same_index(reader->reads().chart_index(), want_index);
}
