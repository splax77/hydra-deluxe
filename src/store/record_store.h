// SQLite-backed storage for analysis records (D87, D115). hydra.db keeps the
// chart library, one record per chart and profile, and `meta`.
//
//   * `profiles` — one row per set of settings a record is filed under: the
//     chart mode, the SP cap, the Lens (ms limit, score range, fill rule,
//     early-fill window and song speed),
//     the results stamp (stored_versions.h) and the hydra_rules.ini
//     fingerprint. A record made under other rules or by another build sits
//     under its own profile, beside this build's.
//   * `records` — one row per chart and profile: the record's own counts, or
//     a stored failure's kind and text (failure_record).
//   * `record_paths` — the record's kept paths, ranked from 1 (the best).
//   * `charts` — the chart library, one row per scanned file. A record's
//     names come from here (ChartIndex, store/chart_index.h).
//
// A Convertible file (store/library_file.h) held one `results` row per chart
// and settings instead. The first open by this build converts it into the
// three tables above, once (convert_results). A TooOld file is set aside or
// refused, as the caller's OldFilePolicy says; which file is which is
// classify_library_file's.
//
// Why the full settings and not just the cap: a run under a different ms
// limit or score range is a different answer, so each keeps its own record,
// and a lookup asks for the one it wants. The SP cap half of that identity is
// docs/adr/0003; lookups name the cap with a CapQuery and the rest with a Lens.

#ifndef HYDRA_STORE_RECORD_STORE_H
#define HYDRA_STORE_RECORD_STORE_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <string>
#include <vector>

#include "core/drum_keys.h"
#include "core/error_kind.h"
#include "core/model.h"
#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"
#include "store/library_file.h"
#include "store/stored_versions.h"  // ResultsGame, StoreResults
#include "core/rules.h"
#include "core/timing.h"

struct sqlite3;
struct sqlite3_stmt;

namespace hydra::store {

// Opens a SQLite database at a UTF-8 path of any length. The one place Hydra
// calls sqlite3_open: RecordStore and the tools both come through here.
// `flags` are sqlite3_open_v2's (SQLITE_OPEN_*). Returns its result code; *db
// is set even on failure, so the caller closes it either way.
int open_sqlite(const std::string& utf8_path, sqlite3** db, int flags);

// The summary columns computed from a record's best path. All fields are
// unset when the record has no paths (an empty/incompatible result);
// has_scored_best_path says which case a summary is.
struct PathSummary {
    std::optional<int64_t> score;
    std::optional<int> actcount;
    std::optional<int> maxskip;
    // The engine's figure, sign included (path_row_of); shown_timing applies
    // the needs-timing rule.
    std::optional<double> hardest_ms;
    std::optional<double> avgmult;
    std::optional<int> notecount;
    std::optional<int> sqin_count;
    std::optional<int> sqout_count;
    std::optional<int> pathcount;
    // The best path's star count by core/stars' path_stars (solo bonus left
    // out, as Clone Hero counts it).
    std::optional<int> stars;

    // Does this record have a scored best path? The one answer (D51 call 11):
    // a record with no paths has no score and so no facts. Read off `score`,
    // so every summary answers it the same way, whatever made it.
    bool has_scored_best_path() const { return score.has_value(); }

    // Every field, unset against set counting as a difference. Spelled out
    // rather than defaulted: this project builds as C++17.
    bool operator==(const PathSummary& other) const {
        return score == other.score && actcount == other.actcount &&
               maxskip == other.maxskip && hardest_ms == other.hardest_ms &&
               avgmult == other.avgmult && notecount == other.notecount &&
               sqin_count == other.sqin_count && sqout_count == other.sqout_count &&
               pathcount == other.pathcount && stars == other.stars;
    }
    bool operator!=(const PathSummary& other) const { return !(*this == other); }
};

// Which cap's record a lookup wants: at(N), the record analyzed at exactly N
// bars.
struct CapQuery {
    int exact = kCloneHeroSpCap;
    static CapQuery at(int cap) { return CapQuery{cap}; }
    // Spelled out rather than defaulted: this project builds as C++17.
    bool operator==(const CapQuery& other) const { return exact == other.exact; }
    bool operator!=(const CapQuery& other) const { return !(*this == other); }
};

// The store's one encode of the fill version for the profiles table's
// legacy_fills column, and its one decode. The decode reads any integer the
// encode never writes as neither rule, so its caller decides what such a row
// is.
int fill_rule_column(FillDeadlineRule rule);
std::optional<FillDeadlineRule> fill_rule_of_column(int value);

// Lens and Profile name it as a friend (it is defined further down).
class RecordStore;

// The rest of the settings a run happened under: the ms limit, the score
// range, the fill rule, the early-fill window, the song speed and Safe paths.
// Two runs of
// the same chart at the same cap under different lenses are two results,
// neither overwriting the other.
//
// Canonical form, so equal settings always compare equal: a disabled ms limit
// stores value 0, because the engine ignores the number when the limit is off
// -- "off at 10" and "off at 42" ran the identical search.
//
// The fields are private. Lens::from writes them, the store writes them when
// it reads an old row back, and tests reach them through LensTestDoor;
// everyone else reads them through the accessors below.
struct Lens {
private:
    // 1 = ms limit on, 0 = off. No lens carries -1, the store's "settings
    // unknown", so no lookup finds a row that holds it.
    int ms_enabled = 0;
    int ms_value = 0;
    // The score range's mode as its integer (app/depth_mode_int.h).
    int depth_mode = 0;
    int depth_value = 0;
    // Which Clone Hero version's fill rule the search ran under
    // (core/fill_rule.h). Part of the key, so a chart's 1.0 and 1.1 results
    // sit side by side; docs/adr/0010's notes say why. The profiles table
    // holds it as an integer: fill_rule_column and fill_rule_of_column, above,
    // are its one encode and one decode.
    FillDeadlineRule fill_rule = FillDeadlineRule::Ch11;
    // The early-fill window the search ran under, in whole ms
    // (HydraRecord::early_fill_window_ms). Part of the key, so a chart's
    // results at two windows sit side by side. A row saved before the store
    // kept it is filed under the default (add_early_fill_column).
    int efill_window_ms = static_cast<int>(kDefaultEarlyFillWindowMs);
    // The song speed the chart was read at, in whole percent
    // (HydraRecord::speed_percent). Part of the key, so a chart's results at
    // two speeds sit side by side. A row saved before the store kept it is
    // filed under the default (add_speed_column).
    int speed_percent = kNormalSpeedPercent;
    // 1 = the search ran with Safe paths on, 0 = off
    // (HydraRecord::safe_paths). Part of the key, so a chart's results with
    // the option on and off sit side by side. A row saved before the store
    // kept it is filed under off, the search it really ran
    // (add_safe_paths_column).
    int safe_paths = 0;

public:
    // `ms` is Settings::mslimit_value when the limit is on, nullopt when off.
    // `efill_window_ms` is the early-fill setting, `speed_percent` the song
    // speed setting and `safe_paths` the Safe paths setting.
    static Lens from(std::optional<int> ms, int depth_mode, int depth_value,
                     FillDeadlineRule fill_rule = FillDeadlineRule::Ch11,
                     int efill_window_ms = static_cast<int>(kDefaultEarlyFillWindowMs),
                     int speed_percent = kNormalSpeedPercent, bool safe_paths = false) {
        Lens lens;
        lens.ms_enabled = ms ? 1 : 0;
        lens.ms_value = ms ? *ms : 0;
        lens.depth_mode = depth_mode;
        lens.depth_value = depth_value;
        lens.fill_rule = fill_rule;
        lens.efill_window_ms = efill_window_ms;
        lens.speed_percent = speed_percent;
        lens.safe_paths = safe_paths ? 1 : 0;
        return lens;
    }

