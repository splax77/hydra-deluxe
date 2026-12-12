// The sentences a database that won't open or can't be read shows name the
// open mode's database file: Stage Tour's in Stage Tour mode, Clone Hero's in
// Clone Hero mode (plan 2026-12-12-stage-tour, task C2).
#include "doctest.h"

#include <string>

#include "app/config.h"         // GameMode, set_game_mode, database_file_name
#include "app/user_messages.h"  // plain_error
#include "core/error_kind.h"

using hydra::app::GameMode;

namespace {

// Opens `mode` for one test and puts the earlier mode back when the scope
// ends, even when a REQUIRE throws.
struct ScopedGameMode {
    GameMode previous;
    explicit ScopedGameMode(GameMode mode) : previous(hydra::app::game_mode()) {
        hydra::app::set_game_mode(mode);
    }
    ~ScopedGameMode() { hydra::app::set_game_mode(previous); }
    ScopedGameMode(const ScopedGameMode&) = delete;
    ScopedGameMode& operator=(const ScopedGameMode&) = delete;
};

// What the user reads for a database failure of `kind`, in the mode open now.
std::string shown_for(hydra::ErrorKind kind) {
    return hydra::app::plain_error(hydra::KindedError(kind, "file is not a database"));
}

}  // namespace

TEST_CASE("stage tour: the couldn't-open and couldn't-read sentences name the open mode's "
          "database") {
    const std::string st_name(hydra::app::database_file_name(GameMode::StageTour));
    const std::string ch_name(hydra::app::database_file_name(GameMode::CloneHero));
    // The two names must differ, or the checks below could not tell them apart.
    REQUIRE(st_name.find(ch_name) == std::string::npos);
    for (hydra::ErrorKind kind : {hydra::ErrorKind::DatabaseOpen, hydra::ErrorKind::DatabaseRead}) {
        INFO("kind ", static_cast<int>(kind));
        {
            const ScopedGameMode ch(GameMode::CloneHero);
            const std::string shown = shown_for(kind);
            CHECK(shown.find("(" + ch_name + ")") != std::string::npos);
            CHECK(shown.find(st_name) == std::string::npos);
        }
        {
            const ScopedGameMode st(GameMode::StageTour);
            const std::string shown = shown_for(kind);
            CHECK(shown.find("(" + st_name + ")") != std::string::npos);
            CHECK(shown.find(ch_name) == std::string::npos);
        }
    }
}
