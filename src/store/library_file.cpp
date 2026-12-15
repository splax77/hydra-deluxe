#include "store/library_file.h"

#include <sqlite3.h>

#include <set>
#include <string_view>

#include "core/winstr.h"
#include "store/record_store.h"

namespace hydra::store {

namespace {

// A read-only look at one open file's tables. Every question returns false
// when SQLite fails, and `failed` says whether any did.
class TableProbe {
public:
    explicit TableProbe(sqlite3* db) : db_(db) {}

    // The names of the file's tables.
    std::set<std::string> tables() {
        std::set<std::string> names;
        each_row("SELECT name FROM sqlite_master WHERE type='table'",
                 [&](sqlite3_stmt* s) { names.insert(text(s, 0)); });
        return names;
    }

    // Whether `table` has a column named `column`.
    bool has_column(const std::string& table, const char* column) {
        bool found = false;
        each_row("PRAGMA table_info(\"" + table + "\")", [&](sqlite3_stmt* s) {
            if (text(s, 1) == column) found = true;
        });
        return found;
    }

    bool failed() const { return failed_; }

private:
    template <class F>
    void each_row(const std::string& sql, F on_row) {
        sqlite3_stmt* s = nullptr;
        if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &s, nullptr) != SQLITE_OK) {
            failed_ = true;
            sqlite3_finalize(s);
            return;
        }
        int rc;
        while ((rc = sqlite3_step(s)) == SQLITE_ROW) on_row(s);
        if (rc != SQLITE_DONE) failed_ = true;
        sqlite3_finalize(s);
    }

    static std::string text(sqlite3_stmt* s, int i) {
        const unsigned char* t = sqlite3_column_text(s, i);
        return t ? reinterpret_cast<const char*>(t) : "";
    }

    sqlite3* db_;
    bool failed_ = false;
};

// Whether the charts table is there without its album column. Reads false
// when SQLite fails; the caller asks probe.failed().
bool lacks_album(TableProbe& probe, const std::set<std::string>& tables) {
    return tables.count("charts") && !probe.has_column("charts", "album");
}

// Whether the charts table is there without every kSongIniColumnList column.
// Reads false when SQLite fails; the caller asks probe.failed().
bool lacks_song_ini(TableProbe& probe, const std::set<std::string>& tables) {
    if (!tables.count("charts")) return false;
    std::string_view rest = kSongIniColumnList;
    while (!rest.empty()) {
        const size_t comma = rest.find(',');
        std::string_view name = rest.substr(0, comma);
        while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
        if (!probe.has_column("charts", std::string(name).c_str())) return true;
        rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    }
    return false;
}

// Whether the profiles table is there without its early-fill window column.
// Reads false when SQLite fails; the caller asks probe.failed().
bool lacks_early_fill(TableProbe& probe, const std::set<std::string>& tables) {
    return tables.count("profiles") && !probe.has_column("profiles", kEarlyFillWindowColumn);
}

// Whether the profiles table is there without its song speed column. Reads
// false when SQLite fails; the caller asks probe.failed().
bool lacks_speed(TableProbe& probe, const std::set<std::string>& tables) {
    return tables.count("profiles") && !probe.has_column("profiles", kSpeedColumn);
}

// Whether the profiles table is there without its Safe paths column. Reads
// false when SQLite fails; the caller asks probe.failed().
bool lacks_safe_paths(TableProbe& probe, const std::set<std::string>& tables) {
    return tables.count("profiles") && !probe.has_column("profiles", kSafePathsColumn);
}

