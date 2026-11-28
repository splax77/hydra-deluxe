#include "db_compare.h"

#include <algorithm>
#include <ostream>
#include <set>

#include <sqlite3.h>

#include "core/winstr.h"
#include "store/record_store.h"

namespace compare_db {

using hydra::store::bind_text;
using hydra::store::prepare_read;
using hydra::store::Stmt;
using hydra::store::step_row;

std::string column_string(sqlite3_stmt* s, int column) {
    const unsigned char* t = sqlite3_column_text(s, column);
    const int n = sqlite3_column_bytes(s, column);
    return t ? std::string(reinterpret_cast<const char*>(t), static_cast<size_t>(n)) : std::string();
}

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

namespace {

int64_t single_integer(sqlite3* db, const std::string& sql) {
    Stmt s = prepare_read(db, sql.c_str());
    if (!step_row(s)) throw CompareError("query returned no row: " + sql);
    return sqlite3_column_int64(s, 0);
}

// Reads the file's table list once, so a file that is not a database fails
// here with SQLite's own words rather than in the middle of the report.
void check_readable(sqlite3* db, const char* schema, const std::string& shown) {
    try {
        Stmt s = prepare_read(db, (std::string("SELECT count(*) FROM ") + schema + ".sqlite_master").c_str());
        while (step_row(s)) {
        }
    } catch (const std::runtime_error& e) {
        throw CompareError("can't read " + shown + ": " + e.what());
    }
}

// A name for a column the tool adds to a query, starting from `base`: one no
// compared column already has.
std::string added_column(const std::vector<std::string>& columns, std::string base) {
    while (contains(columns, base)) base += "_";
    return base;
}

// Fills in the naming copies' part of `result`: for each copies_column value
// both files hold, with more than one row in either, whether the first row in
// rowid order is the same in both. `selected` and `quoted` are compare_table's
// column lists. This mirrors the store's owner of which copy names a chart,
// ChartIndex::from_rows fed by chart_index_on's rowid-order read
// (src/store/record_store.cpp). The tool can't call it: the store reads a
// library only through a RecordStore, which opens its file for writing, while
// the tool reads both files read-only on one connection by schema name; and
// the owner keeps only the ChartLibraryEntry fields, where this compares every
// shared column.
void compare_naming(const FilePair& pair, const TableSpec& spec, const std::vector<std::string>& quoted,
                    const std::vector<std::string>& selected, size_t max_keys, TableResult& result) {
    if (spec.rows_sql)
        throw CompareError(spec.table + ": its naming copies are read from the table's own rows, "
                                        "so its rows can't come from another query");
    const std::string copies = quote_ident(spec.copies_column);
    const std::string table = quote_ident(spec.table);
    const std::string rank = quote_ident(added_column(spec.columns, "copy_rank"));
    const std::string value = quote_ident(added_column(spec.columns, "copy_value"));
    const std::string rows_of = quote_ident(added_column(spec.columns, "copy_rows"));

    // Each value one file holds, with how many rows hold it.
    auto values = [&](const char* schema) {
        return "SELECT " + copies + " COLLATE BINARY AS " + value + ", count(*) AS " + rows_of + " FROM " + schema +
               "." + table + " GROUP BY 1";
    };
    // The values both files hold, with more than one row in at least one.
    const std::string shared = "SELECT " + value + " FROM (" + values(kSchemaA) + " UNION ALL " + values(kSchemaB) +
                               ") GROUP BY " + value + " HAVING count(*) = 2 AND max(" + rows_of + ") > 1";
    // One file's first row of each of those values, in rowid order.
    auto first_rows = [&](const char* schema) {
        return "SELECT " + join(selected, ", ") + " FROM (SELECT " + join(quoted, ", ") +
               ", row_number() OVER (PARTITION BY " + copies + " COLLATE BINARY ORDER BY rowid) AS " + rank +
               " FROM " + schema + "." + table + ") WHERE " + rank + " = 1 AND " + copies + " COLLATE BINARY IN (" +
               shared + ")";
    };
    const std::string a_first = first_rows(kSchemaA);
    const std::string b_first = first_rows(kSchemaB);
    const std::string differing = "SELECT * FROM (" + a_first + " EXCEPT " + b_first + ") UNION ALL SELECT * FROM (" +
                                  b_first + " EXCEPT " + a_first + ")";
    const std::string differing_values = "SELECT DISTINCT " + copies + " FROM (" + differing + ")";

    result.naming_compared = single_integer(pair.db(), "SELECT count(*) FROM (" + shared + ")");
    result.naming_differ = single_integer(pair.db(), "SELECT count(*) FROM (" + differing_values + ")");
    if (result.naming_differ == 0 || max_keys == 0) return;
    Stmt s = prepare_read(pair.db(), ("SELECT quote(" + copies + ") FROM (" + differing_values + ") ORDER BY " +
                                      copies + " LIMIT ?1")
                                         .c_str());
    sqlite3_bind_int64(s, 1, static_cast<sqlite3_int64>(max_keys));
    while (step_row(s)) result.naming_differing_keys.push_back(spec.copies_column + "=" + column_string(s, 0));
}

}  // namespace

FilePair::FilePair(const std::string& a_utf8_path, const std::string& b_utf8_path) {
    // SQLITE_OPEN_READONLY without SQLITE_OPEN_URI: the path is a plain file
    // name, and ATTACH opens file B with the same flags (attachFunc in
    // sqlite3.c starts from db->openFlags), so both files are read-only.
    // File A opens through the store's open_sqlite. ATTACH takes file B's
    // path as SQL text, so it goes in win32_path's form, back in UTF-8, the
    // form open_sqlite hands SQLite for file A.
    const std::string b_path = hydra::wide_to_utf8(hydra::win32_path(b_utf8_path));
    if (hydra::store::open_sqlite(a_utf8_path, &db_, SQLITE_OPEN_READONLY) != SQLITE_OK) {
        const std::string msg = db_ ? sqlite3_errmsg(db_) : "out of memory";
        sqlite3_close(db_);
        db_ = nullptr;
        throw CompareError("can't open " + a_utf8_path + ": " + msg);
    }
    try {
        check_readable(db_, kSchemaA, a_utf8_path);
        // ATTACH counts as a read for prepare_read: sqlite3_stmt_readonly is
        // true for it (sqlite3.h), since it writes nothing to either file.
        Stmt attach = prepare_read(db_, (std::string("ATTACH DATABASE ?1 AS ") + kSchemaB).c_str());
        bind_text(attach, 1, b_path);
        try {
            step_row(attach);
        } catch (const std::runtime_error&) {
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
    const std::string sql = std::string("SELECT name FROM ") + schema +
                            ".sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite\\_%' ESCAPE '\\'"
                            " ORDER BY name";
    Stmt s = prepare_read(pair.db(), sql.c_str());
    std::vector<std::string> names;
    while (step_row(s)) names.push_back(column_string(s, 0));
    return names;
}

std::vector<std::string> column_names(const FilePair& pair, const char* schema, const std::string& table) {
    Stmt s = prepare_read(pair.db(), "SELECT name FROM pragma_table_info(?1, ?2) ORDER BY cid");
    bind_text(s, 1, table);
    bind_text(s, 2, schema);
    std::vector<std::string> names;
    while (step_row(s)) names.push_back(column_string(s, 0));
    return names;
}

std::vector<std::string> primary_key(const FilePair& pair, const char* schema, const std::string& table) {
    Stmt s = prepare_read(pair.db(), "SELECT name FROM pragma_table_info(?1, ?2) WHERE pk > 0 ORDER BY pk");
    bind_text(s, 1, table);
    bind_text(s, 2, schema);
    std::vector<std::string> names;
    while (step_row(s)) names.push_back(column_string(s, 0));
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
        if (whole_row) sql += ", count(*) AS " + quote_ident(added_column(spec.columns, "rows_alike"));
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
        const std::string sql = "SELECT " + join(shown, ", ") + " FROM (SELECT DISTINCT " + keys + " FROM (" +
                                differing + ")) ORDER BY " + keys + " LIMIT ?1";
        Stmt s = prepare_read(pair.db(), sql.c_str());
        sqlite3_bind_int64(s, 1, static_cast<sqlite3_int64>(max_keys));
        const std::vector<std::string>& key_names = whole_row ? spec.columns : spec.key;
        while (step_row(s)) {
            std::vector<std::string> parts;
            const int columns = sqlite3_column_count(s);
            for (int i = 0; i < columns; ++i)
                parts.push_back(key_names[static_cast<size_t>(i)] + "=" + column_string(s, i));
            result.differing_keys.push_back(join(parts, ", "));
        }
    }
    if (!spec.copies_column.empty() && contains(spec.columns, spec.copies_column))
        compare_naming(pair, spec, quoted, selected, max_keys, result);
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
    if (result.naming_compared > 0)
        out << "  naming copies: " << result.naming_compared << " compared, " << result.naming_differ << " differ\n";
    for (const std::string& k : result.naming_differing_keys) out << "  naming copy differs: " << k << "\n";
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