    // The fields, read-only.
    int ms_limit_on() const { return ms_enabled; }
    int ms_limit_value() const { return ms_value; }
    int depth_unit() const { return depth_mode; }
    int depth_amount() const { return depth_value; }
    FillDeadlineRule fill_deadline_rule() const { return fill_rule; }
    int early_fill_window_ms() const { return efill_window_ms; }
    int song_speed_percent() const { return speed_percent; }
    int safe_paths_on() const { return safe_paths; }

    // The store's old-row reader (RecordStore::convert_results) writes the
    // fields as the row holds them.
    friend class RecordStore;
    // Tests set one field through this door (tests/doors/store_profile_door.h).
    friend struct LensTestDoor;

    // Spelled out rather than defaulted: this project builds as C++17.
    bool operator==(const Lens& other) const {
        return ms_enabled == other.ms_enabled && ms_value == other.ms_value &&
               depth_mode == other.depth_mode && depth_value == other.depth_value &&
               fill_rule == other.fill_rule && efill_window_ms == other.efill_window_ms &&
               speed_percent == other.speed_percent && safe_paths == other.safe_paths;
    }
    bool operator!=(const Lens& other) const { return !(*this == other); }
};

struct Profile;

}  // namespace hydra::store

namespace hydra::app {
struct Settings;
enum class GameMode;
// Settings::profile's one helper, defined beside it in app/config.cpp. It is
// declared here so Profile can name it as its friend.
store::Profile join_profile(const Settings& settings, GameMode mode);
}  // namespace hydra::app

namespace hydra::store {

// A profile: the settings a record is filed under, without the chart. That
// is the chart mode, the SP cap (ADR-0003) and the lens. The store adds the
// results stamp and the rules fingerprint itself when it files or looks up a
// record. A lookup asks with this and the charts' ids. app::join_profile is
// the one function that puts the three parts together.
//
// The fields and the three-part constructor are private. The constructor is
// written out, not defaulted: a defaulted one would leave Profile an
// aggregate, and Profile{a, b, c} would still compile anywhere.
struct Profile {
private:
    std::string chartmode;
    CapQuery cap;
    Lens lens;

    Profile(std::string mode_key, CapQuery cap_at, Lens lens_of)
        : chartmode(std::move(mode_key)), cap(cap_at), lens(lens_of) {}

public:
    // An empty profile, for a member that is filled in later by copying a
    // whole profile into it. Nothing outside the friends sets its parts.
    Profile() = default;

    // The three parts, read-only.
    const std::string& chart_mode() const { return chartmode; }
    const CapQuery& cap_query() const { return cap; }
    const Lens& lens_part() const { return lens; }

    friend Profile app::join_profile(const app::Settings& settings, app::GameMode mode);
    // The store's old-row reader (RecordStore::convert_results) builds the
    // profile a row was filed under.
    friend class RecordStore;
    // Tests build a profile from literal parts through this door
    // (tests/doors/store_profile_door.h).
    friend struct ProfileTestDoor;

    // Spelled out rather than defaulted: this project builds as C++17.
    bool operator==(const Profile& other) const {
        return chartmode == other.chartmode && cap == other.cap && lens == other.lens;
    }
    bool operator!=(const Profile& other) const { return !(*this == other); }
};

// The results version this build stamps on a row of `results` (ADR 0018; not
// the app version). For
// the store and its own tests only -- production callers must not compare
// version stamps themselves; ask a lookup for its RecordStatus instead.
std::string current_record_version(const StoreResults& results = {});

// The rules fingerprint a profile row must carry, as its rules_fp column holds
// it, to be Ready under `stamp`. For the store, its tests, and hydra_bench's
// --as-ready, which stamps a scratch copy with it.
std::vector<uint8_t> ready_rules_fp(const core::RulesStamp& stamp);

// The SQL that lists the profiles whose records this build can never read. A
// save's purge deletes by it, and a batch asks with it whether there is
// anything to delete (RecordStore::BatchWrites), so the two cannot disagree.
// For the store and its tests.
std::string unreadable_profiles_sql(const StoreResults& results = {});

// What a stored-row lookup found. The store is the only place that decides
// whether a row is usable: NotAnalyzed (no row at all), Stale (a row another
// Hydra version wrote, or one made under other rules -- its numbers are not
// trusted), Ready (a real result -- which may legitimately have zero paths),
// or CantAnalyze (a stored failure this build and these rules wrote: the
// chart's own content stops the analysis, failure_record).
enum class RecordStatus { NotAnalyzed, Stale, Ready, CantAnalyze };

struct ChartTimingMeta;
class SongLength;

}  // namespace hydra::store

namespace hydra {
class Song;
}  // namespace hydra

namespace hydra::app {
// The one maker of a SongLength with a value, defined in app/analysis.cpp. It
// is declared here so SongLength can name it as its friend.
store::SongLength analysis_song_length(const std::optional<store::ChartTimingMeta>& scanned,
                                       const std::string& notespath, const Song& song);
}  // namespace hydra::app

namespace hydra::store {

// A song's length as app::analysis_song_length found it. read() says whether
// the length was worked out; a length the owner gave none for has read() set
// and no ms(). A default one is not read. Nothing stores it: the click shows
// it.
class SongLength {
public:
    SongLength() = default;

    bool read() const { return read_; }
    std::optional<double> ms() const { return ms_; }

private:
    friend SongLength app::analysis_song_length(const std::optional<ChartTimingMeta>& scanned,
                                                const std::string& notespath, const Song& song);
    // Parameter names differ from read() and ms(), so none hides a member.
    SongLength(bool was_read, std::optional<double> length_ms)
        : read_(was_read), ms_(length_ms) {}
    static SongLength found(std::optional<double> length_ms) { return SongLength{true, length_ms}; }

    bool read_ = false;
    std::optional<double> ms_;
};

// ---- records (D115) --------------------------------------------------------

// How many paths a record keeps, best first, and so the most the path report
// can show for one chart.
inline constexpr int kPathsPerRecord = 5;

// One kept path of a record: a record_paths row.
struct PathRow {
    int rank = 1;  // the path's place in its record, 1 = best
    std::string path;  // the pathstring
    int64_t score = 0;
    int actcount = 0;
    int maxskip = 0;
    // The engine's figure, sign included (path_row_of); shown_timing applies
    // the needs-timing rule.
    std::optional<double> hardest_ms;
    std::optional<double> hardest_efill;  // the path's hardest E0 early fill
    double avgmult = 0.0;  // unrounded; format_avg_mult rounds it for display
    int sqin_count = 0;
    int sqout_count = 0;
    bool optimal = false;  // HydraRecord::is_optimal

    // Every column. Spelled out rather than defaulted: this project builds as
    // C++17.
    bool operator==(const PathRow& other) const {
        return rank == other.rank && path == other.path && score == other.score &&
               actcount == other.actcount && maxskip == other.maxskip &&
               hardest_ms == other.hardest_ms && hardest_efill == other.hardest_efill &&
               avgmult == other.avgmult && sqin_count == other.sqin_count &&
               sqout_count == other.sqout_count && optimal == other.optimal;
    }
    bool operator!=(const PathRow& other) const { return !(*this == other); }
};

// A saved path whose hardest figure an older build may have left empty, so
// the app can replay it and fill the figure in: one record_paths row, as
// RecordStore::rows_missing_hardest finds it, with the library copy that
// names its chart (ChartIndex::naming).
struct MissingHardestRow {
    // The row's key: its chart, the profile row it is filed under, its rank.
    store::ChartHash song_id;
    int64_t profile_id = 0;
    int rank = 1;
    // The row's own columns a replay is checked against.
    std::string path;  // the pathstring
    int64_t score = 0;
    int sqin_count = 0;
    int sqout_count = 0;
    // The naming copy's chart file and the signature the scan saved for it.
    std::string notespath;
    store::ChartFingerprint sig;
};

// One figure RecordStore::set_hardest writes: the engine's figure for the
// path at `rank`.
struct HardestFigure {
    int rank = 1;
    double hardest_ms = 0.0;
};

// One record: a chart's saved result under one profile.
struct RecordRow {
    store::ChartHash song_id;  // lowercase hex (ADR 0028)
    int pathcount = 0;  // every kept path, roots and variants (HydraRecord::all_paths)
    std::optional<int> stars;  // rank 1's star count; unset when there are no paths
    int notecount = 0;
    // Rank order, at most kPathsPerRecord. Empty means the chart was analyzed
    // and kept no paths, or that the record is a failure.
    std::vector<PathRow> paths;
    // Set on a failure record (failure_record) and only there: the failure's
    // kind, one of core/error_kind.h's remembered kinds, and the thrower's raw
    // text. A screen words the kind through app::plain_error, never from a
    // stored sentence.
    std::optional<ErrorKind> failure_kind;
    std::string failure_text;

