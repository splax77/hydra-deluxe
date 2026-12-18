// The Preview's audio times and frame counts, each its own type.
//
// Hydra has three times. Chart time is where the song is, and it stays a
// plain double. Audio file time is a place in the audio file. Played time is
// a place in the audio as it sounds, after the song speed has stretched it.
// Each of the last two is a type here, and so are the offset between the
// chart and the audio file and a count of audio frames. None of them converts
// to a plain number, to another of them, or back, and none of them does
// arithmetic, so a time passed where another belongs does not compile.
//
// The functions that cross between them are the owners: the sync rule in
// app/preview_source.h (audio_ms_of_chart_ms, chart_ms_of_audio_ms,
// played_ms_of_chart_ms) and the frame conversion in audio/frames.h
// (ms_of_frames, frames_of_ms). They read a value with ms() or count() and
// build the answer's type by name. tests/test_audio_time_types.cpp holds the
// compile checks that say which conversions stay refused.
//
// This file sits in core, below both hydra_app and hydra_audio, because both
// name the types. Header-only.

#ifndef HYDRA_CORE_AUDIO_TIME_H
#define HYDRA_CORE_AUDIO_TIME_H

#include <cstdint>

namespace hydra::audio {

// A span of ms of one kind. `Kind` only tells the kinds apart; it is never
// defined. Built from a double by name only, read back with ms(), compared
// only with its own kind.
template <class Kind>
class TimeMs {
public:
    using kind = Kind;

    constexpr TimeMs() = default;
    constexpr explicit TimeMs(double ms) : ms_(ms) {}

    constexpr double ms() const { return ms_; }

    friend constexpr bool operator==(TimeMs a, TimeMs b) { return a.ms_ == b.ms_; }
    friend constexpr bool operator!=(TimeMs a, TimeMs b) { return a.ms_ != b.ms_; }
    friend constexpr bool operator<(TimeMs a, TimeMs b) { return a.ms_ < b.ms_; }
    friend constexpr bool operator<=(TimeMs a, TimeMs b) { return a.ms_ <= b.ms_; }
    friend constexpr bool operator>(TimeMs a, TimeMs b) { return a.ms_ > b.ms_; }
    friend constexpr bool operator>=(TimeMs a, TimeMs b) { return a.ms_ >= b.ms_; }

private:
    double ms_ = 0.0;
};

struct AudioFileKind;
struct PlayedKind;
struct AudioOffsetKind;

// A place in the audio file, in the file's own ms.
using AudioFileMs = TimeMs<AudioFileKind>;
// A place in the audio as it sounds at the song speed, in played ms.
using PlayedMs = TimeMs<PlayedKind>;
// Where chart time 0 sits in the audio file, in the file's own ms, so the
// song speed never scales it.
using AudioOffsetMs = TimeMs<AudioOffsetKind>;

// A count of audio frames (one sample per channel). Built from an integer by
// name only, read back with count(), compared only with another count.
class Frames {
public:
    constexpr Frames() = default;
    constexpr explicit Frames(int64_t count) : count_(count) {}

    constexpr int64_t count() const { return count_; }

    friend constexpr bool operator==(Frames a, Frames b) { return a.count_ == b.count_; }
    friend constexpr bool operator!=(Frames a, Frames b) { return a.count_ != b.count_; }
    friend constexpr bool operator<(Frames a, Frames b) { return a.count_ < b.count_; }
    friend constexpr bool operator<=(Frames a, Frames b) { return a.count_ <= b.count_; }
    friend constexpr bool operator>(Frames a, Frames b) { return a.count_ > b.count_; }
    friend constexpr bool operator>=(Frames a, Frames b) { return a.count_ >= b.count_; }

private:
    int64_t count_ = 0;
};

}  // namespace hydra::audio

#endif  // HYDRA_CORE_AUDIO_TIME_H
