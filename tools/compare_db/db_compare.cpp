#include "db_compare.h"

#include <algorithm>
#include <ostream>
#include <set>

#include <sqlite3.h>

#include "core/winstr.h"

namespace compare_db {
namespace {

// A prepared statement that finalizes itself.
class Statement {
public:
    Statement(sqlite3* db, const std::string& sql) : db_(db) {
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK)
            throw CompareError(std::string("query failed: ") + sqlite3_errmsg(db));
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bind(int index, const std::string& text) {
        if (sqlite3_bind_text(stmt_, index, text.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
            throw CompareError(std::string("query failed: ") + sqlite3_errmsg(db_));
    }
    void bind(int index, int64_t value) {
        if (sqlite3_bind_int64(stmt_, index, value) != SQLITE_OK)
            throw CompareError(std::string("query failed: ") + sqlite3_errmsg(db_));
    }

    // True while a row is ready; false once the statement is done.
    bool step() {
        const int rc = sqlite3_step(stmt_);
        if (rc == SQLITE_ROW) return true;
        if (rc == SQLITE_DONE) return false;
        throw CompareError(std::string("query failed: ") + sqlite3_errmsg(db_));
    }

    std::string text(int column) const {
        const unsigned char* t = sqlite3_column_text(stmt_, column);
        return t ? reinterpret_cast<const char*>(t) : std::string();
    }
    int64_t integer(int column) const { return sqlite3_column_int64(stmt_, column); }
    int columns() const { return sqlite3_column_count(stmt_); }

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
};

// An SQL identifier, quoted so any table or column name reads as itself.
std::string quote_ident(const std::string& name) {
    std::string out = "\"";
    for (char c : name) {
        if (c == '"') out += '"';
        out += c;
    }
    out += '"';
    return out;
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

bool contains(const std::vector<std::string>& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

int64_t single_integer(sqlite3* db, const std::string& sql) {
    Statement s(db, sql);
    if (!s.step()) throw CompareError("query returned no row: " + sql);
    return s.integer(0);
}

// A path SQLite can hand to the wide Windows calls at any length: SQLite
// takes UTF-8, so win32_path's form goes back to UTF-8.
std::string sqlite_path(const std::string& utf8_path) {
    return hydra::wide_to_utf8(hydra::win32_path(utf8_path));
}

// Reads the file's table list once, so a file that is not a database fails
// here with SQLite's own words rather than in the middle of the report.
void check_readable(sqlite3* db, const char* schema, const std::string& shown) {
    char* err = nullptr;
    const std::string sql = std::string("SELECT count(*) FROM ") + schema + ".sqlite_master";
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        const std::string msg = err ? err : "unknown error";
        sqlite3_free(err);
        throw CompareError("can't read " + shown + ": " + msg);
    }
}

// The name of the column that counts how often a row appears, when the whole
// row is the key: one no compared column already has.
std::string count_column(const std::vector<std::string>& columns) {
    std::string name = "rows_alike";
    while (contains(columns, name)) name += "_";
    return name;
}

}  // namespace

FilePair::FilePair(const std::string& a_utf8_path, const std::string& b_utf8_path) {
    // SQLITE_OPEN_READONLY without SQLITE_OPEN_URI: the path is a plain file
    // name, and ATTACH opens file B with the same flags (attachFunc in
    // sqlite3.c starts from db->openFlags), so both files are read-only.
    if (sqlite3_open_v2(sqlite_path(a_utf8_path).c_str(), &db_, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        const std::string msg = db_ ? sqlite3_errmsg(db_) : "out of memory";
        sqlite3_close(db_);
        db_ = nullptr;
        throw CompareError("can't open " + a_utf8_path + ": " + msg);
    }
    try {
        check_readable(db_, kSchemaA, a_utf8_path);
        Statement attach(db_, std::string("ATTACH DATABASE ?1 AS ") + kSchemaB);
        attach.bind(1, sqlite_path(b_utf8_path));
        try {
            attach.step();
        } catch (const CompareError&) {
            throw CompareError("can't open " + b_utf8_path + ": " + sqlite3_errmsg(db_));
        }
        check_readable(db_, kSchemaB, b_utf8_path);
    } catch (...) {
        sqlite3_close(db_);
        db_ = nullptr;
        throw;
    }
}

FilePair::~FilePair() { sqlite3_close(db_); }

std::vector<std::string> table_names(const FilePair& pair, const char* schema) {
    Statement s(pair.db(), std::string("SELECT name FROM ") + schema +
                               ".sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite\\_%' ESCAPE '\\'"
                               " ORDER BY name");
    std::vector<std::string> names;
    while (s.step()) names.push_back(s.text(0));
    return names;
}

std::vector<std::string> column_names(const FilePair& pair, const char* schema, const std::string& table) {
    Statement s(pair.db(), "SELECT name FROM pragma_table_info(?1, ?2) ORDER BY cid");
    s.bind(1, table);
    s.bind(2, std::string(schema));
    std::vector<std::string> names;
    while (s.step()) names.push_back(s.text(0));
    return names;
}

std::vector<std::string> primary_key(const FilePair& pair, const char* schema, const std::string& table) {
    Statement s(pair.db(), "SELECT name FROM pragma_table_info(?1, ?2) WHERE pk > 0 ORDER BY pk");
    s.bind(1, table);
    s.bind(2, std::string(schema));
    std::vector<std::string> names;
    while (s.step()) names.push_back(s.text(0));
    return names;
}

TableSpec default_spec(const FilePair& pair, const std::string& table) {
    TableSpec spec;
    spec.table = table;
    const std::vector<std::string> b_columns = column_names(pair, kSchemaB, table);
    for (const std::string& c : column_names(pair, kSchemaA, table))
        if (contains(b_columns, c)) spec.columns.push_back(c);
    std::vector<std::string> key = primary_key(pair, kSchemaA, table);
    const bool key_shared = !key.empty() && std::all_of(key.begin(), key.end(), [&](const std::string& k) {
        return contains(spec.columns, k);
    });
    if (key_shared) spec.key = std::move(key);
    return spec;
}

TableResult compare_table(const FilePair& pair, const TableSpec& spec, size_t max_keys) {
    TableResult result;
    result.table = spec.table;
    const std::vector<std::string> a_columns = column_names(pair, kSchemaA, spec.table);
    const std::vector<std::string> b_columns = column_names(pair, kSchemaB, spec.table);
    for (const std::string& c : a_columns)
        if (!contains(b_columns, c)) result.columns_only_in_a.push_back(c);
    for (const std::string& c : b_columns)
        if (!contains(a_columns, c)) result.columns_only_in_b.push_back(c);
    if (spec.columns.empty()) return result;  // nothing both files share to compare

    // Each value is compared byte for byte (COLLATE BINARY), whatever
    // collation a column declares, so two values that differ only in letter
    // case never count as the same.
    std::vector<std::string> quoted, selected;
    for (const std::string& c : spec.columns) {
        quoted.push_back(quote_ident(c));
        selected.push_back(quote_ident(c) + " COLLATE BINARY AS " + quote_ident(c));
    }
    const bool whole_row = spec.key.empty();
    std::vector<std::string> key_quoted;
    for (const std::string& k : whole_row ? spec.columns : spec.key) key_quoted.push_back(quote_ident(k));

    auto rows = [&](const char* schema) {
        const std::string source = spec.rows_sql ? spec.rows_sql(schema)
                                                 : "SELECT " + join(quoted, ", ") + " FROM " + schema + "." +
                                                       quote_ident(spec.table);
        std::string sql = "SELECT " + join(selected, ", ");
        // With no key, a row that repeats is told apart only by how often it
        // appears, so the count is compared as one more value.
        if (whole_row) sql += ", count(*) AS " + quote_ident(count_column(spec.columns));
        sql += " FROM (" + source + ")";
        if (whole_row) {
            std::vector<std::string> group;
            for (const std::string& q : quoted) group.push_back(q + " COLLATE BINARY");
            sql += " GROUP BY " + join(group, ", ");
        }
        return sql;
    };
    const std::string a_rows = rows(kSchemaA);
    const std::string b_rows = rows(kSchemaB);
    const std::string keys = join(key_quoted, ", ");
    const std::string differing = "SELECT * FROM (" + a_rows + " EXCEPT " + b_rows + ") UNION ALL SELECT * FROM (" +
                                  b_rows + " EXCEPT " + a_rows + ")";

    result.rows_compared = single_integer(pair.db(), "SELECT count(*) FROM (SELECT " + keys + " FROM (" + a_rows +
                                                         ") UNION SELECT " + keys + " FROM (" + b_rows + "))");
    result.rows_differ =
        single_integer(pair.db(), "SELECT count(*) FROM (SELECT DISTINCT " + keys + " FROM (" + differing + "))");

    if (result.rows_differ > 0 && max_keys > 0) {
        std::vector<std::string> shown;
        for (const std::string& k : key_quoted) shown.push_back("quote(" + k + ")");
        Statement s(pair.db(), "SELECT " + join(shown, ", ") + " FROM (SELECT DISTINCT " + keys + " FROM (" +
                                   differing + ")) ORDER BY " + keys + " LIMIT ?1");
        s.bind(1, static_cast<int64_t>(max_keys));
        const std::vector<std::string>& key_names = whole_row ? spec.columns : spec.key;
        while (s.step()) {
            std::vector<std::string> parts;
            for (int i = 0; i < s.columns(); ++i) parts.push_back(key_names[static_cast<size_t>(i)] + "=" + s.text(i));
            result.differing_keys.push_back(join(parts, ", "));
        }
    }
    return result;
}

void print_result(std::ostream& out, const TableResult& result) {
    if (result.only_in_a) {
        out << result.table << ": only in A\n";
        return;
    }
    if (result.only_in_b) {
        out << result.table << ": only in B\n";
        return;
    }
    out << result.table << ": " << result.rows_compared << " rows compared, " << result.rows_differ << " differ\n";
    if (!result.columns_only_in_a.empty()) out << "  columns only in A: " << join(result.columns_only_in_a, ", ") << "\n";
    if (!result.columns_only_in_b.empty()) out << "  columns only in B: " << join(result.columns_only_in_b, ", ") << "\n";
    for (const std::string& k : result.differing_keys) out << "  differs: " << k << "\n";
}

bool compare_files(const std::string& a_utf8_path, const std::string& b_utf8_path, std::ostream& out,
                   const std::function<TableSpec(const FilePair&, const std::string&)>& spec_for) {
    FilePair pair(a_utf8_path, b_utf8_path);
    const std::vector<std::string> a_tables = table_names(pair, kSchemaA);
    const std::vector<std::string> b_tables = table_names(pair, kSchemaB);
    std::set<std::string> all(a_tables.begin(), a_tables.end());
    all.insert(b_tables.begin(), b_tables.end());

    bool same = true;
    for (const std::string& table : all) {
        TableResult result;
        if (!contains(b_tables, table)) {
            result.table = table;
            result.only_in_a = true;
        } else if (!contains(a_tables, table)) {
            result.table = table;
            result.only_in_b = true;
        } else {
            const TableSpec spec = spec_for ? spec_for(pair, table) : default_spec(pair, table);
            result = compare_table(pair, spec, kKeysShown);
        }
        print_result(out, result);
        if (result.differs()) same = false;
    }
    return same;
}

}  // namespace compare_db
