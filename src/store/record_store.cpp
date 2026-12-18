#include "store/record_store.h"

#include <sqlite3.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdlib>
#include <exception>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string_view>
#include <thread>

#include "core/error_kind.h"
#include "core/little_endian.h"
#include "core/stars.h"
#include "core/winstr.h"
#include "search/graph.h"  // fill_rule_name, legacy_fills_for
#include "store/chart_index.h"
#include "store/stored_versions.h"
#include "store/upgrade_files.h"

namespace hydra::store {

// Stmt (record_store.h): every query site finalizes even on an early throw.
Stmt::Stmt(Stmt&& other) noexcept : p(other.p) { other.p = nullptr; }
Stmt& Stmt::operator=(Stmt&& other) noexcept {
    if (this != &other) {
        if (p) sqlite3_finalize(p);
        p = other.p;
        other.p = nullptr;
    }
    return *this;
}
Stmt::~Stmt() {
    if (p) sqlite3_finalize(p);
}

namespace {

// Compiles a statement. A read that fails to compile is a failed read, and a
// write a failed write (D73), so each call site says which it is through
// prepare_read or prepare_write. SQLite's own sqlite3_stmt_readonly checks
// that word: a site that names the wrong one is a bug in this file.
Stmt prepare_as(sqlite3* db, const char* sql, bool read) {
    Stmt s;
    if (sqlite3_prepare_v2(db, sql, -1, &s.p, nullptr) != SQLITE_OK)
        throw KindedError(read ? ErrorKind::DatabaseRead : ErrorKind::DatabaseWrite,
                          std::string("prepare failed: ") + sqlite3_errmsg(db) + " (" + sql + ")");
    if ((sqlite3_stmt_readonly(s) != 0) != read)
        throw std::logic_error(std::string(read ? "a write" : "a read") +
                               " was prepared as the other kind: " + sql);
    return s;
}

}  // namespace

Stmt prepare_read(sqlite3* db, const char* sql) { return prepare_as(db, sql, true); }
Stmt prepare_write(sqlite3* db, const char* sql) { return prepare_as(db, sql, false); }

namespace {

// A statement borrowed from a connection's cache (StoreConnection::stmt_cache). At
// scope end it is reset and its bindings cleared, so no cursor stays open and
// no value carries into its next use; the cache keeps it compiled.
struct CachedStmt {
    sqlite3_stmt* p = nullptr;
    explicit CachedStmt(sqlite3_stmt* p_) : p(p_) {}
    CachedStmt(const CachedStmt&) = delete;
    CachedStmt& operator=(const CachedStmt&) = delete;
    ~CachedStmt() {
        sqlite3_reset(p);
        sqlite3_clear_bindings(p);
    }
    operator sqlite3_stmt*() const { return p; }
};

// The cached statement for `sql`, compiled through prepare_as the first time
// this connection runs it. use_read and use_write say which kind it is, as
// prepare_read and prepare_write do.
using StmtCache = std::unordered_map<std::string, sqlite3_stmt*>;
CachedStmt use_stmt(sqlite3* db, StmtCache& cache, const std::string& sql, bool read) {
    auto it = cache.find(sql);
    if (it == cache.end()) {
        Stmt s = prepare_as(db, sql.c_str(), read);
        it = cache.emplace(sql, s.p).first;
        s.p = nullptr;
    }
    return CachedStmt(it->second);
}
CachedStmt use_read(sqlite3* db, StmtCache& cache, const std::string& sql) {
    return use_stmt(db, cache, sql, true);
}
CachedStmt use_write(sqlite3* db, StmtCache& cache, const std::string& sql) {
    return use_stmt(db, cache, sql, false);
}

}  // namespace

// Steps a read. True: a row is ready. False: the query has finished. Any
// other answer throws, so a failed read never passes for an empty one (D73).
bool step_row(sqlite3_stmt* s) {
    const int rc = sqlite3_step(s);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw KindedError(ErrorKind::DatabaseRead, std::string("reading the database failed: ") +
                                                   sqlite3_errmsg(sqlite3_db_handle(s)));
}

// Steps a write to its end. `what` names the write in the raw text: "<what>
// failed: <sqlite's message>".
void step_done(sqlite3_stmt* s, const std::string& what) {
    if (sqlite3_step(s) != SQLITE_DONE)
        throw KindedError(ErrorKind::DatabaseWrite,
                          what + " failed: " + sqlite3_errmsg(sqlite3_db_handle(s)));
}

void bind_text(sqlite3_stmt* s, int i, const std::string& v) {
    sqlite3_bind_text(s, i, v.data(), static_cast<int>(v.size()), SQLITE_TRANSIENT);
}
void bind_blob(sqlite3_stmt* s, int i, const std::vector<uint8_t>& v) {
    // An empty vector's data() may be null, and SQLite binds a null pointer
    // as NULL. An old file's rules_fp can be the empty blob, which must stay a
    // blob, not become NULL.
    if (v.empty()) sqlite3_bind_zeroblob(s, i, 0);
    else sqlite3_bind_blob(s, i, v.data(), static_cast<int>(v.size()), SQLITE_TRANSIENT);
}

namespace {

std::string column_text(sqlite3_stmt* s, int i) {
    const unsigned char* p = sqlite3_column_text(s, i);
    int n = sqlite3_column_bytes(s, i);
    return p ? std::string(reinterpret_cast<const char*>(p), static_cast<size_t>(n))
             : std::string();
}
std::vector<uint8_t> column_blob(sqlite3_stmt* s, int i) {
    const void* p = sqlite3_column_blob(s, i);
    int n = sqlite3_column_bytes(s, i);
    if (!p || n <= 0) return {};
    const uint8_t* b = static_cast<const uint8_t*>(p);
    return std::vector<uint8_t>(b, b + n);
}
std::optional<int64_t> column_opt_i64(sqlite3_stmt* s, int i) {
    if (sqlite3_column_type(s, i) == SQLITE_NULL) return std::nullopt;
    return sqlite3_column_int64(s, i);
}
std::optional<double> column_opt_f64(sqlite3_stmt* s, int i) {
    if (sqlite3_column_type(s, i) == SQLITE_NULL) return std::nullopt;
    return sqlite3_column_double(s, i);
}
// An optional number as SQL: NULL when empty, so column_opt_f64 reads it back.
void bind_opt_f64(sqlite3_stmt* s, int i, std::optional<double> v) {
    if (v) sqlite3_bind_double(s, i, *v);
    else sqlite3_bind_null(s, i);
}

// ---- an older file's summary columns, in its declared order ----------------

// convert_results reads an older file's results row through this.
PathSummary read_summary(sqlite3_stmt* s, int first_idx) {
    PathSummary sum;
    sum.score = column_opt_i64(s, first_idx);
    if (auto v = column_opt_i64(s, first_idx + 1)) sum.actcount = static_cast<int>(*v);
    if (auto v = column_opt_i64(s, first_idx + 2)) sum.maxskip = static_cast<int>(*v);
    sum.hardest_ms = column_opt_f64(s, first_idx + 3);
    sum.avgmult = column_opt_f64(s, first_idx + 4);
    if (auto v = column_opt_i64(s, first_idx + 5)) sum.notecount = static_cast<int>(*v);
    if (auto v = column_opt_i64(s, first_idx + 6)) sum.sqin_count = static_cast<int>(*v);
    if (auto v = column_opt_i64(s, first_idx + 7)) sum.sqout_count = static_cast<int>(*v);
    if (auto v = column_opt_i64(s, first_idx + 8)) sum.pathcount = static_cast<int>(*v);
    if (auto v = column_opt_i64(s, first_idx + 9)) sum.stars = static_cast<int>(*v);
    return sum;
}

// The lens's columns, in Lens's field order, the order bind_lens binds them.
// The profile rows and lens_match are built from this list.
constexpr const char* kLensColumnList =
    "ms_enabled, ms_value, depth_mode, depth_value, legacy_fills, efill_window_ms, speed_percent, "
    "safe_paths";

// The lens columns a file from before Safe paths holds: every one but Safe
// paths, which no file kept before add_safe_paths_column.
// add_safe_paths_column copies such a profiles table's rows through it.
constexpr const char* kLensColumnsBeforeSafePaths =
    "ms_enabled, ms_value, depth_mode, depth_value, legacy_fills, efill_window_ms, speed_percent";

// The lens columns a file from before the song speed holds: every one but the
// speed and Safe paths, which no file kept before add_speed_column.
// add_speed_column copies such a profiles table's rows through it.
constexpr const char* kLensColumnsBeforeSpeed =
    "ms_enabled, ms_value, depth_mode, depth_value, legacy_fills, efill_window_ms";

// The lens columns an older file holds: every one but the early-fill window,
// the speed and Safe paths, which no file kept before add_early_fill_column.
// convert_results reads a Convertible file's results table through it, and
// add_early_fill_column copies an older profiles table's rows through it.
constexpr const char* kLensColumnsBeforeEarlyFill =
    "ms_enabled, ms_value, depth_mode, depth_value, legacy_fills";

// Whether `list` is `head`, a comma, a space and then `tail`.
constexpr bool list_is(const char* list, const char* head, const char* tail) {
    for (; *head; ++head, ++list)
        if (*list != *head) return false;
    if (*list++ != ',' || *list++ != ' ') return false;
    for (; *tail; ++tail, ++list)
        if (*list != *tail) return false;
    return *list == '\0';
}
static_assert(list_is(kLensColumnList, kLensColumnsBeforeSafePaths, kSafePathsColumn),
              "the lens columns are the pre-Safe-paths file's seven and then Safe paths, "
              "by the name library_file.h probes for");
static_assert(list_is(kLensColumnsBeforeSafePaths, kLensColumnsBeforeSpeed, kSpeedColumn),
              "the pre-Safe-paths lens columns are the pre-speed file's six and then the song "
              "speed, by the name library_file.h probes for");
static_assert(list_is(kLensColumnsBeforeSpeed, kLensColumnsBeforeEarlyFill,
                      kEarlyFillWindowColumn),
              "the pre-speed lens columns are the older file's five and then the early-fill "
              "window, by the name library_file.h probes for");

// An older file's results summary columns, in the order read_summary reads
// them. Only convert_results reads them, to turn each row into a record.
constexpr const char* kSummaryColumnList =
    "score, actcount, maxskip, hardest_ms, avgmult, notecount, sqin_count, "
    "sqout_count, pathcount, stars";

// How many names a comma-separated column list holds.
constexpr int count_list_names(const char* list) {
    int n = 1;
    for (const char* c = list; *c; ++c)
        if (*c == ',') ++n;
    return n;
}

// read_summary walks the slots by hand, so the assert stops the build when
// the list grows and it doesn't.
static_assert(count_list_names(kSummaryColumnList) == 10,
              "read_summary walks ten slots: grow it with the list");

// bind_lens walks the lens's slots by hand, so the assert stops the build
// when kLensColumnList grows and it doesn't.
static_assert(count_list_names(kLensColumnList) == 8,
              "bind_lens binds eight slots: grow it and Lens with the list");
// convert_results reads an older file's lens by hand the same way.
static_assert(count_list_names(kLensColumnsBeforeEarlyFill) == 5,
              "convert_results reads five lens slots: grow it with the list");

// A comma-separated column list with every name written as before + name +
// after, joined by `sep`: "r.score, r.actcount, ..." or "a=? AND b=?".
std::string each_column(const char* list, const char* before, const char* after,
                        const char* sep) {
    std::string out;
    std::string_view rest = list;
    while (!rest.empty()) {
        const size_t comma = rest.find(',');
        std::string_view name = rest.substr(0, comma);
        while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
        if (!out.empty()) out += sep;
        out += before;
        out += name;
        out += after;
        rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    }
    return out;
}

// ---- the record tables (D115) ----------------------------------------------
//
// `profiles`: the settings a record is filed under, plus the results stamp
// (hyversion) and the rules fingerprint (rules_fp, rules_fp_bytes). Its lens
// columns are kLensColumnList, so lens_match and bind_lens read this table.
// `records` and `record_paths` are WITHOUT ROWID tables: each row lives inside
// its key's index, so the key is stored once (sqlite.org/withoutrowid.html).

// The two columns only a failure record fills (failure_record), as `records`
// declares them: NULL on every real record. record_tables_sql declares them
// on a new table and add_failure_columns adds them to a 2.8.0 file's, both
// from this list.
constexpr const char* kFailureColumnsSql[] = {"failure_kind TEXT", "failure_text TEXT"};

// The charts table's album column, as set_up_schema declares it on a new
// table and add_album_column adds it to an older file's.
constexpr const char* kAlbumColumnSql = "album TEXT";

// The SQL type of each kSongIniColumnList column (library_file.h), in that
// list's order: the two drum keys hold 0 or 1 and the path holds text. Each
// is NULL on a row whose entry has none.
constexpr const char* kSongIniColumnTypes[] = {"INTEGER", "INTEGER", "TEXT"};
static_assert(count_list_names(kSongIniColumnList) ==
                  static_cast<int>(sizeof(kSongIniColumnTypes) / sizeof(kSongIniColumnTypes[0])),
              "every kSongIniColumnList column has its type in kSongIniColumnTypes");

// Each kSongIniColumnList column with its type, as set_up_schema declares it
// on a new charts table and add_song_ini_columns adds it to an older file's.
std::vector<std::string> song_ini_columns_sql() {
    const std::vector<std::string> names = song_ini_column_names();
    std::vector<std::string> out;
    for (size_t i = 0; i < names.size(); ++i) out.push_back(names[i] + " " + kSongIniColumnTypes[i]);
    return out;
}

// "SET" terms that empty every kSongIniColumnList column, for an update whose
// row no longer holds what the scan read from its song.ini.
std::string song_ini_columns_cleared_sql() {
    std::string out;
    for (const std::string& name : song_ini_column_names()) {
        if (!out.empty()) out += ", ";
        out += name + " = NULL";
    }
    return out;
}

std::string record_tables_sql() {
    return std::string(
               "CREATE TABLE IF NOT EXISTS profiles ("
               "  id          INTEGER PRIMARY KEY,"
               "  chartmode   TEXT NOT NULL,"
               "  sp_cap      INTEGER NOT NULL, ") +
           each_column(kLensColumnList, "", " INTEGER NOT NULL", ", ") +
           ","
           "  hyversion   TEXT NOT NULL,"
           "  rules_fp    BLOB NOT NULL,"
           "  UNIQUE (chartmode, sp_cap, " + kLensColumnList + ", hyversion, rules_fp));"
           "CREATE TABLE IF NOT EXISTS records ("
           "  song_id     TEXT NOT NULL,"
           "  profile_id  INTEGER NOT NULL,"
           "  pathcount   INTEGER NOT NULL,"
           "  stars       INTEGER,"
           "  notecount   INTEGER NOT NULL,"
           "  " + kFailureColumnsSql[0] + ","
           "  " + kFailureColumnsSql[1] + ","
           "  PRIMARY KEY (song_id, profile_id)) WITHOUT ROWID;"
           "CREATE TABLE IF NOT EXISTS record_paths ("
           "  song_id     TEXT NOT NULL,"
           "  profile_id  INTEGER NOT NULL,"
           "  rank        INTEGER NOT NULL,"
           "  path        TEXT NOT NULL,"
           "  score       INTEGER NOT NULL,"
           "  actcount    INTEGER NOT NULL,"
           "  maxskip     INTEGER NOT NULL,"
           "  hardest_ms  REAL,"
           "  hardest_efill REAL,"
           "  avgmult     REAL NOT NULL,"
           "  sqin_count  INTEGER NOT NULL,"
           "  sqout_count INTEGER NOT NULL,"
           "  optimal     INTEGER NOT NULL,"
           "  PRIMARY KEY (song_id, profile_id, rank)) WITHOUT ROWID;";
}

// A record_paths row's own columns, in the order write_record binds them and
// read_path_row reads them (rank is bound and read on its own).
constexpr const char* kPathRowColumnList =
    "path, score, actcount, maxskip, hardest_ms, hardest_efill, avgmult, sqin_count, "
    "sqout_count, optimal";
static_assert(count_list_names(kPathRowColumnList) == 10,
              "write_record and read_path_row walk ten slots: grow them with the list");

}  // namespace

// kPathRowColumnList with every name as `a` + name.
std::string path_row_columns(const char* a) {
    return each_column(kPathRowColumnList, a, "", ", ");
}

// A path row read at `idx` onwards (kPathRowColumnList's order). Unset when
// the row's path is NULL: a LEFT JOIN found no path at that rank.
std::optional<PathRow> read_path_row(sqlite3_stmt* s, int idx, int rank) {
    if (sqlite3_column_type(s, idx) == SQLITE_NULL) return std::nullopt;
    PathRow p;
    p.rank = rank;
    p.path = column_text(s, idx);
    p.score = sqlite3_column_int64(s, idx + 1);
    p.actcount = sqlite3_column_int(s, idx + 2);
    p.maxskip = sqlite3_column_int(s, idx + 3);
    p.hardest_ms = column_opt_f64(s, idx + 4);
    p.hardest_efill = column_opt_f64(s, idx + 5);
    p.avgmult = sqlite3_column_double(s, idx + 6);
    p.sqin_count = sqlite3_column_int(s, idx + 7);
    p.sqout_count = sqlite3_column_int(s, idx + 8);
    p.optimal = sqlite3_column_int(s, idx + 9) != 0;
    return p;
}

// The column holds the on/off flag that names the rule (legacy_fills_for) as
// 1 or 0, the integers it has always held.
int fill_rule_column(FillDeadlineRule rule) {
    return legacy_fills_for(rule) ? 1 : 0;
}

std::optional<FillDeadlineRule> fill_rule_of_column(int value) {
    if (value == fill_rule_column(FillDeadlineRule::Ch10)) return FillDeadlineRule::Ch10;
    if (value == fill_rule_column(FillDeadlineRule::Ch11)) return FillDeadlineRule::Ch11;
    return std::nullopt;
}

namespace {

// A record's own columns after song_id, in the order write_record binds them
// and read_record_columns reads them.
constexpr const char* kRecordColumnList =
    "pathcount, stars, notecount, failure_kind, failure_text";
static_assert(count_list_names(kRecordColumnList) == 5,
              "write_record and read_record_columns walk five slots: grow them with the list");

// The record's own columns read at `idx` onwards (kRecordColumnList's order).
// False when the row is a failure whose kind this build cannot name
// (failure_kind_from_name): a later build wrote it, so lookup reads it as
// another build's record.
bool read_record_columns(sqlite3_stmt* s, int idx, RecordRow& r) {
    r.pathcount = sqlite3_column_int(s, idx);
    if (auto v = column_opt_i64(s, idx + 1)) r.stars = static_cast<int>(*v);
    r.notecount = sqlite3_column_int(s, idx + 2);
    if (sqlite3_column_type(s, idx + 3) == SQLITE_NULL) return true;
    r.failure_kind = failure_kind_from_name(column_text(s, idx + 3));
    r.failure_text = column_text(s, idx + 4);
    return r.failure_kind.has_value();
}

// A summary as a record: what an older file's results row holds, the best
// path's text and its summary. The best path becomes rank 1 and is optimal
// (it ties the top score by definition). A summary with no score is a record
// that kept no paths: no path rows, pathcount and notecount 0, no stars.
// convert_results files every old row through here.
RecordRow record_from_summary(std::string song_id, const std::string& bestpath,
                              const PathSummary& s) {
    RecordRow r;
    r.song_id = ChartHash::from_stored_text(std::move(song_id));
    if (!s.has_scored_best_path()) return r;
    r.pathcount = s.pathcount.value_or(0);
    r.stars = s.stars;
    r.notecount = s.notecount.value_or(0);
    PathRow best;
    best.rank = 1;
    best.path = bestpath;
    best.score = *s.score;
    best.actcount = s.actcount.value_or(0);
    best.maxskip = s.maxskip.value_or(0);
    best.hardest_ms = s.hardest_ms;
    best.avgmult = s.avgmult.value_or(0.0);
    best.sqin_count = s.sqin_count.value_or(0);
    best.sqout_count = s.sqout_count.value_or(0);
    best.optimal = true;
    r.paths.push_back(std::move(best));
    return r;
}

// SQLite refuses a statement with more than 32,766 bound values (the vendored
// 3.46's SQLITE_MAX_VARIABLE_NUMBER). lookup sends a whole library's
// hashes, so it sends them this many at a time.
constexpr size_t kHashesPerQuery = 10000;

// ---- which row answers a lookup -------------------------------------------
//
// Every lookup answers one question: "which row ran under these settings?".
// The candidates are the rows with the wanted lens at the wanted cap. A row
// with ms_enabled = -1 means "the settings are unknown". No lens has -1, so
// those rows are never candidates and read as no row at all.

// "the row at alias `a` carries exactly this lens". Eight bound parameters, in
// Lens's field order. `a` is "" or "r.".
std::string lens_match(const char* a) {
    return "(" + each_column(kLensColumnList, a, "=?", " AND ") + ")";
}
int bind_lens(sqlite3_stmt* s, int idx, const Lens& lens) {
    sqlite3_bind_int(s, idx, lens.ms_limit_on());
    sqlite3_bind_int(s, idx + 1, lens.ms_limit_value());
    sqlite3_bind_int(s, idx + 2, lens.depth_unit());
    sqlite3_bind_int(s, idx + 3, lens.depth_amount());
    sqlite3_bind_int(s, idx + 4, fill_rule_column(lens.fill_deadline_rule()));
    sqlite3_bind_int(s, idx + 5, lens.early_fill_window_ms());
    sqlite3_bind_int(s, idx + 6, lens.song_speed_percent());
    sqlite3_bind_int(s, idx + 7, lens.safe_paths_on());
    return idx + 8;
}
// "the row at alias `a` was stored at the lookup's SP cap". One bound
// parameter, bound by bind_cap. `a` is "" or "r.".
std::string cap_match(const char* a) {
    return std::string(a) + "sp_cap=?";
}
int bind_cap(sqlite3_stmt* s, int idx, const CapQuery& cap) {
    sqlite3_bind_int(s, idx, cap.exact);
    return idx + 1;
}

// A rules fingerprint as the rules_fp column holds it.
std::vector<uint8_t> rules_fp_bytes(uint64_t fingerprint) {
    std::vector<uint8_t> bytes;
    core::append_le_u64(bytes, fingerprint);
    return bytes;
}

}  // namespace

// The fingerprint a row must carry to be Ready in this process, as the
// rules_fp column holds it: rank_row's `fixed_fp`.
std::vector<uint8_t> ready_rules_fp(const core::RulesStamp& stamp) {
    return rules_fp_bytes(stamp.fixed);
}

namespace {

// The facts that decide whether a row is readable and how it places among
// the candidates for its chart and mode, and why a row that is not ready is
// Stale. rank_row is the only place they are read off a row. Whether a chart
// has a current result under some settings is lookup's answer, from its
// winner's ready() (D79).
struct Candidate {
    bool current = false;     // stamped with this build's results version
    bool same_rules = false;  // analyzed under the rules this process runs
    int64_t profile_id = 0;   // the profile row the record is filed under
    // Why a row that is not ready is Stale, for callers that explain it
    // (the song panel, the library row's tooltip). Both can be true; neither
    // is on a ready row.
    bool stale_build = false;  // another Hydra build
    bool stale_rules = false;  // analyzed under other rules
    // Readable: stamped with this results version, under these rules.
    // Anything else is Stale.
    bool ready() const { return current && same_rules; }
};

// `hyversion` and `rules_fp` are the record's profile row's columns, and
// `profile_id` its id; `fixed_fp` is rules_fp_bytes of the fingerprint this
// process runs under, and `results` the results the store holds (its results
// stamp). `kind_known` is read_record_columns' answer: a failure whose kind
// this build cannot name came from another build, whatever its stamp says.
Candidate rank_row(const std::string& hyversion, const std::vector<uint8_t>& rules_fp,
                   int64_t profile_id, const std::vector<uint8_t>& fixed_fp,
                   const StoreResults& results, bool kind_known) {
    Candidate c;
    c.current = results_stamp_is_current(results, hyversion) && kind_known;
    c.same_rules = rules_fp == fixed_fp;
    c.profile_id = profile_id;
    c.stale_build = !c.current;
    c.stale_rules = !c.same_rules;
    return c;
}

// `n` comma-separated "?" placeholders.
std::string placeholders(size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) out += i ? ", ?" : "?";
    return out;
}

// "This build can read the row at all", spelled in SQL for
// unreadable_profiles_sql, which names the rows that fail it: this results
// version. It leaves out the rules, so a row made under other rules is kept
// (D51 call 8). Negate with "NOT ", never by spelling the opposite, so the
// rule has one SQL spelling. hyversion is NOT NULL, so NOT never meets a NULL.
//
// Built from the same StampRule list is_current reads, for the `results` the
// store holds, so the two spellings cannot drift. bind_readable_params binds
// it and returns the next free index.
std::string row_readable_sql(const StoreResults& results) {
    return "(hyversion IN (" + placeholders(accepted_results_stamps(results).size()) + "))";
}

int bind_readable_params(sqlite3_stmt* s, int idx, const StoreResults& results) {
    for (const std::string& v : accepted_results_stamps(results)) bind_text(s, idx++, v);
    return idx;
}

// Does `a` beat `b`? This version before another, then these rules before
// the rest, then the later profile. A profile row is made the first time a
// record is filed under its settings, stamp and rules, so a bigger id means
// "made later". Every lookup names one exact cap and lens. A chart holds one
// record per profile, so it offers one candidate per stamp and set of rules
// it was analyzed under, and the one made under
// this build's stamp and this process's rules wins. Two candidates that tie
// on both are both Stale for the same reasons, so the id only picks which of
// two identical answers to give.
bool outranks(const Candidate& a, const Candidate& b) {
    if (a.current != b.current) return a.current;
    if (a.same_rules != b.same_rules) return a.same_rules;
    return a.profile_id > b.profile_id;
}

// Which chart a winner is picked for: one per chart and mode.
using GroupKey = std::pair<std::string, std::string>;

// The one owner of "which row wins". A lookup offers its candidate rows here
// in any order, then asks which offer won each chart and mode: lookup, for
// one chart or many. Nothing else compares two rows.
class WinnerPicker {
public:
    // Offers one candidate. Its offer index is the number of earlier offers.
    void offer(const std::string& hyhash, const std::string& chartmode,
               const Candidate& rank) {
        const size_t index = ranks_.size();
        ranks_.push_back(rank);
        auto [it, inserted] = winner_.emplace(GroupKey{hyhash, chartmode}, index);
        if (!inserted && outranks(rank, ranks_[it->second])) it->second = index;
    }
    // One flag per offer: true for each chart and mode's winner.
    std::vector<bool> winners() const {
        std::vector<bool> won(ranks_.size(), false);
        for (const auto& kv : winner_) won[kv.second] = true;
        return won;
    }
    const Candidate& rank(size_t index) const { return ranks_[index]; }

private:
    std::vector<Candidate> ranks_;
    std::map<GroupKey, size_t> winner_;  // chart+mode -> index of its best offer
};

// Every row that could answer a lookup: the wanted lens at the wanted cap.
// Which of them wins is WinnerPicker's decision and not SQL's, so there is
// deliberately no ORDER BY or LIMIT here. `a` is the table alias, "" or "r.".
// Appended after a WHERE that already has a term.
void append_candidate_filter(std::string& sql, const char* a) {
    sql += " AND " + lens_match(a);
    sql += " AND " + cap_match(a);
}
// Binds the lens's five parameters, then the cap.
int bind_candidate_filter(sqlite3_stmt* s, int idx, const CapQuery& cap, const Lens& lens) {
    idx = bind_lens(s, idx, lens);
    return bind_cap(s, idx, cap);
}

// Whether a transaction is still open on this connection. Some failures (a
// full disk, an I/O error) make sqlite roll the transaction back by itself,
// so after a failure this is the one way to ask whether it still stands.
bool transaction_open(sqlite3* db) { return !sqlite3_get_autocommit(db); }

// The file other connections can open beside `db`, or empty when it has none
// (a ":memory:" store). The store's reader and the threaded chart list read
// both ask here.
std::string shared_file_path(sqlite3* db) {
    const char* file = sqlite3_db_filename(db, "main");
    return file ? file : "";
}

// Rolls back the open transaction, if there still is one. A second ROLLBACK
// after sqlite rolled back by itself (see transaction_open) would throw over
// the error that caused it.
void rollback_if_open(sqlite3* db) {
    if (transaction_open(db)) sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
}

// The failure every save in a lost group reports, and its COMMIT too.
KindedError group_lost_error() {
    return KindedError(ErrorKind::DatabaseWrite, "the save group's transaction was rolled back");
}

}  // namespace

