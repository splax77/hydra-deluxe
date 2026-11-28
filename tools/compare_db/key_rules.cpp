#include "key_rules.h"

#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>

#include <sqlite3.h>

namespace compare_db {
namespace {

// Each row's text values of a query whose parameters are all text.
std::vector<std::vector<std::string>> text_rows(const FilePair& pair, const std::string& sql,
                                                const std::vector<std::string>& params) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(pair.db(), sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        throw CompareError(std::string("query failed: ") + sqlite3_errmsg(pair.db()));
    std::vector<std::vector<std::string>> rows;
    int rc = SQLITE_OK;
    for (size_t i = 0; i < params.size() && rc == SQLITE_OK; ++i)
        rc = sqlite3_bind_text(stmt, static_cast<int>(i + 1), params[i].c_str(), -1, SQLITE_TRANSIENT);
    while (rc == SQLITE_OK || rc == SQLITE_ROW) {
        rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) break;
        std::vector<std::string> row;
        for (int c = 0; c < sqlite3_column_count(stmt); ++c) {
            const unsigned char* t = sqlite3_column_text(stmt, c);
            row.push_back(t ? reinterpret_cast<const char*>(t) : std::string());
        }
        rows.push_back(std::move(row));
    }
    const std::string msg = sqlite3_errmsg(pair.db());
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) throw CompareError("query failed: " + msg);
    return rows;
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

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// The file's name for itself in an error: A or B.
const char* shown(const char* schema) { return std::string(schema) == kSchemaA ? "A" : "B"; }

// The columns of the one UNIQUE constraint `table` declares in one file, in
// the constraint's order. A table with an INTEGER PRIMARY KEY has its number
// as that key, so the UNIQUE constraint is what the file says tells two of
// its rows apart.
std::vector<std::string> unique_columns(const FilePair& pair, const char* schema, const NumberedTable& numbered) {
    const std::string table = numbered.table;
    const auto key = text_rows(pair, "SELECT name, type FROM pragma_table_info(?1, ?2) WHERE pk > 0", {table, schema});
    if (key.size() != 1 || key[0][0] != numbered.id_column || upper(key[0][1]) != "INTEGER")
        throw CompareError(table + " in file " + shown(schema) + ": " + numbered.id_column +
                           " is not the table's INTEGER PRIMARY KEY, so its rows can't be matched");
    const auto indexes =
        text_rows(pair, "SELECT name FROM pragma_index_list(?1, ?2) WHERE origin = 'u'", {table, schema});
    if (indexes.size() != 1)
        throw CompareError(table + " in file " + shown(schema) + " declares " + std::to_string(indexes.size()) +
                           " UNIQUE constraints, not one, so its rows can't be matched");
    std::vector<std::string> columns;
    for (const auto& row :
         text_rows(pair, "SELECT name FROM pragma_index_info(?1, ?2) ORDER BY seqno", {indexes[0][0], schema}))
        columns.push_back(row[0]);
    if (columns.empty() || contains(columns, ""))
        throw CompareError(table + " in file " + shown(schema) +
                           ": its UNIQUE constraint is not a list of columns, so its rows can't be matched");
    return columns;
}

// The UNIQUE columns of a numbered table, the same in both files.
std::vector<std::string> shared_unique_columns(const FilePair& pair, const NumberedTable& numbered) {
    std::vector<std::string> a = unique_columns(pair, kSchemaA, numbered);
    const std::vector<std::string> b = unique_columns(pair, kSchemaB, numbered);
    if (a != b)
        throw CompareError(std::string(numbered.table) + ": file A names a row by (" + join(a, ", ") +
                           ") and file B by (" + join(b, ", ") + "), so their rows can't be matched");
    return a;
}

// Replaces `column` in `names` by `replacement`, in place, keeping the order.
void replace_column(std::vector<std::string>& names, const std::string& column,
                    const std::vector<std::string>& replacement) {
    const auto at = std::find(names.begin(), names.end(), column);
    if (at == names.end()) return;
    const auto pos = names.erase(at);
    names.insert(pos, replacement.begin(), replacement.end());
}

// One reference a table holds: the column, the table it names a row of, and
// that table's UNIQUE columns.
struct Reference {
    std::string column;
    const NumberedTable* target;
    std::vector<std::string> unique;
};

}  // namespace

TableSpec keyed_spec(const FilePair& pair, const std::string& table) {
    TableSpec spec = default_spec(pair, table);
    const std::vector<std::string> a_tables = table_names(pair, kSchemaA);
    const std::vector<std::string> b_tables = table_names(pair, kSchemaB);

    for (const NumberedTable& numbered : kNumberedTables) {
        if (table != numbered.table) continue;
        // Both files hold this table, or compare_files would not ask.
        const std::vector<std::string> unique = shared_unique_columns(pair, numbered);
        for (const std::string& c : unique)
            if (!contains(spec.columns, c))
                throw CompareError(table + ": UNIQUE column " + c + " is missing from one file");
        spec.columns.erase(std::remove(spec.columns.begin(), spec.columns.end(), numbered.id_column),
                           spec.columns.end());
        spec.key = unique;
        return spec;
    }

    std::vector<Reference> references;
    for (const NumberedTable& numbered : kNumberedTables) {
        if (!contains(spec.columns, numbered.referenced_as)) continue;
        const bool in_a = contains(a_tables, numbered.table);
        const bool in_b = contains(b_tables, numbered.table);
        // In neither file, the column is a plain value that names nothing.
        if (!in_a && !in_b) continue;
        if (!in_a || !in_b)
            throw CompareError(table + "." + numbered.referenced_as + " names a row of " + numbered.table +
                               ", which only file " + (in_a ? "A" : "B") + " holds, so its rows can't be matched");
        references.push_back({numbered.referenced_as, &numbered, shared_unique_columns(pair, numbered)});
    }
    if (references.empty()) return spec;

    // Each SELECT item, by the name compare_table reads it under.
    std::vector<std::string> items;
    for (const std::string& c : spec.columns) items.push_back("t." + quote_ident(c) + " AS " + quote_ident(c));
    // Each join's text after the schema name: `<table> AS nI ON nI.<id> = t.<column>`.
    std::vector<std::string> joins;
    for (size_t i = 0; i < references.size(); ++i) {
        const Reference& ref = references[i];
        const std::string alias = "n" + std::to_string(i);
        std::vector<std::string> named, named_items;
        for (const std::string& u : ref.unique) {
            const std::string name = ref.column + "." + u;
            named.push_back(name);
            named_items.push_back(alias + "." + quote_ident(u) + " AS " + quote_ident(name));
        }
        replace_column(spec.columns, ref.column, named);
        replace_column(spec.key, ref.column, named);
        replace_column(items, "t." + quote_ident(ref.column) + " AS " + quote_ident(ref.column), named_items);
        // A LEFT JOIN keeps a row whose number names no row; its named
        // columns read NULL, and it still counts in the comparison.
        joins.push_back(quote_ident(ref.target->table) + " AS " + alias + " ON " + alias + "." +
                        quote_ident(ref.target->id_column) + " = t." + quote_ident(ref.column));
    }
    const std::string select = "SELECT " + join(items, ", ") + " FROM ";
    const std::string from = quote_ident(table) + " AS t";
    spec.rows_sql = [select, from, joins](const char* schema) {
        std::string sql = select + schema + "." + from;
        for (const std::string& j : joins) sql += std::string(" LEFT JOIN ") + schema + "." + j;
        return sql;
    };
    return spec;
}

}  // namespace compare_db