    // The library's view of the record, read off rank 1 and the record's own
    // columns. Every field is unset when there are no paths, so
    // PathSummary::has_scored_best_path keeps its meaning (D51 call 11).
    PathSummary summary() const;
    // Does this record have a scored best path? Its summary's answer
    // (PathSummary::has_scored_best_path), the one owner of the question.
    bool has_scored_best_path() const { return summary().has_scored_best_path(); }
    // The record's best path as text: rank 1's, or empty when the record kept
    // no paths. Every screen and tool that shows a record's best path reads it
    // here.
    std::string best_path_text() const;

    // Every column and every path, so a fresh record can be compared with the
    // stored one. Spelled out rather than defaulted: this project builds as
    // C++17.
    bool operator==(const RecordRow& other) const {
        return song_id == other.song_id && pathcount == other.pathcount &&
               stars == other.stars && notecount == other.notecount && paths == other.paths &&
               failure_kind == other.failure_kind && failure_text == other.failure_text;
    }
    bool operator!=(const RecordRow& other) const { return !(*this == other); }
};

// What an analysis becomes before it is saved. It holds no db connection, so
// a worker thread can build it off the main store.
struct PreparedRecord {
    Profile profile;
    // HydraRecord::rules_fingerprint. A failure record has no analysis and so
    // no fingerprint of its own: the save files it under the rules the store
    // runs (RecordStore::save).
    uint64_t rules_fp = 0;
    RecordRow record;
};

// The one place an analysis becomes a record and its path rows. Throws
// std::invalid_argument if the analysis carries no sp_cap (every analyzer
// result does), if the profile's cap isn't the cap it was analyzed at, if the
// profile's lens has the ms limit on at a value it wasn't analyzed under (or
// off when it was), if the lens names the other fill rule, or if the lens's
// early-fill window isn't the one it was analyzed under: each mismatch would
// file the analysis under settings it doesn't belong to.
PreparedRecord prepare_record(store::ChartHash song_id, const Profile& profile,
                              const HydraRecord& analysis);

// The record an analysis becomes, with no profile check: prepare_record's own
// step, for a reader that has no profile (hydra_replay's result block) or
// must not throw (the click's fallback when saving failed). A record that is
// saved goes through prepare_record, so it is checked against its profile.
RecordRow record_of(store::ChartHash song_id, const HydraRecord& analysis);

// The one place a failed analysis becomes a record: a failure record for
// `song_id` under `profile`, with no paths, no stars and note count 0, that
// carries `kind` and `text` (the thrower's raw what()). Throws
// std::invalid_argument when `kind` is not remembered (remembered_failure in
// core/error_kind.h): only those are stored.
PreparedRecord failure_record(store::ChartHash song_id, const Profile& profile, ErrorKind kind,
                              std::string text);

// What a record lookup found. `record` is filled only when status is Ready:
// a Stale record's numbers came from a build or rules this one doesn't trust.
struct RecordLookup {
    RecordStatus status = RecordStatus::NotAnalyzed;
    // Why a Stale record is Stale; both can be true, neither is when not
    // Stale. The library's row tooltip names the cause.
    bool stale_build = false;  // another Hydra build
    bool stale_rules = false;  // analyzed under other rules
    RecordRow record;
    // Set only when status is CantAnalyze: the stored failure's kind and raw
    // text (RecordRow::failure_kind, failure_text).
    std::optional<ErrorKind> failure_kind;
    std::string failure_text;
};

// What a chart's own metadata states about its timing, read by the scan with
// its names (app::discover_charts, app::read_chart_timing_meta): the song's
// length, which app::song_length_ms turns into the song's one length (D75),
// and the delay that moves it into chart time. Both in ms, both empty when
// the metadata states none (app::stated_length_ms says which lengths count).
struct ChartTimingMeta {
    std::optional<double> length_ms;
    std::optional<double> delay_ms;