std::string unreadable_profiles_sql(const StoreResults& results) {
    return "SELECT id FROM profiles WHERE NOT " + row_readable_sql(results);
}

template <class F>
void RecordStore::in_transaction(F work) {
    exec("BEGIN");
    try {
        work();
        exec("COMMIT");
    } catch (...) {
        rollback_if_open(writer_.db);
        throw;
    }
}

// ---- an analysis as a record: prepare_record --------------------------------

namespace {

// One path's own facts as a path row, at `rank`, under `game`, the song's
// own game, which the analysis carries. Whether the path is optimal
// is the analysis's answer, so record_of sets it. The one place a path's
// facts are read off it.
PathRow path_row_of(const Path& path, int rank, const GameRules& game) {
    PathRow row;
    row.rank = rank;
    row.path = path.pathstring();
    row.score = path.totalscore();
    const ActivationWalk acts = path.walk_activations();
    row.actcount = static_cast<int>(acts.size());
    for (const Activation& a : acts) {
        if (a.skips() > row.maxskip) row.maxskip = a.skips();
        for (const SPSqueeze& sq : a.sqinouts) {
            if (sq.kind == SqueezeKind::SqIn) ++row.sqin_count;
            else ++row.sqout_count;
        }
        const std::optional<double> efill = a.e_difficulty();
        if (efill && (!row.hardest_efill || *efill > *row.hardest_efill))
            row.hardest_efill = efill;
    }
    // The engine's own figure, sign included; shown_timing turns it into what
    // a screen shows.
    row.hardest_ms = engine_hardest_ms(path);
    row.avgmult = path.avg_mult(game);
    return row;
}

}  // namespace

