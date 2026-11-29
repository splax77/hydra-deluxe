// A number written as English text, and a count written next to its noun.
// Plain wording with no game meaning, so it sits in hydra_platform, where a
// tool that links no other Hydra library writes its counts too.

#ifndef HYDRA_CORE_COUNT_WORDS_H
#define HYDRA_CORE_COUNT_WORDS_H

#include <cstdint>
#include <string>

namespace hydra {

// Format an integer with thousands separators, matching Python's `{:,}`.
std::string group_thousands(int64_t n);

// A count next to its noun: "1 bar", "2 bars", "1,000 bars". Singular at
// exactly 1, commas from 1,000 (D48 Q12). Every screen writes counts here.
std::string counted(int64_t n, const std::string& one, const std::string& many);

// The verb a sentence puts after such a count: "has" at exactly 1, else "have".
const char* has_have(int64_t n);

}  // namespace hydra

#endif  // HYDRA_CORE_COUNT_WORDS_H