    // Spelled out rather than defaulted: this project builds as C++17.
    bool operator==(const ChartTimingMeta& other) const {
        return length_ms == other.length_ms && delay_ms == other.delay_ms;
    }
    bool operator!=(const ChartTimingMeta& other) const { return !(*this == other); }
};

// One scanned chart file, as browsed in the library table. It lives in the
// same db file as the records.
// `sig` is the chart's fingerprint (app::chart_files_sig says what it
// covers) that powers the rescan cache (see chart_library_cache). The
// Preview's changed-chart check and the click read it too, through
// app::chart_changed_since, to skip re-hashing the file.
struct ChartLibraryEntry {
    store::ChartHash md5;
    std::string title;
    std::string artist;
    std::string charter;
    std::string notespath;
    std::string rootfolder;
    store::ChartFingerprint sig;
    // Empty for a chart that names no album, and for a row an older scan
    // wrote; a stale stamp drops those from the rescan cache (kChartMetaStamp).
    std::string album;
    // Empty for a row an older scan wrote, before the scan read timing
    // (list_chart_library says which rows those are). Whoever needs it then
    // reads it from the chart's files (app::chart_timing_meta).
    std::optional<ChartTimingMeta> timing;
    // What the scan read from a folder chart's song.ini: its two drum keys
    // (chart_drum_keys in parse/song.h reads them) and the song.ini's own
    // path. Both empty for a .sng or .srb chart, which has no song.ini, and
    // for a row an older scan wrote, as `timing` is.
    std::optional<ChartDrumKeys> drum_keys;
    std::string ini_path;
};

// What a rescan can reuse for a chart whose files are unchanged: the stored
// entry, keyed by notespath, valid while `sig` still matches what the walk
// sees on disk. Only rows the current readers stamped are listed, so every
// entry's timing is set (chart_library_cache).
using ChartLibraryCache = std::unordered_map<std::string, ChartLibraryEntry>;

// The most charts one save group holds: the user's choice (D86 addendum). A
// bigger group commits less often, so it writes less to the log; a full one
// holds the store's lock, and its charts' reports, for longer. When a group
// closes sooner: see run_batch's flush_group (app/analysis.cpp).
inline constexpr int kSaveGroupSize = 1024;
// How many pages the WAL log grows between checkpoints while a batch runs
// (D86 item 3). RecordStore::BatchWrites' checkpoint thread folds the log in
// each time.
inline constexpr int kBatchWalAutocheckpointPages = 10000;
// SQLite's own default for that threshold (SQLITE_DEFAULT_WAL_AUTOCHECKPOINT
// in sqlite3.c), which BatchWrites puts back when the batch ends.
inline constexpr int kSqliteWalAutocheckpointPages = 1000;
// The most bytes the WAL file keeps after a checkpoint resets it, set on every
// open (D93): about SQLite's default 1,000-page checkpoint, so the log
// never sits at its high-water size. Firefox ships the same default for the
// same reason (Mozilla bug 1820478).
inline constexpr int kJournalSizeLimitBytes = 4194304;

// ---- opening, and converting a Convertible file ----------------------------

// The name an older file's profiles table goes by while
// RecordStore::add_early_fill_column rebuilds it. Named here so a test can
// leave a table of that name in the way and see the rebuild undone.
inline constexpr const char* kProfilesBeforeEarlyFillTable = "profiles_before_efill";
// The same for RecordStore::add_speed_column.
inline constexpr const char* kProfilesBeforeSpeedTable = "profiles_before_speed";
// The same for RecordStore::add_safe_paths_column.
inline constexpr const char* kProfilesBeforeSafePathsTable = "profiles_before_safe_paths";

// What the store is doing while it opens, in the order the steps run. An open
// of a file this build already wrote reports Opening alone.
enum class OpenStep {
    Opening,            // the journal settings and the tables
    ConvertingRecords,  // convert_results turning a Convertible file's results into records
};

// One progress report from an opening store.
struct OpenProgress {
    OpenStep step = OpenStep::Opening;
    // ConvertingRecords only: the rows converted so far, and the rows the
    // step will convert, both counted from the file itself. Zero otherwise.
    int64_t rows_done = 0;
    int64_t rows_total = 0;
};

// Called at every step change and, while ConvertingRecords, once per row
// converted. A false return asks the store to stop: it leaves the old file as
// it was and the constructor throws KindedError(ErrorKind::Cancelled). Called
// on the thread that builds the store, never after the constructor returns.
using OpenProgressFn = std::function<bool(const OpenProgress&)>;

// Called by RecordStore::list_chart_library once per row it reads, with the
// rows read so far. A false return stops the read: list_chart_library throws
// Cancelled (core/error_kind.h) and the store answers later calls as before.
using RowsReadFn = std::function<bool(int64_t rows_read)>;

// The order RecordStore hands library rows over in. ByName is by the stored
// name; its SQL clause in record_store.cpp (kByName) says exactly how.
// Unsorted promises no order, so SQLite reads the table without a sort: for a
// reader that sorts the rows itself (ui::read_library, whose LibraryModel
// sorts on the shown text). Scan order has its own one reader,
// RecordStore::chart_index.
enum class LibraryOrder { ByName, Unsorted };

// How many threads the library's open works on at once, the calling thread
// included: it does the first share and 7 helpers do the rest. Both
// threaded steps of the open use it: RecordStore::list_chart_library's whole
// unsorted read, and ui::LibraryModel::set_charts' row build. The count is
// the user's ruling "8 threads" (docs/agents/rulings/code-and-engine.md);
// hydra_bench --open counts threads the same way.
inline constexpr size_t kLibraryOpenThreads = 8;

// ---- the store's own statement and row readers ------------------------------
// RecordStore compiles, steps and reads its rows through these. They are
// declared here so hydra_bench's --open mode can build the same row objects
// from connections of its own, and write its --as-ready stamp the way the
// store writes (tools/bench.cpp). Their comments in record_store.cpp say what
// each does.

// A compiled statement, finalized when it goes. Movable but not copyable: a
// copy would finalize the same handle twice.
struct Stmt {
    sqlite3_stmt* p = nullptr;
    Stmt() = default;
    Stmt(Stmt&& other) noexcept;
    Stmt& operator=(Stmt&& other) noexcept;
    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;
    ~Stmt();
    operator sqlite3_stmt*() const { return p; }
};
Stmt prepare_read(sqlite3* db, const char* sql);
Stmt prepare_write(sqlite3* db, const char* sql);
bool step_row(sqlite3_stmt* s);
void step_done(sqlite3_stmt* s, const std::string& what);
void bind_text(sqlite3_stmt* s, int i, const std::string& v);
void bind_blob(sqlite3_stmt* s, int i, const std::vector<uint8_t>& v);
std::string library_entry_select();
std::vector<ChartLibraryEntry> read_library_entries(sqlite3_stmt* s, bool timing_read,
                                                    const RowsReadFn& on_row = {});
std::string path_row_columns(const char* a);
std::optional<PathRow> read_path_row(sqlite3_stmt* s, int idx, int rank);

class ChartIndex;  // store/chart_index.h

// One connection to the store's file: its handle, the lock over its sqlite
// calls, and its compiled statements. A read written over a connection
// answers on any connection the store holds. RecordStore holds the writer's,
// and a StoreReader holds a read-only one.
struct StoreConnection {
    sqlite3* db = nullptr;
    // The rule: this lock covers sqlite calls and nothing else. A prepared
    // statement is compiled, stepped, reset and finalized with the lock held,
    // because all four are sqlite calls.
    std::recursive_mutex mutex;
    // Compiled statements kept for reuse, keyed by their SQL, so each
    // statement is compiled once per connection. Used and reset under the
    // lock; close() finalizes them before the connection closes.
    std::unordered_map<std::string, sqlite3_stmt*> stmt_cache;

    StoreConnection() = default;
    StoreConnection(const StoreConnection&) = delete;
    StoreConnection& operator=(const StoreConnection&) = delete;
    // Finalizes the cached statements, then closes the handle. A statement
    // still compiled keeps the connection from closing.
    void close();
};

// The store's reads that code which only reads takes. RecordStore is one,
// answering on its own connection; RecordStore::reader() hands out the one a
// reading caller asks. Each method's rule is in RecordStore's comment of the
// same name.
class StoreReads {
public:
    virtual ~StoreReads() = default;
    virtual std::vector<RecordLookup> lookup(const std::vector<store::ChartHash>& song_ids,
                                             const Profile& want) = 0;
    RecordLookup lookup_one(const store::ChartHash& song_id, const Profile& want) {
        return lookup({song_id}, want).front();
    }
    virtual std::unordered_map<store::ChartHash, RecordStatus> settled_song_ids(
        const Profile& want) = 0;
    virtual std::vector<ChartLibraryEntry> list_chart_library(
        int offset, int limit, const RowsReadFn& on_row = {},
        LibraryOrder order = LibraryOrder::ByName) = 0;
    virtual std::vector<ChartLibraryEntry> list_chart_library_copies(const store::ChartHash& md5) = 0;
    // Whether the store holds any record, the one thing code outside the
    // store asks of record_count (app::holds_results).
    bool holds_any_record() { return record_count() > 0; }
    virtual int64_t chart_library_count() = 0;
    virtual ChartIndex chart_index() = 0;

    // Tests read the raw count through this door (tests/doors/record_store_door.h).
    friend struct RecordStoreTestDoor;

protected:
    StoreReads() = default;
    StoreReads(const StoreReads&) = default;
    StoreReads& operator=(const StoreReads&) = default;

private:
    // The raw count holds_any_record asks. Code outside the store asks only
    // holds_any_record; tests read the count through RecordStoreTestDoor.
    virtual int64_t record_count() = 0;
};

class RecordStore;

// A read-only connection to a store's file, answering StoreReads with the
// store's own rules fingerprint and the same code the store reads with.
// RecordStore::reader() hands one out. It opens at its first read, through
// open_reader in record_store.cpp, and a failed open is a failed read; the
// next read tries again. Each outermost call runs in one read transaction, so
// it sees one moment of the file, and nothing stays open between calls. The
// store must outlive it.
class StoreReader : public StoreReads {
public:
    // `path`: the store's file, as shared_file_path in record_store.cpp gives it.
    StoreReader(RecordStore& store, std::string path);
    ~StoreReader() override;
    StoreReader(const StoreReader&) = delete;
    StoreReader& operator=(const StoreReader&) = delete;

