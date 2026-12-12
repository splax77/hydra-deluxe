// Tests for a Stage Tour song's tracks on their way to the Preview
// (app::stagetour_preview_tracks, app/preview_source.h): each track of a sound
// bank comes back with its rebuilt file or the rebuild's own refusal, and a
// bank that cannot be read, or holds no tracks, is refused whole. No real Stage
// Tour sound is checked into the repo, so each bank is built byte by byte, as
// in test_fsb5_vorbis.cpp. Whether real sound comes out is checked on the
// user's own songs by hydra_stcheck, not here.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/preview_source.h"
#include "app/user_messages.h"  // plain_error_line
#include "bytes_util.h"
#include "stagetour/fsb5_reader.h"
#include "stagetour/fsb5_vorbis.h"
#include "vorbis_setup_69ef6302.h"

namespace app = hydra::app;
namespace st = hydra::stagetour;

namespace {

// The extra-chunk type that holds a track's setup header id (vgmstream's fsb5.c).
constexpr uint32_t kSaChunkVorbisSetup = 0x0B;
// The mode word's channel code for 2 channels, the only count Hydra's setup
// header reads with (fsb5_vorbis.cpp), and its sample-rate code for 44100 Hz.
constexpr uint64_t kSaStereoCode = 1;
constexpr uint64_t kSaRateCode = 8;
// Each track's length in samples. The first of a track's two packets finishes
// none (spec 1.3.2) and the second finishes more than this whichever block
// size mode 0 has, so the rebuild takes it.
constexpr uint64_t kSaFrames = 100;
// A track's start is stored in 32-byte steps (fsb5_reader.cpp).
constexpr size_t kSaTrackStep = 32;

// One track of a test bank: its name and the setup header id it stores.
struct SaTrack {
    std::string name;
    uint32_t setup_id;
};

// One track's data: two audio packets of mode 0 (the first byte's low seven
// bits clear, spec 4.3.1), each after its 16-bit size, then the size that ends
// a track, padded to one 32-byte step.
std::vector<uint8_t> sa_track_data() {
    const std::vector<uint8_t> packet = {0x80, 0x5A};
    std::vector<uint8_t> out;
    for (int i = 0; i < 2; ++i) {
        testbytes::put_u16(out, packet.size());
        out.insert(out.end(), packet.begin(), packet.end());
    }
    testbytes::put_u16(out, 0);
    out.resize(kSaTrackStep, 0);
    return out;
}

// A version-1 Vorbis sound bank holding `tracks` in order, each a 2-channel
// track of kSaFrames samples with sa_track_data's packets and one setup chunk
// naming its id with an empty seek table.
std::vector<uint8_t> sa_bank(const std::vector<SaTrack>& tracks) {
    std::vector<uint8_t> entries;
    std::vector<uint8_t> data;
    for (const SaTrack& t : tracks) {
        const uint64_t step = data.size() / kSaTrackStep;
        testbytes::put_u64(entries, (kSaFrames << 34) | (step << 7) | (kSaStereoCode << 5) | (kSaRateCode << 1) | 1u);
        testbytes::put_u32(entries, (kSaChunkVorbisSetup << 25) | (8u << 1));  // one 8-byte chunk, no more after it
        testbytes::put_u32(entries, t.setup_id);
        testbytes::put_u32(entries, 0);  // the seek table's size
        const std::vector<uint8_t> track = sa_track_data();
        data.insert(data.end(), track.begin(), track.end());
    }
    // The name table: one offset per track from the table's start, then the names.
    std::vector<uint8_t> names;
    std::vector<uint8_t> text;
    for (const SaTrack& t : tracks) {
        testbytes::put_u32(names, 4 * tracks.size() + text.size());
        text.insert(text.end(), t.name.begin(), t.name.end());
        text.push_back(0);
    }
    names.insert(names.end(), text.begin(), text.end());

    std::vector<uint8_t> out = {'F', 'S', 'B', '5'};
    testbytes::put_u32(out, st::kFsb5Version);
    testbytes::put_u32(out, tracks.size());
    testbytes::put_u32(out, entries.size());
    testbytes::put_u32(out, names.size());
    testbytes::put_u32(out, data.size());
    testbytes::put_u32(out, st::kFsb5VorbisFormat);
    out.resize(0x3C, 0);  // the rest of the version-1 header: flags and hashes the reader skips
    out.insert(out.end(), entries.begin(), entries.end());
    out.insert(out.end(), names.begin(), names.end());
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

}  // namespace

TEST_CASE("stagetour song audio: a track whose setup header id is not Hydra's comes back named, with the rebuild's refusal and no bytes") {
    const std::vector<uint8_t> bank = sa_bank({{"drums", 0x12345678}});
    const std::vector<st::Fsb5Stream> streams = st::read_fsb5_streams(bank);
    REQUIRE(streams.size() == 1);
    // The rebuild's own refusal of that track, as its one plain line.
    std::string refusal;
    try {
        st::fsb5_stream_ogg_vorbis(bank, streams[0]);
    } catch (const std::runtime_error& e) {
        refusal = app::plain_error_line(e);
    }
    REQUIRE(refusal.find("0x12345678") != std::string::npos);

    const std::vector<app::StageTourTrack> tracks = app::stagetour_preview_tracks(bank);
    REQUIRE(tracks.size() == 1);
    CHECK(tracks[0].label == "drums");
    CHECK(tracks[0].ogg.empty());
    CHECK(tracks[0].error == refusal);
}

TEST_CASE("stagetour song audio: a track that will not rebuild does not stop the next one, which comes back as the rebuild's file") {
    const std::vector<uint8_t> bank = sa_bank({{"vocals", 0x12345678}, {"drums", vcb_69ef6302_id}});
    const std::vector<st::Fsb5Stream> streams = st::read_fsb5_streams(bank);
    REQUIRE(streams.size() == 2);
    const std::vector<uint8_t> rebuilt = st::fsb5_stream_ogg_vorbis(bank, streams[1]);
    REQUIRE_FALSE(rebuilt.empty());

    const std::vector<app::StageTourTrack> tracks = app::stagetour_preview_tracks(bank);
    REQUIRE(tracks.size() == 2);
    CHECK(tracks[0].label == "vocals");
    CHECK(tracks[0].ogg.empty());
    CHECK_FALSE(tracks[0].error.empty());
    CHECK(tracks[1].label == "drums");
    CHECK(tracks[1].error.empty());
    CHECK(tracks[1].ogg == rebuilt);
}

TEST_CASE("stagetour song audio: a blob that is not a sound bank is refused whole, with the sound bank reader's refusal") {
    const std::vector<uint8_t> blob = {'n', 'o', 't', ' ', 'a', ' ', 'b', 'a', 'n', 'k'};
    std::string reader_refusal;
    try {
        st::read_fsb5_streams(blob);
    } catch (const std::runtime_error& e) {
        reader_refusal = e.what();
    }
    REQUIRE_FALSE(reader_refusal.empty());
    CHECK_THROWS_WITH_AS(app::stagetour_preview_tracks(blob), reader_refusal.c_str(), std::runtime_error);
}

TEST_CASE("stagetour song audio: a sound bank that holds no tracks is refused whole, saying so") {
    const std::vector<uint8_t> bank = sa_bank({});
    // The reader takes the bank and finds no tracks, so the refusal is the
    // Preview's own.
    REQUIRE(st::read_fsb5_streams(bank).empty());
    std::string refusal;
    try {
        app::stagetour_preview_tracks(bank);
    } catch (const std::runtime_error& e) {
        refusal = e.what();
    }
    CHECK(refusal.find("holds no tracks") != std::string::npos);
}