// The layouts, oldest first. Each test reads only what a release wrote; the
// releases themselves are in testdata/store/README.md.
LibraryFileKind kind_of(TableProbe& probe) {
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (tables.empty()) return LibraryFileKind::Fresh;

    // A paths table holds every path's details. No layout that still converts
    // has one: those keep summaries only.
    if (tables.count("paths")) return LibraryFileKind::TooOld;
    // A records table without profiles is Hydra 1.6's own, older than results.
    if (tables.count("records") && !probe.has_column("records", "profile_id"))
        return LibraryFileKind::TooOld;
    if (tables.count("results")) {
        // 2.2.0 to 2.7.0 wrote results with these three columns and no
        // structure blob; a file missing any of them, or still holding the
        // blob, was last opened by an older release.
        const bool convertible = !probe.has_column("results", "structure") &&
                                 probe.has_column("results", "stars") &&
                                 probe.has_column("results", "legacy_fills") &&
                                 probe.has_column("results", "rules_fp");
        if (probe.failed()) return LibraryFileKind::Unreadable;
        return convertible ? LibraryFileKind::Convertible : LibraryFileKind::TooOld;
    }
    // 2.8.0 wrote records without the two columns a stored failure fills.
    const bool lacks_failure_columns =
        tables.count("records") && !(probe.has_column("records", "failure_kind") &&
                                     probe.has_column("records", "failure_text"));
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_failure_columns) return LibraryFileKind::LacksFailureColumns;
    // The scan's album came after; a file a release before it wrote holds a
    // charts table without that column.
    const bool lacks_album_column = lacks_album(probe, tables);
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_album_column) return LibraryFileKind::LacksAlbumColumn;
    // Results saved per early-fill window came after the album; a file a
    // build before them wrote holds a profiles table without that column.
    const bool lacks_early_fill_column = lacks_early_fill(probe, tables);
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_early_fill_column) return LibraryFileKind::LacksEarlyFillColumn;
    // Results saved per song speed came after the early-fill window; a file a
    // build before them wrote holds a profiles table without that column.
    const bool lacks_speed_column = lacks_speed(probe, tables);
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_speed_column) return LibraryFileKind::LacksSpeedColumn;
    // Results saved per Safe paths setting came after the song speed; a file
    // a build before them wrote holds a profiles table without that column.
    const bool lacks_safe_paths_column = lacks_safe_paths(probe, tables);
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_safe_paths_column) return LibraryFileKind::LacksSafePathsColumn;
    // The scan's song.ini drum keys and path came after Safe paths; a file a
    // build before them wrote holds a charts table without those columns.
    const bool lacks_song_ini_columns = lacks_song_ini(probe, tables);
    if (probe.failed()) return LibraryFileKind::Unreadable;
    if (lacks_song_ini_columns) return LibraryFileKind::LacksSongIniColumns;
    return LibraryFileKind::Current;
}

}  // namespace

bool charts_table_lacks_album(sqlite3* db) {
    TableProbe probe(db);
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return true;
    return lacks_album(probe, tables) || probe.failed();
}

bool charts_table_lacks_song_ini(sqlite3* db) {
    TableProbe probe(db);
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return true;
    return lacks_song_ini(probe, tables) || probe.failed();
}

bool profiles_table_lacks_early_fill(sqlite3* db) {
    TableProbe probe(db);
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return true;
    return lacks_early_fill(probe, tables) || probe.failed();
}

bool profiles_table_lacks_speed(sqlite3* db) {
    TableProbe probe(db);
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return true;
    return lacks_speed(probe, tables) || probe.failed();
}

bool profiles_table_lacks_safe_paths(sqlite3* db) {
    TableProbe probe(db);
    const std::set<std::string> tables = probe.tables();
    if (probe.failed()) return true;
    return lacks_safe_paths(probe, tables) || probe.failed();
}

LibraryFileKind classify_library_file(const std::string& dbpath) {
    if (dbpath.empty() || dbpath == ":memory:") return LibraryFileKind::Fresh;
    if (!file_exists_utf8(dbpath)) return LibraryFileKind::Fresh;
    sqlite3* db = nullptr;
    // Read-write without create: the file exists, and a read-only open of a
    // WAL file could leave its side files behind.
    if (open_sqlite(dbpath, &db, SQLITE_OPEN_READWRITE) != SQLITE_OK) {
        sqlite3_close(db);
        return LibraryFileKind::Unreadable;
    }
    TableProbe probe(db);
    const LibraryFileKind kind = kind_of(probe);
    sqlite3_close(db);
    return kind;
}

}  // namespace hydra::store
