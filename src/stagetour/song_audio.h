// A Stage Tour song's tracks, ready for the Preview: each track of the song's
// sound bank (SongSource::song_audio decrypts it) rebuilt as an Ogg Vorbis file
// in memory (stagetour/fsb5_vorbis.h), which Hydra's stem reader
// (audio/stem_reader.h) opens the way it opens a Clone Hero stem. Nothing here
// decodes sound, and nothing here loads the game's FMOD.

#ifndef HYDRA_STAGETOUR_SONG_AUDIO_H
#define HYDRA_STAGETOUR_SONG_AUDIO_H

#include <cstdint>
#include <string>
#include <vector>

namespace hydra::stagetour {

// One track of a song's sound bank: its name, and either its rebuilt file or
// the reason it has none.
struct SongTrack {
    std::string name;          // the track's name in the sound bank
    std::vector<uint8_t> ogg;  // the whole Ogg Vorbis file; empty when `error` is set
    // Why the track could not be rebuilt: fsb5_stream_ogg_vorbis's refusal
    // text, unchanged. Empty when `ogg` holds the file.
    std::string error;
};

// Each track of the sound bank `bank`, in the bank's order, each rebuilt by
// fsb5_stream_ogg_vorbis. A track that cannot be rebuilt does not stop the
// others: it comes back with its reason and no bytes. Throws
// std::runtime_error with a plain message when the bank itself cannot be read
// (read_fsb5_streams' refusal) or holds no tracks, since a Stage Tour song
// always ships its sound.
std::vector<SongTrack> song_tracks(const std::vector<uint8_t>& bank);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_SONG_AUDIO_H
