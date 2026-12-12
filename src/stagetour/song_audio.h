// A Stage Tour song's stems, ready for the Preview: the song's audio
// decrypted through the game's AssetLoading.dll (stagetour/decryptor.h), each
// stream of its sound bank decoded through the game's fmodstudio.dll
// (stagetour/fmod_decoder.h), and each one wrapped as a WAV file in memory,
// which Hydra's stem reader (audio/stem_reader.h) already opens.

#ifndef HYDRA_STAGETOUR_SONG_AUDIO_H
#define HYDRA_STAGETOUR_SONG_AUDIO_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "stagetour/fmod_decoder.h"  // DecodedPcm
#include "stagetour/song_file.h"     // SongSource, InstallFiles

namespace hydra::stagetour {

// One stem: its stream's name in the sound bank, and the stream as a complete
// WAV file.
struct DecodedStem {
    std::string name;
    std::vector<uint8_t> wav;
};

// Every stream of the song `song_id`'s audio, in the sound bank's order. The
// audio is decrypted through `source`, and decoded through the FMOD DLL at
// files.fmod_dll. Throws std::runtime_error with a plain message when anything
// fails; an FMOD failure names the call and its result.
std::vector<DecodedStem> decode_song_stems(SongSource& source, const InstallFiles& files, std::string_view song_id);

// The song `song_id`'s decrypted audio through `source`: its sound bank, before
// decoding. Throws std::runtime_error naming the id when the package lacks the
// song or no key asset has its MD5, and whatever the decryptor throws.
std::vector<uint8_t> read_song_audio(SongSource& source, std::string_view song_id);

// `stream` as a complete WAV file: a RIFF header with one format chunk and one
// data chunk holding its samples unchanged. 16-bit samples are written as
// integer PCM, 32-bit ones as IEEE float. Throws std::runtime_error when the
// samples are too many for a WAV file's 32-bit sizes.
std::vector<uint8_t> wav_file(const DecodedPcm& stream);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_SONG_AUDIO_H