// The record an analysis becomes: its kept paths in all_paths()'s order,
// which is best first (rank 1 is best_path()), at most kPathsPerRecord of
// them. Every path of one analysis carries the same note count, so the
// record keeps rank 1's once.
RecordRow record_of(ChartHash song_id, const HydraRecord& analysis) {
    RecordRow r;
    r.song_id = std::move(song_id);
    const std::vector<const Path*> paths = analysis.all_paths();
    // Every kept path, roots and variants: the count the Paths tab shows.
    r.pathcount = static_cast<int>(paths.size());
    if (paths.empty()) return r;
    // Counted under the song's own game, which the analysis carries.
    r.stars = path_stars(*paths.front(), *analysis.game_rules);
    r.notecount = paths.front()->notecount;
    const size_t kept = std::min(paths.size(), static_cast<size_t>(kPathsPerRecord));
    for (size_t i = 0; i < kept; ++i) {
        PathRow row = path_row_of(*paths[i], static_cast<int>(i + 1), *analysis.game_rules);
        row.optimal = analysis.is_optimal(*paths[i]);
        r.paths.push_back(std::move(row));
    }
    return r;
}

namespace {

// Throws std::invalid_argument when `profile` is not what `analysis` ran
// under: its cap, its ms limit, its Safe paths setting, its fill rule, its
// early-fill window or its song speed. Each mismatch would file the analysis under settings it doesn't
// belong to. `who` starts the message.
void check_profile_fits(const Profile& profile, const HydraRecord& record, const char* who) {
    const std::string w = std::string(who) + ": ";
    if (!record.sp_cap) throw std::invalid_argument(w + "record carries no sp_cap");
    const Lens& lens = profile.lens_part();
    if (profile.cap_query().exact != *record.sp_cap)
        throw std::invalid_argument(w + "key asks for sp_cap " +
                                    std::to_string(profile.cap_query().exact) +
                                    " but the record was analyzed at " +
                                    std::to_string(*record.sp_cap));
    // Both sides come from the same int (Settings::mslimit_value, widened to
    // the engine's double), so an exact comparison is the right one.
    if (lens.ms_limit_on() == 1 &&
        (!record.ms_limit || *record.ms_limit != static_cast<double>(lens.ms_limit_value())))
        throw std::invalid_argument(
            w + "key asks for an ms limit of " + std::to_string(lens.ms_limit_value()) +
            " but the record was analyzed " +
            (record.ms_limit ? "at " + std::to_string(*record.ms_limit) : "without one"));
    // And the other way: a record searched with a limit never files under a
    // lens that has the limit off (finding 130).
    if (lens.ms_limit_on() == 0 && record.ms_limit)
        throw std::invalid_argument(w + "key asks for no ms limit but the record was analyzed at " +
                                    std::to_string(*record.ms_limit));
    // The record's own Safe paths setting as a lens stores it (Lens::from).
    // It is its own key part: neither side of it reads the ms limit above.
    const Lens record_safe =
        Lens::from(std::nullopt, 0, 0, FillDeadlineRule::Ch11,
                   static_cast<int>(kDefaultEarlyFillWindowMs),
                   kNormalSpeedPercent, record.safe_paths);
    if (lens.safe_paths_on() != record_safe.safe_paths_on())
        throw std::invalid_argument(w + "key asks for Safe paths " +
                                    (lens.safe_paths_on() ? "on" : "off") +
                                    " but the record was analyzed with it " +
                                    (record.safe_paths ? "on" : "off"));
    if (lens.fill_deadline_rule() != record.fill_rule)
        throw std::invalid_argument(
            w + "key asks for " + fill_rule_name(lens.fill_deadline_rule(), FillRuleNameStyle::Long) +
            " fills but the record was analyzed under the " +
            fill_rule_name(record.fill_rule, FillRuleNameStyle::Long) + " rule");
    // Both sides come from the same int (the early-fill setting, widened to
    // the engine's double), so an exact comparison is the right one.
    if (static_cast<double>(lens.early_fill_window_ms()) != record.early_fill_window_ms)
        throw std::invalid_argument(w + "key asks for an early-fill window of " +
                                    std::to_string(lens.early_fill_window_ms()) +
                                    " ms but the record was analyzed at " +
                                    std::to_string(record.early_fill_window_ms) + " ms");
    // Both sides are the same whole percent (the speed setting), so an exact
    // comparison is the right one.
    if (lens.song_speed_percent() != record.speed_percent)
        throw std::invalid_argument(w + "key asks for a song speed of " +
                                    std::to_string(lens.song_speed_percent()) +
                                    "% but the record was analyzed at " +
                                    std::to_string(record.speed_percent) + "%");
}

}  // namespace

PreparedRecord prepare_record(ChartHash song_id, const Profile& profile,
                              const HydraRecord& analysis) {
    check_profile_fits(profile, analysis, "prepare_record");
    PreparedRecord out;
    out.profile = profile;
    out.rules_fp = analysis.rules_fingerprint;
    out.record = record_of(std::move(song_id), analysis);
    return out;
}

PreparedRecord failure_record(ChartHash song_id, const Profile& profile, ErrorKind kind,
                              std::string text) {
    if (!remembered_failure(kind))
        throw std::invalid_argument("failure_record: this kind of failure is not remembered");
    PreparedRecord out;
    out.profile = profile;
    // rules_fp stays unset: the save files a failure under the store's rules.
    out.record.song_id = std::move(song_id);
    out.record.failure_kind = kind;
    out.record.failure_text = std::move(text);
    return out;
}

// A Ready record with no paths has no facts (D51 call 11): every field is
// unset and has_scored_best_path() is false.
PathSummary RecordRow::summary() const {
    if (paths.empty()) return PathSummary{};

    const PathRow& best = paths.front();
    PathSummary s;
    s.score = best.score;
    s.actcount = best.actcount;
    s.maxskip = best.maxskip;
    s.hardest_ms = best.hardest_ms;
    s.avgmult = best.avgmult;
    s.notecount = notecount;
    s.sqin_count = best.sqin_count;
    s.sqout_count = best.sqout_count;
    s.pathcount = pathcount;
    s.stars = stars;
    return s;
}

std::string RecordRow::best_path_text() const {
    return paths.empty() ? std::string() : paths.front().path;
}

std::string current_record_version(const StoreResults& results) {
    return written_results_stamp(results);
}

int open_sqlite(const std::string& utf8_path, sqlite3** db, int flags) {
    // "win32-longpath" is SQLite's own Windows layer with its path buffer
    // raised from 260 characters to 32,767; it is otherwise the default one.
    // An attached file goes through the same layer as its connection. SQLite
    // takes UTF-8 and understands the \\?\ prefix win32_path adds (ADR 0020).
    return sqlite3_open_v2(wide_to_utf8(win32_path(utf8_path)).c_str(), db, flags,
                           "win32-longpath");
}

namespace {

// "A result with a score and no stars", spelled once in SQL. A Convertible
// file can hold such rows. Filling their stars needs stored paths, which that
// file does not have, so the conversion leaves them behind, and a click or a
// batch writes them again. The conversion's row count and its read both use
// it.
constexpr const char* kNoStarsResultSql = "stars IS NULL AND score IS NOT NULL";

// The one integer a counting query returns.
int64_t count_of(sqlite3* db, const std::string& sql) {
    Stmt s = prepare_read(db, sql.c_str());
    if (!step_row(s)) return 0;
    return sqlite3_column_int64(s, 0);
}

// How many bytes of the file's pages `db` may keep in memory. SQLite gives
// the limit in one of two forms: a page count, or a count of KiB written as a
// negative number. Compiled on every call, because SQLite fixes this pragma's
// answer when it compiles the statement.
int64_t cache_limit_bytes(sqlite3* db) {
    const int64_t limit = count_of(db, "PRAGMA cache_size");
    return limit < 0 ? -limit * 1024 : limit * count_of(db, "PRAGMA page_size");
}

// A connection open_beside opened, closed when it goes.
struct CloseDb {
    void operator()(sqlite3* db) const { sqlite3_close(db); }
};
using OwnedDb = std::unique_ptr<sqlite3, CloseDb>;

// How long a connection waits for a lock on the file before its call fails,
// when it is one open_beside opened or the store's own connection while a
// BatchWrites guard lives. A first read on a new connection can meet a lock
// another connection holds for a moment (several readers opening at once, a
// checkpoint, or a read of the log's shared header that SQLite repeats under
// the write lock), which normally clears within milliseconds; without a wait
// SQLite fails that call at once with "database is locked". Two seconds is
// far past such a lock, and short enough that a lock that never clears
// still fails the call soon, and says so, as any failed call does. The
// store's own read-write connection waits only under a BatchWrites guard;
// otherwise its writes rely on failing fast when another connection holds
// the write lock (drop_empty_profiles).
constexpr int kBusyTimeoutMs = 2000;

// Opens `path`, the store's file (shared_file_path), on a connection beside
// the writer's, waiting up to kBusyTimeoutMs for a lock. A failed open
// throws KindedError(failure), worded with `what` and SQLite's own message.
OwnedDb open_beside(const std::string& path, int flags, ErrorKind failure, const char* what) {
    sqlite3* db = nullptr;
    const int rc = open_sqlite(path, &db, flags);
    OwnedDb owned(db);  // open_sqlite sets *db even on failure
    if (rc != SQLITE_OK)
        throw KindedError(failure, std::string("opening ") + what + " failed: " +
                                       (db ? sqlite3_errmsg(db) : "unknown error"));
    sqlite3_busy_timeout(db, kBusyTimeoutMs);
    return owned;
}

}  // namespace

// ---- a batch's checkpoints ---------------------------------------------

// Folds the WAL log into the file while a batch runs, on a thread and a
// connection of its own, so the thread that saves never waits for the fold
// (BatchWrites). SQLite calls on_commit after each of the saving connection's
// commits; a commit that leaves the log `threshold` pages longer than it was
// when the last checkpoint began wakes the thread. One checkpoint runs at a
// time.
//
// The checkpoints are SQLite's passive kind, which waits for no reader and no
// writer. SQLite starts the log over only after a checkpoint has copied every
// page in it, so while saves keep arriving the log can grow well past the
// threshold. BatchWrites' last checkpoint empties it.
class RecordStore::BatchCheckpoints {
public:
    // `path`: the store's file, as shared_file_path gives it. Throws
    // KindedError when the connection cannot open or read the file.
    BatchCheckpoints(const std::string& path, int threshold)
        : db_(open_beside(path, SQLITE_OPEN_READWRITE, ErrorKind::DatabaseWrite,
                          "the batch's checkpoint connection")),
          threshold_(threshold) {
        // A checkpoint on a connection that has read nothing yet does
        // nothing: SQLite opens the log at the first read. Any read does;
        // meta is a small table every open store has.
        count_of(db_.get(), "SELECT COUNT(*) FROM meta");
        thread_ = std::thread([this] { run(); });
    }
    // Lets a running checkpoint finish, drops one that is only waiting, ends
    // the thread, then closes the connection.
    ~BatchCheckpoints() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        thread_.join();
    }
    BatchCheckpoints(const BatchCheckpoints&) = delete;
    BatchCheckpoints& operator=(const BatchCheckpoints&) = delete;

    // The sqlite3_wal_hook callback; `self` is the BatchCheckpoints and
    // `log_pages` the pages the log holds now. Called on the saving thread,
    // after SQLite released the write lock.
    static int on_commit(void* self, sqlite3*, const char*, int log_pages) {
        static_cast<BatchCheckpoints*>(self)->log_grew_to(log_pages);
        return SQLITE_OK;
    }

    int threshold() {
        std::lock_guard<std::mutex> lock(mutex_);
        return threshold_;
    }
    void set_threshold(int pages) {
        std::lock_guard<std::mutex> lock(mutex_);
        threshold_ = pages;
    }
    // Waits until no checkpoint is running or waiting to run, then returns
    // how many have copied pages into the file.
    int64_t wait_until_idle() {
        std::unique_lock<std::mutex> lock(mutex_);
        idle_.wait(lock, [this] { return !wanted_ && !running_; });
        return folds_;
    }

