// The test door to a Song's meter maps: its ticks-per-measure map and its
// time signature map, which apply_timesig writes. Source reads them only
// inside Song, so no source file searches the marks for a second answer. A
// test that checks the stored maps themselves (a parsed meter, a digest, two
// songs compared) reads them here, and a test that times one song's maps at
// another speed copies them here.
#ifndef HYDRA_TESTS_DOORS_SONG_DOOR_H
#define HYDRA_TESTS_DOORS_SONG_DOOR_H

#include <cstdint>
#include <map>
#include <utility>

#include "core/song.h"

namespace hydra {

// The door to Song: its one friend.
struct SongTestDoor {
    // The meter map, tick -> ticks per measure.
    static const std::map<int64_t, int64_t>& tpm_changes(const Song& song) {
        return song.tpm_changes;
    }
    // The time signature map, tick -> (numerator, denominator).
    static const std::map<int64_t, std::pair<int, int>>& timesig_changes(const Song& song) {
        return song.timesig_changes;
    }
    // Gives `to` the meter maps of `from`, both maps together.
    static void copy_meter_maps(const Song& from, Song& to) {
        to.tpm_changes = from.tpm_changes;
        to.timesig_changes = from.timesig_changes;
    }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SONG_DOOR_H
