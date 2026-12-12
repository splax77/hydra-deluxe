// A scoped guard for a test that opens one game mode (app::set_game_mode) for
// a while. The guard puts the earlier mode back when the test's scope ends,
// even when a REQUIRE throws, so one test's mode never leaks into the next.

#ifndef HYDRA_TESTS_SCOPED_GAME_MODE_H
#define HYDRA_TESTS_SCOPED_GAME_MODE_H

#include "app/config.h"  // GameMode, game_mode, set_game_mode

// Opens `mode` for one test and puts the earlier mode back when the scope
// ends, even when a REQUIRE throws.
struct ScopedGameMode {
    hydra::app::GameMode previous;
    explicit ScopedGameMode(hydra::app::GameMode mode) : previous(hydra::app::game_mode()) {
        hydra::app::set_game_mode(mode);
    }
    ~ScopedGameMode() { hydra::app::set_game_mode(previous); }
    ScopedGameMode(const ScopedGameMode&) = delete;
    ScopedGameMode& operator=(const ScopedGameMode&) = delete;
};

#endif  // HYDRA_TESTS_SCOPED_GAME_MODE_H