private:
    void log_grew_to(int log_pages) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            // Every commit adds at least one page to the log it continues, so
            // a count that did not rise means SQLite started the log over.
            if (log_pages <= log_pages_) begun_at_ = 0;
            log_pages_ = log_pages;
            if (log_pages_ - begun_at_ < threshold_) return;
            wanted_ = true;
        }
        wake_.notify_one();
    }

    void run() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            wake_.wait(lock, [this] { return wanted_ || stop_; });
            if (stop_) return;
            wanted_ = false;
            running_ = true;
            begun_at_ = log_pages_;
            lock.unlock();
            // Every result is already committed, so a checkpoint that fails
            // loses nothing: a later one, or the batch's last, folds the same
            // pages in. SQLite's automatic checkpoint ignores a failure too.
            int copied = -1;
            const int rc = sqlite3_wal_checkpoint_v2(db_.get(), "main", SQLITE_CHECKPOINT_PASSIVE,
                                                     nullptr, &copied);
            lock.lock();
            running_ = false;
            if (rc == SQLITE_OK && copied > 0) ++folds_;
            idle_.notify_all();
        }
    }

    // Used by the constructor until the thread starts, then by the thread
    // alone.
    OwnedDb db_;
    // Covers everything below but the thread, and is never held during a
    // checkpoint, so on_commit never waits for one.
    std::mutex mutex_;
    std::condition_variable wake_;  // wanted_ or stop_ was set
    std::condition_variable idle_;  // a checkpoint ended
    int threshold_;
    int log_pages_ = 0;  // the log's pages at the last commit
    int begun_at_ = 0;   // log_pages_ when the last checkpoint began; 0 in a log started over since
    bool wanted_ = false;
    bool running_ = false;
    bool stop_ = false;
    int64_t folds_ = 0;
    std::thread thread_;
};

// ---- RecordStore ------------------------------------------------------

RecordStore::RecordStore(const std::string& dbpath, core::RulesStamp rules_fingerprint,
                         OpenProgressFn progress, StoreResults results)
    : RecordStore(dbpath, OldFilePolicy::Refuse, rules_fingerprint, std::move(progress),
                  std::move(results)) {}

RecordStore::RecordStore(const std::string& dbpath, OldFilePolicy old_files,
                         core::RulesStamp rules_fingerprint, OpenProgressFn progress,
                         StoreResults results)
    : rules_fingerprint_(rules_fingerprint),
      results_(std::move(results)),
      progress_(std::move(progress)) {
    // Whatever happens below, the callback is not kept past the constructor.
    struct ForgetProgress {
        OpenProgressFn& fn;
        ~ForgetProgress() { fn = nullptr; }
    } forget{progress_};

    report(OpenStep::Opening);
    // Read before anything opens the file for writing. An Unreadable file
    // goes on to the open below, whose first statement fails with SQLite's
    // own words, as any unreadable file's open does.
    const LibraryFileKind kind = classify_library_file(dbpath);
    if (kind == LibraryFileKind::TooOld) {
        if (old_files == OldFilePolicy::Refuse)
            throw KindedError(ErrorKind::OldLibraryRefused, dbpath);
        if (std::optional<std::string> why = set_aside_old_library(dbpath))
            throw KindedError(ErrorKind::OldLibrarySetAsideFailed, *why);
        set_aside_path_ = store::set_aside_path(dbpath);
    }
    open_file(dbpath);

    // SQLite notices a locked file, or one that isn't a database, only at
    // the first statement below. Any throw from here on is still a failed
    // open (D72 item 2), with the raw text kept. A constructor that throws
    // never runs the destructor, so the handle is closed here. Running out of
    // memory keeps its own type, which plain_error answers by. A stop the
    // callback asked for, and a failed conversion that left the file whole,
    // keep their own kinds too.
    try {
        set_up_schema(kind);
        shared_file_ = shared_file_path(writer_.db);
        if (!shared_file_.empty()) reader_ = std::make_unique<StoreReader>(*this, shared_file_);
    } catch (const std::bad_alloc&) {
        close();
        throw;
    } catch (const KindedError& e) {
        close();
        if (e.kind() == ErrorKind::Cancelled || e.kind() == ErrorKind::DatabaseUpgrade) throw;
        throw KindedError(ErrorKind::DatabaseOpen, e.what());
    } catch (const std::exception& e) {
        close();
        throw KindedError(ErrorKind::DatabaseOpen, e.what());
    } catch (...) {
        close();
        throw;
    }
}

void RecordStore::set_up_schema(LibraryFileKind kind) {
    // WAL journal mode: a commit appends to hydra.db-wal instead of rewriting
    // pages in place, and with synchronous=NORMAL it syncs to disk only at
    // checkpoints, not on every commit. A power cut can lose the last few
    // commits but never corrupts
    // the file, and readers stop blocking the writer
    // (https://www.sqlite.org/wal.html). journal_mode is stored in the file;
    // synchronous and journal_size_limit are per connection, so all three are
    // set on every open. A ":memory:" store answers "memory" and is
    // unaffected.
    exec("PRAGMA journal_mode=WAL");
    exec("PRAGMA synchronous=NORMAL");
    // SQLite truncates the WAL file to this size when a full checkpoint
    // resets the log (D93).
    exec(("PRAGMA journal_size_limit=" + std::to_string(kJournalSizeLimitBytes)).c_str());

    std::string song_ini_columns;
    for (const std::string& column : song_ini_columns_sql()) song_ini_columns += ",  " + column;
    exec((std::string("CREATE TABLE IF NOT EXISTS charts ("
                      "  md5    TEXT,"
                      "  name   TEXT,"
                      "  artist TEXT,"
                      "  charter TEXT,  ") +
          kAlbumColumnSql +
          ","
          "  path   TEXT,"
          "  folder TEXT,"
          "  sig    TEXT,"
          "  stated_length_ms REAL,"
          "  delay_ms REAL" +
          song_ini_columns +
          ");"
          "CREATE TABLE IF NOT EXISTS meta ("
          "  key   TEXT PRIMARY KEY,"
          "  value TEXT"
          ");")
             .c_str());
    // The reads by name (LibraryOrder::ByName) walk this instead of sorting.
    exec("CREATE INDEX IF NOT EXISTS charts_by_name ON charts (name)");
    // The scan's purge and list_chart_library_copies find a chart's library
    // rows by md5 (D76).
    exec("CREATE INDEX IF NOT EXISTS charts_by_md5 ON charts (md5)");
    create_result_tables();
    if (kind == LibraryFileKind::Convertible) convert_results();
    if (kind == LibraryFileKind::LacksFailureColumns) add_failure_columns();
    // Every kind older than Current may hold a charts table from before the
    // album; the table made just above already has it.
    if (kind == LibraryFileKind::Convertible || kind == LibraryFileKind::LacksFailureColumns ||
        kind == LibraryFileKind::LacksAlbumColumn)
        add_album_column();
    // Every kind older than Current may hold a profiles table from before the
    // early-fill window; a table made just above already has it.
    if (kind == LibraryFileKind::Convertible || kind == LibraryFileKind::LacksFailureColumns ||
        kind == LibraryFileKind::LacksAlbumColumn || kind == LibraryFileKind::LacksEarlyFillColumn)
        add_early_fill_column();
    // And from before the song speed; the early-fill rebuild just above, or a
    // table made above, already has it.
    if (kind == LibraryFileKind::Convertible || kind == LibraryFileKind::LacksFailureColumns ||
        kind == LibraryFileKind::LacksAlbumColumn ||
        kind == LibraryFileKind::LacksEarlyFillColumn || kind == LibraryFileKind::LacksSpeedColumn)
        add_speed_column();
    // And from before Safe paths; either rebuild just above, or a table made
    // above, already has it.
    if (kind == LibraryFileKind::Convertible || kind == LibraryFileKind::LacksFailureColumns ||
        kind == LibraryFileKind::LacksAlbumColumn ||
        kind == LibraryFileKind::LacksEarlyFillColumn ||
        kind == LibraryFileKind::LacksSpeedColumn || kind == LibraryFileKind::LacksSafePathsColumn)
        add_safe_paths_column();
    // Every kind older than Current may hold a charts table from before the
    // scan's song.ini columns; the table made just above already has them.
    if (kind == LibraryFileKind::Convertible || kind == LibraryFileKind::LacksFailureColumns ||
        kind == LibraryFileKind::LacksAlbumColumn ||
        kind == LibraryFileKind::LacksEarlyFillColumn ||
        kind == LibraryFileKind::LacksSpeedColumn ||
        kind == LibraryFileKind::LacksSafePathsColumn ||
        kind == LibraryFileKind::LacksSongIniColumns)
        add_song_ini_columns();
    // The saves and the scan's purge leave a profile they emptied in place:
    // the deletion reads every record, too slow to run on each save. Every
    // read joins records to profiles, so an empty profile shows nowhere.
    drop_empty_profiles();
}

