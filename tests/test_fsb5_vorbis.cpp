// Tests for rebuilding a Stage Tour track as an Ogg Vorbis file
// (stagetour/fsb5_vorbis.h). No real Stage Tour sound is checked into the
// repo, so each test builds a sound bank byte by byte, reads it with the real
// reader and hands the reader's track to the rebuild. The audio packets start
// as a Vorbis audio packet of mode 0, which is all the rebuild reads of one. Whether real sound comes out is checked on the
// user's own songs by the plan's B5 run, not here.

#include "doctest.h"

#include <ogg/ogg.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "bytes_util.h"
#include "core/little_endian.h"
#include "stagetour/fsb5_reader.h"
#include "stagetour/fsb5_vorbis.h"
#include "vorbis_setup_69ef6302.h"

namespace st = hydra::stagetour;

namespace {

// The extra-chunk types the bank's stream entries use (vgmstream's fsb5.c).
constexpr uint32_t kVbChunkVorbisSetup = 0x0B;
constexpr uint32_t kVbChunkVorbisLayers = 0x0E;

// One stream of a test bank: its length, the codes its mode word carries and
// its extra chunks (each a type and its body).
struct VbStream {
    uint64_t frames;
    uint64_t channel_code = 0;  // 0..3: 1, 2, 6 or 8 channels
    uint64_t rate_code = 8;     // 0..10: 4000 Hz up to 96000 Hz
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> chunks;
    uint64_t data_at = 0;  // where its packets start inside the data section; a multiple of 32
};

// A whole bank of `streams`: the 0x3C-byte version-1 header, the stream
// entries, a name table and `data` as the data section.
std::vector<uint8_t> vb_bank_streams(const std::vector<VbStream>& streams, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> entry;
    for (const VbStream& s : streams) {
        testbytes::put_u64(entry, (s.frames << 34) | ((s.data_at >> 5) << 7) | (s.channel_code << 5) |
                                      (s.rate_code << 1) | (s.chunks.empty() ? 0u : 1u));
        for (size_t i = 0; i < s.chunks.size(); ++i) {
            const auto& [type, body] = s.chunks[i];
            const uint32_t more = i + 1 < s.chunks.size() ? 1u : 0u;
            testbytes::put_u32(entry, (type << 25) | (static_cast<uint32_t>(body.size()) << 1) | more);
            entry.insert(entry.end(), body.begin(), body.end());
        }
    }
    std::vector<uint8_t> names;
    std::vector<uint8_t> text;
    for (size_t i = 0; i < streams.size(); ++i) {
        testbytes::put_u32(names, static_cast<uint32_t>(4 * streams.size() + text.size()));
        for (const char c : "track" + std::to_string(i)) text.push_back(static_cast<uint8_t>(c));
        text.push_back(0);
    }
    names.insert(names.end(), text.begin(), text.end());

    std::vector<uint8_t> out = {'F', 'S', 'B', '5'};
    testbytes::put_u32(out, st::kFsb5Version);
    testbytes::put_u32(out, static_cast<uint32_t>(streams.size()));
    testbytes::put_u32(out, static_cast<uint32_t>(entry.size()));
    testbytes::put_u32(out, static_cast<uint32_t>(names.size()));
    testbytes::put_u32(out, static_cast<uint32_t>(data.size()));
    testbytes::put_u32(out, st::kFsb5VorbisFormat);
    out.resize(0x3C, 0);  // the rest of the version-1 header: flags and hashes the reader skips
    out.insert(out.end(), entry.begin(), entry.end());
    out.insert(out.end(), names.begin(), names.end());
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

// A whole one-stream bank whose data section is `data`.
std::vector<uint8_t> vb_bank(const VbStream& s, const std::vector<uint8_t>& data) { return vb_bank_streams({s}, data); }

// The body of a Vorbis setup chunk: the setup header id, then a seek table of
// (sample, offset from the start of the stream's own packets) entries.
std::vector<uint8_t> vb_setup_chunk(uint32_t id, const std::vector<std::pair<uint32_t, uint32_t>>& seek = {}) {
    std::vector<uint8_t> out;
    testbytes::put_u32(out, id);
    testbytes::put_u32(out, static_cast<uint32_t>(8 * seek.size()));
    for (const auto& [sample, offset] : seek) {
        testbytes::put_u32(out, sample);
        testbytes::put_u32(out, offset);
    }
    return out;
}

std::vector<uint8_t> vb_u32(uint32_t v) {
    std::vector<uint8_t> out;
    testbytes::put_u32(out, v);
    return out;
}

// Each test audio packet's bytes. The first byte's low seven bits are 0: an
// audio packet (bit 0) of mode 0 (the next ilog(mode count - 1) bits, at most
// six, spec 4.3.1). The rest is never read by the rebuild.
const std::vector<uint8_t> kVbPacket = {0x80, 0x5A};

// A data section of `count` copies of kVbPacket, each after its 16-bit size,
// then the size that ends a track, padded to 32 bytes. Packet k's size field
// sits at byte 4k.
std::vector<uint8_t> vb_packets(size_t count) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < count; ++i) {
        testbytes::put_u16(out, kVbPacket.size());
        out.insert(out.end(), kVbPacket.begin(), kVbPacket.end());
    }
    testbytes::put_u16(out, 0);
    out.resize((out.size() + 31) / 32 * 32, 0);
    return out;
}

