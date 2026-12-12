#include "stagetour/song_audio.h"

#include <stdexcept>
#include <utility>

#include "stagetour/fsb5_reader.h"  // read_fsb5_streams
#include "stagetour/fsb5_vorbis.h"  // fsb5_stream_ogg_vorbis

namespace hydra::stagetour {

std::vector<SongTrack> song_tracks(const std::vector<uint8_t>& bank) {
    const std::vector<Fsb5Stream> streams = read_fsb5_streams(bank);
    if (streams.empty()) throw std::runtime_error("The song's sound bank holds no tracks.");
    std::vector<SongTrack> out;
    out.reserve(streams.size());
    for (const Fsb5Stream& stream : streams) {
        SongTrack track;
        track.name = stream.name;
        try {
            track.ogg = fsb5_stream_ogg_vorbis(bank, stream);
        } catch (const std::runtime_error& e) {
            // This track is skipped; the rest of the bank still plays.
            track.error = e.what();
        }
        out.push_back(std::move(track));
    }
    return out;
}

}  // namespace hydra::stagetour