void RecordStore::add_album_column() {
    // A failure undoes the add (in_transaction), so the file is as it was:
    // DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            if (charts_table_lacks_album(writer_.db))
                exec((std::string("ALTER TABLE charts ADD COLUMN ") + kAlbumColumnSql).c_str());
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::add_song_ini_columns() {
    // A failure undoes every add (in_transaction), so the file is as it was:
    // DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            if (!charts_table_lacks_song_ini(writer_.db)) return;
            for (const std::string& column : song_ini_columns_sql())
                exec(("ALTER TABLE charts ADD COLUMN " + column).c_str());
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::add_early_fill_column() {
    // A failure undoes the rebuild (in_transaction), so the file is as it
    // was: DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            if (!profiles_table_lacks_early_fill(writer_.db)) return;
            // Every old row is filed under the default window, the default
            // speed and Safe paths off: no older file recorded any of them,
            // and off is the search those rows ran. The new table holds all
            // three.
            rebuild_profiles(kProfilesBeforeEarlyFillTable, kLensColumnsBeforeEarlyFill,
                             std::string(kEarlyFillWindowColumn) + ", " + kSpeedColumn + ", " +
                                 kSafePathsColumn,
                             std::to_string(Lens{}.early_fill_window_ms()) + ", " +
                                 std::to_string(Lens{}.song_speed_percent()) + ", " +
                                 std::to_string(Lens{}.safe_paths_on()));
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::add_speed_column() {
    // A failure undoes the rebuild (in_transaction), so the file is as it
    // was: DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            if (!profiles_table_lacks_speed(writer_.db)) return;
            // Every old row is filed under the default speed and Safe paths
            // off: no older file recorded either, and off is the search
            // those rows ran.
            rebuild_profiles(kProfilesBeforeSpeedTable, kLensColumnsBeforeSpeed,
                             std::string(kSpeedColumn) + ", " + kSafePathsColumn,
                             std::to_string(Lens{}.song_speed_percent()) + ", " +
                                 std::to_string(Lens{}.safe_paths_on()));
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::add_safe_paths_column() {
    // A failure undoes the rebuild (in_transaction), so the file is as it
    // was: DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            if (!profiles_table_lacks_safe_paths(writer_.db)) return;
            // Every old row is filed under Safe paths off: no older file
            // recorded the option, and off is the search those rows ran.
            rebuild_profiles(kProfilesBeforeSafePathsTable, kLensColumnsBeforeSafePaths,
                             kSafePathsColumn, std::to_string(Lens{}.safe_paths_on()));
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::rebuild_profiles(const char* old_table, const std::string& kept_lens,
                                   const std::string& added_columns,
                                   const std::string& added_values) {
    exec((std::string("ALTER TABLE profiles RENAME TO ") + old_table).c_str());
    // records and record_paths exist already, so this makes only the new
    // profiles table.
    create_result_tables();
    const std::string shared = "id, chartmode, sp_cap, " + kept_lens;
    exec(("INSERT INTO profiles (" + shared + ", " + added_columns +
          ", hyversion, rules_fp) SELECT " + shared + ", " + added_values +
          ", hyversion, rules_fp FROM " + old_table)
             .c_str());
    exec((std::string("DROP TABLE ") + old_table).c_str());
}

void RecordStore::add_failure_columns() {
    // A failure undoes both columns (in_transaction), so the file is as it
    // was: DatabaseUpgrade says so. Running out of memory keeps its own type.
    try {
        in_transaction([&] {
            for (const char* column : kFailureColumnsSql)
                exec((std::string("ALTER TABLE records ADD COLUMN ") + column).c_str());
        });
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

// The meta row where a Convertible file keeps one fill-rule label for the
// whole file. Each record's profile carries its own rule (Lens::fill_rule),
// so one file holds both rules and the label is retired (D115): the
// conversion deletes the row, and nothing reads it.
constexpr const char* kRetiredFillLabelKey = "engine_mode";

void RecordStore::convert_results() {
    const std::string kept = std::string("NOT (") + kNoStarsResultSql + ")";
    // A failure undoes the whole conversion (in_transaction), so the file is
    // as it was: DatabaseUpgrade says so. A stop asked for and running out of
    // memory keep their own kinds.
    try {
        const int64_t rows_total =
            count_of(writer_.db, "SELECT COUNT(*) FROM results WHERE " + kept);
        int64_t rows_done = 0;
        report(OpenStep::ConvertingRecords, rows_done, rows_total);
        in_transaction([&] {
        {
            // Oldest first, so of two rows that become one record (a hash
            // that differed only in case) the newer write is kept, as a
            // lookup ranked them.
            static constexpr const char* kLeadColumns =
                "lower(hyhash), chartmode, sp_cap, hyversion, rules_fp, bestpath";
            static constexpr int kFirstLens = count_list_names(kLeadColumns);
            static constexpr int kFirstSummary =
                kFirstLens + count_list_names(kLensColumnsBeforeEarlyFill);
            // The results table never had the early-fill window, the song
            // speed or Safe paths, so every row keeps the lens's defaults for
            // all three (add_early_fill_column, add_speed_column and
            // add_safe_paths_column say why).
            const std::string sql = std::string("SELECT ") + kLeadColumns + ", " +
                                    kLensColumnsBeforeEarlyFill + ", " + kSummaryColumnList +
                                    " FROM results WHERE " + kept + " ORDER BY result_id";
            Stmt s = prepare_read(writer_.db, sql.c_str());
            while (step_row(s)) {
                // The row's own lens, as it holds it: Lens::from would
                // rewrite it into canonical form, and the row must keep
                // the profile it was filed under.
                Lens lens;
                lens.ms_enabled = sqlite3_column_int(s, kFirstLens);
                lens.ms_value = sqlite3_column_int(s, kFirstLens + 1);
                lens.depth_mode = sqlite3_column_int(s, kFirstLens + 2);
                lens.depth_value = sqlite3_column_int(s, kFirstLens + 3);
                // Lens::from wrote this column as 0 or 1. A row holding any
                // other integer matched no lookup's lens, so nothing could
                // read it; it is not carried over.
                const std::optional<FillDeadlineRule> fill_rule =
                    fill_rule_of_column(sqlite3_column_int(s, kFirstLens + 4));
                if (!fill_rule) {
                    report(OpenStep::ConvertingRecords, ++rows_done, rows_total);
                    continue;
                }
                lens.fill_rule = *fill_rule;
                const Profile profile(column_text(s, 1), CapQuery::at(sqlite3_column_int(s, 2)),
                                      lens);
                const int64_t profile_id =
                    profile_id_for(profile, column_text(s, 3), column_blob(s, 4));
                write_record(profile_id, record_from_summary(column_text(s, 0), column_text(s, 5),
                                                             read_summary(s, kFirstSummary)));
                report(OpenStep::ConvertingRecords, ++rows_done, rows_total);
            }
        }
        // The library's ids take the records' spelling (ADR 0028).
        exec("UPDATE charts SET md5 = lower(md5)");
        exec("DROP TABLE results");
        exec((std::string("DELETE FROM meta WHERE key = '") + kRetiredFillLabelKey + "'").c_str());
        });
    } catch (const KindedError& e) {
        if (e.kind() == ErrorKind::Cancelled) throw;
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& e) {
        throw KindedError(ErrorKind::DatabaseUpgrade, e.what());
    }
}

void RecordStore::open_file(const std::string& dbpath) {
    if (open_sqlite(dbpath, &writer_.db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE) !=
        SQLITE_OK) {
        std::string msg = writer_.db ? sqlite3_errmsg(writer_.db) : "unknown error";
        close();
        throw KindedError(ErrorKind::DatabaseOpen,
                          "failed to open database '" + dbpath + "': " + msg);
    }
}

void RecordStore::report(OpenStep step, int64_t rows_done, int64_t rows_total) {
    if (!progress_) return;
    OpenProgress p;
    p.step = step;
    p.rows_done = rows_done;
    p.rows_total = rows_total;
    if (!progress_(p))
        throw Cancelled("opening the database was stopped");
}

void StoreConnection::close() {
    // A statement still compiled keeps the connection from closing.
    for (auto& [sql, p] : stmt_cache) sqlite3_finalize(p);
    stmt_cache.clear();
    if (db) {
        sqlite3_close(db);
        db = nullptr;
    }
}

RecordStore::~RecordStore() { close(); }

void RecordStore::close() {
    if (reader_) reader_->close();
    writer_.close();
}

void RecordStore::exec(const char* sql) {
    char* errmsg = nullptr;
    if (sqlite3_exec(writer_.db, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::string msg = errmsg ? errmsg : "unknown error";
        sqlite3_free(errmsg);
        throw KindedError(ErrorKind::DatabaseWrite, "sqlite exec failed: " + msg);
    }
}

void RecordStore::ctl(const char* sql) {
    // sqlite3_stmt_readonly calls transaction control read-only, so it is
    // compiled as a read; a failed step is a failed write, worded as exec's.
    CachedStmt s = use_read(writer_.db, writer_.stmt_cache, sql);
    step_done(s, "sqlite exec");
}

void RecordStore::begin_save() {
    if (!batch_) {
        ctl("BEGIN");
        return;
    }
    // A save that skips the unreadable purge reads before it writes. SQLite
    // waits out another connection's write lock (kBusyTimeoutMs) only for a
    // transaction that has read nothing yet (btreeBeginTrans in sqlite3.c), so
    // a batch's transaction takes the write lock as it begins. SQLite counts
    // this form of BEGIN as a write.
    CachedStmt s = use_write(writer_.db, writer_.stmt_cache, "BEGIN IMMEDIATE");
    step_done(s, "sqlite exec");
}

void RecordStore::begin_save_group() {
    writer_.mutex.lock();
    try {
        begin_save();
    } catch (...) {
        writer_.mutex.unlock();
        throw;
    }
    group_open_ = true;
    group_lost_ = false;
}

void RecordStore::commit_save_group() {
    if (!group_open_) return;
    group_open_ = false;
    try {
        if (group_lost_) throw group_lost_error();
        if (fail_next_group_commit_) {
            fail_next_group_commit_ = false;
            throw KindedError(ErrorKind::DatabaseWrite,
                              "sqlite exec failed: the test seam failed this COMMIT");
        }
        ctl("COMMIT");
    } catch (...) {
        group_lost_ = false;
        rollback_if_open(writer_.db);
        writer_.mutex.unlock();
        throw;
    }
    raise_batch_cache_limit();
    writer_.mutex.unlock();
}

void RecordStore::raise_batch_cache_limit() noexcept {
    if (!batch_ || batch_->restore_cache_limit.empty()) return;
    try {
        const int64_t pages = count_of(writer_.db, "PRAGMA page_count");
        if (pages * count_of(writer_.db, "PRAGMA page_size") <= cache_limit_bytes(writer_.db))
            return;
        // A positive limit is a page count. A KiB limit of the file's size
        // would hold fewer pages than the file, because SQLite counts its own
        // bookkeeping per page against it (numberOfCachePages in sqlite3.c).
        exec(("PRAGMA cache_size=" + std::to_string(pages)).c_str());
    } catch (const std::exception&) {
        // The group is already on disk, and the old limit still works: the
        // saver only reads more pages again.
    }
}

RecordStore::BatchWrites::BatchWrites(RecordStore& store) : store_(store) {
    std::lock_guard<std::recursive_mutex> lock(store_.writer_.mutex);
    // The checkpoint connection's reads of the log's shared header can hold
    // the write lock for a moment, which would fail a save that begins then.
    // The wait ends in ~BatchWrites, before its checkpoint.
    sqlite3_busy_timeout(store_.writer_.db, kBusyTimeoutMs);
    try {
        BatchState state;
        state.unreadable_profiles = store_.holds_unreadable_profile();
        // A ":memory:" store has no log to fold, no file to open twice and no
        // page to read from a file again.
        if (!store_.shared_file_.empty()) {
            state.restore_cache_limit =
                "PRAGMA cache_size=" +
                std::to_string(count_of(store_.writer_.db, "PRAGMA cache_size"));
            store_.batch_checkpoints_ = std::make_unique<BatchCheckpoints>(
                store_.shared_file_, store_.batch_checkpoint_pages_);
            // SQLite keeps one such callback per connection, so this one
            // switches the connection's own automatic checkpoint off.
            sqlite3_wal_hook(store_.writer_.db, &BatchCheckpoints::on_commit,
                             store_.batch_checkpoints_.get());
        }
        store_.batch_ = std::move(state);
    } catch (...) {
        // A constructor that throws never runs the destructor, and the wait is
        // all that was set by then.
        sqlite3_busy_timeout(store_.writer_.db, 0);
        throw;
    }
}

RecordStore::BatchWrites::~BatchWrites() {
    std::lock_guard<std::recursive_mutex> lock(store_.writer_.mutex);
    // SQLite's own default threshold (D86 item 3). It replaces the callback,
    // so nothing calls the checkpoints object once it is gone. A store closed
    // under the guard has no connection left to set.
    if (store_.writer_.db) {
        sqlite3_wal_autocheckpoint(store_.writer_.db, kSqliteWalAutocheckpointPages);
        // No wait again, so the checkpoint below never waits on a reader it
        // passes by today.
        sqlite3_busy_timeout(store_.writer_.db, 0);
        // SQLite drops the pages over the old limit at once. If this fails,
        // the connection only keeps more memory, so the failure is ignored.
        if (store_.batch_ && !store_.batch_->restore_cache_limit.empty())
            sqlite3_exec(store_.writer_.db, store_.batch_->restore_cache_limit.c_str(), nullptr,
                         nullptr, nullptr);
    }
    // From here a save deletes the chart's unreadable records unasked again.
    store_.batch_.reset();
    // Ends the checkpoint thread and closes its connection first, so the
    // checkpoint below never finds another one holding SQLite's checkpoint
    // lock.
    store_.batch_checkpoints_.reset();
    // Every result is already committed, so a checkpoint that cannot finish
    // (another connection still reading) loses nothing: SQLite folds the rest
    // of the log in at a later checkpoint. Nothing here throws out of a
    // destructor.
    sqlite3_exec(store_.writer_.db, "PRAGMA wal_checkpoint(TRUNCATE)", nullptr, nullptr, nullptr);
}

int RecordStore::wal_autocheckpoint_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    Stmt s = prepare_read(writer_.db, "PRAGMA wal_autocheckpoint");
    return step_row(s) ? sqlite3_column_int(s, 0) : -1;
}

int RecordStore::batch_checkpoint_pages_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return batch_checkpoints_ ? batch_checkpoints_->threshold() : -1;
}

void RecordStore::set_wal_autocheckpoint_for_test(int pages) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    batch_checkpoint_pages_ = pages;
    if (batch_checkpoints_) batch_checkpoints_->set_threshold(pages);
}

int64_t RecordStore::wait_for_batch_checkpoints_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return batch_checkpoints_ ? batch_checkpoints_->wait_until_idle() : -1;
}

int64_t RecordStore::journal_size_limit_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    Stmt s = prepare_read(writer_.db, "PRAGMA journal_size_limit");
    return step_row(s) ? sqlite3_column_int64(s, 0) : -1;
}

int64_t RecordStore::page_reads_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    int reads = 0;
    int highest = 0;  // SQLite always answers 0 here for this counter
    const int rc =
        sqlite3_db_status(writer_.db, SQLITE_DBSTATUS_CACHE_MISS, &reads, &highest, /*reset=*/0);
    return rc == SQLITE_OK ? reads : -1;
}

int64_t RecordStore::cache_limit_bytes_for_test() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return cache_limit_bytes(writer_.db);
}

namespace {

// RecordStore::meta_get, read on the connection `db`. Every connection's
// meta read is this one. The caller holds that connection's lock.
std::optional<std::string> meta_get_on(sqlite3* db, const std::string& key) {
    Stmt s = prepare_read(db, "SELECT value FROM meta WHERE key=?");
    bind_text(s, 1, key);
    if (!step_row(s)) return std::nullopt;
    return column_text(s, 0);
}

}  // namespace

std::optional<std::string> RecordStore::meta_get(const std::string& key) {
    return meta_get_on(writer_.db, key);
}

void RecordStore::meta_set(const std::string& key, const std::string& value) {
    Stmt s = prepare_write(writer_.db, "INSERT OR REPLACE INTO meta (key, value) VALUES (?,?)");
    bind_text(s, 1, key);
    bind_text(s, 2, value);
    step_done(s, "meta_set");
}

// The meta row that holds the charts table's kChartMetaStamp, written by each
// rebuild_chart_library and checked by chart_meta_current.
constexpr const char* kChartMetaKey = "chart_meta_version";

template <class F>
void RecordStore::in_save_frame(F work) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    // Inside a save group this chart is one SAVEPOINT of the group's
    // transaction; otherwise it is a transaction of its own.
    const bool grouped = group_open_;
    if (grouped) {
        if (group_lost_) throw group_lost_error();
        ctl("SAVEPOINT chart");
    } else {
        begin_save();
    }
    try {
        after_save_step();
        work();
        ctl(grouped ? "RELEASE chart" : "COMMIT");
    } catch (...) {
        if (!grouped) {
            rollback_if_open(writer_.db);
        } else if (transaction_open(writer_.db)) {
            sqlite3_exec(writer_.db, "ROLLBACK TO chart", nullptr, nullptr, nullptr);
            sqlite3_exec(writer_.db, "RELEASE chart", nullptr, nullptr, nullptr);
        } else {
            // SQLite rolled the whole group back itself: the group is lost,
            // not just this chart.
            group_lost_ = true;
        }
        throw;
    }
    // Still under the lock: the step after COMMIT or RELEASE.
    after_save_step();
}

void RecordStore::after_save_step() {
    if (after_save_step_for_test_) after_save_step_for_test_();
}

bool RecordStore::writer_lock_held_by_other_thread_for_test() {
    if (!writer_.mutex.try_lock()) return true;
    writer_.mutex.unlock();
    return false;
}

void RecordStore::save(const PreparedRecord& prepared) {
    save_under(prepared, current_record_version(results_));
}

void RecordStore::save_under_build_for_test(const PreparedRecord& prepared,
                                            const std::string& build) {
    save_under(prepared, build);
}

void RecordStore::save_under(const PreparedRecord& prepared, const std::string& build) {
    // A failure has no analysis to carry a fingerprint, so it is filed under
    // the rules this store runs. none() names no rules: no record is filed
    // under it.
    const bool failure = prepared.record.failure_kind.has_value();
    if (failure && rules_fingerprint_.fixed == core::RulesStamp::none().fixed)
        throw std::invalid_argument("save: a failure record needs the rules the store runs, "
                                    "and this store runs none");
    const uint64_t rules_fp = failure ? rules_fingerprint_.fixed : prepared.rules_fp;
    in_save_frame([&] { file_record(prepared.profile, build, rules_fp, prepared.record); });
}

void RecordStore::create_result_tables() { exec(record_tables_sql().c_str()); }

void RecordStore::delete_records_where(const std::string& where,
                                       const std::function<void(sqlite3_stmt*)>& bind,
                                       const std::string& what) {
    for (const char* table : {"record_paths", "records"}) {
        CachedStmt d = use_write(writer_.db, writer_.stmt_cache,
                                 std::string("DELETE FROM ") + table + " WHERE " + where);
        bind(d);
        step_done(d, what);
    }
}

int64_t RecordStore::profile_id_for(const Profile& profile, const std::string& hyversion,
                                    const std::vector<uint8_t>& rules_fp) {
    // Binds the profile's columns in the order both statements name them:
    // the mode, the cap, the lens, the stamp, the rules.
    auto bind_profile = [&](sqlite3_stmt* s) {
        bind_text(s, 1, profile.chart_mode());
        int idx = bind_lens(s, bind_cap(s, 2, profile.cap_query()), profile.lens_part());
        bind_text(s, idx++, hyversion);
        bind_blob(s, idx, rules_fp);
    };
    {
        CachedStmt find = use_read(writer_.db, writer_.stmt_cache,
            "SELECT id FROM profiles WHERE chartmode=? AND " + cap_match("") + " AND " +
                lens_match("") + " AND hyversion=? AND rules_fp=?");
        bind_profile(find);
        if (step_row(find)) return sqlite3_column_int64(find, 0);
    }
    CachedStmt insert = use_write(writer_.db, writer_.stmt_cache,
        std::string("INSERT INTO profiles (chartmode, sp_cap, ") + kLensColumnList +
            ", hyversion, rules_fp) VALUES (" +
            placeholders(2 + count_list_names(kLensColumnList) + 2) + ")");
    bind_profile(insert);
    step_done(insert, "filing a record's profile");
    const int64_t id = sqlite3_last_insert_rowid(writer_.db);
    // The new row may be one this build cannot read. If its transaction is
    // undone the answer is still safe: the row is gone, and at worst a save
    // runs a delete that finds nothing.
    if (batch_) batch_->unreadable_profiles = holds_unreadable_profile();
    return id;
}

