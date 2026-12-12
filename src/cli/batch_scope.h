// Which game and which charts a hydra_batch run reads. A run over the whole
// library must be asked for by name, so a bare `hydra_batch` never starts one.
// A run reads one game: Clone Hero's chart folders and database, or Stage
// Tour's songs (named by their text ids) and database, never a mix.
// hydra_replay reads its game flag here too.
#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>

#include "app/config.h"  // GameMode, database_file_name

namespace hydra::cli {

// The flag that picks a run's game, and the word for each game after it.
// Without the flag a run is Clone Hero's, as every run was before Stage Tour.
inline constexpr std::string_view kGameFlag = "--game";
inline constexpr std::string_view kCloneHeroGameWord = "clonehero";
inline constexpr std::string_view kStageTourGameWord = "stagetour";
// The flag that names one Stage Tour song by its text id (the package index's
// id, which the library files as the song's id).
inline constexpr std::string_view kSongFlag = "--song";

// The game `word` names, or nothing for a word that names no game.
inline std::optional<app::GameMode> game_from_word(std::string_view word) {
    if (word == kCloneHeroGameWord) return app::GameMode::CloneHero;
    if (word == kStageTourGameWord) return app::GameMode::StageTour;
    return std::nullopt;
}

// The line a --game value that names no game prints.
inline std::string unknown_game_error(std::string_view word) {
    return std::string(kGameFlag) + " takes " + std::string(kCloneHeroGameWord) + " or " +
           std::string(kStageTourGameWord) + ", not \"" + std::string(word) + "\".";
}

// Whether a run mixes the two games: Stage Tour with chart folders, Clone Hero
// with Stage Tour song ids, or a database file named as the other game's
// (app::database_file_name). The one line it prints, or empty for a run that
// reads one game. `db_arg` is the --db path given, if any.
inline std::string mixed_game_error(app::GameMode game, bool has_folders, bool has_song_ids,
                                    const std::optional<std::string>& db_arg) {
    const bool stage_tour = game == app::GameMode::StageTour;
    if (stage_tour && has_folders)
        return "A Stage Tour run reads the game's own songs, named by " + std::string(kSongFlag) +
               " <id>, so it takes no chart folders.";
    if (!stage_tour && has_song_ids)
        return std::string(kSongFlag) + " names a Stage Tour song. Add " + std::string(kGameFlag) + " " +
               std::string(kStageTourGameWord) + " to read Stage Tour's songs.";
    if (db_arg) {
        const app::GameMode other = stage_tour ? app::GameMode::CloneHero : app::GameMode::StageTour;
        const size_t cut = db_arg->find_last_of("\\/");
        std::string name = cut == std::string::npos ? *db_arg : db_arg->substr(cut + 1);
        std::string other_name(app::database_file_name(other));
        // Windows file names match in any case.
        auto lower = [](std::string& s) {
            std::transform(s.begin(), s.end(), s.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        };
        lower(name);
        lower(other_name);
        if (name == other_name)
            return "--db names " + std::string(app::database_file_name(other)) + ", the other game's database. A " +
                   (stage_tour ? "Stage Tour" : "Clone Hero") + " run writes only to " +
                   std::string(app::database_file_name(game)) + ".";
    }
    return {};
}

// The database a run opens: the --db path when one is given (mixed_game_error
// has refused the other game's), else the game's own (app::db_path).
inline std::string run_database(app::GameMode game, const std::optional<std::string>& db_arg) {
    return db_arg ? *db_arg : app::db_path(game);
}

inline constexpr std::string_view kWholeLibraryFlag = "--whole-library";

// What a run's folder arguments and kWholeLibraryFlag ask for.
enum class BatchScope {
    Library,    // every folder in the app's settings
    Folders,    // just the folders given
    Refused,    // neither: a whole-library run must be asked for by name
    Ambiguous,  // both: the flag and folders contradict each other
};

inline BatchScope batch_scope(bool whole_library, bool has_folders) {
    if (whole_library) return has_folders ? BatchScope::Ambiguous : BatchScope::Library;
    return has_folders ? BatchScope::Folders : BatchScope::Refused;
}

// The one line a refused or ambiguous run prints; empty for a run that goes ahead.
inline std::string batch_scope_error(BatchScope scope) {
    const std::string flag(kWholeLibraryFlag);
    switch (scope) {
        case BatchScope::Refused:
            return "A run over the whole library needs " + flag +
                   ". Name chart folders to analyze just those.";
        case BatchScope::Ambiguous:
            return flag + " analyzes every folder in the app's settings, so it takes no folder names.";
        case BatchScope::Library:
        case BatchScope::Folders:
            break;
    }
    return {};
}

// batch_scope_error for a run of `game`: a Stage Tour run names songs, not
// chart folders, so its lines say so. A Clone Hero run's are batch_scope_error's.
inline std::string batch_scope_error(BatchScope scope, app::GameMode game) {
    if (game != app::GameMode::StageTour) return batch_scope_error(scope);
    const std::string flag(kWholeLibraryFlag);
    switch (scope) {
        case BatchScope::Refused:
            return "A run over the whole Stage Tour library needs " + flag + ". Name songs with " +
                   std::string(kSongFlag) + " <id> to analyze just those.";
        case BatchScope::Ambiguous:
            return flag + " analyzes every song the game lists, so it takes no " + std::string(kSongFlag) + ".";
        case BatchScope::Library:
        case BatchScope::Folders:
            break;
    }
    return {};
}

}  // namespace hydra::cli
