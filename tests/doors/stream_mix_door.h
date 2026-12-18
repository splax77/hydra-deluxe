// The tests' door to StreamMix's constructor. A test that mixes its own stem
// readers, rather than a song's stems through audio::mix_labelled_stems,
// builds the mix here; source and tools never define this struct, so only
// tests reach the constructor (stream_mix.h names it as a friend).
#ifndef HYDRA_TESTS_DOORS_STREAM_MIX_DOOR_H
#define HYDRA_TESTS_DOORS_STREAM_MIX_DOOR_H

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "audio/stem_reader.h"
#include "audio/stream_mix.h"

namespace hydra::audio {

struct StreamMixTestDoor {
    // A mix of `stems`, built by StreamMix's own constructor.
    static StreamMix make(std::vector<std::unique_ptr<StemReader>> stems, int out_rate,
                          int out_channels, int64_t front_pad_frames) {
        return StreamMix(std::move(stems), out_rate, out_channels, front_pad_frames);
    }

    // The same mix on the heap, for a caller that takes ownership of a source.
    static std::unique_ptr<StreamMix> make_unique(std::vector<std::unique_ptr<StemReader>> stems,
                                                  int out_rate, int out_channels,
                                                  int64_t front_pad_frames) {
        return std::unique_ptr<StreamMix>(
            new StreamMix(std::move(stems), out_rate, out_channels, front_pad_frames));
    }
};

}  // namespace hydra::audio

#endif  // HYDRA_TESTS_DOORS_STREAM_MIX_DOOR_H