bool RecordStore::holds_unreadable_profile() {
    CachedStmt s = use_read(writer_.db, writer_.stmt_cache,
                            "SELECT EXISTS (" + unreadable_profiles_sql(results_) + ")");
    bind_readable_params(s, 1, results_);
    return step_row(s) && sqlite3_column_int(s, 0) != 0;
}

void RecordStore::write_record(int64_t profile_id, const RecordRow& record) {
    delete_records_where(
        "song_id=? AND profile_id=?",
        [&](sqlite3_stmt* s) {
            bind_text(s, 1, record.song_id.text());
            sqlite3_bind_int64(s, 2, profile_id);
        },
        "replacing a record");
    after_save_step();
    {
        CachedStmt s = use_write(writer_.db, writer_.stmt_cache,
            std::string("INSERT INTO records (song_id, profile_id, ") + kRecordColumnList +
                ") VALUES (" + placeholders(2 + count_list_names(kRecordColumnList)) + ")");
        bind_text(s, 1, record.song_id.text());
        sqlite3_bind_int64(s, 2, profile_id);
        sqlite3_bind_int(s, 3, record.pathcount);
        if (record.stars) sqlite3_bind_int(s, 4, *record.stars);
        else sqlite3_bind_null(s, 4);
        sqlite3_bind_int(s, 5, record.notecount);
        if (record.failure_kind) {
            const char* name = failure_kind_name(*record.failure_kind);
            if (!name)
                throw std::invalid_argument("saving a record: a failure of a kind that is "
                                            "not remembered");
            bind_text(s, 6, name);
            bind_text(s, 7, record.failure_text);
        } else {
            sqlite3_bind_null(s, 6);
            sqlite3_bind_null(s, 7);
        }
        step_done(s, "saving a record");
    }
    after_save_step();
    for (const PathRow& p : record.paths) {
        CachedStmt s = use_write(writer_.db, writer_.stmt_cache,
            std::string("INSERT INTO record_paths (song_id, profile_id, rank, ") +
                kPathRowColumnList + ") VALUES (" +
                placeholders(3 + count_list_names(kPathRowColumnList)) + ")");
        bind_text(s, 1, record.song_id.text());
        sqlite3_bind_int64(s, 2, profile_id);
        sqlite3_bind_int(s, 3, p.rank);
        bind_text(s, 4, p.path);
        sqlite3_bind_int64(s, 5, p.score);
        sqlite3_bind_int(s, 6, p.actcount);
        sqlite3_bind_int(s, 7, p.maxskip);
        bind_opt_f64(s, 8, p.hardest_ms);
        bind_opt_f64(s, 9, p.hardest_efill);
        sqlite3_bind_double(s, 10, p.avgmult);
        sqlite3_bind_int(s, 11, p.sqin_count);
        sqlite3_bind_int(s, 12, p.sqout_count);
        sqlite3_bind_int(s, 13, p.optimal ? 1 : 0);
        step_done(s, "saving a record's path");
        after_save_step();
    }
}

void RecordStore::drop_empty_profiles() {
    try {
        exec("DELETE FROM profiles WHERE NOT EXISTS"
             " (SELECT 1 FROM records WHERE records.profile_id = profiles.id)");
    } catch (const KindedError&) {
        // Another connection holding the write lock, such as a batch's open
        // save group, does not fail the open: no read shows an empty
        // profile, so it can wait for an open that can write. exec leaves
        // the failed statement's code on the connection.
        const int code = sqlite3_errcode(writer_.db) & 0xff;
        if (code == SQLITE_BUSY || code == SQLITE_LOCKED) return;
        throw;
    }
}

void RecordStore::file_record(const Profile& profile, const std::string& hyversion,
                              uint64_t rules_fp, const RecordRow& record) {
    // The caller holds the lock and an open transaction, so a failure
    // anywhere leaves the store exactly as it was.

    // (1) Anything this chart holds, in any mode, that this build can never
    //     read -- another Hydra version's stamp, which includes every row an
    //     old migration left -- is superseded by a write here. A record made
    //     under other rules is not: it reads Ready again once the rules match
    //     (D51 call 8). The test is against what is current, not against this
    //     record: a test writing a deliberately old-stamped record must not
    //     take the real ones with it, and this runs before the write so the
    //     new record is untouched.
    //     A batch that knows no such profile exists skips it: the delete's own
    //     inner query names no profile, so it could remove nothing.
    if (!batch_ || batch_->unreadable_profiles) {
        delete_records_where(
            "song_id=? AND profile_id IN (" + unreadable_profiles_sql(results_) + ")",
            [&](sqlite3_stmt* s) {
                bind_text(s, 1, record.song_id.text());
                bind_readable_params(s, 2, results_);
            },
            "unreadable purge");
    }
    after_save_step();

    // (2) The record, replacing the chart's record under the same profile.
    const int64_t profile_id = profile_id_for(profile, hyversion, rules_fp_bytes(rules_fp));
    after_save_step();
    write_record(profile_id, record);
    // A profile the purge emptied stays until the next open
    // (drop_empty_profiles, from set_up_schema).
}

namespace {
// "No library row lists this chart", spelled once in SQL for
// purge_charts_not_in_library. `hash` is the column holding the chart's hash
// in the table the statement reads.
std::string not_in_library(const char* hash) {
    return std::string("NOT EXISTS (SELECT 1 FROM charts WHERE charts.md5 = ") + hash + ")";
}
}  // namespace

void RecordStore::reidentify_chart(const std::string& notespath, const ChartHash& new_md5,
                                   const ChartFingerprint& new_sig) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    // The drum keys and song.ini path were read from the files as they were.
    // With the new fingerprint stored, a batch's fresh check would match and
    // trust them, so they are emptied here; the batch then reads song.ini
    // itself until the next scan fills them (app::batch_known_keys).
    static const std::string sql = "UPDATE charts SET md5 = ?, sig = ?, " +
                                   song_ini_columns_cleared_sql() + " WHERE path = ?";
    in_transaction([&] {
        {
            CachedStmt s = use_write(writer_.db, writer_.stmt_cache, sql);
            bind_text(s, 1, new_md5.text());
            bind_text(s, 2, new_sig.stored_text());
            bind_text(s, 3, notespath);
            step_done(s, "reidentify_chart");
        }
        purge_charts_not_in_library("reidentify_chart");
    });
}

void RecordStore::purge_charts_not_in_library(const char* caller) {
    delete_records_where(not_in_library("song_id"), [](sqlite3_stmt*) {},
                         std::string(caller) + " purge");
    // A profile this emptied stays until the next open (drop_empty_profiles,
    // from set_up_schema).
}

namespace {

// RecordStore::lookup, answered on `conn` for a store whose rules are
// `rules` and whose results are `results`. Every connection's lookup is this
// one. `between_reads`, when set, is called between its two reads
// (RecordStore::set_between_lookup_reads_for_test).
std::vector<RecordLookup> lookup_on(StoreConnection& conn, const core::RulesStamp& rules,
                                    const StoreResults& results,
                                    const std::vector<ChartHash>& song_ids,
                                    const Profile& want,
                                    const std::function<void()>& between_reads) {
    std::vector<RecordLookup> out(song_ids.size());
    if (song_ids.empty()) return out;

    // Each chart is asked about once, however many folders list it. A chart's
    // rows all come back in its own chunk, so one picker sees every
    // candidate a chart has.
    std::vector<ChartHash> distinct(song_ids);
    std::sort(distinct.begin(), distinct.end());
    distinct.erase(std::unique(distinct.begin(), distinct.end()), distinct.end());

    // The lookup's own columns, read below at 0 onwards: the record and its
    // profile (the profile id is the ranking's newest-write tiebreak), then
    // the record's counts. The candidates are every record under a profile
    // with the wanted mode, cap and lens, whatever its stamp and rules;
    // rank_row says which is readable.
    static constexpr const char* kLeadColumns = "r.song_id, p.hyversion, p.id, p.rules_fp";
    static constexpr int kFirstRecord = count_list_names(kLeadColumns);
    const std::vector<uint8_t> fixed_fp = ready_rules_fp(rules);
    WinnerPicker picker;
    std::vector<RecordRow> offered;
    std::unordered_map<ChartHash, RecordLookup> by_id;
    // The profile each Ready record is filed under, by song id: whose path
    // rows the second read keeps.
    std::unordered_map<ChartHash, int64_t> ready_profile;
    std::lock_guard<std::recursive_mutex> lock(conn.mutex);
    for (size_t first = 0; first < distinct.size(); first += kHashesPerQuery) {
        const size_t n = std::min(kHashesPerQuery, distinct.size() - first);
        std::string sql = std::string("SELECT ") + kLeadColumns + ", " +
                          each_column(kRecordColumnList, "r.", "", ", ") +
                          " FROM records r JOIN profiles p ON p.id = r.profile_id"
                          " WHERE p.chartmode=? AND r.song_id IN (" +
                          placeholders(n) + ")";
        append_candidate_filter(sql, "p.");
        CachedStmt s = use_read(conn.db, conn.stmt_cache, sql);
        int idx = 1;
        bind_text(s, idx++, want.chart_mode());
        for (size_t i = 0; i < n; ++i) bind_text(s, idx++, distinct[first + i].text());
        bind_candidate_filter(s, idx, want.cap_query(), want.lens_part());
        while (step_row(s)) {
            RecordRow record;
            record.song_id = ChartHash::from_stored_text(column_text(s, 0));
            const bool kind_known = read_record_columns(s, kFirstRecord, record);
            picker.offer(record.song_id.text(), want.chart_mode(),
                         rank_row(column_text(s, 1), column_blob(s, 3),
                                  sqlite3_column_int64(s, 2), fixed_fp, results, kind_known));
            offered.push_back(std::move(record));
        }
    }

    // One answer per chart. A stale winner is reported as Stale, not hidden:
    // the library has to tell "analyzed by another build" apart from "never
    // analyzed". A readable winner that is a failure record is CantAnalyze,
    // with its kind and text and no record.
    const std::vector<bool> won = picker.winners();
    for (size_t i = 0; i < offered.size(); ++i) {
        if (!won[i]) continue;
        RecordLookup& answer = by_id[offered[i].song_id];
        const Candidate& rank = picker.rank(i);
        if (rank.ready() && offered[i].failure_kind) {
            answer.status = RecordStatus::CantAnalyze;
            answer.failure_kind = offered[i].failure_kind;
            answer.failure_text = std::move(offered[i].failure_text);
        } else if (rank.ready()) {
            answer.status = RecordStatus::Ready;
            answer.record = std::move(offered[i]);
            ready_profile.emplace(answer.record.song_id, rank.profile_id);
        } else {
            answer.status = RecordStatus::Stale;
            answer.stale_build = rank.stale_build;
            answer.stale_rules = rank.stale_rules;
        }
    }

    if (between_reads) between_reads();

    // The Ready records' paths, in rank order: one more read over
    // record_paths for those charts, keeping each chart's winning profile's.
    std::vector<ChartHash> ready_ids;
    ready_ids.reserve(ready_profile.size());
    for (const auto& kv : ready_profile) ready_ids.push_back(kv.first);
    for (size_t first = 0; first < ready_ids.size(); first += kHashesPerQuery) {
        const size_t n = std::min(kHashesPerQuery, ready_ids.size() - first);
        const std::string sql = std::string("SELECT song_id, profile_id, rank, ") +
                                path_row_columns("") +
                                " FROM record_paths WHERE song_id IN (" + placeholders(n) +
                                ") ORDER BY song_id, profile_id, rank";
        CachedStmt s = use_read(conn.db, conn.stmt_cache, sql);
        for (size_t i = 0; i < n; ++i) bind_text(s, static_cast<int>(i + 1), ready_ids[first + i].text());
        while (step_row(s)) {
            const ChartHash id = ChartHash::from_stored_text(column_text(s, 0));
            if (ready_profile.at(id) != sqlite3_column_int64(s, 1)) continue;
            if (std::optional<PathRow> p = read_path_row(s, 3, sqlite3_column_int(s, 2)))
                by_id[id].record.paths.push_back(std::move(*p));
        }
    }

    for (size_t i = 0; i < song_ids.size(); ++i) {
        auto it = by_id.find(song_ids[i]);
        if (it != by_id.end()) out[i] = it->second;
    }
    return out;
}

// Every chart with a record under `want`'s mode, cap and lens, any stamp or
// rules, read on `conn`: what lookup is asked about to list the Ready ones.
// The caller holds `conn`'s lock.
std::vector<ChartHash> candidate_song_ids(StoreConnection& conn, const Profile& want) {
    std::vector<ChartHash> out;
    std::string sql =
        "SELECT DISTINCT r.song_id FROM records r JOIN profiles p ON p.id = r.profile_id"
        " WHERE p.chartmode=?";
    append_candidate_filter(sql, "p.");
    Stmt s = prepare_read(conn.db, sql.c_str());
    bind_text(s, 1, want.chart_mode());
    bind_candidate_filter(s, 2, want.cap_query(), want.lens_part());
    while (step_row(s)) out.push_back(ChartHash::from_stored_text(column_text(s, 0)));
    return out;
}

// RecordStore::settled_song_ids, answered on `conn`. Every connection's
// settled_song_ids is this one. `results` and `between_reads` go to its
// lookup.
std::unordered_map<ChartHash, RecordStatus> settled_on(
    StoreConnection& conn, const core::RulesStamp& rules, const StoreResults& results,
    const Profile& want, const std::function<void()>& between_reads) {
    // Every chart with a candidate record under these settings, then
    // lookup's answer for each (D79), so the batch skips exactly the charts
    // the library's chips count as Analyzed or Can't analyze. One lock over
    // both reads, so no write on this connection lands between them.
    std::lock_guard<std::recursive_mutex> lock(conn.mutex);
    const std::vector<ChartHash> candidates = candidate_song_ids(conn, want);
    const std::vector<RecordLookup> found =
        lookup_on(conn, rules, results, candidates, want, between_reads);
    std::unordered_map<ChartHash, RecordStatus> out;
    for (size_t i = 0; i < candidates.size(); ++i)
        if (found[i].status == RecordStatus::Ready || found[i].status == RecordStatus::CantAnalyze)
            out.emplace(candidates[i], found[i].status);
    return out;
}

}  // namespace

