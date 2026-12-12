// Star cutoffs. Each game's multipliers and star count are its GameRules
// (core/game_rules.h); Clone Hero's are the table below, copied from the game
// (v1.1.0.6142, decoded from GameAssembly.dll on 2026-09-27).
//
// A star's cutoff is the chart's base score times a fixed multiplier,
// rounded up, with the multiply done in 32-bit float as the game does. You
// get a star when your score *without the solo bonus* is at or above its
// cutoff. The game stops counting at its last star. A caller that names no
// game gets Clone Hero's, as a Song with no game named is Clone Hero's.

#ifndef HYDRA_CORE_STARS_H
#define HYDRA_CORE_STARS_H

#include <array>
#include <cstdint>

#include "core/model.h"

namespace hydra {

struct ReplayScore;  // core/replay.h

// Clone Hero's star count, and the most stars any game's GameRules::star_count
// may hold: StarCutoffs is sized by it, and star_cutoffs refuses a game with
// more.
inline constexpr int kMaxStars = 7;

// Clone Hero's 1 through 7 stars. The game's table has two more entries (5.2
// and 6.0), but its star counter stops at 7, so they are never reached.
inline constexpr std::array<float, kMaxStars> kStarMultipliers{
    0.1f, 0.5f, 1.0f, 2.0f, 2.8f, 3.6f, 4.4f};

// The score needed for `stars` (1..game.star_count) on a chart with this base
// score, under `game`'s multipliers. Throws std::out_of_range for a star the
// game does not have.
int64_t star_cutoff(int64_t chart_base_score, int stars,
                    const GameRules& game = kCloneHeroRules);

// Everything the Stars tab shows, for one path of a record.
struct StarCutoffs {
    int64_t chart_base_score = 0;  // Path::chart_base_score()
    int64_t solo_bonus = 0;  // Path::score_solo; not counted toward stars
    // How many stars the game has (GameRules::star_count): only the first
    // this many cutoffs are the game's. star_cutoffs sets it.
    int star_count = kMaxStars;
    std::array<int64_t, kMaxStars> cutoffs{};  // [0] is 1 star
    // The score you see at each cutoff if you also collect every solo bonus:
    // the cutoff plus solo_bonus. The Stars tab's "With full solo bonus"
    // column. [0] is 1 star.
    std::array<int64_t, kMaxStars> with_solo{};
};

StarCutoffs star_cutoffs(const Path& path, const GameRules& game = kCloneHeroRules);

// How many stars (0..cutoffs.star_count) a score earns against these cutoffs. The score
// must already leave out the solo bonus, as the game counts it: the game adds
// the solo bonus only after counting stars.
int stars_for_score(const StarCutoffs& cutoffs, int64_t score_without_solo);

// A path's score as the game counts it for stars: its total minus its solo
// bonus.
int64_t score_without_solo(const Path& path);

// The same, for a replay's running score (ReplayChord::cum at one chord, or
// ReplayResult::final), so the Preview's star counter reads it at every chord.
int64_t score_without_solo(const ReplayScore& score);

// The stars a path earns under `game`: score_without_solo against its own
// cutoffs. The one place a star count is worked out.
int path_stars(const Path& path, const GameRules& game = kCloneHeroRules);

}  // namespace hydra

#endif  // HYDRA_CORE_STARS_H
