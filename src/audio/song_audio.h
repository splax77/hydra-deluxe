// A song's audio as one piece: its stems opened, mixed into the one stream the
// Preview plays. Nothing here says where the song ends: app::song_length_ms
// answers that from the chart's metadata, with no audio opened (D75, D255),
// and the Preview's playback and beat lines stop there.
//
// Nothing here decodes audio in the usual case. Opening a stem reads its
// layout, not its sound (open_stem_reader).

#ifndef HYDRA_AUDIO_SONG_AUDIO_H
#define HYDRA_AUDIO_SONG_AUDIO_H

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/preview_source.h"
#include "audio/stem_reader.h"
#include "audio/stream_mix.h"
#include "core/audio_time.h"
#include "parse/song.h"

namespace hydra::audio {

// The format the song's stems are mixed to: what the audio device plays.
inline constexpr int kOutRate = 48000;
inline constexpr int kOutChannels = 2;

// A stem the song plays without, because its file would not map or its bytes
// would not open: the Preview names it to the player.
struct SkippedStem {
    std::string label;  // the stem's own label (app::PreviewAudioStem::label)
    // The mapper's or the reader's error as its one plain line
    // (app::plain_error_line), the form the device line's hover shows.
    std::string error;
};

// One stem on its way to a reader: its label, and the bytes its reader will
// walk, or why it has none.
struct MappedStem {
    std::string label;
    std::optional<StemBytes> bytes;  // empty when the loose file would not map
    std::string error;  // why `bytes` is empty, in SkippedStem::error's form
};

// The bytes each stem's reader will walk, in the stems' order, each with its
// stem's label: a loose stem's file mapped read-only, a container stem's
// extracted bytes moved in. A loose file that will not map has no bytes, and
// open_labelled_stems skips it, as it skips a stem that will not open.
std::vector<MappedStem> map_labelled_stems(std::vector<app::PreviewAudioStem> stems);

// map_labelled_stems' bytes alone, for a caller that does not name the stems.
std::vector<std::optional<StemBytes>> map_song_stems(std::vector<app::PreviewAudioStem> stems);

// The total compressed bytes across all mapped stems: the denominator for the
// loading bar's progress and for the openers' progress callback.
uint64_t stems_total_bytes(const std::vector<MappedStem>& stems);
uint64_t stems_total_bytes(const std::vector<std::optional<StemBytes>>& stems);

// The stems that opened, each with its label, and the stems that were skipped.
struct OpenedStems {
    std::vector<std::unique_ptr<StemReader>> readers;
    std::vector<std::string> labels;   // labels[i] is readers[i]'s stem's label
    std::vector<SkippedStem> skipped;  // in the stems' order
};

// Opens each stem's bytes with open_stem_reader, in order, and returns every
// reader that opened. A stem with no bytes, or one that will not open, is
// skipped and recorded, so one unreadable or corrupt stem never silences the
// rest of the song.
//
// `progress`, when set, hears the bytes done across all stems (the stems
// before the current one counted whole) out of their total, during each open
// that reports and once after each stem with bytes. Returning false cancels:
// the open throws OpenCancelled, which this lets through.
OpenedStems open_labelled_stems(std::vector<MappedStem> stems,
                                const OpenProgress& progress = nullptr);

// open_labelled_stems' readers alone, for a caller that does not name the
// stems.
std::vector<std::unique_ptr<StemReader>> open_song_stems(
    std::vector<std::optional<StemBytes>> stems, const OpenProgress& progress = nullptr);

// The song's stems mixed into one stream.
struct SongMix {
    // Every reader mixed while it plays, at kOutRate and kOutChannels, and
    // played at the song speed (audio::play_at_speed). A negative chart
    // offset is silence in front of the stems (the mix's front pad).
    std::unique_ptr<MixSource> mix;
    // Where chart time 0 sits in `mix`, in the file's own time, as
    // app::audio_ms_of_chart_ms takes it. Never negative: a negative offset
    // is padded into the front of `mix` instead, because the playhead cannot
    // seek below 0.
    AudioOffsetMs audio_offset_ms;
    // Which stems have stopped early while `mix` plays (StreamMix's record),
    // read on any thread; flag i belongs to labels[i]. Never null.
    std::shared_ptr<const StemsStopped> stopped;
    std::vector<std::string> labels;
};

// Mixes `opened.readers` for a chart whose time 0 sits `offset_ms` into the
// audio (app::chart_audio_offset_ms), played at `speed_ratio` (the song's
// SongTiming::speed_ratio) through audio::play_at_speed, keeping each
// reader's label beside its stopped-early flag. The Preview's load mixes
// here. Throws a KindedError of kind AudioDecode when the mix cannot be set
// up (StreamMix, StretchSource).
SongMix mix_labelled_stems(OpenedStems opened, AudioOffsetMs offset_ms, double speed_ratio);

// mix_labelled_stems for readers with no labels (each label is empty).
SongMix mix_song_stems(std::vector<std::unique_ptr<StemReader>> readers, AudioOffsetMs offset_ms,
                       double speed_ratio);

// The labels of the stems that have stopped early so far, in the stems'
// order: label i for each flag i set in `stopped`.
std::vector<std::string> stopped_stem_labels(const StemsStopped& stopped,
                                             const std::vector<std::string>& labels);

}  // namespace hydra::audio

#endif  // HYDRA_AUDIO_SONG_AUDIO_H
