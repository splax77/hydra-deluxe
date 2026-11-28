#pragma once

// Whether two Hydra database files hold the same stored rows, table by table.
// This is the tool's own question: no other code compares two files (the
// owner map for K1 in docs/plans/2026-11-28-no-python.md found none). It reads
// each file's own table list and columns from the file itself, and knows
// nothing of what the tables mean, so it decides nothing about the game.
//
// Both files are opened read-only, so a comparison never changes what either
// file holds.

#include <cstdint>
#include <functional>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace compare_db {

// A file that can't be opened or read as a database, or two files whose rows
// can't be matched. The tool reports it and exits with its error code, never
// with a verdict.
struct CompareError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The two files, open on one read-only connection: file A as SQLite's "main"
// schema and file B attached as "b", so one query can read both.
class FilePair {
public:
    FilePair(const std::string& a_utf8_path, const std::string& b_utf8_path);
    ~FilePair();
    FilePair(const FilePair&) = delete;
    FilePair& operator=(const FilePair&) = delete;

    sqlite3* db() const { return db_; }

private:
    sqlite3* db_ = nullptr;
};

// The schema names FilePair gives the two files.
inline constexpr const char* kSchemaA = "main";
inline constexpr const char* kSchemaB = "b";

// Every query the tool runs is compiled with the store's prepare_read and
// stepped with its step_row (store/record_store.h), so a query that fails
// throws the store's own error, which the tool reports with its exit 2.

// One column of the row a statement holds, as text; empty for NULL.
std::string column_string(sqlite3_stmt* s, int column);

// An SQL identifier, quoted so any table or column name reads as itself.
std::string quote_ident(const std::string& name);

// The parts with `sep` between them.
std::string join(const std::vector<std::string>& parts, const std::string& sep);

// Whether `name` is one of `names`.
bool contains(const std::vector<std::string>& names, const std::string& name);

// The tables a file holds, by name, sorted. SQLite's own bookkeeping tables
// (names starting "sqlite_") are left out: they hold the file's counters and
// statistics, not stored results.
std::vector<std::string> table_names(const FilePair& pair, const char* schema);

// A table's columns in the file's declared order.
std::vector<std::string> column_names(const FilePair& pair, const char* schema, const std::string& table);

// A table's primary key columns in key order, empty when it declares none.
std::vector<std::string> primary_key(const FilePair& pair, const char* schema, const std::string& table);

// How one table is compared. `columns` are the values each row is compared
// on. `key` names the columns that say which row is which, so the report can
// name a row that differs; empty means the whole row is its own key, and
// rows that repeat are counted by how often they appear.
struct TableSpec {
    std::string table;
    std::vector<std::string> columns;
    std::vector<std::string> key;
    // The SELECT that yields one file's rows, with every name in `columns`
    // as a result column. Empty means the table's own rows. A caller that
    // must match rows another way (a column one file numbers for itself, for
    // instance) supplies its own; it is given kSchemaA or kSchemaB.
    std::function<std::string(const char* schema)> rows_sql;
    // When set, a shared column whose equal values mark rows as copies of one
    // item, the first copy in rowid order naming it (kNamingTable in
    // key_rules.h says which table). Two files with the same rows can still
    // name a different copy, so for each value both files hold, with more than
    // one row in either, the first rows are compared too. Needs the table's
    // own rows: a spec with rows_sql and this set is refused.
    std::string copies_column;
};

// What a comparison found in one table.
struct TableResult {
    std::string table;
    bool only_in_a = false;  // the table exists in file A only
    bool only_in_b = false;  // the table exists in file B only
    std::vector<std::string> columns_only_in_a;
    std::vector<std::string> columns_only_in_b;
    int64_t rows_compared = 0;  // distinct keys across both files
    int64_t rows_differ = 0;    // keys whose rows are not the same in both
    // The first differing keys, each written as `col=value, ...` with SQL's
    // own quoting of each value. At most the max_keys the caller asked for.
    std::vector<std::string> differing_keys;
    // With a spec's copies_column: the values both files hold with more than
    // one row in either, how many of those are named by a different first
    // row, and the first of those values, written as differing_keys are.
    int64_t naming_compared = 0;
    int64_t naming_differ = 0;
    std::vector<std::string> naming_differing_keys;

    bool differs() const {
        return only_in_a || only_in_b || !columns_only_in_a.empty() || !columns_only_in_b.empty() ||
               rows_differ != 0 || naming_differ != 0;
    }
};

// The spec for a table both files hold, read from the files alone: the
// columns both files have, in file A's order, keyed by file A's primary key
// when both files have every key column, and by the whole row otherwise.
TableSpec default_spec(const FilePair& pair, const std::string& table);

// Compares one table that both files hold. The column lists that differ
// between the files are filled in from the files, whatever the spec says.
TableResult compare_table(const FilePair& pair, const TableSpec& spec, size_t max_keys);

// The report's line for one table, then one indented line per differing key.
// A table whose naming rows were compared gets an indented count line and one
// indented line per value named by a different row.
void print_result(std::ostream& out, const TableResult& result);

// How many differing keys the report names per table. The requirement
// (docs/development.md, "Proving identical results") asks for "the first
// few"; the main session's report to the user names this choice.
inline constexpr size_t kKeysShown = 5;

// Compares every table of the two files and prints the report. `spec_for`
// gives the spec for a table both files hold; default_spec when empty.
// Returns true when every table is the same in both files. Throws
// CompareError when a file can't be read.
bool compare_files(const std::string& a_utf8_path, const std::string& b_utf8_path, std::ostream& out,
                   const std::function<TableSpec(const FilePair&, const std::string&)>& spec_for = {});

}  // namespace compare_db
