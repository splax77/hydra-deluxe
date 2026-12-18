// The test door to a MIDI file's whole track list (MidiFile::tracks in
// src/parse/midi.h). Only tests include it: a test that checks every track the
// reader produced, in file order, asks here.

#ifndef HYDRA_TESTS_DOORS_MIDI_FILE_DOOR_H
#define HYDRA_TESTS_DOORS_MIDI_FILE_DOOR_H

#include <vector>

#include "parse/midi.h"

namespace hydra {

struct MidiFileTestDoor {
    // MidiFile::tracks: every track of `file`, in file order.
    static const std::vector<MidiTrack>& tracks(const MidiFile& file) { return file.tracks; }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_MIDI_FILE_DOOR_H