    std::vector<RecordLookup> lookup(const std::vector<store::ChartHash>& song_ids,
                                     const Profile& want) override;
    std::unordered_map<store::ChartHash, RecordStatus> settled_song_ids(const Profile& want) override;
    // The whole library unsorted is read on this one connection too, inside
    // the call's one read transaction, never on threads.
    std::vector<ChartLibraryEntry> list_chart_library(
        int offset, int limit, const RowsReadFn& on_row = {},
        LibraryOrder order = LibraryOrder::ByName) override;
    std::vector<ChartLibraryEntry> list_chart_library_copies(const store::ChartHash& md5) override;
    int64_t chart_library_count() override;
    ChartIndex chart_index() override;
    // Closes the connection; a later read opens it again.
    void close();

private:
    // Private as StoreReads' is (StoreReads::holds_any_record asks it).
    int64_t record_count() override;
    // Opens it at once, and gives its hold (OwnReader::Hold).
    friend class OwnReader;
    RecordStore& store_;
    std::string path_;
    StoreConnection conn_;
    // Opens conn_ when it is closed. The caller holds conn_'s lock.
    void open_if_closed();
    // Opens conn_ now, so an open that fails throws here. Takes conn_'s lock.
    void open_now();
    // Opens the read transaction a hold keeps, which every call made until
    // end_hold joins; false when one is already open, so the caller owns
    // nothing to end. Takes conn_'s lock.
    bool begin_hold();
    // Ends the read transaction begin_hold opened. Takes conn_'s lock.
    void end_hold();
};

// A reader a caller owns (RecordStore::open_own_reader), for code that makes
// several reads and wants them to see one moment of the file: a hold keeps
// one read transaction open across them. For a store with a file it is a
// StoreReader of its own, opened at once. For a store with none (":memory:")
// it reads through the store, and its hold does nothing. The store must
// outlive it, and it must outlive its holds.
class OwnReader {
public:
    // While it lives, every call on its reader joins one read transaction, so
    // every call sees the file as it was at the first read made under it. It
    // must end before its reader goes.
    class Hold {
    public:
        ~Hold();
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

    private:
        friend class OwnReader;
        Hold(StoreReader* reader, bool owns) : reader_(reader), owns_(owns) {}
        StoreReader* reader_;
        // Whether this hold opened the read transaction, so it ends it.
        bool owns_;
    };

    ~OwnReader();
    OwnReader(const OwnReader&) = delete;
    OwnReader& operator=(const OwnReader&) = delete;

    // The reads: its own StoreReader, or the store itself for a store with
    // no file, each answering unchanged.
    StoreReads& reads() { return reads_; }

    // Opens a hold (Hold). A hold opened inside another owns nothing, and the
    // outer one decides when the moment ends.
    [[nodiscard]] Hold hold();

private:
    // Only RecordStore::open_own_reader makes one.
    friend class RecordStore;
    // `path`: the store's file, or empty for a store with none.
    OwnReader(RecordStore& store, const std::string& path);
    // The reader's own connection; null for a store with no file.
    std::unique_ptr<StoreReader> own_;
    // What reads() hands out: own_, or the store itself.
    StoreReads& reads_;
    // Hold's end, which only OwnReader may ask of a StoreReader.
    static void end_hold(StoreReader& reader);
};

}  // namespace hydra::store

namespace hydra::app {
struct BatchPlan;
struct BatchRun;
enum class BatchItems;
struct BatchCallbacks;
// The one function that saves a scan as the library and the one that opens
// and commits save groups, defined in app/analysis.cpp. They are declared
// here so RecordStore can name them as its friends.
std::optional<std::string> save_scan_as_library(store::RecordStore&,
                                                const std::vector<store::ChartLibraryEntry>& items);
void run_batch(const BatchPlan& plan, const BatchRun& run, store::RecordStore& store,
               int worker_count, BatchItems from, const BatchCallbacks& callbacks);
}  // namespace hydra::app

namespace hydra::store {

class RecordStore : public StoreReads {
public:
    // The library's rebuild is save_scan_as_library's, and the save groups
    // are run_batch's.
    friend std::optional<std::string> app::save_scan_as_library(
        RecordStore& store, const std::vector<ChartLibraryEntry>& items);
    friend void app::run_batch(const app::BatchPlan& plan, const app::BatchRun& run,
                               RecordStore& store, int worker_count, app::BatchItems from,
                               const app::BatchCallbacks& callbacks);
    // Tests reach the rebuild, the save groups and the tests' open through
    // this door (tests/doors/record_store_door.h).
    friend struct RecordStoreTestDoor;

    // dbpath may be ":memory:" for an ephemeral store (used by tests).
    // old_files: what to do with a file too old to convert (OldFilePolicy,
    // store/library_file.h). rules_fingerprint: core::RulesStamp::of() the
    // rules this process runs under. A row stamped with any other fingerprint
    // reads Stale. core::RulesStamp::none() (a bad hydra_rules.ini) makes every
    // row Stale. progress: told what the open is doing (OpenProgressFn); empty
    // for a caller with nothing to show. results: which game's results the
    // file holds (StoreResults, store/stored_versions.h), so which results
    // stamp every save writes, every lookup reads as current and every save's
    // purge keeps; a row with any other stamp, such as the other game's,
    // reads Stale.
    //
    // Throws KindedError: Cancelled when `progress` asked to stop,
    // OldLibraryRefused for a file too old to convert under Refuse,
    // OldLibrarySetAsideFailed when SetAside could not rename it,
    // DatabaseUpgrade when converting a Convertible file failed with the
    // file whole, and DatabaseOpen for any other failed open.
    RecordStore(const std::string& dbpath, OldFilePolicy old_files,
                core::RulesStamp rules_fingerprint, OpenProgressFn progress = {},
                StoreResults results = {});
    ~RecordStore();

    RecordStore(const RecordStore&) = delete;
    RecordStore& operator=(const RecordStore&) = delete;

    void close();

    // Where this open set a file too old to convert aside
    // (OldFilePolicy::SetAside), so the app can say so; empty when it set
    // nothing aside.
    const std::optional<std::string>& set_aside_path() const { return set_aside_path_; }

    // ---- writing ----------------------------------------------------------

    // The one save (D115). In one transaction, or one SAVEPOINT of the open
    // save group when there is one: deletes the chart's records under every
    // profile whose results stamp this build cannot read, in any mode; files
    // the record under its profile, this build's stamp and its rules,
    // replacing the chart's record there. A profile left with no records
    // stays until the store next opens (drop_empty_profiles). A record made
    // under other rules stays (D51 call 8). While a batch runs, the delete is
    // skipped when the batch knows no such profile exists (BatchWrites).
    //
    // A failure record (failure_record) is saved the same way, under the rules
    // this store runs, so it replaces a real record and its paths, and a real
    // record replaces it. Throws std::invalid_argument for a failure record
    // when the store runs no rules (core::RulesStamp::none()), which no
    // record may be filed under.
    void save(const PreparedRecord& prepared);
    // Test seam: save, but with the record filed under the stamp `build`
    // instead of this build's, as if another Hydra version had saved it. A
    // test stores an old-build record this way (it reads Stale for another
    // build).
    void save_under_build_for_test(const PreparedRecord& prepared, const std::string& build);
    // Test seam: every save calls `fn` on the saving thread after each of its
    // steps that makes sqlite calls, the last one after its COMMIT or
    // RELEASE, so a test can check the store's lock at each. Empty to stop.
    void set_after_save_step_for_test(std::function<void()> fn) {
        after_save_step_for_test_ = std::move(fn);
    }
    // For the tests: tries the writer's lock (StoreConnection::mutex) and
    // lets it go again; true when another thread holds it. The lock is
    // recursive, so the thread that holds it always gets it: call this from
    // a thread other than the one being checked.
    bool writer_lock_held_by_other_thread_for_test();

