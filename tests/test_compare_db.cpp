// hydra_compare_db's comparison (tools/compare_db) on real database files:
// the record-layout files real hydra_batch runs wrote (testdata/replay/
// compare_db/README.md says how) and the v1.8.4 files a real release wrote
// (testdata/store/README.md). Those files' charts tables are empty, so the
// naming-copy case saves a real scan of a corpus chart and a copy of it
// through the store. Each expected count is worked out here by
// reading both files row by row with plain SELECTs and matching the rows in
// C++, never by running the tool's own SQL again.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <sqlite3.h>

#include "app/analysis.h"  // discover_charts, save_scan_as_library
#include "compare_db/db_compare.h"
#include "compare_db/key_rules.h"
#include "compare_db/summary_only.h"
#include "core/winstr.h"
#include "corpus_fixtures.h"  // scanned_copy
#include "corpus_util.h"
#include "parse/chart_files.h"  // find_song_ini
#include "store/chart_index.h"
#include "store/record_store.h"
#include "db_file_util.h"
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "temp_util.h"
#include "testdata_dirs.h"

namespace {

// ---- reading a file with plain SQL ----------------------------------------

// One file's rows of one query: the result columns' names, then each row as
// column name to value. A value carries its storage type, so an integer 1 and
// a text "1" never read as the same value.
struct TableRows {
    std::vector<std::string> names;
    std::vector<std::map<std::string, std::string>> rows;
};

std::string value_text(sqlite3_stmt* s, int column) {
    switch (sqlite3_column_type(s, column)) {
        case SQLITE_NULL:
            return "null";
        case SQLITE_INTEGER:
            return "int:" + std::to_string(sqlite3_column_int64(s, column));
        case SQLITE_FLOAT: {
            std::ostringstream out;
            out.precision(17);
            out << sqlite3_column_double(s, column);
            return "real:" + out.str();
        }
        case SQLITE_BLOB: {
            const auto* bytes = static_cast<const char*>(sqlite3_column_blob(s, column));
            return "blob:" + std::string(bytes ? bytes : "", static_cast<size_t>(sqlite3_column_bytes(s, column)));
        }
        default: {
            const auto* t = reinterpret_cast<const char*>(sqlite3_column_text(s, column));
            return "text:" + std::string(t ? t : "");
        }
    }
}

// Runs `sql` on the file at `path`, opened read-only so the test's own reads
// never write beside a checked-in file.
TableRows read_rows(const std::string& path, const std::string& sql) {
    CAPTURE(path);
    CAPTURE(sql);
    sqlite3* db = nullptr;
    const std::string open_path = hydra::wide_to_utf8(hydra::win32_path(path));
    REQUIRE(sqlite3_open_v2(open_path.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK);
    sqlite3_stmt* s = nullptr;
    const int prepared = sqlite3_prepare_v2(db, sql.c_str(), -1, &s, nullptr);
    const std::string error = sqlite3_errmsg(db);
    INFO(error);
    if (prepared != SQLITE_OK) sqlite3_close(db);
    REQUIRE(prepared == SQLITE_OK);
    TableRows out;
    for (int c = 0; c < sqlite3_column_count(s); ++c) out.names.push_back(sqlite3_column_name(s, c));
    int rc = SQLITE_ROW;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
        std::map<std::string, std::string> row;
        for (int c = 0; c < sqlite3_column_count(s); ++c) row[out.names[static_cast<size_t>(c)]] = value_text(s, c);
        out.rows.push_back(std::move(row));
    }
    sqlite3_finalize(s);
    sqlite3_close(db);
    REQUIRE(rc == SQLITE_DONE);
    return out;
}

// The one integer `sql` yields on the file at `path`.
int64_t integer_on(const std::string& path, const std::string& sql) {
    const TableRows r = read_rows(path, sql);
    REQUIRE(r.rows.size() == 1);
    REQUIRE(r.names.size() == 1);
    // value_text writes the storage type, a colon, then the value.
    const std::string v = r.rows[0].at(r.names[0]);
    return std::stoll(v.substr(v.find(':') + 1));
}

// The table names a file holds, SQLite's own bookkeeping tables left out.
std::set<std::string> tables_of(const std::string& path) {
    std::set<std::string> names;
    for (const auto& row :
         read_rows(path, "SELECT name FROM sqlite_master WHERE type = 'table' AND substr(name, 1, 7) <> 'sqlite_'").rows)
        names.insert(row.at("name").substr(5));
    return names;
}

// ---- the expected counts ---------------------------------------------------

// How many rows two files' rows make between them, and how many of those are
// not the same in both, when a row is named by `key` and compared on every
// other column but `left_out`.
struct Expected {
    int64_t compared = 0;
    int64_t differ = 0;
};

std::map<std::string, std::string> values_by_key(const TableRows& rows, const std::vector<std::string>& key,
                                          const std::set<std::string>& left_out) {
    std::map<std::string, std::string> out;
    for (const auto& row : rows.rows) {
        std::string k, v;
        for (const std::string& c : key) k += row.at(c) + '\x1f';
        for (const auto& [name, value] : row)
            if (!left_out.count(name)) v += name + '=' + value + '\x1f';
        // Each key names one row in each file, or the counts mean nothing.
        CHECK(out.emplace(k, v).second);
    }
    return out;
}

Expected expected_counts(const TableRows& a, const TableRows& b, const std::vector<std::string>& key,
                         const std::set<std::string>& left_out = {}) {
    const auto ka = values_by_key(a, key, left_out);
    const auto kb = values_by_key(b, key, left_out);
    Expected e;
    std::set<std::string> all;
    for (const auto& entry : ka) all.insert(entry.first);
    for (const auto& entry : kb) all.insert(entry.first);
    e.compared = static_cast<int64_t>(all.size());
    for (const std::string& k : all) {
        const auto ia = ka.find(k);
        const auto ib = kb.find(k);
        if (ia == ka.end() || ib == kb.end() || ia->second != ib->second) ++e.differ;
    }
    return e;
}

// The columns of `table` in the file at `path`.
std::vector<std::string> columns_of(const std::string& path, const std::string& table) {
    return read_rows(path, "SELECT * FROM " + table + " LIMIT 0").names;
}

// A record table's rows, each beside the profile it is filed under, so a row
// is named by its profile's own settings rather than the number one file gave
// that profile. `own_key` is the record table's key less profile_id. The
// profile columns come from the file, so every setting a profile holds is in
// the key.
struct RecordRead {
    TableRows rows;
    std::vector<std::string> key;
};

RecordRead record_rows(const std::string& path, const std::string& table, const std::vector<std::string>& own_key) {
    RecordRead out;
    out.rows = read_rows(path, "SELECT t.*, p.* FROM " + table + " AS t JOIN profiles AS p ON p.id = t.profile_id");
    out.key = own_key;
    for (const std::string& c : columns_of(path, "profiles"))
        if (c != "id") out.key.push_back(c);
    return out;
}

// The numbers each file hands out for itself: never compared.
const std::set<std::string> kProfileNumbers = {"id", "profile_id"};

// The record tables, each with its key less profile_id.
struct RecordTable {
    const char* table;
    std::vector<std::string> own_key;
};
const RecordTable kRecordTables[] = {{"records", {"song_id"}}, {"record_paths", {"song_id", "rank"}}};

// ---- the files ------------------------------------------------------------

std::string record_file(const char* name) { return corpus::testdata_root() + "/replay/compare_db/" + name; }
std::string store_file(const char* name) { return corpus::testdata_root() + "/store/" + name; }

// A scratch copy of a checked-in file, so a comparison of a file with itself
// reads two files.
testtemp::ScopedFile scratch_copy(const std::string& source) {
    CAPTURE(source);
    REQUIRE(std::filesystem::exists(hydra::os_path(source)));
    testtemp::ScopedFile copy("compare_db", ".db");
    std::filesystem::copy_file(hydra::os_path(source), hydra::os_path(copy.path));
    return copy;
}

// What the tool found in one table, matching rows as it does by default.
compare_db::TableResult keyed_result(const std::string& a, const std::string& b, const std::string& table) {
    const compare_db::FilePair pair(a, b);
    return compare_db::compare_table(pair, compare_db::keyed_spec(pair, table), compare_db::kKeysShown);
}

// The report's line for `table`, or empty when it has none.
std::string report_line(const std::string& report, const std::string& table) {
    std::istringstream in(report);
    for (std::string line; std::getline(in, line);)
        if (line.rfind(table + ": ", 0) == 0) return line;
    return {};
}

std::string count_line(const std::string& table, const Expected& e) {
    return table + ": " + std::to_string(e.compared) + " rows compared, " + std::to_string(e.differ) + " differ";
}

const char* const kRecordFiles[] = {"profiles-default-only.db", "profiles-default-first.db",
                                    "profiles-legacy-first.db"};

// Saves `items` as the library of a new store file at `path`, in the items'
// order, and gives the notes path of the row the store's own chart index
// (ChartIndex::naming) says names chart `md5`. The file is then put in
// rollback-journal mode, as the checked-in files are, so the tool's read-only
// open reads it without a WAL file beside it.
std::string save_library(const std::string& path, const std::vector<hydra::app::ScanItem>& items,
                         const hydra::store::ChartHash& md5) {
    std::string naming;
    {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path);
        REQUIRE_FALSE(hydra::app::save_scan_as_library(store, items).has_value());
        const hydra::store::ChartIndex index = store.chart_index();
        const hydra::store::ChartLibraryEntry* row = index.naming(md5);
        REQUIRE(row != nullptr);
        naming = row->notespath;
    }
    hydra::test::exec_on_file(path, "PRAGMA journal_mode=DELETE");
    return naming;
}

}  // namespace

