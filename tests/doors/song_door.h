// The test door to a Song's private parts, in three groups.
//
// The meter maps: its ticks-per-measure map and its time signature map, which
// apply_timesig writes. Source reads them only inside SongMeter, so no source
// file searches the marks for a second answer. A test that checks the stored
// maps themselves (a parsed meter, a digest, two songs compared) reads them
// here, and a test that times one song's maps at another speed copies them
// here.
//
// The two ticks the chart readers store: the end event's and the last note
// end's. Source reads them only through Song's own answers
// (Song::counted_end_event_ms, Song::last_note_end_ms,
// Song::beat_past_last_note_tick). A test that checks what a reader stored
// reads them here, and a test that sets up a song by hand writes the last
// note's end here.
//
// Song::check_activations, which only the chart readers call. A test that
// builds a song by hand and then generates its fills calls it here.
#ifndef HYDRA_TESTS_DOORS_SONG_DOOR_H
#define HYDRA_TESTS_DOORS_SONG_DOOR_H

#include <cstdint>
#include <map>
#include <optional>
#include <utility>

#include "core/rules.h"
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

    // The stored tick of the chart's end event (Song::end_event_tick_).
    static const std::optional<int64_t>& end_event_tick(const Song& song) { return song.end_event_tick_; }
    // The stored tick where the file's last note ends (Song::last_note_end_tick_).
    static const std::optional<int64_t>& last_note_end_tick(const Song& song) {
        return song.last_note_end_tick_;
    }
    // Stores `tick` as the last note's end, as a chart reader does.
    static void set_last_note_end_tick(Song& song, std::optional<int64_t> tick) {
        song.last_note_end_tick_ = tick;
    }
    // Song::check_activations, as a chart reader calls it.
    static void check_activations(Song& song, const core::Rules& rules, FillDeadlineRule fills) {
        song.check_activations(rules, fills);
    }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SONG_DOOR_H
