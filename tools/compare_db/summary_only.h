#pragma once

// The --summary-only comparison. A baseline written before the store kept
// summaries only (ADR 0026) holds tables and a column of path details that a
// newer file no longer has. This mode compares just the tables a summary-only
// store keeps and names everything it skips, so such a baseline can still be
// checked against a new file.
//
// Which tables and column those are is a fact about Hydra's files, which this
// tool owns (the user's answer on K1's non-game rows, session 445c375e); the
// sources for each are named beside the lists in summary_only.cpp.

#include <iosfwd>
#include <string>
#include <vector>

#include "db_compare.h"

namespace compare_db {

// The tables a summary-only store keeps, sorted.
const std::vector<std::string>& summary_tables();

// A column of path details a kept table may still hold in a baseline: it is
// never compared, and the report names it as skipped.
struct LeftOutColumn {
    const char* table;
    const char* column;
};
const std::vector<LeftOutColumn>& summary_left_out_columns();

// The spec for a kept table both files hold: keyed_spec's (key_rules.h),
// less the table's left-out columns. Throws CompareError when a left-out
// column is one the rows are matched by, since the rows then can't be told
// apart without it.
TableSpec summary_spec(const FilePair& pair, const std::string& table);

// Compares the kept tables of two files and prints the report: a line naming
// the tables skipped, then each kept table's lines as compare_files prints
// them, with a line naming the columns skipped in it. A kept table that only
// one file holds counts as a difference. Returns true when every kept table
// is the same in both files. Throws CompareError when a file can't be read.
bool compare_summary(const std::string& a_utf8_path, const std::string& b_utf8_path, std::ostream& out);

}  // namespace compare_db