TEST_CASE("compare_db: a real file compared with a copy of itself differs in no table") {
    std::vector<std::string> files;
    for (const char* f : kRecordFiles) files.push_back(record_file(f));
    files.push_back(store_file("v1.8.4-schema2.db"));
    for (const std::string& file : files) {
        CAPTURE(file);
        const testtemp::ScopedFile copy = scratch_copy(file);
        std::ostringstream report;
        CHECK(compare_db::compare_files(file, copy.path, report, compare_db::keyed_spec));
        for (const std::string& table : tables_of(file)) {
            CAPTURE(table);
            const compare_db::TableResult r = keyed_result(file, copy.path, table);
            CHECK_FALSE(r.differs());
            CHECK(r.rows_differ == 0);
            CHECK(r.differing_keys.empty());
            // Every row is its own key or carries a unique key, so each
            // distinct row is one compared row.
            CHECK(r.rows_compared == integer_on(file, "SELECT count(*) FROM (SELECT DISTINCT * FROM " + table + ")"));
        }
    }
}

TEST_CASE("compare_db: two files that number the same profiles the other way round hold the same rows") {
    const std::string a = record_file("profiles-default-first.db");
    const std::string b = record_file("profiles-legacy-first.db");
    // The premise: each file gave the legacy-fills profile its own number.
    const std::string legacy_id = "SELECT id FROM profiles WHERE legacy_fills = 1";
    REQUIRE(integer_on(a, legacy_id) != integer_on(b, legacy_id));

    std::ostringstream report;
    CHECK(compare_db::compare_files(a, b, report, compare_db::keyed_spec));
    INFO(report.str());
    for (const RecordTable& t : kRecordTables) {
        CAPTURE(t.table);
        const RecordRead ra = record_rows(a, t.table, t.own_key);
        const RecordRead rb = record_rows(b, t.table, t.own_key);
        const Expected e = expected_counts(ra.rows, rb.rows, ra.key, kProfileNumbers);
        CHECK(e.differ == 0);
        CHECK(report_line(report.str(), t.table) == count_line(t.table, e));
    }

    // Compared on the numbers as stored, the profiles do differ: the
    // matching above is what leaves each file's own numbering out.
    const compare_db::FilePair pair(a, b);
    const compare_db::TableResult raw =
        compare_db::compare_table(pair, compare_db::default_spec(pair, "profiles"), compare_db::kKeysShown);
    const Expected by_id = expected_counts(read_rows(a, "SELECT * FROM profiles"),
                                           read_rows(b, "SELECT * FROM profiles"), {"id"});
    REQUIRE(by_id.differ > 0);
    CHECK(raw.rows_compared == by_id.compared);
    CHECK(raw.rows_differ == by_id.differ);
}

