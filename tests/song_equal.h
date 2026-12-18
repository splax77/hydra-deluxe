// The one test definition of "the same Song": what a chart read out of a
// container must match when its notes file is read directly. Audit finding
// 122: it compares more than ticks, so a loader that drops SP phrases or fills
// fails.

#ifndef HYDRA_TESTS_SONG_EQUAL_H
#define HYDRA_TESTS_SONG_EQUAL_H

#include <cstddef>

#include "doors/song_door.h"
#include "parse/song.h"

namespace testsong {

// Tick resolution, the meter and tempo maps, the features, the drum lanes,
// and per note the tick, chord code, solo and SP flags and fill length.
inline bool songs_equal(const hydra::Song& a, const hydra::Song& b) {
    if (a.tick_resolution() != b.tick_resolution()) return false;
    if (hydra::SongTestDoor::tpm_changes(a) != hydra::SongTestDoor::tpm_changes(b)) return false;
    if (a.bpm_changes != b.bpm_changes) return false;
    if (a.features != b.features) return false;
    if (a.drum_lanes.size() != b.drum_lanes.size()) return false;
    for (size_t i = 0; i < a.drum_lanes.size(); ++i) {
        const hydra::DrumLane& x = a.drum_lanes[i];
        const hydra::DrumLane& y = b.drum_lanes[i];
        if (x.start_tick != y.start_tick || x.end_tick != y.end_tick) return false;
        if (x.double_lane != y.double_lane || x.pads != y.pads) return false;
    }
    if (a.sequence.size() != b.sequence.size()) return false;
    for (size_t i = 0; i < a.sequence.size(); ++i) {
        const hydra::SongTimestamp& x = a.sequence[i];
        const hydra::SongTimestamp& y = b.sequence[i];
        if (x.timecode.ticks() != y.timecode.ticks()) return false;
        if (x.chord.code() != y.chord.code()) return false;
        if (x.flag_solo != y.flag_solo || x.ends_sp_phrase() != y.ends_sp_phrase()) return false;
        if (x.activation_length != y.activation_length) return false;
    }
    return true;
}

}  // namespace testsong

#endif  // HYDRA_TESTS_SONG_EQUAL_H
