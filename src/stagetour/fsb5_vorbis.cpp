// Rebuilding one Stage Tour track as an Ogg Vorbis file.
//
// What FMOD leaves in the bank, as vgmstream reads it
// (https://github.com/vgmstream/vgmstream, src/coding/vorbis_custom_utils_fsb.c
// and src/coding/vorbis_custom_utils.c, read 2026-12-12):
//
// A track is a run of packets. Each is a 16-bit little-endian size, then that
// many bytes of one Vorbis packet. A size of 0 or 0xFFFF ends the track
// (`vorbis_custom_parse_packet_fsb`). The three Vorbis headers are gone, so
// they are written back the way vgmstream builds them. The identification
// packet is 30 bytes: type 1, "vorbis", version 0, the channel count, the
// sample rate, three zero bitrates, one block-size byte and the framing bit
// (`build_header_identification`). The comment packet is 25 bytes: type 3,
// "vorbis", the vendor string "vgmstream", no user comments and the framing
// bit (`build_header_comment`). The setup packet is the one FMOD's id names;
// vgmstream keeps a table of them and refuses an id it does not hold, and
// Hydra carries one (third_party/vgmstream/README.md says which).
//
// The block-size byte is 0xB8. vgmstream packs it as `(2048's exponent << 4) |
// 256's exponent` and names 2048 `blocksize_0`. The Vorbis I specification
// names them the other way round: its `blocksize_0` is the low four bits and
// must not exceed `blocksize_1` (spec 4.2.2). This file uses the spec's names,
// so blocksize_0 is 256 and blocksize_1 is 2048.
//
// A track with a layer count above 1 is one Vorbis stream of the multiplied
// channel count: vgmstream's fsb5.c multiplies the channels by the layer chunk
// ("info only as decoding is standard Vorbis that handles Nch multichannel")
// and decodes the track as one stream of that many channels. The reader has
// already multiplied them, so the identification packet carries its count.
//
// How each page gets its sample position. The Vorbis I specification
// (https://xiph.org/vorbis/doc/Vorbis_I_spec.html) gives the rule; stb_vorbis
// cannot report it per packet, so this file works it out.
//  (a) The setup header is read forward to its end, field by field (spec 4.2.4),
//      to learn the mode list: how many modes there are and each one's
//      blockflag.
//  (b) An audio packet starts with 1 bit of packet type, which must be 0, then
//      ilog(mode count - 1) bits of mode number (spec 4.3.1). The packet's
//      block size is blocksize_0 for a mode whose blockflag is 0 and
//      blocksize_1 for blockflag 1.
//  (c) A packet finishes previous block size / 4 + current block size / 4
//      samples; the first audio packet finishes none, because it only primes
//      the decoder (spec 1.3.2, "return finished audio data").
//  (d) Each audio packet's granule position is the running total through it,
//      so each page carries the total through the last packet that finishes
//      on it. The header pages carry 0, and the first audio packet starts a
//      fresh page (spec Appendix A.2). The last packet is marked end of stream
//      and carries the bank's own length for the track, which the spec lets be
//      lower than what the packets decode, to drop trailing samples (A.2).
// Two cross-checks keep this from guessing. When the bank's length is above
// the running total, the track is refused with both numbers. When the bank
// stores a seek table, each entry names a packet (by the byte where its size
// field sits) and a sample; that sample must equal the running total through
// that packet, or the track is refused with both numbers. Through, not before:
// a seek resets the decoder and decodes from the entry's packet
// (`seek_vorbis_custom` in vgmstream's vorbis_custom_decoder.c), and by (c) a
// reset decoder's first packet finishes no samples. The next packet then
// finishes the samples it finishes in a straight decode, which start at the
// total through the entry's packet. One
// further refusal keeps the positions in order: the bank's length must not be
// below the total the packets before the last one finish, or the last page
// would carry a position lower than the page before it. No number is ever
// moved to make a check pass.

#include "stagetour/fsb5_vorbis.h"

#include <ogg/ogg.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/little_endian.h"
#include "vorbis_setup_69ef6302.h"