TEST_CASE("compare_db: the records of a profile only one file holds are each reported") {
    const std::string a = record_file("profiles-default-only.db");
    const std::string b = record_file("profiles-default-first.db");
    const std::string legacy_profiles = "SELECT count(*) FROM profiles WHERE legacy_fills = 1";
    REQUIRE(integer_on(a, legacy_profiles) == 0);
    REQUIRE(integer_on(b, legacy_profiles) > 0);

    std::ostringstream report;
    CHECK_FALSE(compare_db::compare_files(a, b, report, compare_db::keyed_spec));
    INFO(report.str());

    std::vector<std::string> profile_key;
    for (const std::string& c : columns_of(a, "profiles"))
        if (c != "id") profile_key.push_back(c);
    const Expected profiles = expected_counts(read_rows(a, "SELECT * FROM profiles"),
                                              read_rows(b, "SELECT * FROM profiles"), profile_key, kProfileNumbers);
    REQUIRE(profiles.differ > 0);
    CHECK(report_line(report.str(), "profiles") == count_line("profiles", profiles));

    for (const RecordTable& t : kRecordTables) {
        CAPTURE(t.table);
        const RecordRead ra = record_rows(a, t.table, t.own_key);
        const RecordRead rb = record_rows(b, t.table, t.own_key);
        const Expected e = expected_counts(ra.rows, rb.rows, ra.key, kProfileNumbers);
        CHECK(e.differ > 0);
        CHECK(report_line(report.str(), t.table) == count_line(t.table, e));

        // Each key the report names is a row under the profile only file B
        // holds, named by its settings, not by a number.
        const compare_db::TableResult r = keyed_result(a, b, t.table);
        CHECK(r.differing_keys.size() == std::min<size_t>(compare_db::kKeysShown, static_cast<size_t>(e.differ)));
        for (const std::string& k : r.differing_keys) {
            CAPTURE(k);
            CHECK(k.find("song_id=") != std::string::npos);
            CHECK(k.find("profile_id.legacy_fills=1") != std::string::npos);
            CHECK(k.find("profile_id=") == std::string::npos);
        }
    }
}

