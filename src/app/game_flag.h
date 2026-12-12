// The command-line flags that pick a run's game and name a Stage Tour song,
// shared by every tool that reads either game (hydra_batch and hydra_replay).
// It lives in hydra_app, beside kLegacyFillsFlag (app/config.h), because both
// tools link hydra_app and neither may reach the other's code.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "app/config.h"  // GameMode

namespace hydra::app {

// The flag that picks a run's game, and the word for each game after it.
// Without the flag a run is Clone Hero's, as every run was before Stage Tour.
inline constexpr std::string_view kGameFlag = "--game";
inline constexpr std::string_view kCloneHeroGameWord = "clonehero";
inline constexpr std::string_view kStageTourGameWord = "stagetour";
// The flag that names one Stage Tour song by its text id (the package index's
// id, which the library files as the song's id).
inline constexpr std::string_view kSongFlag = "--song";

// The game `word` names, or nothing for a word that names no game.
inline std::optional<GameMode> game_from_word(std::string_view word) {
    if (word == kCloneHeroGameWord) return GameMode::CloneHero;
    if (word == kStageTourGameWord) return GameMode::StageTour;
    return std::nullopt;
}

// The line a kGameFlag value that names no game prints.
inline std::string unknown_game_error(std::string_view word) {
    return std::string(kGameFlag) + " takes " + std::string(kCloneHeroGameWord) + " or " +
           std::string(kStageTourGameWord) + ", not \"" + std::string(word) + "\".";
}

}  // namespace hydra::app