namespace hydra::stagetour {

namespace {

// The spec's two block sizes for an FMOD track (spec names; see the top of
// this file). vgmstream's `vorbis_custom_setup_init_fsb` sets them.
constexpr uint32_t kBlocksize0 = 256;
constexpr uint32_t kBlocksize1 = 2048;
constexpr uint8_t kBlocksizeByte = 0xB8;  // high nibble 11 (2048), low nibble 8 (256)

// The channel count Hydra's one setup header is written for. Its mappings carry
// a coupling step whose channel numbers are ilog(channels - 1) bits wide, so the
// header reads to its framing bit, at its last bit, with 2 channels only; with
// 1, 4 or 6 the same bytes stop reading as Vorbis.
constexpr uint32_t kSetupChannels = 2;

// Two packet sizes that end a track instead of naming a packet.
constexpr uint16_t kEndOfTrack = 0;
constexpr uint16_t kEndPadding = 0xFFFF;

// The Ogg stream's serial number. The file holds one logical stream, and any
// serial names it.
constexpr int kOggSerial = 1;

[[noreturn]] void refuse(const std::string& why) {
    throw std::runtime_error("Hydra couldn't rebuild this audio track: " + why + ".");
}

std::string hex32(uint32_t v) {
    char text[16];
    std::snprintf(text, sizeof(text), "0x%08X", v);
    return text;
}

// The spec's ilog: the position of the highest set bit, 0 for 0 (spec 9.2.1).
uint32_t ilog(uint32_t v) {
    uint32_t n = 0;
    while (v != 0) {
        ++n;
        v >>= 1;
    }
    return n;
}

// The spec's lookup1_values: the greatest r with r to the power `dimensions`
// not above `entries` (spec 9.2.3).
uint64_t lookup1_values(uint32_t entries, uint32_t dimensions) {
    const auto fits = [&](uint64_t r) {
        uint64_t p = 1;
        for (uint32_t i = 0; i < dimensions; ++i) {
            p *= r;
            if (p > entries) return false;
        }
        return true;
    };
    double guess = std::floor(std::exp(std::log(static_cast<double>(entries)) / dimensions));
    uint64_t r = guess > 0 ? static_cast<uint64_t>(guess) : 0;
    while (r > 0 && !fits(r)) --r;
    while (fits(r + 1)) ++r;
    return r;
}

// Reads a Vorbis packet's bits in the spec's order: each byte from its lowest
// bit up, and a field's first bit is its lowest (spec 2.1.4).
class VorbisBits {
public:
    VorbisBits(const uint8_t* data, size_t size, const char* what) : data_(data), size_(size), what_(what) {}

    uint32_t read(uint32_t bits) {
        uint32_t value = 0;
        for (uint32_t i = 0; i < bits; ++i) {
            if (bit_ >= size_ * 8) refuse(std::string(what_) + " ends before its last field");
            const uint32_t bit = (data_[bit_ / 8] >> (bit_ % 8)) & 1u;
            value |= bit << i;
            ++bit_;
        }
        return value;
    }

