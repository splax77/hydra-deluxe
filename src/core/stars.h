// Star cutoffs. Each game's multipliers, star count and star icons are its
// GameRules (core/game_rules.h).
//
// A star's cutoff is the chart's base score times a fixed multiplier,
// rounded up, with the multiply done in 32-bit float as the game does. You
// get a star when your score *without the solo bonus* is at or above its
// cutoff. The game stops counting at its last star. A caller that names no
// game gets Clone Hero's, as a Song with no game named is Clone Hero's.

#ifndef HYDRA_CORE_STARS_H
#define HYDRA_CORE_STARS_H

#include <cstdint>
#include <vector>

#include "core/model.h"

namespace hydra {

struct ReplayScore;  // core/replay.h

// The score needed for `stars` (1..game.star_count) on a chart with this base
// score, under `game`'s multipliers. Throws std::out_of_range for a star the
// game does not have.
int64_t star_cutoff(int64_t chart_base_score, int stars,
                    const GameRules& game = kCloneHeroRules);

// Everything the Stars tab shows, for one path of a record.
struct StarCutoffs {
    // The game the cutoffs are of, so whoever shows a star count made from
    // them words it by the same game's rules.
    const GameRules* game = &kCloneHeroRules;
    int64_t chart_base_score = 0;  // Path::chart_base_score()
    int64_t solo_bonus = 0;  // Path::score_solo; not counted toward stars
    // How many cutoffs there are: the game's GameRules::star_count once
    // star_cutoffs has filled them, and 0 before that.
    int star_count = 0;
    std::vector<int64_t> cutoffs;  // star_count of them; [0] is 1 star
    // The score you see at each cutoff if you also collect every solo bonus:
    // the cutoff plus solo_bonus. The Stars tab's "With full solo bonus"
    // column. [0] is 1 star.
    std::vector<int64_t> with_solo;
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
