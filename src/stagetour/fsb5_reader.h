// Reading the header of a Stage Tour song's audio. A song's decrypted audio is
// one FMOD sound bank (FSB5) holding one named stream per stem
// (docs/stage-tour/README.md, "The audio"). This reader takes only what the
// header says about each stream: its name, sample rate, channel count and
// length, where its packets lie in the bank, and the Vorbis facts FMOD keeps
// beside them (the setup header id, the seek table and the layer count). It
// decodes nothing.

#ifndef HYDRA_STAGETOUR_FSB5_READER_H
#define HYDRA_STAGETOUR_FSB5_READER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hydra::stagetour {

// One entry of a stream's Vorbis seek table, as the bank stores it.
struct Fsb5SeekEntry {
    uint32_t sample;  // the sample position the entry names
    size_t offset;    // where its packet starts, as a byte position in the whole bank
};

// One stream of a sound bank, as its header describes it.
struct Fsb5Stream {
    std::string name;      // from the bank's name table; empty when the bank has none
    uint32_t sample_rate;  // samples per second
    uint32_t channels;     // already multiplied by `layers`, as vgmstream does
    uint64_t frames;       // samples per channel
    size_t data_offset;    // where the stream's packets start, as a byte position in the whole bank
    size_t data_size;      // how many bytes its packets take
    // The id of the Vorbis setup header FMOD stripped from the stream. Empty
    // when the stream carries no Vorbis setup chunk; the reader never fills one in.
    std::optional<uint32_t> setup_id;
    uint32_t layers = 1;  // the Vorbis layer count; 1 when the stream has no layer chunk
    std::vector<Fsb5SeekEntry> seek;  // in the bank's order; empty when the bank stores none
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
// kFsb5VorbisFormat, its sizes do not add up to the bytes given, a stream's
// entry or seek table runs past where it should end, or a stream's packets do
// not lie inside the bank's data section.
std::vector<Fsb5Stream> read_fsb5_streams(const std::vector<uint8_t>& audio);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_FSB5_READER_H
