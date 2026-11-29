// The facts table: one row for each game fact the Clone Hero pages cite, and
// each fact tools/ch_probe/constants.py names, looked up in one build's dump.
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
// paths in messages are shown from it, and the Python module names a dotted
// span may name are read from its tools/ folder.
struct TableInputs {
    std::string dump_path;  // a dump.cs or a facts.json
    std::optional<std::string> version;
    std::string pages_dir;
    std::string dll_path;  // the game DLL whose MD5 the header carries
    std::string constants_path;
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

// The top-level `NAME = <int>` lines of constants.py, in file order, with
// their line numbers.
struct Constant {
    std::string name;
    int64_t value = 0;
    int line = 0;
};
std::vector<Constant> read_constants(const std::string& constants_path);

// The value of one constant, or FactsError naming the file.
int64_t constant_value(const std::string& constants_path, const std::string& name);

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