TEST_CASE("compare_db: --summary-only compares the kept tables of two v1.8.4 files and names the rest") {
    const std::string a = store_file("v1.8.4-schema2.db");
    const std::string b = store_file("v1.8.4-schema2-legacy-fills.db");
    std::ostringstream report;
    CHECK_FALSE(compare_db::compare_summary(a, b, report));
    INFO(report.str());

    // Every table either file holds is named once: on the skipped line when
    // the summary-only store does not keep it, on its own line when it does.
    std::set<std::string> all = tables_of(a);
    for (const std::string& t : tables_of(b)) all.insert(t);
    // report_line finds a line by its label, as it finds a table's line.
    const std::string skipped_label = "skipped tables";
    const std::string skipped_line = report_line(report.str(), skipped_label);
    REQUIRE_FALSE(skipped_line.empty());
    std::set<std::string> skipped;
    {
        std::istringstream names(skipped_line.substr(skipped_label.size() + 2));
        for (std::string name; std::getline(names, name, ',');) {
            if (!name.empty() && name[0] == ' ') name.erase(0, 1);
            if (name != "none") skipped.insert(name);
        }
    }
    const auto& kept = compare_db::summary_tables();
    for (const std::string& t : all) {
        CAPTURE(t);
        const bool is_kept = std::find(kept.begin(), kept.end(), t) != kept.end();
        CHECK(skipped.count(t) == (is_kept ? 0u : 1u));
        CHECK(report_line(report.str(), t).empty() == !is_kept);
    }
    REQUIRE(std::find(kept.begin(), kept.end(), "results") != kept.end());

    // The results rows are matched by chart, each file's own result_id and
    // the left-out detail columns aside; the premise is one row per chart.
    REQUIRE(integer_on(a, "SELECT count(*) - count(DISTINCT hyhash) FROM results") == 0);
    REQUIRE(integer_on(b, "SELECT count(*) - count(DISTINCT hyhash) FROM results") == 0);
    std::set<std::string> left_out = {"result_id"};
    for (const compare_db::LeftOutColumn& c : compare_db::summary_left_out_columns())
        if (std::string(c.table) == "results") left_out.insert(c.column);
    const Expected results = expected_counts(read_rows(a, "SELECT * FROM results"),
                                             read_rows(b, "SELECT * FROM results"), {"hyhash"}, left_out);
    REQUIRE(results.differ > 0);
    CHECK(report_line(report.str(), "results") == count_line("results", results));
}

