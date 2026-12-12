// Turning one Stage Tour audio track into an Ogg Vorbis file in memory, so it
// goes through the same reader every Clone Hero stem uses. A track in the
// sound bank is a run of bare Vorbis packets: FMOD strips the Ogg pages and the
// three Vorbis headers. This puts them back. It copies the packets as they are
// and decodes nothing.

#ifndef HYDRA_STAGETOUR_FSB5_VORBIS_H
#define HYDRA_STAGETOUR_FSB5_VORBIS_H

#include <cstdint>
#include <vector>

#include "stagetour/fsb5_reader.h"

namespace hydra::stagetour {

// The track `stream` of the sound bank `bank` (as read_fsb5_streams gave it)
// as the bytes of a whole Ogg Vorbis file. Throws std::runtime_error with a
// plain reason when the track cannot be rebuilt: its setup header is not the
// one Hydra carries, its channel count is not the 2 that header is written for,
// its packets run past the track, a packet or the setup
// header does not read as Vorbis, or its sample positions disagree with the
// bank's own length or seek table. The .cpp's opening comment says how each
// page gets its sample position.
std::vector<uint8_t> fsb5_stream_ogg_vorbis(const std::vector<uint8_t>& bank, const Fsb5Stream& stream);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_FSB5_VORBIS_H
