#include "stagetour/fsb5_reader.h"

#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/little_endian.h"

// FMOD publishes no description of the FSB5 header. The layout read here is
// the one vgmstream reads, in parse_header of its src/meta/fsb5.c
// (https://github.com/vgmstream/vgmstream/blob/master/src/meta/fsb5.c): the
// field offsets, the bits of each stream's 64-bit mode word, the sample-rate
// and channel codes, and the extra chunks that override them. Each constant
// below is that function's.
//
// Where a stream's packets lie, as parse_header works it out: bits 7 to 33 of
// the mode word, `((sample_mode >> 7) & 0x07FFFFFF) << 5`, give the stream's
// start inside the data section, and the data section starts after the base
// header, the stream headers and the name table. A stream ends where the next
// stream starts, and the last one ends with the data section. vgmstream refuses
// a stream whose next start is not above its own, and a stream that starts past
// the end of the file. Hydra also refuses a stream whose end lies past the data
// section, since the sizes above already make that section the rest of the bank
// and a packet outside it would be read from the wrong place; vgmstream does
// not check that end.
//
// What the Vorbis chunks hold, as parse_header and read_vorbis_seek read them.
// Chunk 0x0B starts with the stream's setup header id (32 bits), then the size
// of its seek table in bytes (32 bits, which may be 0), then the table: 8-byte
// entries of a sample position and an offset that points at a packet's 16-bit
// size. The offset counts from the start of that stream's own packets, so this
// reader adds the stream's start in the bank. vgmstream's read_vorbis_seek adds
// the data section's start instead. The two agree only for the first stream,
// whose packets start the data section; on a Stage Tour bank, the entries of
// the streams after the first name no packet of their stream when counted from
// the section's start. Chunk 0x0E holds a layer count, and parse_header
// multiplies the channel count by it. vgmstream drops seek entries whose sample
// or offset lies outside the stream; this reader hands back every entry the
// table holds, and refuses a table whose size says more entries than its chunk
// holds (vgmstream would read the bytes after the chunk as entries).

