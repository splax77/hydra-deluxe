#pragma once

// How rows are matched across two files when a file numbers some rows for
// itself. A profile's id (and, in a file older than the record tables, a
// result's result_id) is a number the file handed out as rows arrived, so the
// same profile can carry one number in file A and another in file B. Those
// numbers are left out of the comparison. A row is matched by the columns the
// file itself declares unique for it, and a column in another table that holds
// such a number is replaced by those columns of the row it names.
//
// What the table and column names below mean is a fact about Hydra's files,
// which this tool owns (the user's answer on K1's non-game rows, session
// 445c375e). Which columns make a row unique is never listed here: it is read
// from each file's own UNIQUE constraint, so a later layout is matched by its
// own declaration.

#include <string>

#include "db_compare.h"

namespace compare_db {

// A table whose rows the file numbers for itself.
struct NumberedTable {
    const char* table;          // the table that hands out the numbers
    const char* id_column;      // its whole primary key, the number
    const char* referenced_as;  // the column other tables hold the number in
};

// The current store's record tables: `records` and `record_paths` file each
// row under `profile_id`, which is a `profiles.id` (record_store.cpp joins
// them as `p.id = r.profile_id`). Files older than the record tables hold
// `results.result_id`, and `path_refs` names a result by that column (the
// schema in testdata/store/v1.8.4-schema2.db and its siblings).
inline constexpr NumberedTable kNumberedTables[] = {
    {"profiles", "id", "profile_id"},
    {"results", "result_id", "result_id"},
};

// The library table, whose rows for one chart are its copies; the first copy
// in rowid order names the chart (D63; the store's owner is
// ChartIndex::from_rows, fed by chart_index_on in src/store/record_store.cpp).
// The table has no primary key, so its rows are compared as a whole-row
// multiset, which can't see which copy comes first.
struct NamingTable {
    const char* table;
    const char* copies_column;  // equal values are copies of one chart
};
inline constexpr NamingTable kNamingTable = {"charts", "md5"};

// The spec for a table both files hold. It starts from default_spec. The
// library table (kNamingTable) also has its naming copies compared. A
// numbered table drops its number and is keyed by its UNIQUE columns. A table
// holding a numbered table's number has that column swapped for the UNIQUE
// columns of the row it names, each called `<column>.<unique column>` (for
// instance `profile_id.chartmode`), in its compared values and in its key.
// Throws CompareError when the files can't be matched this way: a numbered
// table whose number is not its whole primary key, that has no single
// UNIQUE constraint, or whose UNIQUE columns differ between the files, or a
// table holding the number when only one file has the numbered table.
TableSpec keyed_spec(const FilePair& pair, const std::string& table);

}  // namespace compare_db
