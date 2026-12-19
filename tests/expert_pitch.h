// The one owner of a drum lane's Expert .mid pitch for the parser tests.

#ifndef HYDRA_TESTS_EXPERT_PITCH_H
#define HYDRA_TESTS_EXPERT_PITCH_H

#include <cstdint>

#include "core/model.h"
#include "parse/song.h"

namespace hydra::test::midi_pitches {

// The Expert pitch of a lane: the kick's pitch, then red, yellow, blue and
// green in NoteColor order (DifficultyChartCodes).
inline uint8_t expert_pitch(NoteColor lane) {
    const int kick = difficulty_chart_codes(Difficulty::Expert).kick_pitch;
    return static_cast<uint8_t>(kick + static_cast<int>(lane) - static_cast<int>(NoteColor::Kick));
}

}  // namespace hydra::test::midi_pitches

#endif  // HYDRA_TESTS_EXPERT_PITCH_H