    // Whether a save group is open. Opening and committing one is
    // app::run_batch's alone (begin_save_group, private below).
    bool save_group_open() const { return group_open_; }
    // True once a save inside the open group failed in a way that made SQLite
    // roll back the whole transaction (which failures do: see transaction_open
    // in record_store.cpp). Every later save in the group then throws, and so
    // does its commit.
    bool save_group_lost() const { return group_lost_; }
    // Test seam: the next commit_save_group throws as a failed COMMIT does,
    // after rolling the group back.
    void fail_next_group_commit_for_test() { fail_next_group_commit_ = true; }

    // What the saving connection does differently while a batch runs, held for
    // as long as the guard lives.
    //
    // The checkpoints (D86 item 3). While it lives the saving connection folds nothing in itself: a
    // thread with a connection of its own does, each time the WAL log has
    // grown by kBatchWalAutocheckpointPages (BatchCheckpoints in
    // record_store.cpp), so a save never waits for a checkpoint. The saving
    // connection also waits out a lock another connection holds for a moment
    // (kBusyTimeoutMs in record_store.cpp). When it ends, that thread ends,
    // the wait ends, one checkpoint writes every result into the
    // file and empties the log, and SQLite's own threshold comes back.
    //
    // The page cache. After each save group commits, the saving connection's
    // cache limit is raised to the file's own size when the file has outgrown
    // it (raise_batch_cache_limit), so a save does not read a page again that
    // an earlier group already read. The limit the guard found comes back when
    // it ends.
    //
    // The unreadable records. The guard asks once whether the store holds any
    // profile this build cannot read, and again each time a save adds a
    // profile. While the answer is no, a save skips the delete of such
    // records. A record another program files under such a profile meanwhile
    // stays until a later save of its chart, and no lookup shows it.
    //
    // A store with no file has no log and no page to read again, so there only
    // the last of the three applies.
    class BatchWrites {
    public:
        // Throws KindedError when the store cannot be read, or when the second
        // connection cannot open or read the file.
        explicit BatchWrites(RecordStore& store);
        ~BatchWrites();
        BatchWrites(const BatchWrites&) = delete;
        BatchWrites& operator=(const BatchWrites&) = delete;

    private:
        RecordStore& store_;
    };
    // For the tests: the saving connection's own automatic checkpoint
    // threshold in pages, 0 while it is switched off.
    int wal_autocheckpoint_for_test();
    // For the tests: the threshold the open BatchWrites guard's checkpoint
    // thread uses, in pages; -1 with no guard open.
    int batch_checkpoint_pages_for_test();
    // Test seam: sets the threshold of the open BatchWrites guard, and of
    // every later one on this store, to `pages`, so a few saves cross it.
    void set_wal_autocheckpoint_for_test(int pages);
    // Test seam: waits until the open BatchWrites guard has no checkpoint
    // running or waiting to run, then returns how many have copied pages into
    // the file since the guard opened; -1 with no guard open.
    int64_t wait_for_batch_checkpoints_for_test();
    // The connection's journal_size_limit in bytes, for the tests.
    int64_t journal_size_limit_for_test();
    // For the tests: how many pages the saving connection has read from the
    // file or its log because its cache did not hold them, since the store
    // opened; -1 when SQLite cannot say.
    int64_t page_reads_for_test();
    // For the tests: how many bytes of pages the saving connection's cache may
    // hold now.
    int64_t cache_limit_bytes_for_test();

    // ---- reading ------------------------------------------------------

    // The one status lookup (D115): one answer per entry of `song_ids`, in
    // the same order (a repeated id gets the same answer twice). The
    // candidates are the chart's records under `want`'s mode, cap and lens,
    // whatever their stamp and rules; the winner is Ready, CantAnalyze (a
    // readable winner that is a failure record), Stale (with why) or, with no
    // candidate, NotAnalyzed. A Ready answer carries the whole record, its
    // paths in rank order; a CantAnalyze answer carries the failure's kind and
    // text. A failure whose kind this build cannot name (a later build wrote
    // it) reads Stale for another build. Ids are sent in chunks under
    // SQLite's bound-value limit.
    std::vector<RecordLookup> lookup(const std::vector<store::ChartHash>& song_ids,
                                     const Profile& want) override;
    // lookup_one (StoreReads): lookup of one chart.
    // Every chart lookup calls Ready or CantAnalyze under `want`, with that
    // status: the charts that have a current result, which a batch skips.
    std::unordered_map<store::ChartHash, RecordStatus> settled_song_ids(const Profile& want) override;
    // The reads a caller that only reads goes through. A store with a file
    // hands back its StoreReader, whose own connection and lock never wait for
    // the writer's lock. A store with none (":memory:") cannot be opened
    // twice, so it hands back itself, and a read answers on its connection.
    StoreReads& reader();
    // A reader of the caller's own (OwnReader), on a connection of its own
    // opened now, so a failed open throws KindedError(DatabaseRead) from this
    // call. Unlike reader(), it offers a hold. The store must outlive it.
    std::unique_ptr<OwnReader> open_own_reader();
    // Test seam: the next open of any reader this store hands out fails, as
    // an open that fails does. It fires once.
    void fail_next_reader_open_for_test() { fail_next_reader_open_for_test_ = true; }
    // Test seam: every reader this store hands out calls `fn` between
    // lookup's two reads, so a test can save in between. Empty to stop.
    void set_between_lookup_reads_for_test(std::function<void()> fn) {
        between_lookup_reads_for_test_ = std::move(fn);
    }

    // ---- the saved hardest figure (PathRow::hardest_ms) -----------------
    //
    // An older build left a path's figure empty where this build saves the
    // engine's figure. The app fills those rows in once per profile by
    // replaying their saved paths. The store only says which rows, writes
    // what the app found and keeps the marker that the fill has run; it
    // reads no chart.

    // The rows the fill replays under `profile`: every Ready path row with
    // no saved figure whose own columns say engine_hardest_ms gives its path
    // one, and whose chart the library lists. In chart, profile row and rank
    // order. A profile the store holds
    // no Ready row for has none.
    std::vector<MissingHardestRow> rows_missing_hardest(const Profile& profile);
    // Writes `figures` onto chart `song_id`'s path rows under profile row
    // `profile_id` (MissingHardestRow's key), in one transaction, so a stop
    // between calls leaves whole charts done. A row that already holds a
    // figure keeps it, and a rank the record lacks changes nothing.
    void set_hardest(const store::ChartHash& song_id, int64_t profile_id,
                     const std::vector<HardestFigure>& figures);
    // Whether the fill has run for `profile`: every Ready profile row of it
    // carries the marker mark_hardest_figure_filled writes. True when it has
    // no Ready profile row, since then there is nothing to fill.
    bool hardest_figure_filled(const Profile& profile);
    // Marks every Ready profile row of `profile` as filled, in one
    // transaction. The marker is a meta row in the file, so it survives a
    // reopen.
    void mark_hardest_figure_filled(const Profile& profile);

    // ---- chart library (scan results) ----------------------------------

    // Replacing the whole library with a scan's rows is
    // app::save_scan_as_library's alone (rebuild_chart_library, private below).

    // One chart's files changed since the scan (D87 item 3): the library row
    // at `notespath` takes the hash and fingerprint the files now give, its
    // drum keys and song.ini path (read from the old files) are emptied, and
    // whatever the old hash leaves unlisted is deleted, by
    // purge_charts_not_in_library, in the same transaction. A path the
    // library doesn't list changes nothing. The hash can be the row's own,
    // for files only saved again (D96); ui::ViewJob::run decides when a
    // click calls this.
    void reidentify_chart(const std::string& notespath, const store::ChartHash& new_md5,
                          const store::ChartFingerprint& new_sig);

    // The previous scan's rows as a rescan cache (empty on a fresh db, or one
    // whose kChartMetaStamp is missing or not current). Read this BEFORE
    // rebuild_chart_library replaces the table.
    ChartLibraryCache chart_library_cache();