    void skip(uint64_t bits) {
        for (uint64_t i = 0; i < bits; ++i) read(1);
    }

private:
    const uint8_t* data_;
    size_t size_;
    const char* what_;
    size_t bit_ = 0;
};

// The setup header read to its end (spec 4.2.4); what it gives back is each
// mode's blockflag, in mode order. `channels` is the identification packet's
// count, which sizes the mapping fields.
std::vector<bool> setup_mode_blockflags(const uint8_t* data, size_t size, uint32_t channels) {
    const char* what = "Hydra's Vorbis setup header";
    VorbisBits b(data, size, what);
    const auto bad = [&](const std::string& field) { refuse(std::string(what) + " has " + field); };

    if (b.read(8) != 5) bad("the wrong packet type");
    for (const char c : {'v', 'o', 'r', 'b', 'i', 's'})
        if (b.read(8) != static_cast<uint32_t>(static_cast<uint8_t>(c))) bad("no \"vorbis\" mark");

    // Codebooks (spec 3.2.1).
    const uint32_t codebooks = b.read(8) + 1;
    for (uint32_t i = 0; i < codebooks; ++i) {
        if (b.read(24) != 0x564342) bad("a codebook without its sync pattern");
        const uint32_t dimensions = b.read(16);
        const uint32_t entries = b.read(24);
        if (b.read(1) == 0) {  // not ordered
            const bool sparse = b.read(1) != 0;
            for (uint32_t e = 0; e < entries; ++e)
                if (!sparse || b.read(1) != 0) b.read(5);
        } else {
            uint32_t entry = 0;
            b.read(5);  // the first length
            while (entry < entries) {
                entry += b.read(ilog(entries - entry));
                if (entry > entries) bad("an ordered codebook with too many entries");
            }
        }
        const uint32_t lookup_type = b.read(4);
        if (lookup_type > 2) bad("a codebook lookup type above 2");
        if (lookup_type > 0) {
            b.read(32);  // minimum value
            b.read(32);  // delta value
            const uint32_t value_bits = b.read(4) + 1;
            b.read(1);  // sequence_p
            uint64_t values = 0;
            if (lookup_type == 1) {
                if (dimensions == 0) bad("a codebook of no dimensions");
                values = lookup1_values(entries, dimensions);
            } else {
                values = static_cast<uint64_t>(entries) * dimensions;
            }
            if (values == 0) bad("a codebook lookup of no values");
            b.skip(values * value_bits);
        }
    }

    // Time domain transforms: placeholders that must be 0.
    const uint32_t times = b.read(6) + 1;
    for (uint32_t i = 0; i < times; ++i)
        if (b.read(16) != 0) bad("a time domain transform that is not 0");

    // Floors.
    const uint32_t floors = b.read(6) + 1;
    for (uint32_t i = 0; i < floors; ++i) {
        const uint32_t type = b.read(16);
        if (type == 0) {
            b.read(8);   // order
            b.read(16);  // rate
            b.read(16);  // bark map size
            b.read(6);   // amplitude bits
            b.read(8);   // amplitude offset
            const uint32_t books = b.read(4) + 1;
            b.skip(8ull * books);
        } else if (type == 1) {
            const uint32_t partitions = b.read(5);
            std::vector<uint32_t> partition_class(partitions);
            int max_class = -1;
            for (uint32_t p = 0; p < partitions; ++p) {
                partition_class[p] = b.read(4);
                if (static_cast<int>(partition_class[p]) > max_class) max_class = static_cast<int>(partition_class[p]);
            }
            std::vector<uint32_t> class_dimensions(static_cast<size_t>(max_class + 1));
            for (int c = 0; c <= max_class; ++c) {
                class_dimensions[static_cast<size_t>(c)] = b.read(3) + 1;
                const uint32_t subclasses = b.read(2);
                if (subclasses != 0) b.read(8);  // master book
                b.skip(8ull << subclasses);      // one book per subclass
            }
            b.read(2);  // multiplier
            const uint32_t rangebits = b.read(4);
            for (uint32_t p = 0; p < partitions; ++p)
                b.skip(static_cast<uint64_t>(class_dimensions[partition_class[p]]) * rangebits);
        } else {
            bad("a floor type above 1");
        }
    }

    // Residues.
    const uint32_t residues = b.read(6) + 1;
    for (uint32_t i = 0; i < residues; ++i) {
        if (b.read(16) > 2) bad("a residue type above 2");
        b.read(24);  // begin
        b.read(24);  // end
        b.read(24);  // partition size - 1
        const uint32_t classifications = b.read(6) + 1;
        b.read(8);  // class book
        std::vector<uint32_t> cascade(classifications);
        for (uint32_t c = 0; c < classifications; ++c) {
            const uint32_t low = b.read(3);
            const uint32_t high = b.read(1) != 0 ? b.read(5) : 0;
            cascade[c] = high * 8 + low;
        }
        for (uint32_t c = 0; c < classifications; ++c)
            for (uint32_t k = 0; k < 8; ++k)
                if (cascade[c] & (1u << k)) b.read(8);
    }

    // Mappings.
    const uint32_t mappings = b.read(6) + 1;
    for (uint32_t i = 0; i < mappings; ++i) {
        if (b.read(16) != 0) bad("a mapping type that is not 0");
        const uint32_t submaps = b.read(1) != 0 ? b.read(4) + 1 : 1;
        if (b.read(1) != 0) {
            const uint32_t steps = b.read(8) + 1;
            b.skip(2ull * steps * ilog(channels - 1));  // magnitude and angle channels
        }
        if (b.read(2) != 0) bad("a mapping's reserved field that is not 0");
        if (submaps > 1) b.skip(4ull * channels);
        b.skip(24ull * submaps);  // per submap: an unused time slot, a floor and a residue
    }

    // Modes: the list this parse is for.
    const uint32_t modes = b.read(6) + 1;
    std::vector<bool> blockflags(modes);
    for (uint32_t i = 0; i < modes; ++i) {
        blockflags[i] = b.read(1) != 0;
        if (b.read(16) != 0) bad("a window type that is not 0");
        if (b.read(16) != 0) bad("a transform type that is not 0");
        if (b.read(8) >= mappings) bad("a mode naming a mapping it does not have");
    }
    if (b.read(1) != 1) bad("no framing bit at its end");
    return blockflags;
}

std::vector<uint8_t> identification_packet(const Fsb5Stream& stream) {
    std::vector<uint8_t> out = {1, 'v', 'o', 'r', 'b', 'i', 's'};
    core::append_le_u32(out, 0);  // version
    out.push_back(static_cast<uint8_t>(stream.channels));
    core::append_le_u32(out, stream.sample_rate);
    core::append_le_u32(out, 0);  // bitrate maximum
    core::append_le_u32(out, 0);  // bitrate nominal
    core::append_le_u32(out, 0);  // bitrate minimum
    out.push_back(kBlocksizeByte);
    out.push_back(1);  // framing
    return out;
}

std::vector<uint8_t> comment_packet() {
    std::vector<uint8_t> out = {3, 'v', 'o', 'r', 'b', 'i', 's'};
    const std::string vendor = "vgmstream";
    core::append_le_u32(out, vendor.size());
    out.insert(out.end(), vendor.begin(), vendor.end());
    core::append_le_u32(out, 0);  // no user comments
    out.push_back(1);             // framing
    return out;
}

// One audio packet as the bank stores it.
struct TrackPacket {
    size_t size_at;  // where its 16-bit size sits, as a byte position in the whole bank
    size_t data_at;  // where its bytes start
    size_t size;
};

// The track's packets, in order, up to the size that ends the track or to the
// track's end. Fewer than two bytes left cannot hold a size, so they end it too.
std::vector<TrackPacket> track_packets(const std::vector<uint8_t>& bank, const Fsb5Stream& stream) {
    if (stream.data_offset > bank.size() || stream.data_size > bank.size() - stream.data_offset)
        refuse("its packets run past the end of the sound bank");
    const size_t end = stream.data_offset + stream.data_size;
    std::vector<TrackPacket> out;
    size_t at = stream.data_offset;
    while (end - at >= 2) {
        const uint16_t size = core::read_le_u16(bank.data() + at);
        if (size == kEndOfTrack || size == kEndPadding) break;
        if (size > end - at - 2)
            refuse("the packet at byte " + std::to_string(at) + " runs past the end of the track");
        out.push_back({at, at + 2, size});
        at += 2 + size;
    }
    if (out.empty()) refuse("the track holds no packets");
    return out;
}

}  // namespace

std::vector<uint8_t> fsb5_stream_ogg_vorbis(const std::vector<uint8_t>& bank, const Fsb5Stream& stream) {
    if (!stream.setup_id) refuse("it stores no Vorbis setup header id, and Hydra carries only " + hex32(vcb_69ef6302_id));
    if (*stream.setup_id != vcb_69ef6302_id)
        refuse("its Vorbis setup header id is " + hex32(*stream.setup_id) + ", and Hydra carries only " +
               hex32(vcb_69ef6302_id));
    if (stream.layers == 0) refuse("its layer count is 0");
    if (stream.channels != kSetupChannels)
        refuse("it has " + std::to_string(stream.channels) + " channels, and Hydra's Vorbis setup header is for " +
               std::to_string(kSetupChannels));

    const std::vector<bool> blockflags = setup_mode_blockflags(vcb_69ef6302, sizeof(vcb_69ef6302), stream.channels);
    const uint32_t mode_bits = ilog(static_cast<uint32_t>(blockflags.size()) - 1);
    const std::vector<TrackPacket> packets = track_packets(bank, stream);

    // Each packet's running total: before it (`before`) and through it (`through`).
    std::vector<uint64_t> before(packets.size());
    std::vector<uint64_t> through(packets.size());
    uint64_t total = 0;
    uint32_t previous_block = 0;
    for (size_t i = 0; i < packets.size(); ++i) {
        const TrackPacket& p = packets[i];
        VorbisBits b(bank.data() + p.data_at, p.size, "an audio packet");
        if (b.read(1) != 0)
            refuse("the packet at byte " + std::to_string(p.size_at) + " is not a Vorbis audio packet");
        const uint32_t mode = b.read(mode_bits);
        if (mode >= blockflags.size())
            refuse("the packet at byte " + std::to_string(p.size_at) + " names mode " + std::to_string(mode) +
                   ", and the setup header has " + std::to_string(blockflags.size()));
        const uint32_t block = blockflags[mode] ? kBlocksize1 : kBlocksize0;
        before[i] = total;
        if (i > 0) total += previous_block / 4 + block / 4;
        through[i] = total;
        previous_block = block;
    }

    if (stream.frames > total)
        refuse("the bank says the track is " + std::to_string(stream.frames) + " samples long, and its packets finish " +
               std::to_string(total));
    if (stream.frames < before.back())
        refuse("the bank says the track is " + std::to_string(stream.frames) +
               " samples long, and its packets before the last one already finish " + std::to_string(before.back()));

    for (const Fsb5SeekEntry& entry : stream.seek) {
        size_t i = 0;
        while (i < packets.size() && packets[i].size_at != entry.offset) ++i;
        if (i == packets.size())
            refuse("its seek table names byte " + std::to_string(entry.offset) + ", where none of its packets starts");
        if (entry.sample != through[i])
            refuse("its seek table puts sample " + std::to_string(entry.sample) + " at byte " +
                   std::to_string(entry.offset) + ", and the packets through that one finish " +
                   std::to_string(through[i]));
    }

    ogg_stream_state os;
    if (ogg_stream_init(&os, kOggSerial) != 0) refuse("libogg could not start a stream");
    struct Clear {
        ogg_stream_state* s;
        ~Clear() { ogg_stream_clear(s); }
    } clear{&os};

    std::vector<uint8_t> out;
    const auto emit = [&](const ogg_page& page) {
        out.insert(out.end(), page.header, page.header + page.header_len);
        out.insert(out.end(), page.body, page.body + page.body_len);
    };
    ogg_int64_t packetno = 0;
    const auto put = [&](const uint8_t* data, size_t size, bool bos, bool eos, uint64_t granule) {
        ogg_packet op{};
        op.packet = const_cast<unsigned char*>(data);
        op.bytes = static_cast<long>(size);
        op.b_o_s = bos ? 1 : 0;
        op.e_o_s = eos ? 1 : 0;
        op.granulepos = static_cast<ogg_int64_t>(granule);
        op.packetno = packetno++;
        if (ogg_stream_packetin(&os, &op) != 0) refuse("libogg would not take a packet");
    };
    const auto flush = [&] {
        ogg_page page;
        while (ogg_stream_flush(&os, &page) != 0) emit(page);
    };
    const auto pageout = [&] {
        ogg_page page;
        while (ogg_stream_pageout(&os, &page) != 0) emit(page);
    };

    const std::vector<uint8_t> id = identification_packet(stream);
    const std::vector<uint8_t> comment = comment_packet();
    put(id.data(), id.size(), true, false, 0);
    flush();
    put(comment.data(), comment.size(), false, false, 0);
    flush();
    put(vcb_69ef6302, sizeof(vcb_69ef6302), false, false, 0);
    flush();
    for (size_t i = 0; i < packets.size(); ++i) {
        const bool last = i + 1 == packets.size();
        put(bank.data() + packets[i].data_at, packets[i].size, false, last, last ? stream.frames : through[i]);
        pageout();
    }
    flush();
    return out;
}

}  // namespace hydra::stagetour
