#include "app/display_format.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/model.h"  // group_thousands

namespace hydra::app {

double py_round3(double v) {
    // Python's round(x, 3) rounds the exact binary value to 3 decimal places,
    // ties-to-even. MSVC's printf does the same correctly-rounded conversion,
    // so format-and-reparse reproduces it.
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.3f", v);
    return std::strtod(buf, nullptr);
}

std::string format_avg_mult(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.3f", py_round3(v));
    return buf;
}

std::string star_factor_hint(const GameRules& game, int64_t solo_bonus) {
    const bool without_solo = game.average_multiplier_counts_solo && solo_bonus > 0;
    return std::string("The average multiplier ") + (without_solo ? "without the solo bonus " : "") +
           "a path needs for this many stars. The cutoff is the Base score times this factor.";
}

std::string star_count_text(int stars, const GameRules& game) {
    return is_gold_star_count(stars, game) ? "gold stars" : counted(stars, "star", "stars");
}

std::string star_row_text(int stars, const GameRules& game) {
    return is_gold_star_count(stars, game) ? "Gold" : std::to_string(stars);
}

std::string next_star_text(int stars, int64_t points, const GameRules& game) {
    return (is_gold_star_count(stars, game) ? star_count_text(stars, game)
                                            : "star " + std::to_string(stars)) +
           " in " + group_thousands(points);
}

namespace {

int64_t ten_to(int decimals) {
    int64_t scale = 1;
    for (int i = 0; i < decimals; ++i) scale *= 10;
    return scale;
}

}  // namespace

int64_t percent_steps(int64_t part, int64_t total, int decimals) {
    // Count in steps of 10^-decimals percent, in whole numbers, so the
    // rounding is exact: part * 100 * 10^decimals / total, to the nearest.
    const int64_t num = part * 100 * ten_to(decimals);
    const bool negative = num < 0;
    const int64_t mag = negative ? -num : num;
    const int64_t steps = (2 * mag + total) / (2 * total);  // a half rounds up
    return negative ? -steps : steps;
}

std::string format_cost(int64_t cost) { return kCostMinus + group_thousands(cost); }

std::string format_percent(int64_t part, int64_t total, int decimals) {
    const int64_t steps = percent_steps(part, total, decimals);
    const int64_t scale = ten_to(decimals);
    const int64_t mag = steps < 0 ? -steps : steps;
    const int64_t whole = mag / scale;
    const int64_t frac = mag % scale;
    char buf[64];
    if (decimals > 0)
        std::snprintf(buf, sizeof(buf), "%s%lld.%0*lld%%", steps < 0 ? "-" : "",
                      static_cast<long long>(whole), decimals, static_cast<long long>(frac));
    else
        std::snprintf(buf, sizeof(buf), "%s%lld%%", steps < 0 ? "-" : "",
                      static_cast<long long>(whole));
    return buf;
}

std::string clock_str(double ms) {
    const long long total = std::llround(ms);
    const long long mag = total < 0 ? -total : total;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%s%lld:%02lld.%03lld", total < 0 ? "-" : "", mag / 60000,
                  (mag / 1000) % 60, mag % 1000);
    return buf;
}

std::string format_duration(double seconds) {
    const long long total = seconds <= 0.0 ? 0 : static_cast<long long>(seconds + 0.5);
    const long long h = total / 3600, m = (total / 60) % 60, s = total % 60;
    char buf[32];
    if (h > 0)
        std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld", h, m, s);
    else
        std::snprintf(buf, sizeof(buf), "%lld:%02lld", m, s);
    return buf;
}

}  // namespace hydra::app