std::vector<RecordLookup> RecordStore::lookup(const std::vector<ChartHash>& song_ids,
                                              const Profile& want) {
    return lookup_on(writer_, rules_fingerprint_, results_, song_ids, want, {});
}

std::unordered_map<ChartHash, RecordStatus> RecordStore::settled_song_ids(const Profile& want) {
    return settled_on(writer_, rules_fingerprint_, results_, want, {});
}

StoreReads& RecordStore::reader() {
    if (reader_) return *reader_;
    return *this;
}

std::unique_ptr<OwnReader> RecordStore::open_own_reader() {
    return std::unique_ptr<OwnReader>(new OwnReader(*this, shared_file_));
}

namespace {

// RecordStore::record_count, read on the connection `db`. Every connection's
// count is this one. The caller holds that connection's lock.
int64_t record_count_on(sqlite3* db) {
    // A failure record is the row whose failure_kind is set (failure_record).
    Stmt s = prepare_read(db, "SELECT COUNT(*) FROM records WHERE failure_kind IS NULL");
    if (!step_row(s)) return 0;
    return sqlite3_column_int64(s, 0);
}

}  // namespace

int64_t RecordStore::record_count() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return record_count_on(writer_.db);
}

// ---- the saved hardest figure -------------------------------------------

namespace {
// The meta row that says the fill has run for profile row `profile_id`
// (mark_hardest_figure_filled).
std::string hardest_filled_key(int64_t profile_id) {
    return "hardest_ms_is_engine_figure." + std::to_string(profile_id);
}
}  // namespace

std::vector<int64_t> RecordStore::ready_profile_ids(const Profile& want) {
    // The profile rows lookup's candidates are filed under (candidate_song_ids
    // reads the same rows); rank_row then says which are Ready.
    std::string sql =
        "SELECT DISTINCT p.id, p.hyversion, p.rules_fp FROM records r"
        " JOIN profiles p ON p.id = r.profile_id WHERE p.chartmode=?";
    append_candidate_filter(sql, "p.");
    Stmt s = prepare_read(writer_.db, sql.c_str());
    bind_text(s, 1, want.chart_mode());
    bind_candidate_filter(s, 2, want.cap_query(), want.lens_part());
    const std::vector<uint8_t> fixed_fp = ready_rules_fp(rules_fingerprint_);
    std::vector<int64_t> out;
    while (step_row(s)) {
        const int64_t id = sqlite3_column_int64(s, 0);
        // rank_row's last fact is a record's (a failure kind a later build
        // wrote). A profile row holds no failure, and a failure record keeps
        // no path rows (failure_record), so it is true here.
        if (rank_row(column_text(s, 1), column_blob(s, 2), id, fixed_fp, results_,
                     /*kind_known=*/true)
                .ready())
            out.push_back(id);
    }
    return out;
}

std::vector<MissingHardestRow> RecordStore::rows_missing_hardest(const Profile& profile) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    std::vector<MissingHardestRow> out;
    const std::vector<int64_t> ids = ready_profile_ids(profile);
    if (ids.empty()) return out;
    // Which charts the library lists, and the copy that names each, are
    // ChartIndex's answers.
    const ChartIndex library = chart_index();
    // A row needs the figure when its own columns say the path holds one of
    // the things engine_hardest_ms reads. path_row_of writes those columns
    // from the same walk, so this picks a row exactly when the engine would
    // give its path a figure, and replays no path that has none.
    const std::string sql =
        "SELECT song_id, profile_id, rank, path, score, sqin_count, sqout_count"
        " FROM record_paths WHERE profile_id IN (" + placeholders(ids.size()) +
        ") AND hardest_ms IS NULL"
        " AND (sqin_count > 0 OR sqout_count > 0 OR hardest_efill IS NOT NULL)"
        " ORDER BY song_id, profile_id, rank";
    Stmt s = prepare_read(writer_.db, sql.c_str());
    for (size_t i = 0; i < ids.size(); ++i) sqlite3_bind_int64(s, static_cast<int>(i + 1), ids[i]);
    while (step_row(s)) {
        MissingHardestRow row;
        row.song_id = ChartHash::from_stored_text(column_text(s, 0));
        const ChartLibraryEntry* copy = library.naming(row.song_id);
        if (!copy) continue;
        row.profile_id = sqlite3_column_int64(s, 1);
        row.rank = sqlite3_column_int(s, 2);
        row.path = column_text(s, 3);
        row.score = sqlite3_column_int64(s, 4);
        row.sqin_count = sqlite3_column_int(s, 5);
        row.sqout_count = sqlite3_column_int(s, 6);
        row.notespath = copy->notespath;
        row.sig = copy->sig;
        out.push_back(std::move(row));
    }
    return out;
}

void RecordStore::set_hardest(const ChartHash& song_id, int64_t profile_id,
                              const std::vector<HardestFigure>& figures) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    in_transaction([&] {
        for (const HardestFigure& f : figures) {
            CachedStmt s = use_write(writer_.db, writer_.stmt_cache,
                "UPDATE record_paths SET hardest_ms=?"
                " WHERE song_id=? AND profile_id=? AND rank=? AND hardest_ms IS NULL");
            sqlite3_bind_double(s, 1, f.hardest_ms);
            bind_text(s, 2, song_id.text());
            sqlite3_bind_int64(s, 3, profile_id);
            sqlite3_bind_int(s, 4, f.rank);
            step_done(s, "set_hardest");
        }
    });
}

bool RecordStore::hardest_figure_filled(const Profile& profile) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    for (int64_t id : ready_profile_ids(profile))
        if (!meta_get(hardest_filled_key(id))) return false;
    return true;
}

void RecordStore::mark_hardest_figure_filled(const Profile& profile) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    in_transaction([&] {
        for (int64_t id : ready_profile_ids(profile)) meta_set(hardest_filled_key(id), "1");
    });
}

// ---- chart library ------------------------------------------------------

namespace {

// How many characters the text `s` holds before its terminating zero.
constexpr size_t text_length(const char* s) {
    size_t n = 0;
    while (s[n]) ++n;
    return n;
}

// A column list held as text of its own, with room for `N` characters and
// the terminating zero.
template <size_t N>
struct ColumnListText {
    char text[N + 1];
};

// The column list `head`, a comma, a space and then the column list `tail`,
// at build time. `N` is the two lists' lengths plus the two joining
// characters.
template <size_t N>
constexpr ColumnListText<N> joined_column_lists(const char* head, const char* tail) {
    ColumnListText<N> out{};
    size_t i = 0;
    for (const char* c = head; *c; ++c) out.text[i++] = *c;
    out.text[i++] = ',';
    out.text[i++] = ' ';
    for (const char* c = tail; *c; ++c) out.text[i++] = *c;
    out.text[i] = '\0';
    return out;
}

// The charts table's columns before the song.ini ones (kSongIniColumnList,
// library_file.h), which follow them.
constexpr const char* kLibraryColumnsBeforeSongIni =
    "md5, name, artist, charter, album, path, folder, sig, stated_length_ms, delay_ms";
constexpr ColumnListText<text_length(kLibraryColumnsBeforeSongIni) + 2 +
                         text_length(kSongIniColumnList)>
    kLibraryColumnText = joined_column_lists<text_length(kLibraryColumnsBeforeSongIni) + 2 +
                                             text_length(kSongIniColumnList)>(
        kLibraryColumnsBeforeSongIni, kSongIniColumnList);

// The charts table's columns as one library entry fills them, in the order
// rebuild_chart_library writes them and read_library_entries reads them.
constexpr const char* kLibraryColumnList = kLibraryColumnText.text;
// Both walk the slots by hand, so the assert stops the build when the list
// grows and they don't.
static_assert(count_list_names(kLibraryColumnList) == 13,
              "rebuild_chart_library and read_library_entries walk thirteen slots: grow them "
              "with the list");

// LibraryOrder::ByName. The name compares byte for byte (the column has no
// COLLATE, so SQLite's BINARY), and copies of one name keep the order the scan
// wrote them in: rebuild_chart_library inserts in scan order into an emptied
// table, so rowid order is scan order. The charts_by_name index holds the rows
// in this order, so the whole-library read walks it without a sort.
constexpr const char* kByName = " ORDER BY name, rowid";

}  // namespace

// The query read_library_entries reads; callers add a WHERE or an ORDER BY.
std::string library_entry_select() {
    return std::string("SELECT ") + kLibraryColumnList + " FROM charts";
}

// Every row `s` (a library_entry_select query) steps to. Rows an older scan
// wrote never read their timing, drum keys or song.ini path: none, not "none
// stated"; `timing_read` (RecordStore::chart_meta_current) says which rows
// those are. `on_row`, when set, is told each row as it is read (RowsReadFn).
std::vector<ChartLibraryEntry> read_library_entries(sqlite3_stmt* s, bool timing_read,
                                                    const RowsReadFn& on_row) {
    std::vector<ChartLibraryEntry> out;
    while (step_row(s)) {
        ChartLibraryEntry e;
        e.md5 = ChartHash::from_stored_text(column_text(s, 0));
        e.title = column_text(s, 1);
        e.artist = column_text(s, 2);
        e.charter = column_text(s, 3);
        e.album = column_text(s, 4);
        e.notespath = column_text(s, 5);
        e.rootfolder = column_text(s, 6);
        e.sig = ChartFingerprint::from_text(column_text(s, 7));
        if (timing_read) {
            e.timing = ChartTimingMeta{column_opt_f64(s, 8), column_opt_f64(s, 9)};
            const std::optional<int64_t> five_lane = column_opt_i64(s, 10);
            const std::optional<int64_t> pro = column_opt_i64(s, 11);
            if (five_lane && pro) e.drum_keys = ChartDrumKeys{*five_lane != 0, *pro != 0};
            e.ini_path = column_text(s, 12);
        }
        out.push_back(std::move(e));
        if (on_row && !on_row(static_cast<int64_t>(out.size())))
            throw Cancelled("reading the chart list was stopped");
    }
    return out;
}

void RecordStore::rebuild_chart_library(const std::vector<ChartLibraryEntry>& items) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);

    // One transaction around the whole swap, opened before anything changes:
    // a failure anywhere rolls back to the previous scan's rows, which are
    // also the rescan cache. The table is emptied rather than dropped, so its
    // columns and index stay as they are.
    in_transaction([&] {
        exec("DELETE FROM charts");
        Stmt s = prepare_write(writer_.db,
            (std::string("INSERT INTO charts (") + kLibraryColumnList + ") VALUES (" +
             placeholders(count_list_names(kLibraryColumnList)) + ")")
                .c_str());
        for (const ChartLibraryEntry& item : items) {
            sqlite3_reset(s);
            bind_text(s, 1, item.md5.text());
            bind_text(s, 2, item.title);
            bind_text(s, 3, item.artist);
            bind_text(s, 4, item.charter);
            bind_text(s, 5, item.album);
            bind_text(s, 6, item.notespath);
            bind_text(s, 7, item.rootfolder);
            bind_text(s, 8, item.sig.stored_text());
            const ChartTimingMeta timing = item.timing.value_or(ChartTimingMeta{});
            bind_opt_f64(s, 9, timing.length_ms);
            bind_opt_f64(s, 10, timing.delay_ms);
            if (item.drum_keys) {
                sqlite3_bind_int(s, 11, item.drum_keys->five_lane_drums ? 1 : 0);
                sqlite3_bind_int(s, 12, item.drum_keys->pro_drums ? 1 : 0);
            } else {
                sqlite3_bind_null(s, 11);
                sqlite3_bind_null(s, 12);
            }
            if (item.ini_path.empty()) sqlite3_bind_null(s, 13);
            else bind_text(s, 13, item.ini_path);
            step_done(s, "rebuild_chart_library");
        }
        // What this scan no longer lists goes, in this transaction, so a
        // scan that fails deletes nothing (D87 item 4).
        purge_charts_not_in_library("rebuild_chart_library");
        // The readers that filled these rows answer for them (kChartMetaStamp).
        meta_set(kChartMetaKey, std::to_string(kChartMetaStamp.written));
    });
}

ChartLibraryCache RecordStore::chart_library_cache() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);

    ChartLibraryCache cache;
    // Rows the current readers didn't vouch for are no cache at all: a file
    // from before the stamp, or one an older reader filled (D51 call 12).
    // The next scan reads every chart once and stamps what it writes.
    if (!chart_meta_current()) return cache;

    Stmt s = prepare_read(writer_.db, library_entry_select().c_str());
    for (ChartLibraryEntry& e : read_library_entries(s, /*timing_read=*/true)) {
        if (!sig_can_show_unchanged(e.sig)) continue;
        std::string key = e.notespath;
        cache[std::move(key)] = std::move(e);
    }
    return cache;
}

namespace {

// RecordStore::chart_meta_current, read on the connection `db`. Every
// connection's answer is this one. The caller holds that connection's lock.
bool chart_meta_current_on(sqlite3* db) {
    const std::optional<std::string> stamp = meta_get_on(db, kChartMetaKey);
    return stamp && kChartMetaStamp.is_current(std::atoi(stamp->c_str()));
}

// RecordStore::chart_library_count, read on the connection `db`. Every
// connection's count is this one. The caller holds that connection's lock.
int64_t chart_library_count_on(sqlite3* db) {
    Stmt s = prepare_read(db, "SELECT COUNT(*) FROM charts");
    if (!step_row(s)) return 0;
    return sqlite3_column_int64(s, 0);
}

}  // namespace

bool RecordStore::chart_meta_current() { return chart_meta_current_on(writer_.db); }

int64_t RecordStore::chart_library_count() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return chart_library_count_on(writer_.db);
}

bool RecordStore::chart_library_out_of_date() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);

    return chart_library_count() > 0 && !chart_meta_current();
}