// The bank's one track, as the real reader gives it.
st::Fsb5Stream vb_track(const std::vector<uint8_t>& bank) {
    const std::vector<st::Fsb5Stream> streams = st::read_fsb5_streams(bank);
    REQUIRE(streams.size() == 1);
    return streams[0];
}

// The rebuild's refusal text for the bank's track number `index`, or empty
// when it gave bytes.
std::string vb_refusal_of(const std::vector<uint8_t>& bank, size_t index) {
    const std::vector<st::Fsb5Stream> streams = st::read_fsb5_streams(bank);
    REQUIRE(index < streams.size());
    try {
        st::fsb5_stream_ogg_vorbis(bank, streams[index]);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

// The rebuild's refusal text for the bank's one track, or empty when it gave bytes.
std::string vb_refusal(const std::vector<uint8_t>& bank) {
    vb_track(bank);
    return vb_refusal_of(bank, 0);
}

// How many samples the rebuild says `count` test packets finish in all, read
// from its own refusal of a track the bank says is longer than that. The test
// packets are of mode 0, whose block size is the setup header's to say, so the
// tests take the total from the rebuild rather than work it out again.
uint64_t vb_packets_finish(size_t count) {
    const std::string why = vb_refusal(
        vb_bank({uint64_t{1} << 29, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}}}, vb_packets(count)));
    const std::string mark = "its packets finish ";
    const size_t at = why.find(mark);
    REQUIRE(at != std::string::npos);
    const uint64_t finished = std::stoull(why.substr(at + mark.size()));
    // The number is the rebuild's own, so check it against what the spec
    // fixes: the first packet finishes none, and each later one finishes
    // previous block size / 4 + current block size / 4, which for same-mode
    // packets is 128 (blocksize 256) or 1024 (blocksize 2048) apiece.
    REQUIRE(count >= 1);
    const uint64_t per_packet = count > 1 ? finished / (count - 1) : 0;
    REQUIRE(finished == per_packet * (count > 1 ? count - 1 : 0));
    REQUIRE((count == 1 || per_packet == 128 || per_packet == 1024));
    return finished;
}

// One Ogg page as libogg reads it back, with the packets that finish on it.
struct VbPage {
    int64_t granule;
    bool bos;
    bool eos;
    bool continued;
    std::vector<std::vector<uint8_t>> packets;
};

std::vector<VbPage> vb_read_ogg(const std::vector<uint8_t>& file) {
    ogg_sync_state sync;
    ogg_sync_init(&sync);
    char* buffer = ogg_sync_buffer(&sync, static_cast<long>(file.size()));
    std::memcpy(buffer, file.data(), file.size());
    ogg_sync_wrote(&sync, static_cast<long>(file.size()));
    std::vector<VbPage> pages;
    ogg_stream_state os{};
    bool started = false;
    ogg_page og;
    while (ogg_sync_pageout(&sync, &og) == 1) {
        if (!started) {
            ogg_stream_init(&os, ogg_page_serialno(&og));
            started = true;
        }
        ogg_stream_pagein(&os, &og);
        VbPage page{ogg_page_granulepos(&og), ogg_page_bos(&og) != 0, ogg_page_eos(&og) != 0,
                    ogg_page_continued(&og) != 0, {}};
        ogg_packet op;
        while (ogg_stream_packetout(&os, &op) == 1) page.packets.emplace_back(op.packet, op.packet + op.bytes);
        pages.push_back(std::move(page));
    }
    if (started) ogg_stream_clear(&os);
    ogg_sync_clear(&sync);
    return pages;
}

}  // namespace

