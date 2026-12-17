// The display text for numbers and labels that more than one screen shows.
// Each rule lives here once, and every screen reads it from here.

#ifndef HYDRA_APP_DISPLAY_FORMAT_H
#define HYDRA_APP_DISPLAY_FORMAT_H

#include <algorithm>
#include <cstdint>
#include <string>

namespace hydra {
struct GameRules;  // core/game_rules.h
}  // namespace hydra

namespace hydra::app {

// The separator between two facts on one line of text: " · " (U+00B7 in UTF-8
// with a space each side). Every screen joins facts with this one spelling; a
// line that spells the dot another way says why beside it.
inline constexpr char kFactSeparator[] = " \xC2\xB7 ";

// round(v, 3), matching Python's correctly-rounded decimal rounding.
double py_round3(double v);

// The average multiplier as every screen shows it: py_round3, three places.
std::string format_avg_mult(double v);

// The average multiplier's name, wherever a screen labels it (D115).
inline constexpr char kAverageMultiplierLabel[] = "Average Multiplier";

// The Stars tab's hover on its average multiplier column. A star counts the
// score without solo points (core/stars.h), so when the game's average
// multiplier counts them (GameRules::average_multiplier_counts_solo) and the
// chart has a solo, the hover says the factor is the one without the solo
// bonus.
std::string star_factor_hint(const GameRules& game, int64_t solo_bonus);

// A star count in words, the one owner of that wording for every screen: "1
// star", "5 stars", or "gold stars" for the game's gold tier
// (is_gold_star_count, core/game_rules.h).
std::string star_count_text(int stars, const GameRules& game);

// The same count as the Stars tab's first column names its row: "5", or
// "Gold" for the gold tier.
std::string star_row_text(int stars, const GameRules& game);

// What the Preview says about the next star count, `stars`, and the points it
// still needs, with thousands separators: "star 3 in 595", or "gold stars in
// 4,880" for the gold tier.
std::string next_star_text(int stars, int64_t points, const GameRules& game);

// A timing in ms is written by format_ms in core/model.h, which the copied
// path shares; a whole-ms limit by format_ms_whole beside it.

// Part over total as a percentage with the sign, rounded to the nearest at
// `decimals` places: 12 of 453 at 0 reads "3%", 198,010 of 198,020 at 2 reads
// "99.99%". An exact half rounds away from zero. The total must be above 0;
// a screen with nothing to count says so itself.
std::string format_percent(int64_t part, int64_t total, int decimals);

// The number format_percent writes, in whole steps of 10^-decimals percent:
// 198,010 of 200,000 at 2 is 9901 (99.01%). A page that has to work a percent
// out itself, like the leaderboard page's average tile, is sent these whole
// numbers so it rounds nothing in floating point.
int64_t percent_steps(int64_t part, int64_t total, int decimals);

// The minus sign before a cost on the Path Builder's screen: U+2212 in UTF-8,
// as the mockup writes it. The UI font (ShipporiAntiqueB1-Regular.ttf) has
// the glyph, and so does the first backup font (segoeui.ttf).
inline constexpr char kCostMinus[] = "\xE2\x88\x92";

// A cost in full: kCostMinus, then group_thousands ("−1,234"), the mockup's
// `"−" + fmt(...)`, on the Path Builder's list rows, steps and end choices.
std::string format_cost(int64_t cost);

// A song time as the Preview's clock shows it, "m:ss.mmm" ("1:04.000"). The
// time rounds to the nearest whole ms first (a half rounds away from zero),
// then splits into minutes and seconds, so 59,999.6 ms reads "1:00.000".
std::string clock_str(double ms);

// A duration as "0:42", "12:03" or "1:02:05". Negative reads as 0:00.
std::string format_duration(double seconds);

// How long a job has left, as the batch strip and the Preview loader say it:
// "about 1:30 left". The time itself is format_duration's.
inline std::string time_left_text(double seconds) {
    return "about " + format_duration(seconds) + " left";
}

// How full a progress bar is with `done` of `total` finished: held between 0
// and 1, and empty at a total of 0, which means nothing has been reported yet
// (D48, Q19). Every progress bar reads its fill from here.
inline float progress_fraction(double done, double total) {
    if (!(total > 0.0)) return 0.0f;
    return static_cast<float>(std::clamp(done / total, 0.0, 1.0));
}

}  // namespace hydra::app

#endif  // HYDRA_APP_DISPLAY_FORMAT_H