    // The whole library, in `order` (LibraryOrder). A negative limit means no
    // limit (SQLite's LIMIT convention). Searching is the library view's
    // (query_matches in app/library_query.h), not SQL's. Each entry's timing,
    // drum keys and song.ini path are set only when the table's
    // kChartMetaStamp is current, the stamp the scan that read them wrote;
    // rows an older scan wrote carry none. `on_row`,
    // when set, is told each row as it is read (RowsReadFn); empty for a
    // caller with nothing to show.
    //
    // The whole library unsorted (offset 0, no limit) from a file reads on
    // kLibraryOpenThreads threads, one read-only connection each
    // (read_chart_library_on_threads). on_row is still told every count, in
    // order, from the calling thread only, while the other threads read; a
    // stop it asks for stops every thread. A connection that fails to open
    // fails the whole read with ErrorKind::DatabaseRead and returns no rows.
    int64_t chart_library_count() override;
    std::vector<ChartLibraryEntry> list_chart_library(int offset, int limit,
                                                      const RowsReadFn& on_row = {},
                                                      LibraryOrder order = LibraryOrder::ByName) override;
    // Test seam: the next threaded chart list read fails to open its
    // `nth` reader connection (1 = the first), as an open that fails does.
    void fail_chart_list_reader_open_for_test(int nth) {
        fail_chart_list_reader_open_for_test_ = nth;
    }
    // Whether the library's rows came from a scan whose readers are no longer
    // current, so a new scan would read something the last one did not.
    // kChartMetaStamp owns which stamps count as current. An empty library is
    // never out of date.
    bool chart_library_out_of_date();
    // The library's rows for one chart, one per copy the scan listed, read
    // the way list_chart_library reads them, in LibraryOrder::ByName. A click
    // on a library row picks its copy from these (ui::AppState::select), and
    // so does a chart whose every copy is hidden (ui::AppState::select_chart).
    std::vector<ChartLibraryEntry> list_chart_library_copies(const store::ChartHash& md5) override;

    // The library's charts, their copies and naming copies (ChartIndex),
    // built from the library rows in the order the scan listed them.
    ChartIndex chart_index() override;

private:
    // ---- members each with one owner outside the store ------------------
    //
    // Each is reached only by its owner, a friend named at the top of the
    // class, and by tests through RecordStoreTestDoor.

    // The tests' open: the public constructor, with the OldFilePolicy this
    // one's definition in record_store.cpp passes it. Only RecordStoreTestDoor
    // reaches it, through its open and open_unique; shipped code opens a
    // store with the public constructor and names its own policy.
    // Owner: RecordStoreTestDoor (tests/doors/record_store_door.h).
    explicit RecordStore(const std::string& dbpath,
                         core::RulesStamp rules_fingerprint = core::default_stamp(),
                         OpenProgressFn progress = {},
                         StoreResults results = {});

    // Replaces the whole library with `items`: a scan always fully
    // supersedes the previous one. All or nothing: a failure keeps the
    // previous scan's rows. Stamps the table with kChartMetaStamp. In the
    // same transaction it deletes the results of every chart the library no
    // longer lists (D87 item 4; purge_charts_not_in_library).
    // Owner: app::save_scan_as_library.
    void rebuild_chart_library(const std::vector<ChartLibraryEntry>& items);

    // A save group (D86 item 1, and its addendum for the size): one
    // transaction around up to kSaveGroupSize save calls, which the batch's
    // writer opens so it commits once per group instead of once per chart.
    // begin_save_group takes the store lock and keeps it until
    // commit_save_group, so whatever else needs the lock waits at most one
    // group. Inside a group each save is its own SAVEPOINT, so a
    // save that fails still undoes only its own chart.
    // commit_save_group drops the lock whether or not it throws; when it
    // throws, the whole group was rolled back and none of it was kept.
    // Owner: app::run_batch.
    void begin_save_group();
    void commit_save_group();

    // How many real records the file holds, under any profile. A failure
    // record is not counted. Private as StoreReads' is
    // (StoreReads::holds_any_record asks it).
    int64_t record_count() override;

    // Reads the rules fingerprint and the two reader seams.
    friend class StoreReader;
    // The connection every write and every RecordStore read goes through.
    StoreConnection writer_;
    // The file other connections open beside the writer (shared_file_path in
    // record_store.cpp); empty for a store with none. Set when the store
    // opens, so a reader opened later never waits for the writer's lock.
    std::string shared_file_;
    // What reader() hands out for a store with a file; null for one with none.
    // Made when the store opens; close() closes it before the writer.
    std::unique_ptr<StoreReader> reader_;
    // The open BatchWrites guard's checkpoint thread and its connection; null
    // with no guard open. Read and written under the writer's lock. Defined
    // in record_store.cpp.
    class BatchCheckpoints;
    std::unique_ptr<BatchCheckpoints> batch_checkpoints_;
    // The threshold a BatchWrites guard starts with. Only
    // set_wal_autocheckpoint_for_test changes it.
    int batch_checkpoint_pages_ = kBatchWalAutocheckpointPages;
    // What the open BatchWrites guard knows and will put back; empty with no
    // guard open. Read and written under the writer's lock.
    struct BatchState {
        // holds_unreadable_profile's answer, asked when the guard opened and
        // after each profile row a save has added since.
        bool unreadable_profiles = false;
        // The statement that puts the cache limit back as the guard found it.
        // Empty for a store with no file, whose limit the guard leaves alone.
        std::string restore_cache_limit;
    };
    std::optional<BatchState> batch_;
    // Whether any profile row in the store is one unreadable_profiles_sql
    // lists. The caller holds the lock.
    bool holds_unreadable_profile();
    // Raises the saving connection's cache limit to the file's size in pages
    // when a guard is open and the file is bigger than the limit; never lowers
    // it. A failure leaves the limit as it was. The caller holds the lock.
    void raise_batch_cache_limit() noexcept;
    // What fail_next_reader_open_for_test set; the open it fails clears it.
    std::atomic<bool> fail_next_reader_open_for_test_{false};
    // What set_between_lookup_reads_for_test set.
    std::function<void()> between_lookup_reads_for_test_;
    // What set_after_save_step_for_test set, and the save's call of it.
    std::function<void()> after_save_step_for_test_;
    void after_save_step();
    // The fingerprint of the rules this process runs under. A row stamped
    // with anything but `fixed` reads Stale. Computed once, when the store
    // opens.
    core::RulesStamp rules_fingerprint_;
    // Whose results this store holds, so which results stamp a save writes
    // and a lookup reads as current. Set once, when the store opens.
    StoreResults results_;
    // What set_aside_path returns.
    std::optional<std::string> set_aside_path_;
    // The constructor's progress callback, held only while the constructor
    // runs and emptied before it returns.
    OpenProgressFn progress_;
    // Tells progress_ the open is at `step`; throws KindedError(Cancelled)
    // when it asks to stop.
    void report(OpenStep step, int64_t rows_done = 0, int64_t rows_total = 0);
    // list_chart_library's threaded read of the file at `path`: `shares`
    // rowid ranges up to `max_rowid`, each on its own read-only connection,
    // joined in share order. Called with the lock held, so the store's own
    // connection stays open while the others first read the file.
    std::vector<ChartLibraryEntry> read_chart_library_on_threads(const std::string& path,
                                                                 int64_t max_rowid, size_t shares,
                                                                 bool timing_read,
                                                                 const RowsReadFn& on_row);
    // What fail_chart_list_reader_open_for_test set; 0 when nothing is forced.
    int fail_chart_list_reader_open_for_test_ = 0;
    // The save group's state (begin_save_group). Written only by the thread
    // that holds the group, which also holds the lock.
    bool group_open_ = false;
    bool group_lost_ = false;
    bool fail_next_group_commit_ = false;
    // Runs a transaction-control statement (BEGIN, COMMIT, SAVEPOINT ...)
    // through the statement cache. The caller holds the lock.
    void ctl(const char* sql);
    // Begins the transaction of a save group or of a save on its own; while a
    // batch runs it takes the write lock at once. The caller holds the lock.
    void begin_save();

