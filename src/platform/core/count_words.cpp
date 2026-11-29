#include "core/count_words.h"

#include <algorithm>

namespace hydra {

std::string group_thousands(int64_t n) {
    bool neg = n < 0;
    // Build the magnitude without overflowing on INT64_MIN.
    uint64_t v = neg ? (~static_cast<uint64_t>(n) + 1ULL)
                     : static_cast<uint64_t>(n);
    std::string digits = std::to_string(v);

    std::string out;
    int cnt = 0;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
        out.push_back(digits[static_cast<size_t>(i)]);
        if (++cnt % 3 == 0 && i != 0) out.push_back(',');
    }
    std::reverse(out.begin(), out.end());
    if (neg) out = "-" + out;
    return out;
}

std::string counted(int64_t n, const std::string& one, const std::string& many) {
    return group_thousands(n) + " " + (n == 1 ? one : many);
}

const char* has_have(int64_t n) {
    return n == 1 ? "has" : "have";
}

}  // namespace hydra
