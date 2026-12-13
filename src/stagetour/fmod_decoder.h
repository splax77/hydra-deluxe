// Decoding a Stage Tour song's audio through the game's own FMOD, for
// hydra_stcheck's check against the game. The Preview does not decode here: it
// rebuilds each track as an Ogg Vorbis file instead (stagetour/fsb5_vorbis.h
// says what FMOD leaves out of a track and how it is put back). Hydra ships no
// FMOD code: it loads the user's own copy of the game's fmodstudio.dll from
// their install and makes the FMOD calls itself, as DllDecryptor
// (stagetour/decryptor.h) does with AssetLoading.dll.

#ifndef HYDRA_STAGETOUR_FMOD_DECODER_H
#define HYDRA_STAGETOUR_FMOD_DECODER_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hydra::stagetour {

// The two sample formats a decoded stream may come back in. FMOD may report
// others; FmodDecoder refuses them.
enum class PcmFormat { Int16, Float32 };

// One stream of a sound bank, decoded whole.
struct DecodedPcm {
    std::string name;  // its name in the sound bank
    uint32_t sample_rate = 0;
    uint32_t channels = 0;
    PcmFormat format = PcmFormat::Int16;
    std::vector<uint8_t> samples;  // interleaved, little-endian, as FMOD hands them out
    uint64_t frames = 0;           // samples per channel in `samples`
};

// The bytes one sample of `format` takes.
uint32_t pcm_sample_bytes(PcmFormat format);

// The game's FMOD, loaded once and ready to decode any number of sound banks.
class FmodDecoder {
public:
    // Loads the DLL at `dll_path_utf8` and starts an FMOD system that plays
    // nothing. Throws std::runtime_error with a plain message when the DLL
    // cannot be loaded, lacks one of the calls, or an FMOD call fails; the
    // message names the call and the result it returned.
    explicit FmodDecoder(const std::string& dll_path_utf8);
    ~FmodDecoder();
    FmodDecoder(const FmodDecoder&) = delete;
    FmodDecoder& operator=(const FmodDecoder&) = delete;

    // Every stream of the sound bank `bank`, in the bank's order, each decoded
    // whole. Throws std::runtime_error naming the FMOD call and its result when
    // one fails, and when a stream comes back in a format PcmFormat lacks.
    std::vector<DecodedPcm> decode(const std::vector<uint8_t>& bank);

    struct Calls;  // the DLL's entry points, defined in fmod_decoder.cpp

private:
    void* module_ = nullptr;  // the loaded DLL (an HMODULE)
    void* system_ = nullptr;  // FMOD's system handle
    std::unique_ptr<Calls> calls_;
};

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_FMOD_DECODER_H
