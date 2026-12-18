// The test door to the parser's marker pitch table (MidiMarkerPitches in
// src/parse/song.h). Only tests include it: a test asks here which .mid
// drum-track pitches the parser reads as markers.

#ifndef HYDRA_TESTS_DOORS_MIDI_MARKER_PITCHES_DOOR_H
#define HYDRA_TESTS_DOORS_MIDI_MARKER_PITCHES_DOOR_H

#include "parse/song.h"

namespace hydra {

struct MidiMarkerPitchesTestDoor {
    // MidiMarkerPitches::holds: true when the marker table holds `pitch`.
    static bool holds(int pitch) { return MidiMarkerPitches::holds(pitch); }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_MIDI_MARKER_PITCHES_DOOR_H
