#include "core/stars.h"

#include <cmath>
#include <stdexcept>
#include <string>

#include "core/replay.h"

namespace hydra {

int64_t star_cutoff(int64_t chart_base_score, int stars, const GameRules& game) {
    if (stars < 1 || stars > game.star_count)
        throw std::out_of_range("star_cutoff: the game has no star " + std::to_string(stars));
    // Stored as a float first: the game rounds the product to 32 bits before
    // rounding up, and that can move a large cutoff by one point.
    const float product =
        static_cast<float>(chart_base_score) * game.star_multipliers[stars - 1];
    return static_cast<int64_t>(std::ceil(static_cast<double>(product)));
}

StarCutoffs star_cutoffs(const Path& path, const GameRules& game) {
    if (game.star_count < 0 || game.star_count > kMaxStars)
        throw std::logic_error("star_cutoffs: a game with more stars than kMaxStars");
    StarCutoffs out;
    out.chart_base_score = path.chart_base_score();
    out.solo_bonus = path.score_solo;
    out.star_count = game.star_count;
    for (int stars = 1; stars <= out.star_count; ++stars) {
        out.cutoffs[stars - 1] = star_cutoff(out.chart_base_score, stars, game);
        out.with_solo[stars - 1] = out.cutoffs[stars - 1] + out.solo_bonus;
    }
    return out;
}

int stars_for_score(const StarCutoffs& cutoffs, int64_t score_without_solo) {
    // The game's loop: add a star while the score reaches the next cutoff,
    // and stop at the game's last star.
    int stars = 0;
    while (stars < cutoffs.star_count && score_without_solo >= cutoffs.cutoffs[stars]) ++stars;
    return stars;
}

int64_t score_without_solo(const ReplayScore& score) { return score.total() - score.solo; }

int64_t score_without_solo(const Path& path) { return score_without_solo(score_of(path)); }

int path_stars(const Path& path, const GameRules& game) {
    return stars_for_score(star_cutoffs(path, game), score_without_solo(path));
}

}  // namespace hydra