namespace hydra::stagetour {

namespace {

constexpr size_t kFsb5HeaderSizeV1 = 0x3C;  // vgmstream's base_header_size for version 1

// The sample-rate codes of a stream's mode word, in code order. A higher code
// is refused, as vgmstream refuses it.
constexpr uint32_t kFsb5RateByCode[] = {4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000};
// The channel codes of a stream's mode word, in code order.
constexpr uint32_t kFsb5ChannelsByCode[] = {1, 2, 6, 8};

// The extra-chunk types that change what the mode word says.
constexpr uint32_t kFsb5ChunkChannels = 0x01;
constexpr uint32_t kFsb5ChunkSampleRate = 0x02;
constexpr uint32_t kFsb5ChunkVorbisSetup = 0x0B;  // setup header id and seek table
constexpr uint32_t kFsb5ChunkVorbisLayers = 0x0E;

constexpr size_t kFsb5SeekEntrySize = 8;  // a 32-bit sample and a 32-bit offset

[[noreturn]] void fsb5_refuse(const std::string& why) {
    throw std::runtime_error("The song's audio is not a sound bank Hydra reads: " + why + ".");
}

uint32_t fsb5_u32(const std::vector<uint8_t>& b, size_t at) {
    if (at + 4 > b.size()) fsb5_refuse("its header ends early");
    return core::read_le_u32(b.data() + at);
}

uint64_t fsb5_u64(const std::vector<uint8_t>& b, size_t at) {
    if (at + 8 > b.size()) fsb5_refuse("its header ends early");
    return core::read_le_u64(b.data() + at);
}

}  // namespace

bool starts_fsb5(const std::vector<uint8_t>& audio) {
    return audio.size() >= 4 && audio[0] == 'F' && audio[1] == 'S' && audio[2] == 'B' && audio[3] == '5';
}

std::vector<Fsb5Stream> read_fsb5_streams(const std::vector<uint8_t>& audio) {
    if (!starts_fsb5(audio)) fsb5_refuse("it does not start with an FSB5 header");
    if (audio.size() < kFsb5HeaderSizeV1) fsb5_refuse("its header ends early");
    const uint32_t version = fsb5_u32(audio, 0x04);
    if (version != kFsb5Version)
        fsb5_refuse("its header is version " + std::to_string(version) + ", not " + std::to_string(kFsb5Version));
    const uint32_t count = fsb5_u32(audio, 0x08);
    const uint32_t stream_headers_size = fsb5_u32(audio, 0x0C);
    const uint32_t names_size = fsb5_u32(audio, 0x10);
    const uint32_t data_size = fsb5_u32(audio, 0x14);
    const uint32_t format = fsb5_u32(audio, 0x18);
    if (format != kFsb5VorbisFormat)
        fsb5_refuse("its format is " + std::to_string(format) + ", not " + std::to_string(kFsb5VorbisFormat) +
                    " (Vorbis)");
    const uint64_t total =
        static_cast<uint64_t>(kFsb5HeaderSizeV1) + stream_headers_size + names_size + data_size;
    if (total != audio.size())
        fsb5_refuse("its header gives " + std::to_string(total) + " bytes in all, and it holds " +
                    std::to_string(audio.size()));

    const size_t headers_end = kFsb5HeaderSizeV1 + stream_headers_size;
    // Each stream's entry holds at least its 8-byte mode word, so the count a
    // header may claim is bounded by the header's own size, never by a number
    // alone that could ask for billions of entries.
    if (count > stream_headers_size / 8)
        fsb5_refuse("it claims " + std::to_string(count) + " streams in a stream header of " +
                    std::to_string(stream_headers_size) + " bytes");
    const size_t data_start = headers_end + names_size;
    std::vector<Fsb5Stream> out;
    out.reserve(count);
    std::vector<uint64_t> starts;  // each stream's start inside the data section
    starts.reserve(count);
    size_t at = kFsb5HeaderSizeV1;
    for (uint32_t i = 0; i < count; ++i) {
        if (at + 8 > headers_end) fsb5_refuse("stream " + std::to_string(i) + "'s entry runs past the header");
        const uint64_t mode = fsb5_u64(audio, at);
        at += 8;
        Fsb5Stream s;
        starts.push_back(((mode >> 7) & 0x07FFFFFF) << 5);
        s.frames = (mode >> 34) & 0x3FFFFFFF;
        s.channels = kFsb5ChannelsByCode[(mode >> 5) & 0x03];
        const uint64_t rate_code = (mode >> 1) & 0x0F;
        if (rate_code >= std::size(kFsb5RateByCode))
            fsb5_refuse("stream " + std::to_string(i) + " has the sample-rate code " + std::to_string(rate_code));
        s.sample_rate = kFsb5RateByCode[rate_code];
        bool more = (mode & 0x01) != 0;
        while (more) {
            if (at + 4 > headers_end)
                fsb5_refuse("stream " + std::to_string(i) + "'s extra data runs past the header");
            const uint32_t chunk = fsb5_u32(audio, at);
            const uint32_t type = (chunk >> 25) & 0x7F;
            const uint32_t size = (chunk >> 1) & 0xFFFFFF;
            more = (chunk & 0x01) != 0;
            if (at + 4 + size > headers_end)
                fsb5_refuse("stream " + std::to_string(i) + "'s extra data runs past the header");
            if (type == kFsb5ChunkChannels && size >= 1) s.channels = audio[at + 4];
            if (type == kFsb5ChunkSampleRate && size >= 4) s.sample_rate = fsb5_u32(audio, at + 4);
            if (type == kFsb5ChunkVorbisLayers && size >= 4) {
                s.layers = fsb5_u32(audio, at + 4);
                s.channels *= s.layers;
            }
            if (type == kFsb5ChunkVorbisSetup && size >= 4) s.setup_id = fsb5_u32(audio, at + 4);
            if (type == kFsb5ChunkVorbisSetup && size >= 8) {
                const uint32_t table_size = fsb5_u32(audio, at + 8);
                if (8 + static_cast<uint64_t>(table_size) > size)
                    fsb5_refuse("stream " + std::to_string(i) + "'s seek table runs past its chunk");
                const size_t stream_start = data_start + starts.back();
                for (size_t e = 0; e < table_size / kFsb5SeekEntrySize; ++e) {
                    const size_t entry_at = at + 12 + e * kFsb5SeekEntrySize;
                    s.seek.push_back({fsb5_u32(audio, entry_at), stream_start + fsb5_u32(audio, entry_at + 4)});
                }
            }
            at += 4 + size;
        }
        if (names_size > 0) {
            const size_t name_at = headers_end + fsb5_u32(audio, headers_end + 4 * static_cast<size_t>(i));
            const size_t names_end = headers_end + names_size;
            if (name_at >= names_end) fsb5_refuse("stream " + std::to_string(i) + "'s name lies past the name table");
            size_t end = name_at;
            while (end < names_end && audio[end] != 0) ++end;
            s.name.assign(reinterpret_cast<const char*>(audio.data() + name_at), end - name_at);
        }
        out.push_back(std::move(s));
    }
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t end = i + 1 < count ? starts[i + 1] : uint64_t{data_size};
        if (end <= starts[i])
            fsb5_refuse("stream " + std::to_string(i) + "'s data does not end after it starts");
        if (end > data_size) fsb5_refuse("stream " + std::to_string(i) + "'s data runs past the bank");
        out[i].data_offset = data_start + starts[i];
        out[i].data_size = end - starts[i];
    }
    return out;
}

}  // namespace hydra::stagetour
