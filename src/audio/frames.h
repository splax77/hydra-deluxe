// How many ms a count of audio frames lasts, and how many frames a span of ms
// holds, at a sample rate. The one conversion every audio caller uses (audit
// finding 182): the playhead's seek, position and length, and the mix's front
// pad. Header-only, so the UI can call it as well as the audio code.
//
// The ms are one of core/audio_time.h's time types, and the frames are its
// Frames: these two functions are the only crossing between them.

#ifndef HYDRA_AUDIO_FRAMES_H
#define HYDRA_AUDIO_FRAMES_H

#include <cmath>
#include <cstdint>

#include "core/audio_time.h"

namespace hydra::audio {

// How long `frames` frames last at `sample_rate`, as the time kind `Ms`
// (AudioFileMs for frames of the file, PlayedMs for frames as played). 0 when
// the rate is not above 0 (no audio). `Ms` must be one of those time types.
template <class Ms, class Kind = typename Ms::kind>
inline TimeMs<Kind> ms_of_frames(Frames frames, int sample_rate) {
    return TimeMs<Kind>{sample_rate > 0 ? static_cast<double>(frames.count()) * 1000.0 / sample_rate : 0.0};
}

// How many frames `ms` holds at `sample_rate`, rounded to the nearest frame
// (a half rounds away from zero). `ms` is any of core/audio_time.h's times.
template <class Kind>
inline Frames frames_of_ms(TimeMs<Kind> ms, int sample_rate) {
    return Frames{static_cast<int64_t>(std::llround(ms.ms() * sample_rate / 1000.0))};
}

}  // namespace hydra::audio

#endif  // HYDRA_AUDIO_FRAMES_H
