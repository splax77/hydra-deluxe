// Small text steps the precheck's readers share.
#pragma once

#include <string>

#include "core/strutil.h"

namespace precheck {

// Text folded for compares that ignore case.
inline std::string fold(const std::string& s) { return hydra::to_lower_ascii(s); }

// Is `c` an ASCII decimal digit?
inline bool digit(char c) { return c >= '0' && c <= '9'; }

// The byte at `i` in `s`, or '\0' past its end.
inline char at(const std::string& s, size_t i) { return i < s.size() ? s[i] : '\0'; }

// Where the run of whitespace that starts at `i` in `s` ends: the first byte
// from `i` on that is not hydra::is_ascii_space, or the end of `s`.
inline size_t skip_space(const std::string& s, size_t i) {
    while (i < s.size() && hydra::is_ascii_space(s[i])) ++i;
    return i;
}

}  // namespace precheck
