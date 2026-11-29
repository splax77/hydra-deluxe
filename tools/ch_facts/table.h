// The facts table: one row for each game fact the Clone Hero pages cite, and
// each method address and drum engine offset tools/ch_host/kit_facts.json
// names, looked up in one build's dump.
// docs/clone-hero/README.md, section "Page rules", gives the columns; the
// table adds `cited`, the span as the page writes it. A page writes a
// scrambled game name by our readable name for it, from that build's names
// map (docs/clone-hero/code/names-<build>.tsv).

#ifndef HYDRA_CH_FACTS_TABLE_H
#define HYDRA_CH_FACTS_TABLE_H

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "facts.h"

namespace ch_facts {

// Where the table's inputs are. `repo` is the checkout the pages sit in: the
// paths in messages are shown from it.
struct TableInputs {
    std::string dump_path;  // a dump.cs or a facts.json
    std::optional<std::string> version;
    std::string pages_dir;
    std::string dll_path;        // the game DLL whose MD5 the header carries
    std::string kit_facts_path;  // a kit_facts.json, read by kit_constants
    std::string repo;
};

struct TableResult {
    std::string text;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};

// The facts table text for one build, every error (in the pages, in the
// lookups and in the build's names map) and every warning.
TableResult build_table(const TableInputs& in);

// One row of a facts table, each column's text as build_table writes it.
struct TableRow {
    std::string build;
    std::string kind;  // "class", "field", "method" and the rest build_table writes
    std::string typedef_index;
    std::string cls;
    std::string member;
    std::string rva;
    std::string offset;
    std::string cited;
};

// A facts table read back: the version its header comment names (empty when
// it names none) and its rows, for every build it holds, in file order.
struct FactsTable {
    std::string version;
    std::vector<TableRow> rows;
};

// The facts table at `path`, the one reader of the file build_table writes.
// Throws FactsError naming the file when it cannot be read, when its first
// line that is not a comment is not the column line build_table writes, or
// when a row has a different number of columns.
FactsTable read_table(const std::string& path);

// The game's method addresses and drum engine offsets a kit_facts.json
// holds, by fact name, and the build number its `build` names. Throws
// FactsError naming the file when it cannot be read or parsed, or when an
// entry kit_constants takes has a value that is not hex text.
struct Constant {
    std::string name;
    int64_t value = 0;
};
struct KitConstants {
    std::string build;
    std::vector<Constant> constants;
};
KitConstants kit_constants(const std::string& kit_facts_path);

// The value of one constant, or FactsError naming the file.
int64_t constant_value(const std::string& kit_facts_path, const std::string& name);

// The MD5 of a file's bytes as lower-case hex.
std::string file_md5(const std::string& path);

// The top folder of the git checkout that holds `path`, or none.
std::optional<std::string> enclosing_repo(const std::string& path);

// The lines that differ between two texts, as a unified diff of whole
// lines; empty when they are equal.
std::string line_diff(const std::string& old_text, const std::string& new_text, const std::string& old_name,
                      const std::string& new_name);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_TABLE_H