namespace {

// Opens `path` read-only (open_beside), for one share of the threaded chart
// list read or for a StoreReader. A failed open is a failed read (D73).
OwnedDb open_reader(const std::string& path) {
    return open_beside(path, SQLITE_OPEN_READONLY, ErrorKind::DatabaseRead,
                       "a read-only connection");
}

// Opens a read transaction on a StoreReader's connection `db` when none is
// open there; false when one already is, so the caller owns nothing to end.
// SQLite gives a read transaction one moment of the file. ReadTransaction
// and OwnReader's hold both open theirs here.
bool begin_read(sqlite3* db) {
    if (transaction_open(db)) return false;
    char* errmsg = nullptr;
    if (sqlite3_exec(db, "BEGIN", nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::string msg = errmsg ? errmsg : sqlite3_errmsg(db);
        sqlite3_free(errmsg);
        throw KindedError(ErrorKind::DatabaseRead, "starting a read failed: " + msg);
    }
    return true;
}

// Ends the read transaction begin_read opened, which lets a checkpoint pass
// it. A read transaction wrote nothing, so its end loses nothing. Never
// throws, since destructors call it.
void end_read(sqlite3* db) {
    if (transaction_open(db)) sqlite3_exec(db, "COMMIT", nullptr, nullptr, nullptr);
    rollback_if_open(db);
}

// The read transaction a StoreReader's outermost call runs in, opened by
// begin_read and ended when the call returns or throws. A call made inside
// one joins it.
class ReadTransaction {
public:
    explicit ReadTransaction(sqlite3* db) : db_(db), owns_(begin_read(db)) {}
    ~ReadTransaction() {
        if (owns_) end_read(db_);
    }
    ReadTransaction(const ReadTransaction&) = delete;
    ReadTransaction& operator=(const ReadTransaction&) = delete;

private:
    sqlite3* db_;
    // Whether this call opened the transaction, so it ends it.
    bool owns_;
};

// The threaded read a connection may hand the whole unsorted chart list to
// (RecordStore::read_chart_library_on_threads); empty for a connection that
// reads it alone.
using ThreadedLibraryRead = std::function<std::vector<ChartLibraryEntry>(
    const std::string& path, int64_t max_rowid, size_t shares, bool timing_read,
    const RowsReadFn& on_row)>;

// RecordStore::list_chart_library, read on `conn`. Every connection's chart
// list is this one, the timing check included. The caller holds conn's lock.
std::vector<ChartLibraryEntry> list_library_on(StoreConnection& conn, int offset, int limit,
                                               const RowsReadFn& on_row, LibraryOrder order,
                                               const ThreadedLibraryRead& threaded) {
    const bool timing_read = chart_meta_current_on(conn.db);
    // The whole library unsorted reads on threads, one connection each, split
    // by rowid. It needs a file the other connections can open
    // (shared_file_path), and no transaction open on this connection, whose
    // writes the others would not see.
    const std::string file = shared_file_path(conn.db);
    if (threaded && order == LibraryOrder::Unsorted && offset == 0 && limit < 0 &&
        !file.empty() && !transaction_open(conn.db)) {
        int64_t max_rowid = 0;
        {
            Stmt s = prepare_read(conn.db, "SELECT max(rowid) FROM charts");
            if (step_row(s)) max_rowid = sqlite3_column_int64(s, 0);
        }
        // One share per rowid at most, so no share is empty by its range.
        const size_t shares =
            max_rowid > 0 ? static_cast<size_t>(std::min<int64_t>(
                                static_cast<int64_t>(kLibraryOpenThreads), max_rowid))
                          : 1;
        if (shares > 1) return threaded(file, max_rowid, shares, timing_read, on_row);
    }
    // Unsorted asks for no order, so SQLite reads the table without a sort.
    const char* order_by = order == LibraryOrder::Unsorted ? "" : kByName;
    Stmt s = prepare_read(conn.db,
                          (library_entry_select() + order_by + " LIMIT ? OFFSET ?").c_str());
    sqlite3_bind_int(s, 1, limit);
    sqlite3_bind_int(s, 2, offset);
    return read_library_entries(s, timing_read, on_row);
}

// RecordStore::list_chart_library_copies, read on `conn`. Every connection's
// copies read is this one. The caller holds conn's lock.
std::vector<ChartLibraryEntry> library_copies_on(StoreConnection& conn, const ChartHash& md5) {
    const bool timing_read = chart_meta_current_on(conn.db);
    Stmt s = prepare_read(conn.db, (library_entry_select() + " WHERE md5 = ?" + kByName).c_str());
    bind_text(s, 1, md5.text());
    return read_library_entries(s, timing_read);
}

// RecordStore::chart_index, read on the connection `db`. Every connection's
// chart index is this one, the timing check included. The caller holds that
// connection's lock.
ChartIndex chart_index_on(sqlite3* db) {
    // rebuild_chart_library inserts the rows in the scan's order, so rowid
    // order is scan order.
    const bool timing_read = chart_meta_current_on(db);
    Stmt s = prepare_read(db, (library_entry_select() + " ORDER BY rowid").c_str());
    return ChartIndex::from_rows(read_library_entries(s, timing_read));
}

}  // namespace

// ---- StoreReader ------------------------------------------------------------

StoreReader::StoreReader(RecordStore& store, std::string path)
    : store_(store), path_(std::move(path)) {}

StoreReader::~StoreReader() { close(); }

void StoreReader::close() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    conn_.close();
}

void StoreReader::open_if_closed() {
    if (conn_.db) return;
    // The forced failure opens a file that is not there, so the open fails
    // as a real one does, with SQLite's own words.
    const bool forced = store_.fail_next_reader_open_for_test_.exchange(false);
    conn_.db = open_reader(forced ? path_ + "-not-there" : path_).release();
}

void StoreReader::open_now() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
}

bool StoreReader::begin_hold() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    return begin_read(conn_.db);
}

void StoreReader::end_hold() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    if (conn_.db) end_read(conn_.db);
}

std::vector<RecordLookup> StoreReader::lookup(const std::vector<ChartHash>& song_ids,
                                              const Profile& want) {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return lookup_on(conn_, store_.rules_fingerprint_, store_.results_, song_ids, want,
                     store_.between_lookup_reads_for_test_);
}

std::unordered_map<ChartHash, RecordStatus> StoreReader::settled_song_ids(const Profile& want) {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return settled_on(conn_, store_.rules_fingerprint_, store_.results_, want,
                      store_.between_lookup_reads_for_test_);
}

std::vector<ChartLibraryEntry> StoreReader::list_chart_library(int offset, int limit,
                                                               const RowsReadFn& on_row,
                                                               LibraryOrder order) {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return list_library_on(conn_, offset, limit, on_row, order, {});
}

std::vector<ChartLibraryEntry> StoreReader::list_chart_library_copies(const ChartHash& md5) {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return library_copies_on(conn_, md5);
}

int64_t StoreReader::record_count() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return record_count_on(conn_.db);
}

int64_t StoreReader::chart_library_count() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return chart_library_count_on(conn_.db);
}

ChartIndex StoreReader::chart_index() {
    std::lock_guard<std::recursive_mutex> lock(conn_.mutex);
    open_if_closed();
    const ReadTransaction one_moment(conn_.db);
    return chart_index_on(conn_.db);
}

// ---- OwnReader --------------------------------------------------------------

OwnReader::OwnReader(RecordStore& store, const std::string& path)
    : own_(path.empty() ? std::unique_ptr<StoreReader>()
                        : std::make_unique<StoreReader>(store, path)),
      reads_(own_ ? static_cast<StoreReads&>(*own_) : static_cast<StoreReads&>(store)) {
    if (own_) own_->open_now();
}

OwnReader::~OwnReader() = default;

OwnReader::Hold::~Hold() {
    if (owns_) OwnReader::end_hold(*reader_);
}

void OwnReader::end_hold(StoreReader& reader) { reader.end_hold(); }

OwnReader::Hold OwnReader::hold() {
    const bool owns = own_ && own_->begin_hold();
    return Hold(own_.get(), owns);
}

std::vector<ChartLibraryEntry> RecordStore::read_chart_library_on_threads(
    const std::string& path, int64_t max_rowid, size_t shares, bool timing_read,
    const RowsReadFn& on_row) {
    // Every connection opens here, on the calling thread, before any share
    // reads, so an open that fails fails the whole read with nothing read.
    // The store's own connection stays open all the while, so the new
    // connections find the WAL index built and never race to rebuild it. A
    // lock a new connection's first read still meets for a moment is waited
    // out in open_beside (kBusyTimeoutMs), not failed at once.
    const int fail_at = fail_chart_list_reader_open_for_test_;
    fail_chart_list_reader_open_for_test_ = 0;
    std::vector<OwnedDb> readers;
    readers.reserve(shares);
    for (size_t k = 0; k < shares; ++k) {
        const bool forced = fail_at > 0 && static_cast<size_t>(fail_at) == k + 1;
        // The forced failure opens a file that is not there, so the open fails
        // as a real one does, with SQLite's own words.
        readers.push_back(open_reader(forced ? path + "-not-there" : path));
    }

    const std::string sql = library_entry_select() + " WHERE rowid > ? AND rowid <= ?";
    const int64_t n = static_cast<int64_t>(shares);
    // Rows read so far over every share, counted only when on_row is set.
    std::atomic<int64_t> rows_read{0};
    // Set by a share that failed or by an on_row that asked to stop; every
    // share checks it before each row and stops.
    std::atomic<bool> stop{false};
    // Helpers still reading; the calling thread reports until it is 0.
    std::atomic<size_t> helpers_reading{shares - 1};
    std::vector<std::vector<ChartLibraryEntry>> parts(shares);
    std::vector<std::exception_ptr> failures(shares);

    auto read_share = [&](size_t k, const RowsReadFn& on_share_row) {
        // The first share starts below every rowid and the last ends above
        // them all, so no row falls outside the shares.
        const int64_t kk = static_cast<int64_t>(k);
        const int64_t after = k == 0 ? std::numeric_limits<int64_t>::min() : max_rowid * kk / n;
        const int64_t upto =
            k + 1 == shares ? std::numeric_limits<int64_t>::max() : max_rowid * (kk + 1) / n;
        Stmt s = prepare_read(readers[k].get(), sql.c_str());
        sqlite3_bind_int64(s, 1, after);
        sqlite3_bind_int64(s, 2, upto);
        parts[k] = read_library_entries(s, timing_read, on_share_row);
    };

    // The helpers' shares: count each row, and stop when told. A Cancelled
    // here only means another share set `stop`, so it is no failure of its own.
    const bool counting = static_cast<bool>(on_row);
    const RowsReadFn helper_row = [&](int64_t) {
        if (stop.load(std::memory_order_relaxed)) return false;
        if (counting) rows_read.fetch_add(1, std::memory_order_relaxed);
        return true;
    };
    auto run_helper = [&](size_t k) {
        try {
            read_share(k, helper_row);
        } catch (const Cancelled&) {
        } catch (...) {
            failures[k] = std::current_exception();
            stop.store(true);
        }
        helpers_reading.fetch_sub(1);
    };

    // Only the calling thread tells on_row anything, so on_row runs on the
    // thread that called, as the one-connection read's does. It tells every
    // count from the last one told up to `now`, one call each, so on_row sees
    // the counts it would see from one connection (RowsReadFn). False means
    // on_row asked to stop: every share is then told to stop.
    int64_t reported = 0;
    const auto report_up_to = [&](int64_t now) {
        while (reported < now) {
            if (!on_row(++reported)) {
                stop.store(true);
                return false;
            }
        }
        return true;
    };

    // The calling thread's share. After each of its rows it reports every
    // row read so far, its own and the helpers'.
    bool stopped_by_other = false;
    const RowsReadFn caller_row = [&](int64_t) {
        if (stop.load(std::memory_order_relaxed)) {
            stopped_by_other = true;
            return false;
        }
        if (!counting) return true;
        rows_read.fetch_add(1, std::memory_order_relaxed);
        return report_up_to(rows_read.load(std::memory_order_relaxed));
    };

    std::vector<std::thread> helpers;
    helpers.reserve(shares - 1);
    // A helper that could not start leaves those that did to stop and join.
    try {
        for (size_t k = 1; k < shares; ++k) helpers.emplace_back(run_helper, k);
    } catch (...) {
        stop.store(true);
        for (std::thread& t : helpers) t.join();
        throw;
    }
    try {
        read_share(0, caller_row);
        // Its own share done, the calling thread goes on reporting the
        // helpers' rows while they read, so the count keeps moving and a
        // stop asked for now still stops them. It yields between looks
        // rather than sleeping, so it waits no set time.
        if (counting) {
            while (helpers_reading.load() > 0 && !stop.load(std::memory_order_relaxed)) {
                if (!report_up_to(rows_read.load(std::memory_order_relaxed)))
                    throw Cancelled("reading the chart list was stopped");
                std::this_thread::yield();
            }
        }
    } catch (...) {
        // A stop another share's failure set is that share's failure, below.
        if (!stopped_by_other) failures[0] = std::current_exception();
        stop.store(true);
    }
    for (std::thread& t : helpers) t.join();
    // The calling thread's own failure or stop first, then the first helper's.
    for (const std::exception_ptr& failure : failures)
        if (failure) std::rethrow_exception(failure);

    // Every helper has finished: the rows they read since the last look.
    if (counting && !report_up_to(rows_read.load()))
        throw Cancelled("reading the chart list was stopped");

    size_t count = 0;
    for (const std::vector<ChartLibraryEntry>& part : parts) count += part.size();
    std::vector<ChartLibraryEntry> out;
    out.reserve(count);
    for (std::vector<ChartLibraryEntry>& part : parts)
        for (ChartLibraryEntry& row : part) out.push_back(std::move(row));
    return out;
}

std::vector<ChartLibraryEntry> RecordStore::list_chart_library(int offset, int limit,
                                                               const RowsReadFn& on_row,
                                                               LibraryOrder order) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    // The lock is held through the threaded read too, as it needs.
    const ThreadedLibraryRead threaded = [this](const std::string& path, int64_t max_rowid,
                                                size_t shares, bool timing_read,
                                                const RowsReadFn& rows) {
        return read_chart_library_on_threads(path, max_rowid, shares, timing_read, rows);
    };
    return list_library_on(writer_, offset, limit, on_row, order, threaded);
}

std::vector<ChartLibraryEntry> RecordStore::list_chart_library_copies(const ChartHash& md5) {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return library_copies_on(writer_, md5);
}

ChartIndex RecordStore::chart_index() {
    std::lock_guard<std::recursive_mutex> lock(writer_.mutex);
    return chart_index_on(writer_.db);
}

}  // namespace hydra::store
