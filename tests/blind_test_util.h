// Helpers the blind copy tool's tests share: a file of this checkout by its
// repo path, a text's lines, and the recheck's kept files.
#pragma once

#include <sstream>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "corpus_util.h"
#include "source_tree.h"

namespace blind_test {

// The bytes of a file of this checkout, by its repo path.
inline std::string repo_file(const std::string& path) {
    return corpus::read_bytes(hydra::join_folder(sourcetree::root().u8string(), path));
}

// Each line of `text`, without its line break or a carriage return before it.
inline std::vector<std::string> file_lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        out.push_back(l);
    }
    return out;
}

// The folder of the script-first recheck's kept files, the real output of its
// run, by its repo path.
inline constexpr const char* kKept = "docs/audit/2026-11-20-script-first-recheck";

// The bytes of the kept file `name`.
inline std::string kept(const std::string& name) { return repo_file(std::string(kKept) + "/" + name); }

}  // namespace blind_test