TEST_CASE("fsb5 vorbis: a track that stores no setup header id is refused, naming the id Hydra carries") {
    const std::vector<uint8_t> bank = vb_bank({200, 0, 8, {}}, vb_packets(2));
    const std::string why = vb_refusal(bank);
    CHECK(why.find("no Vorbis setup header id") != std::string::npos);
    CHECK(why.find("0x69EF6302") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a track whose setup header id is another is refused, naming that id") {
    const std::vector<uint8_t> bank = vb_bank({200, 0, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(0x12345678)}}}, vb_packets(2));
    CHECK(vb_refusal(bank).find("0x12345678") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a packet that runs past its track is refused") {
    std::vector<uint8_t> data;
    testbytes::put_u16(data, 1);
    data.push_back(0);
    testbytes::put_u16(data, 200);  // a 200-byte packet in a 32-byte data section
    data.resize(32, 0);
    const std::vector<uint8_t> bank = vb_bank({200, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}}}, data);
    CHECK(vb_refusal(bank).find("runs past the end of the track") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a layer count of 0 is refused") {
    const std::vector<uint8_t> bank = vb_bank(
        {200, 0, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}, {kVbChunkVorbisLayers, vb_u32(0)}}},
        vb_packets(2));
    CHECK(vb_refusal(bank).find("layer count is 0") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a track of another channel count than the setup header's is refused, naming it") {
    // One channel and no layer chunk: the setup header Hydra carries reads as
    // Vorbis with 2 channels only.
    const std::vector<uint8_t> bank =
        vb_bank({200, 0, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}}}, vb_packets(2));
    const std::string why = vb_refusal(bank);
    CHECK(why.find("it has 1 channels") != std::string::npos);
    CHECK(why.find("header is for 2") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: the rebuilt file holds the three headers, then the track's packets with its length") {
    // A layer count of 2 on a one-channel track: the reader's channel count is
    // the multiplied one, and the identification packet must carry it. Two
    // packets: the first finishes no samples (spec 1.3.2), so a length of 100
    // is not below what the packets before the last one finish, and not above
    // what the second finishes, whichever block size mode 0 has.
    const std::vector<uint8_t> data = vb_packets(2);
    const std::vector<uint8_t> bank = vb_bank(
        {100, 0, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}, {kVbChunkVorbisLayers, vb_u32(2)}}}, data);
    const st::Fsb5Stream track = vb_track(bank);
    const std::vector<VbPage> pages = vb_read_ogg(st::fsb5_stream_ogg_vorbis(bank, track));
    REQUIRE(!pages.empty());

    std::vector<std::vector<uint8_t>> packets;
    size_t setup_page = pages.size();
    for (size_t i = 0; i < pages.size(); ++i)
        for (const std::vector<uint8_t>& p : pages[i].packets) {
            packets.push_back(p);
            if (packets.size() == 3) setup_page = i;
        }
    REQUIRE(packets.size() == 5);

    // The identification packet: alone on the first page, which begins the stream.
    CHECK(pages[0].bos);
    REQUIRE(pages[0].packets.size() == 1);
    const std::vector<uint8_t>& id = packets[0];
    REQUIRE(id.size() == 30);
    CHECK(id[0] == 1);
    CHECK(std::string(id.begin() + 1, id.begin() + 7) == "vorbis");
    CHECK(static_cast<uint32_t>(id[11]) == track.channels);
    CHECK(id[11] == 2);
    CHECK(hydra::core::read_le_u32(id.data() + 12) == track.sample_rate);
    // Spec 4.2.2: the low nibble is blocksize_0's exponent, and it must not
    // exceed blocksize_1's; both lie in 6..13 (64 to 8192 samples).
    const int bs0 = id[28] & 0x0F;
    const int bs1 = id[28] >> 4;
    CHECK(bs0 >= 6);
    CHECK(bs1 <= 13);
    CHECK(bs0 <= bs1);
    CHECK(id[29] == 1);

    // The comment packet and the setup header Hydra carries, byte for byte.
    CHECK(packets[1][0] == 3);
    CHECK(std::string(packets[1].begin() + 1, packets[1].begin() + 7) == "vorbis");
    CHECK(packets[2] == std::vector<uint8_t>(vcb_69ef6302, vcb_69ef6302 + sizeof(vcb_69ef6302)));

    // Header pages carry position 0, and the first audio packet starts a fresh page.
    REQUIRE(setup_page + 1 < pages.size());
    for (size_t i = 0; i <= setup_page; ++i) CHECK(pages[i].granule == 0);
    CHECK(pages[setup_page].packets.back() == packets[2]);
    CHECK_FALSE(pages[setup_page + 1].continued);

    // The track's packets come through unchanged, without their size fields.
    CHECK(packets[3] == kVbPacket);
    CHECK(packets[4] == kVbPacket);

    // Positions never go backwards, and the last page ends the stream with the
    // bank's own length for the track.
    int64_t last = 0;
    for (const VbPage& page : pages)
        if (page.granule >= 0) {
            CHECK(page.granule >= last);
            last = page.granule;
        }
    CHECK(pages.back().eos);
    CHECK(pages.back().granule == static_cast<int64_t>(track.frames));
}

