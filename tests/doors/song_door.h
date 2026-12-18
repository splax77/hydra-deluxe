// The test door to a Song's meter maps: its ticks-per-measure map and its
// time signature map, which apply_timesig writes. Source reads them only
// inside SongMeter, so no source file searches the marks for a second answer.
// A test that checks the stored maps themselves (a parsed meter, a digest, two
// songs compared) reads them here, and a test that times one song's maps at
// another speed copies them here.
#ifndef HYDRA_TESTS_DOORS_SONG_DOOR_H
#define HYDRA_TESTS_DOORS_SONG_DOOR_H

#include <cstdint>
#include <map>
#include <utility>

#include "core/song.h"

namespace hydra {

// The door to the meter maps themselves: the one friend of SongMeter.
struct SongMeterTestDoor {
    static const std::map<int64_t, int64_t>& tpm_changes(const SongMeter& meter) {
        return meter.tpm_changes_;
    }
    static const std::map<int64_t, std::pair<int, int>>& timesig_changes(const SongMeter& meter) {
        return meter.timesig_changes_;
    }
};

// The door to Song: its test friend. It hands the song's SongMeter on to
// SongMeterTestDoor.
struct SongTestDoor {
    // The meter map, tick -> ticks per measure.
    static const std::map<int64_t, int64_t>& tpm_changes(const Song& song) {
        return SongMeterTestDoor::tpm_changes(song.meter_);
    }
    // The time signature map, tick -> (numerator, denominator).
    static const std::map<int64_t, std::pair<int, int>>& timesig_changes(const Song& song) {
        return SongMeterTestDoor::timesig_changes(song.meter_);
    }
    // Gives `to` the meter maps of `from`, both maps together.
    static void copy_meter_maps(const Song& from, Song& to) { to.meter_ = from.meter_; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SONG_DOOR_H
