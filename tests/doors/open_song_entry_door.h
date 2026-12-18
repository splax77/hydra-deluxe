// The tests' way into the open song's entry (OpenSongEntry, held by AppState
// in ui/app_state.h): put an entry in or take it out without select, and
// patch one field of it. Both classes name this struct as their friend; only
// this header defines it.
#ifndef HYDRA_TESTS_DOORS_OPEN_SONG_ENTRY_DOOR_H
#define HYDRA_TESTS_DOORS_OPEN_SONG_ENTRY_DOOR_H

#include <optional>
#include <utility>

#include "ui/app_state.h"

namespace hydra::ui {

struct OpenSongEntryTestDoor {
    // The entry whole, with none of select's other work.
    static void replace(AppState& app, store::ChartLibraryEntry entry) {
        app.open_song_.replace(std::move(entry));
    }
    static void clear(AppState& app) { app.open_song_.clear(); }
    // The entry itself, for a test that patches one field.
    static std::optional<store::ChartLibraryEntry>& entry(AppState& app) {
        return app.open_song_.entry_;
    }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_OPEN_SONG_ENTRY_DOOR_H