TEST_CASE("fsb5 vorbis: a bank length above what the packets finish is refused with both numbers") {
    const uint64_t frames = 1u << 29;
    const std::vector<uint8_t> bank =
        vb_bank({frames, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}}}, vb_packets(2));
    const std::string why = vb_refusal(bank);
    CHECK(why.find(std::to_string(frames) + " samples long") != std::string::npos);
    CHECK(why.find("its packets finish") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a seek entry must name the samples the packets through its packet finish") {
    // Two packets; the second one's size field sits at byte 4 of the track.
    // Spec 1.3.2: the first audio packet finishes no samples, so the total
    // through it is 0, and the total through the second is all the two finish.
    const uint64_t through_second = vb_packets_finish(2);
    REQUIRE(through_second > 0);
    const auto bank_with_seek = [](uint32_t sample, uint32_t offset) {
        return vb_bank({100, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id, {{sample, offset}})}}},
                       vb_packets(2));
    };
    CHECK(vb_refusal(bank_with_seek(0, 0)).empty());
    CHECK(vb_refusal(bank_with_seek(static_cast<uint32_t>(through_second), 4)).empty());
    // Sample 0 at the second packet is what the packets before it finish. A
    // check against the total before the packet, not through it, would take
    // this entry and give the first page after a seek the wrong position.
    const std::string before = vb_refusal(bank_with_seek(0, 4));
    CHECK(before.find("puts sample 0 at byte") != std::string::npos);
    CHECK(before.find("the packets through that one finish " + std::to_string(through_second)) != std::string::npos);
    const std::string wrong = vb_refusal(bank_with_seek(1, 0));
    CHECK(wrong.find("puts sample 1") != std::string::npos);
    CHECK(wrong.find("through that one finish 0") != std::string::npos);
    // Byte 1 is inside the first packet's size field, where no packet starts.
    CHECK(vb_refusal(bank_with_seek(0, 1)).find("none of its packets starts") != std::string::npos);
}

TEST_CASE("fsb5 vorbis: a seek entry counts its byte from the start of its own stream's packets") {
    // Two streams of two packets each: the first holds data bytes 0 to 31, the
    // second 32 to 63. The second stream's entry names byte 4 of its own
    // packets, where its second packet's size field sits. Counted from the
    // data section's start, byte 4 is the first stream's second packet, which
    // is none of the second stream's packets, and the rebuild would refuse it.
    const uint64_t through_second = vb_packets_finish(2);
    const std::vector<uint8_t> track = vb_packets(2);
    REQUIRE(track.size() == 32);
    std::vector<uint8_t> data = track;
    data.insert(data.end(), track.begin(), track.end());
    const auto bank_with_seek = [&](uint32_t sample, uint32_t offset) {
        const VbStream first{100, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id)}}, 0};
        const VbStream second{
            100, 1, 8, {{kVbChunkVorbisSetup, vb_setup_chunk(vcb_69ef6302_id, {{sample, offset}})}}, 32};
        return vb_bank_streams({first, second}, data);
    };
    const std::vector<uint8_t> bank = bank_with_seek(static_cast<uint32_t>(through_second), 4);
    const std::vector<st::Fsb5Stream> streams = st::read_fsb5_streams(bank);
    REQUIRE(streams.size() == 2);
    REQUIRE(streams[1].seek.size() == 1);
    CHECK(streams[1].seek[0].offset == streams[1].data_offset + 4);
    CHECK(vb_refusal_of(bank, 1).empty());
    // A wrong sample at the same byte is still refused, naming the byte in the bank.
    const std::string wrong = vb_refusal_of(bank_with_seek(0, 4), 1);
    CHECK(wrong.find("puts sample 0 at byte " + std::to_string(streams[1].data_offset + 4)) != std::string::npos);
}
