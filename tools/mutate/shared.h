#pragma once

// Small helpers more than one of the mutation tool's files use. They live here
// once, so a unity build, which compiles several of the files as one, sees one
// definition of each.

#include <filesystem>
#include <string>

namespace mutate {

// UTF-8 text as a path.
inline std::filesystem::path as_path(const std::string& utf8) { return std::filesystem::u8path(utf8); }

// A path as UTF-8 for the file calls, with Windows' own separators.
inline std::string utf8_of(const std::filesystem::path& p) { return p.u8string(); }

// Is `s` one or more ASCII decimal digits and nothing else?
inline bool all_digits(const std::string& s) { return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos; }

}  // namespace mutate
