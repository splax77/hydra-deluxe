// Helpers the handoff checker's tests share: this repo's work tree, and the
// text change the tests make to a handoff's text.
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

// The text with its first `from` replaced by `to`.
inline std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

}  // namespace handofftest