    // The constructor's work after the file opens: the journal settings, the
    // tables, and, by the file's kind (classify_library_file), the conversion
    // of a Convertible file, the failure columns a LacksFailureColumns file
    // gains, and the album column and the profiles' early-fill window and
    // song speed columns every kind older than Current gains; last, the
    // deletion of empty
    // profiles (drop_empty_profiles). The constructor
    // turns any throw from it into a failed open.
    void set_up_schema(LibraryFileKind kind);
    void exec(const char* sql);
    // Runs `work` inside one BEGIN ... COMMIT. A throw from it rolls back
    // and is rethrown. Defined in record_store.cpp, its only user. The save
    // paths keep their own frame: savepoints and save groups are another
    // shape.
    template <class F>
    void in_transaction(F work);
    // Makes the three record tables (profiles, records, record_paths) when
    // they are missing.
    void create_result_tables();
    // Turns a Convertible file's `results` table into records, once
    // (D115): every row becomes a record under its own profile (its own stamp
    // and rules), so a row this build cannot read reads Stale, as after any
    // stamp bump. Stored ids become lowercase, in `charts` too. Then `results`
    // is dropped, so a second open finds a Current file, and the retired
    // whole-file fill-rule label (kRetiredFillLabelKey) is deleted. One
    // transaction; a failure throws KindedError(DatabaseUpgrade) with the file
    // as it was.
    void convert_results();
    // Gives a LacksFailureColumns file's records table the two failure
    // columns, in one transaction; every record it holds keeps NULL in both,
    // so it reads as it did. A failure throws KindedError(DatabaseUpgrade)
    // with the file as it was. The results stamp does not move (ADR 0018):
    // no stored number changes.
    void add_failure_columns();
    // Gives the charts table its album column when it lacks one
    // (charts_table_lacks_album), in one transaction; every row it holds
    // reads an empty album until the next scan rewrites it. A failure throws
    // KindedError(DatabaseUpgrade) with the file as it was. Only the scan's
    // stamp moves for the album (kChartMetaStamp); the results stamp does not.
    void add_album_column();
    // Gives the charts table its kSongIniColumnList columns when it lacks
    // them (charts_table_lacks_song_ini), in one transaction; every row it
    // holds reads no drum keys and no song.ini path until the next scan
    // rewrites it. A failure throws KindedError(DatabaseUpgrade) with the
    // file as it was. Only the scan's stamp moves for these columns
    // (kChartMetaStamp); the results stamp does not.
    void add_song_ini_columns();
    // Gives the profiles table its early-fill window column when it lacks one
    // (profiles_table_lacks_early_fill), with the column in the table's
    // UNIQUE key too, so two profiles that differ only in the window never
    // collide. SQLite cannot add a column to a key in place, so the table is
    // rebuilt: renamed to kProfilesBeforeEarlyFillTable, made again from the
    // same SQL a new file uses, every row copied across with its id kept and
    // the default window (Lens::efill_window_ms), the default speed
    // (Lens::speed_percent) and Safe paths off (Lens::safe_paths), and the
    // old table dropped (rebuild_profiles).
    // records and record_paths name a profile by id, so they are untouched.
    // One transaction; a failure throws KindedError(DatabaseUpgrade) with the
    // file as it was.
    void add_early_fill_column();
    // Gives the profiles table its song speed column when it lacks one
    // (profiles_table_lacks_speed), the same way add_early_fill_column gives
    // it the window: rebuilt under kProfilesBeforeSpeedTable, every row copied
    // with the default speed (Lens::speed_percent) and Safe paths off
    // (Lens::safe_paths). It runs after add_early_fill_column, whose rebuild
    // already makes the column, so a file older than both columns is rebuilt
    // once.
    void add_speed_column();
    // Gives the profiles table its Safe paths column when it lacks one
    // (profiles_table_lacks_safe_paths), the same way add_speed_column gives
    // it the speed: rebuilt under kProfilesBeforeSafePathsTable, every row
    // copied with Safe paths off (Lens::safe_paths), the search those rows
    // really ran. It runs after add_speed_column, whose rebuild already makes
    // the column.
    void add_safe_paths_column();
    // The rebuild all three of those run, inside their transaction: renames
    // profiles to `old_table`, makes it again from the SQL a new file uses
    // (create_result_tables), copies every row's id, chart mode, cap, the
    // lens columns in `kept_lens`, stamp and rules fingerprint across, gives
    // the columns in `added_columns` the literal values in `added_values`, and
    // drops `old_table`.
    void rebuild_profiles(const char* old_table, const std::string& kept_lens,
                          const std::string& added_columns, const std::string& added_values);
    // Opens the writer's connection on `dbpath`, creating the file if it is missing; throws
    // KindedError(DatabaseOpen) when SQLite refuses.
    void open_file(const std::string& dbpath);
    // The frame of every save: takes the lock and runs `work`
    // in a SAVEPOINT of the open save group, or in a transaction of its own
    // when no group is open. A failure undoes only this chart's writes.
    template <class F>
    void in_save_frame(F work);
    // The body of save and save_under_build_for_test: `prepared` filed under
    // the stamp `build`, in the save frame.
    void save_under(const PreparedRecord& prepared, const std::string& build);
    // The body of every save: the purge and the record, as save says. `hyversion` is the stamp the record is filed
    // under. The caller holds the lock and an open transaction.
    void file_record(const Profile& profile, const std::string& hyversion, uint64_t rules_fp,
                     const RecordRow& record);
    // The ids of the profile rows a record is filed under, at `want`'s mode,
    // cap and lens, that rank_row reads as Ready. The caller holds the lock.
    std::vector<int64_t> ready_profile_ids(const Profile& want);
    // The id of the profile row for these settings, stamp and rules
    // fingerprint (the rules_fp column's bytes), inserted when there is none.
    // The caller holds the lock and an open transaction.
    int64_t profile_id_for(const Profile& profile, const std::string& hyversion,
                           const std::vector<uint8_t>& rules_fp);
    // Files `record` under profile `profile_id`: the chart's record and path
    // rows under that profile are replaced. The caller holds the lock and an
    // open transaction.
    void write_record(int64_t profile_id, const RecordRow& record);
    // Deletes every profile no record is filed under. It runs once, at the end
    // of set_up_schema, while the constructor still owns the store alone.
    // When another connection holds the file's write lock it deletes nothing
    // and returns; any other failure throws KindedError(DatabaseWrite).
    void drop_empty_profiles();
    // Deletes the records `where` names, and their path rows (an SQL
    // fragment over song_id and profile_id, which both tables have, bound by
    // `bind`). The caller holds the lock and an open transaction. `what`
    // names the write in the error message.
    void delete_records_where(const std::string& where,
                              const std::function<void(sqlite3_stmt*)>& bind,
                              const std::string& what);
    // Deletes the records of every chart the library no longer lists (D87
    // item 4). Which charts the library lists: not_in_library in
    // record_store.cpp. A listed chart keeps every row, in every chart mode,
    // Stale ones included. A database with no library rows loses every
    // result. The callers (rebuild_chart_library and reidentify_chart) own
    // the library and already hold the lock and an open transaction.
    // `caller` names the operation in the error message.
    void purge_charts_not_in_library(const char* caller);
    std::optional<std::string> meta_get(const std::string& key);
    void meta_set(const std::string& key, const std::string& value);
    // Whether the charts table's rows were read by this build's readers: its
    // stored kChartMetaStamp is current. The rescan cache and the library
    // listing's timing both ask it. Call under the lock.
    bool chart_meta_current();
};

}  // namespace hydra::store

#endif  // HYDRA_STORE_RECORD_STORE_H
