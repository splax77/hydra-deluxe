// Helpers the handoff checker's tests share: a handoff read out of this
// repo's history, and the text checks the tests make on what it printed.
#pragma once

#include "doctest.h"

#include <cstddef>
#include <string>
#include <string_view>

#include "handoff/git_lookup.h"
#include "source_tree.h"

namespace handofftest {

// This repo's work tree, as UTF-8.
inline std::string repo_root() { return sourcetree::root().u8string(); }

// A handoff as it was committed, read with `git show <rev>` where rev is
// `<commit>:<path>`.
inline std::string committed_handoff(const std::string& rev) {
    const doctext::GitRun r = doctext::run_git(sourcetree::root().u8string(), {"show", rev});
    REQUIRE(r.exit_code == 0);
    return r.out;
}

// The text with its first `from` replaced by `to`.
inline std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

}  // namespace handofftest
