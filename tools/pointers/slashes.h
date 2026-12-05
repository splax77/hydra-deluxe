#pragma once

// The pointer checker's one home for writing a path with forward slashes, so
// its files share one definition when a unity build compiles them as one.

#include <string>

#include "core/strutil.h"

namespace pointers {

// `s` with every backslash turned into a forward slash. relative_slash_path
// owns the turn; an empty root strips nothing.
inline std::string slashes(const std::string& s) { return hydra::relative_slash_path(s, ""); }

}  // namespace pointers
