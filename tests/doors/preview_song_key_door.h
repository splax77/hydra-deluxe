// The tests' way to build a PreviewSongKey (ui/preview_song_key.h) from its
// parts, which only PreviewController does in the app. PreviewSongKey names
// this struct as its friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_PREVIEW_SONG_KEY_DOOR_H
#define HYDRA_TESTS_DOORS_PREVIEW_SONG_KEY_DOOR_H

#include <string>
#include <utility>

#include "ui/preview_song_key.h"

namespace hydra::ui {

struct PreviewSongKeyTestDoor {
    static PreviewSongKey make(std::string md5, const ChartReading& reading, FillDeadlineRule fills,
                               app::GameMode game) {
        return PreviewSongKey(std::move(md5), reading, fills, game);
    }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_PREVIEW_SONG_KEY_DOOR_H
