// Lining a video's audio up with the song's own audio: where in the video the
// song starts, the speed the probes trace, and how far they drift from one
// line. Built from the video-tools README sections "Line the video up with
// the song" and "Runs played below full speed", as requirements.
//
// Nothing here knows what speeds the game allows (owner-map row V-O17 is the
// engine's, on Hydra's side). The speed traced is written down as measured.

#ifndef HYDRA_FCVIDEO_ALIGN_H
#define HYDRA_FCVIDEO_ALIGN_H

#include <string>
#include <vector>

#include "decode.h"

namespace fcvideo {

// Times below are in milliseconds. "Video time" is the recording's own clock;
// "song time" is the song file's clock, which a slowed run plays slower.

// One probe: a stretch of the video's audio matched against the song.
struct Probe {
    double video_ms = 0;        // where the stretch starts in the video
    double song_ms = 0;         // where it matched in the song
    double offset_ms = 0;       // the video time of song time 0 this probe gives
    double score = 0;           // the match's strength, 1 for a perfect match
    bool agrees = false;        // it is in the largest agreeing group
    std::string unread;         // why this probe gave no match; empty when it did
};

struct Alignment {
    std::string method;         // "waveform" or "log-mel": which match settled it
    double declared_speed = 1;  // --speed, the fraction of full speed declared
    double offset_ms = 0;       // video time of song time 0, the agreeing probes' mean
    double speed_traced = 0;    // the agreeing probes' song time per video time,
                                // the line's slope, as measured
    double drift_ms = 0;        // the farthest an agreeing probe sits from that line
    int agreeing = 0;
    std::vector<Probe> probes;  // every probe of the method that settled it
    std::vector<Probe> waveform_probes;  // the waveform probes, when log-mel settled it
};

// Lines `video` up with the stems played together. `declared_speed` is
// --speed. Throws RunError when fewer than three probes agree, with what the
// probes measured in the message; it never guesses an answer.
Alignment align(const Programs& p, const std::string& video, const VideoInfo& info,
                const std::vector<std::string>& stems, double declared_speed);

// The pieces below are pure: no ffmpeg, no files.

// The largest group of offsets that all lie within `tolerance_ms` of each
// other; returns their indexes in `offsets`, empty for no offsets.
std::vector<size_t> largest_agreeing_group(const std::vector<double>& offsets, double tolerance_ms);

// The best normalised match of `needle` inside `hay`: the sample index where
// it starts and its score in [-1, 1]. Needs hay at least as long as needle.
struct Match {
    long long at = 0;
    double score = 0;
};
Match best_waveform_match(const std::vector<float>& needle, const std::vector<float>& hay);

// The loudness picture's shape: forty bands, one row per ten milliseconds
// (README). The window each row is measured over is this tool's own choice.
inline constexpr int kMelBands = 40;
inline constexpr int kMelHopMs = 10;
inline constexpr int kMelWindowMs = 25;

// A loudness-per-band picture: one row per kMelHopMs, kMelBands values a row.
std::vector<std::vector<float>> log_mel(const std::vector<float>& audio, int rate);

// The best match of `needle`'s rows inside `hay`'s, as a row index.
Match best_picture_match(const std::vector<std::vector<float>>& needle,
                         const std::vector<std::vector<float>>& hay);

// A least-squares line y = slope * x + intercept, and the largest distance of
// a point from it along y.
struct Line {
    double slope = 0;
    double intercept = 0;
    double worst_miss = 0;
};
Line fit_line(const std::vector<double>& x, const std::vector<double>& y);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_ALIGN_H