TEST_CASE("compare_db: --summary-only finds a real record file the same as a copy of itself") {
    for (const char* f : kRecordFiles) {
        const std::string file = record_file(f);
        CAPTURE(file);
        const testtemp::ScopedFile copy = scratch_copy(file);
        std::ostringstream report;
        CHECK(compare_db::compare_summary(file, copy.path, report));
    }
}

// A real scan: one corpus song folder, plus a scratch folder holding a second
// copy of its chart, so the library lists one chart twice. File A saves the
// scan's rows as found; file B saves the same rows with the chart's two copies
// the other way round. Both files hold the same charts rows, so the whole-row
// comparison finds them alike, yet the store names the chart by a different
// copy in each.
TEST_CASE("compare_db: two libraries with the same rows that name a chart by different copies differ") {
    // A chart with a song.ini, so its copy is a whole song folder the scan
    // reads as it reads the original.
    std::string chart;
    for (const std::string& p : corpus::chart_paths())
        if (!hydra::find_song_ini(hydra::parent_folder(p)).empty()) {
            chart = p;
            break;
        }
    REQUIRE_FALSE(chart.empty());
    const std::string copy_tag = "compare_db_naming_copy";
    // Emptied first: a crashed run may have left its copy behind.
    testtemp::remove_dir(testtemp::temp_dir(copy_tag));
    const hydra::store::ChartLibraryEntry copy = corpus::scanned_copy(chart, copy_tag, "unused");
    auto [items, errors] = hydra::app::discover_charts({hydra::parent_folder(chart), copy.rootfolder});
    testtemp::remove_dir(copy.rootfolder);
    REQUIRE(errors.empty());

    // The chart's rows in scan order, and which charts the scan found more
    // than once.
    std::vector<size_t> copies;
    std::map<hydra::store::ChartHash, int> rows_of;
    for (size_t i = 0; i < items.size(); ++i) {
        ++rows_of[items[i].md5];
        if (items[i].md5 == copy.md5) copies.push_back(i);
    }
    REQUIRE(copies.size() == 2);
    REQUIRE(items[copies[0]].notespath != items[copies[1]].notespath);
    int64_t charts_with_copies = 0;
    for (const auto& [md5, n] : rows_of)
        if (n > 1) ++charts_with_copies;

    std::vector<hydra::app::ScanItem> swapped = items;
    std::swap(swapped[copies[0]], swapped[copies[1]]);
    const testtemp::ScopedFile a("compare_db_naming_a", ".db");
    const testtemp::ScopedFile b("compare_db_naming_b", ".db");
    // The premise, from the store's own owner: each file names the chart by
    // the copy that comes first in its rows.
    REQUIRE(save_library(a.path, items, copy.md5) == items[copies[0]].notespath);
    REQUIRE(save_library(b.path, swapped, copy.md5) == items[copies[1]].notespath);

    // The charts rows themselves are the same in both files.
    const Expected rows = expected_counts(read_rows(a.path, "SELECT * FROM charts"),
                                          read_rows(b.path, "SELECT * FROM charts"), columns_of(a.path, "charts"));
    REQUIRE(rows.differ == 0);

    const compare_db::TableResult r = keyed_result(a.path, b.path, "charts");
    CHECK(r.rows_compared == rows.compared);
    CHECK(r.rows_differ == 0);
    CHECK(r.naming_compared == charts_with_copies);
    CHECK(r.naming_differ == 1);
    REQUIRE(r.naming_differing_keys.size() == 1);
    CHECK(r.naming_differing_keys[0].find(copy.md5.text()) != std::string::npos);
    CHECK(r.differs());

    // The report names the chart, and counts the files as different, with
    // and without --summary-only.
    for (const bool summary : {false, true}) {
        CAPTURE(summary);
        std::ostringstream report;
        const bool same = summary ? compare_db::compare_summary(a.path, b.path, report)
                                  : compare_db::compare_files(a.path, b.path, report, compare_db::keyed_spec);
        INFO(report.str());
        CHECK_FALSE(same);
        CHECK(report_line(report.str(), "charts") == count_line("charts", rows));
        CHECK(report.str().find("  naming copy differs: " + r.naming_differing_keys[0] + "\n") != std::string::npos);
    }

    // A file compared with a copy of itself names every chart the same way.
    const testtemp::ScopedFile a_again = scratch_copy(a.path);
    const compare_db::TableResult same = keyed_result(a.path, a_again.path, "charts");
    CHECK(same.naming_compared == charts_with_copies);
    CHECK(same.naming_differ == 0);
    CHECK(same.naming_differing_keys.empty());
    CHECK_FALSE(same.differs());
}

