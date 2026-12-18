// Where the Preview's Playhead gets its audio from.
//
// A MixSource is a cursor over one playable signal: read the next N frames,
// or jump to any frame. StreamMix is the one kind Hydra plays: several stems
// at once, straight from their compressed bytes. Every stem is read at one
// shared position, converted to the output rate and channel count as it is
// read, and added into the output. Because one cursor drives all stems, they
// can never drift apart, and no decoded copy of the whole song ever exists.
//
// StreamMix is not thread-safe. The audio device thread drives a source through
// the Playhead, under the Preview Transport's lock (ui/preview_transport.h).
// The one exception is its StemsStopped record, which any thread may read.

#ifndef HYDRA_AUDIO_STREAM_MIX_H
#define HYDRA_AUDIO_STREAM_MIX_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "audio/decode.h"
#include "audio/stem_reader.h"
#include "core/audio_time.h"  // AudioOffsetMs

namespace hydra::audio {

// The song's one mixing step, defined in audio/song_audio.cpp. It is declared
// here, with the two structs it names, so StreamMix can name it as its friend.
struct OpenedStems;
struct SongMix;
SongMix mix_labelled_stems(OpenedStems opened, AudioOffsetMs offset_ms, double speed_ratio);

// A seekable source of interleaved float frames at one rate and channel count.
class MixSource {
public:
    virtual ~MixSource() = default;
    virtual int channels() const = 0;
    virtual int sample_rate() const = 0;
    virtual int64_t length_frames() const = 0;
    // Reads up to `frames` frames into `out`; returns frames read (0 at the
    // end). Never throws.
    virtual int64_t read(float* out, int64_t frames) = 0;
    // Moves to `frame`, clamped to [0, length_frames()]. Never throws.
    virtual void seek(int64_t frame) = 0;
};

// Which of a StreamMix's stems have stopped early, so the Preview can name
// them: one flag per stem, in the order the StreamMix was given them. The
// audio thread sets a flag where the mix decides a stem stopped early
// (StreamMix's read and seek, stream_mix.cpp); any thread may read one. A
// flag is never cleared, so a seek that plays the stem again from before its
// damage leaves it set.
class StemsStopped {
public:
    explicit StemsStopped(std::size_t count);
    std::size_t size() const { return count_; }
    // False for a stem number at or past size().
    bool stopped(std::size_t stem) const;
    // Does nothing for a stem number at or past size(). Never allocates.
    void set(std::size_t stem);

private:
    std::size_t count_;
    std::unique_ptr<std::atomic<bool>[]> flags_;
};

// Whether StreamMix can play a reader: it exists and reports at least one
// channel and a positive sample rate. The one test for it, used by StreamMix's
// constructor and by open_labelled_stems, which names a reader that fails it
// as skipped.
inline bool stem_reader_playable(const StemReader* reader) {
    return reader != nullptr && reader->channels() > 0 && reader->sample_rate() > 0;
}

// Mixes N stems while reading them.
//
// The result matches the whole-stem mix (testaudio::mix_stems in
// tests/audio_util.h) of every stem fully decoded, with
// `front_pad_frames` of silence in front: same length, same samples (within
// float rounding of resampling in blocks instead of in one call).
//
// Length = front pad + the longest stem after conversion. A shorter stem reads
// as silence past its end. A stem whose reader stops early (a decode error)
// goes silent; the others keep playing, and stopped_early() records it.
//
// read() never touches the heap: every scratch buffer is sized here, for a
// 4096-frame block, and a bigger request is served in 4096-frame pieces.
// seek() doesn't allocate either: it resets each stem's converter in place.
//
// Its constructor is private: mix_labelled_stems is its one maker, and tests
// reach it through StreamMixTestDoor (tests/doors/stream_mix_door.h).
class StreamMix : public MixSource {
public:
    ~StreamMix() override;
    StreamMix(const StreamMix&) = delete;
    StreamMix& operator=(const StreamMix&) = delete;

    int channels() const override { return out_channels_; }
    int sample_rate() const override { return out_rate_; }
    int64_t length_frames() const override { return length_; }
    int64_t read(float* out, int64_t frames) override;
    void seek(int64_t frame) override;

    // Which stems have stopped early: flag i is the i-th stem given to the
    // constructor, a dropped one included (its flag is set from the start). Never null;
    // it outlives the mix for whoever holds it.
    std::shared_ptr<const StemsStopped> stopped_early() const { return stopped_; }

    static constexpr int64_t kBlockFrames = 4096;

private:
    friend SongMix mix_labelled_stems(OpenedStems opened, AudioOffsetMs offset_ms,
                                      double speed_ratio);
    friend struct StreamMixTestDoor;

    // `front_pad_frames` of silence come before every stem (a negative chart
    // offset). Each stem converts to out_rate / out_channels as it is read.
    // A reader that fails stem_reader_playable is dropped from the mix, and
    // its flag in stopped_early() is set at once, so a stem that never plays
    // is never silent without a record.
    // Throws a KindedError of kind AudioDecode if the output format is not
    // playable or a converter cannot be set up.
    StreamMix(std::vector<std::unique_ptr<StemReader>> stems, int out_rate,
              int out_channels, int64_t front_pad_frames);

    struct Stem;  // reader + its converter; defined in stream_mix.cpp

    int out_rate_;
    int out_channels_;
    int64_t pad_;
    int64_t length_ = 0;
    int64_t pos_ = 0;
    std::shared_ptr<StemsStopped> stopped_;
    std::vector<std::unique_ptr<Stem>> stems_;
    std::vector<float> block_;  // one converted block of one stem
};

}  // namespace hydra::audio

#endif  // HYDRA_AUDIO_STREAM_MIX_H
