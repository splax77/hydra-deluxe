#include "summary_only.h"

#include <algorithm>
#include <ostream>
#include <set>

#include "key_rules.h"

namespace compare_db {
namespace {

bool contains(const std::vector<std::string>& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

// The left-out columns of one table, in the list's order.
std::vector<std::string> left_out_of(const std::string& table) {
    std::vector<std::string> columns;
    for (const LeftOutColumn& c : summary_left_out_columns())
        if (table == c.table) columns.push_back(c.column);
    return columns;
}

void erase_all(std::vector<std::string>& names, const std::vector<std::string>& drop) {
    names.erase(std::remove_if(names.begin(), names.end(), [&](const std::string& n) { return contains(drop, n); }),
                names.end());
}

}  // namespace

const std::vector<std::string>& summary_tables() {
    // ADR 0026, "The decision": hydra.db keeps charts, results and meta.
    // ADR 0031 then filed each result as a record under a profile, with its
    // top paths: today's store creates profiles, records and record_paths
    // beside charts and meta (the CREATE TABLE statements in
    // src/store/record_store.cpp). results stays on the list because a file
    // from between the two ADRs keeps its summaries there.
    static const std::vector<std::string> tables = {"charts",  "meta",         "profiles",
                                                    "records", "record_paths", "results"};
    return tables;
}

const std::vector<LeftOutColumn>& summary_left_out_columns() {
    // results.structure is the saved path tree (ADR 0017), the details
    // ADR 0026 took out of the store; classify_library_file reads a results
    // table that still has it as a file from before that change
    // (src/store/library_file.cpp).
    static const std::vector<LeftOutColumn> columns = {{"results", "structure"}};
    return columns;
}

TableSpec summary_spec(const FilePair& pair, const std::string& table) {
    TableSpec spec = keyed_spec(pair, table);
    const std::vector<std::string> drop = left_out_of(table);
    for (const std::string& k : spec.key)
        if (contains(drop, k))
            throw CompareError(table + ": rows are matched by " + k +
                               ", a column --summary-only leaves out, so they can't be matched");
    // compare_table selects the compared columns by name from rows_sql's
    // result, so a left-out column that rows_sql still yields is never read.
    erase_all(spec.columns, drop);
    return spec;
}

bool compare_summary(const std::string& a_utf8_path, const std::string& b_utf8_path, std::ostream& out) {
    FilePair pair(a_utf8_path, b_utf8_path);
    const std::vector<std::string> a_tables = table_names(pair, kSchemaA);
    const std::vector<std::string> b_tables = table_names(pair, kSchemaB);
    std::set<std::string> all(a_tables.begin(), a_tables.end());
    all.insert(b_tables.begin(), b_tables.end());

    std::vector<std::string> skipped;
    for (const std::string& table : all)
        if (!contains(summary_tables(), table)) skipped.push_back(table);
    out << "skipped tables: " << (skipped.empty() ? std::string("none") : join(skipped, ", ")) << "\n";

    bool same = true;
    for (const std::string& table : all) {
        if (!contains(summary_tables(), table)) continue;
        TableResult result;
        std::vector<std::string> skipped_columns;
        if (!contains(b_tables, table)) {
            result.table = table;
            result.only_in_a = true;
        } else if (!contains(a_tables, table)) {
            result.table = table;
            result.only_in_b = true;
        } else {
            result = compare_table(pair, summary_spec(pair, table), kKeysShown);
            // A left-out column that one file lacks is skipped, not a
            // difference: a newer file has dropped it by design.
            const std::vector<std::string> drop = left_out_of(table);
            const std::vector<std::string> a_columns = column_names(pair, kSchemaA, table);
            const std::vector<std::string> b_columns = column_names(pair, kSchemaB, table);
            for (const std::string& c : drop)
                if (contains(a_columns, c) || contains(b_columns, c)) skipped_columns.push_back(c);
            erase_all(result.columns_only_in_a, drop);
            erase_all(result.columns_only_in_b, drop);
        }
        print_result(out, result);
        if (!skipped_columns.empty()) out << "  skipped columns: " << join(skipped_columns, ", ") << "\n";
        if (result.differs()) same = false;
    }
    return same;
}

}  // namespace compare_db