TEST_CASE("compare_db: a missing or unreadable file is an error, never a verdict") {
    const std::string real = record_file("profiles-default-only.db");
    const testtemp::ScopedFile missing("compare_db_missing", ".db");
    REQUIRE_FALSE(std::filesystem::exists(hydra::os_path(missing.path)));
    std::ostringstream report;
    CHECK_THROWS_AS(compare_db::compare_files(missing.path, real, report), compare_db::CompareError);
    CHECK_THROWS_AS(compare_db::compare_files(real, missing.path, report), compare_db::CompareError);
    CHECK_THROWS_AS(compare_db::compare_summary(real, missing.path, report), compare_db::CompareError);
    // A read-only open never creates the file it was pointed at.
    CHECK_FALSE(std::filesystem::exists(hydra::os_path(missing.path)));

    const testtemp::ScopedFile junk("compare_db_junk", ".db");
    hydra::test::write_junk_db(junk.path);
    CHECK_THROWS_AS(compare_db::compare_files(junk.path, real, report), compare_db::CompareError);
    CHECK_THROWS_AS(compare_db::compare_files(real, junk.path, report), compare_db::CompareError);
}

TEST_CASE("compare_db: a comparison leaves both files' bytes as they were and writes nothing beside them") {
    const std::string a = record_file("profiles-default-only.db");
    const std::string b = record_file("profiles-default-first.db");
    const std::string a_before = corpus::read_bytes(a);
    const std::string b_before = corpus::read_bytes(b);
    std::ostringstream report;
    compare_db::compare_files(a, b, report, compare_db::keyed_spec);
    compare_db::compare_summary(a, b, report);
    CHECK(corpus::read_bytes(a) == a_before);
    CHECK(corpus::read_bytes(b) == b_before);
    for (const std::string& file : {a, b})
        for (const char* side : {"-journal", "-wal", "-shm"}) {
            CAPTURE(file + side);
            CHECK_FALSE(std::filesystem::exists(hydra::os_path(file + side)));
        }
}
