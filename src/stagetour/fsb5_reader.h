// Reading the header of a Stage Tour song's audio. A song's decrypted audio is
// one FMOD sound bank (FSB5) holding one named stream per stem
// (docs/stage-tour/README.md, "The audio"). This reader takes only what the
// header says about each stream: its name, sample rate, channel count and
// length. It decodes nothing; the streams are decoded through the game's own
// FMOD (stagetour/fmod_decoder.h).

#ifndef HYDRA_STAGETOUR_FSB5_READER_H
#define HYDRA_STAGETOUR_FSB5_READER_H

#include <cstdint>
#include <string>
#include <vector>

namespace hydra::stagetour {

// One stream of a sound bank, as its header describes it.
struct Fsb5Stream {
    std::string name;      // from the bank's name table; empty when the bank has none
    uint32_t sample_rate;  // samples per second
    uint32_t channels;
    uint64_t frames;  // samples per channel
};

// The bank's format number for FMOD's Vorbis, the only one Stage Tour's banks
// use (docs/stage-tour/README.md, "The audio").
constexpr uint32_t kFsb5VorbisFormat = 15;
// The one header version this reader takes.
constexpr uint32_t kFsb5Version = 1;

// True when `audio` starts with the FSB5 header's mark.
bool starts_fsb5(const std::vector<uint8_t>& audio);

// Each stream of the sound bank `audio`, in the bank's order. Throws
// std::runtime_error with a plain message when the bytes do not start with an
// FSB5 header, the header's version is not kFsb5Version, its format is not
// kFsb5VorbisFormat, its sizes do not add up to the bytes given, or a stream's
// entry runs past the header.
std::vector<Fsb5Stream> read_fsb5_streams(const std::vector<uint8_t>& audio);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_FSB5_READER_H
