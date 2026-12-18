// Tests that the chart hash (store::ChartHash) and the file fingerprint
// (store::ChartFingerprint) reach the database as the same text the store
// always wrote. Each is written through the store and read back with plain
// SQL, and written with plain SQL and read back through the store; the text
// is the same both ways. A Stage Tour song's id keeps its capitals, because
// the game's package matches it exactly.

#include "doctest.h"

#include <cstdio>
#include <string>
#include <vector>

#include "db_file_util.h"  // exec_on_file, scalar_on_file
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"
#include "store/record_store.h"
#include "store_fixtures.h"  // at4, fixture
#include "temp_util.h"

using namespace hydra;
using namespace hydra::store;

using hydra::test::at4;
using hydra::test::exec_on_file;
using hydra::test::scalar_on_file;

namespace {

// A Stage Tour song id with capitals in it. Made up for this test: the store
// keeps whatever text it is given, so any id with a capital shows a lowering.
const char* const kStageTourId = "StageTour_SongAb12";
// A hex digest, as app::song_id_read writes a chart file's hash. Made up for
// this test, in the lowercase hex song_id_read gives.
const char* const kDigestHex = "0123456789abcdef0123456789abcdef";
// A fingerprint's text. Made up for this test: the store keeps the text
// app::sig_of builds without reading it, so its shape does not matter here.
const char* const kFingerprintText = "4096:1700000000|512:1700000001";

// One library row for `id` with fingerprint `sig`, filled by position as the
// store tests' fixtures fill theirs.
ChartLibraryEntry library_row_for(const ChartHash& id, const ChartFingerprint& sig) {
    return ChartLibraryEntry{id, "Title", "Artist", "Charter",
                             "C:/songs/hash_store/notes.chart", "C:/songs", sig};
}

// How many rows of `table` hold exactly `text` in `column`. SQLite's = on text
// compares byte for byte, so a lowered or changed text does not count.
int64_t rows_holding(const std::string& path, const char* table, const char* column,
                     const std::string& text) {
    return scalar_on_file(path, std::string("SELECT COUNT(*) FROM ") + table + " WHERE " +
                                    column + " = '" + text + "'");
}

}  // namespace

TEST_CASE("a chart hash and a fingerprint written through the store read back as the same text") {
    const std::string path = testtemp::temp_path("chart_hash_store_write", ".db");
    std::remove(path.c_str());
    const ChartHash stage_tour = ChartHash::from_stage_tour_id(kStageTourId);
    const ChartHash digest = ChartHash::from_digest_hex(kDigestHex);
    const ChartFingerprint sig = ChartFingerprint::from_text(kFingerprintText);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        ChartLibraryEntry other = library_row_for(digest, sig);
        other.notespath = "C:/songs/hash_store_other/notes.chart";
        RecordStoreTestDoor::rebuild_chart_library(store,
                                                   {library_row_for(stage_tour, sig), other});
        store.save(prepare_record(stage_tour, at4(), hydra::test::fixture().record));
    }
    CHECK(rows_holding(path, "charts", "md5", kStageTourId) == 1);
    CHECK(rows_holding(path, "charts", "md5", kDigestHex) == 1);
    CHECK(rows_holding(path, "charts", "sig", kFingerprintText) == 2);
    CHECK(rows_holding(path, "records", "song_id", kStageTourId) == 1);
    // The capitals were kept: no row holds the id lowered.
    CHECK(rows_holding(path, "charts", "md5", "stagetour_songab12") == 0);
    CHECK(rows_holding(path, "records", "song_id", "stagetour_songab12") == 0);
    std::remove(path.c_str());
}

TEST_CASE("a chart hash and a fingerprint written with plain SQL read back through the store unchanged") {
    const std::string path = testtemp::temp_path("chart_hash_store_read", ".db");
    std::remove(path.c_str());
    const ChartHash first = ChartHash::from_digest_hex(kDigestHex);
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        RecordStoreTestDoor::rebuild_chart_library(
            store, {library_row_for(first, ChartFingerprint::from_text(kFingerprintText))});
        store.save(prepare_record(first, at4(), hydra::test::fixture().record));
    }
    // The test's own connection writes the Stage Tour id and a new
    // fingerprint text over the row and its record.
    const std::string new_sig = "8192:1700000002";
    const std::string sql = std::string("UPDATE charts SET md5 = '") + kStageTourId +
                            "', sig = '" + new_sig + "';"
                            "UPDATE records SET song_id = '" + kStageTourId + "';"
                            "UPDATE record_paths SET song_id = '" + kStageTourId + "';";
    exec_on_file(path, sql.c_str());
    {
        RecordStore store = RecordStoreTestDoor::open(path);
        const ChartHash stored = ChartHash::from_stored_text(kStageTourId);
        const std::vector<ChartLibraryEntry> copies = store.list_chart_library_copies(stored);
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].md5.text() == kStageTourId);
        CHECK(copies[0].md5 == ChartHash::from_stage_tour_id(kStageTourId));
        CHECK(copies[0].sig.stored_text() == new_sig);
        CHECK(sig_can_show_unchanged(copies[0].sig));
        const RecordLookup found = store.lookup_one(stored, at4());
        CHECK(found.status == RecordStatus::Ready);
        CHECK(found.record.song_id.text() == kStageTourId);
        // The old id is gone, and the lowered id was never there.
        CHECK(store.list_chart_library_copies(first).empty());
        CHECK(store.list_chart_library_copies(ChartHash::from_stored_text("stagetour_songab12"))
                  .empty());
    }
    std::remove(path.c_str());
}
