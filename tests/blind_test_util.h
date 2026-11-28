// Helpers the blind copy tool's tests share: a file of this checkout by its
// repo path, and a text's lines.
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

}  // namespace blind_test
