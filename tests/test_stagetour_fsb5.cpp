// Tests for stagetour/fsb5_reader: reading each stream's name, sample rate,
// channel count, length, packet place and size, and Vorbis setup id, layer
// count and seek table from the header of a Stage Tour song's sound bank.
// No Stage Tour file ships in the repo, so every test writes its own bank
// header, in the layout the reader's file names as its source, and checks the
// reader gives back what it wrote.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "bytes_util.h"
#include "stagetour/fsb5_reader.h"

namespace st = hydra::stagetour;

namespace {

// One stream the test writes: the codes its mode word carries, and the extra
// chunks after it (each a type and its body).
struct Fsb5BankStream {
    std::string name;
    uint64_t frames;
    uint64_t channel_code;  // 0..3: 1, 2, 6 or 8 channels
    uint64_t rate_code;     // 0..10: 4000 Hz up to 96000 Hz
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> chunks;
    uint64_t data_at = 0;  // where its packets start inside the data section; a multiple of 32
};

void fsb5_put_u32(std::vector<uint8_t>& out, uint32_t v) { testbytes::put_u32(out, v); }
void fsb5_put_u64(std::vector<uint8_t>& out, uint64_t v) { testbytes::put_u64(out, v); }

std::vector<uint8_t> fsb5_u32_bytes(uint32_t v) {
    std::vector<uint8_t> out;
    fsb5_put_u32(out, v);
    return out;
}

// A whole bank: the 0x3C-byte version-1 header, the stream entries, the name
// table and `data_size` bytes of stream data.
std::vector<uint8_t> fsb5_bank_bytes(const std::vector<Fsb5BankStream>& streams, uint32_t version = st::kFsb5Version,
                                uint32_t format = st::kFsb5VorbisFormat, uint32_t data_size = 64) {
    std::vector<uint8_t> entries;
    for (const Fsb5BankStream& s : streams) {
        const uint64_t mode = (s.frames << 34) | ((s.data_at >> 5) << 7) | (s.channel_code << 5) |
                              (s.rate_code << 1) | (s.chunks.empty() ? 0u : 1u);
        fsb5_put_u64(entries, mode);
        for (size_t i = 0; i < s.chunks.size(); ++i) {
            const auto& [type, body] = s.chunks[i];
            const uint32_t more = i + 1 < s.chunks.size() ? 1u : 0u;
            fsb5_put_u32(entries, (type << 25) | (static_cast<uint32_t>(body.size()) << 1) | more);
            entries.insert(entries.end(), body.begin(), body.end());
        }
    }
    std::vector<uint8_t> names;
    std::vector<uint8_t> text;
    const uint32_t offsets_size = static_cast<uint32_t>(4 * streams.size());
    for (const Fsb5BankStream& s : streams) {
        fsb5_put_u32(names, offsets_size + static_cast<uint32_t>(text.size()));
        text.insert(text.end(), s.name.begin(), s.name.end());
        text.push_back(0);
    }
    names.insert(names.end(), text.begin(), text.end());

    std::vector<uint8_t> out = {'F', 'S', 'B', '5'};
    fsb5_put_u32(out, version);
    fsb5_put_u32(out, static_cast<uint32_t>(streams.size()));
    fsb5_put_u32(out, static_cast<uint32_t>(entries.size()));
    fsb5_put_u32(out, static_cast<uint32_t>(names.size()));
    fsb5_put_u32(out, data_size);
    fsb5_put_u32(out, format);
    out.resize(0x3C, 0);  // the rest of the version-1 header: flags and hashes the reader skips
    out.insert(out.end(), entries.begin(), entries.end());
    out.insert(out.end(), names.begin(), names.end());
    out.resize(out.size() + data_size, 0);
    return out;
}

// A whole bank whose data section is `data`.
std::vector<uint8_t> fsb5_bank_with_data(const std::vector<Fsb5BankStream>& streams, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> out =
        fsb5_bank_bytes(streams, st::kFsb5Version, st::kFsb5VorbisFormat, static_cast<uint32_t>(data.size()));
    std::copy(data.begin(), data.end(), out.end() - static_cast<std::ptrdiff_t>(data.size()));
    return out;
}

// The body of a Vorbis setup chunk: the setup header id, then a seek table of
// (sample, offset from the start of the stream's own packets) entries.
std::vector<uint8_t> fsb5_setup_chunk(uint32_t id, const std::vector<std::pair<uint32_t, uint32_t>>& seek) {
    std::vector<uint8_t> out;
    fsb5_put_u32(out, id);
    fsb5_put_u32(out, static_cast<uint32_t>(8 * seek.size()));
    for (const auto& [sample, offset] : seek) {
        fsb5_put_u32(out, sample);
        fsb5_put_u32(out, offset);
    }
    return out;
}

std::string fsb5_refusal(const std::vector<uint8_t>& bytes) {
    try {
        st::read_fsb5_streams(bytes);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

}  // namespace

TEST_CASE("stagetour fsb5: the header gives back each stream's name, rate, channels and length") {
    // "drums" says 48000 Hz stereo in its mode word (codes 9 and 1). "song"
    // says 44100 Hz stereo there, and its extra chunks say 32000 Hz and one
    // channel, which win. Its length needs all 30 bits of the field.
    std::vector<Fsb5BankStream> streams;
    streams.push_back({"drums", 1234567, 1, 9, {}});
    streams.push_back({"song", (uint64_t{1} << 30) - 1, 1, 8,
                       {{0x02, fsb5_u32_bytes(32000)}, {0x01, std::vector<uint8_t>{1}}}, 32});
    const std::vector<st::Fsb5Stream> got = st::read_fsb5_streams(fsb5_bank_bytes(streams));
    REQUIRE(got.size() == 2);
    CHECK(got[0].name == "drums");
    CHECK(got[0].sample_rate == 48000);
    CHECK(got[0].channels == 2);
    CHECK(got[0].frames == 1234567);
    CHECK(got[1].name == "song");
    CHECK(got[1].sample_rate == 32000);
    CHECK(got[1].channels == 1);
    CHECK(got[1].frames == (uint64_t{1} << 30) - 1);
}

TEST_CASE("stagetour fsb5: a header of another version or another format is refused") {
    const std::vector<Fsb5BankStream> one = {{"drums", 100, 1, 8, {}}};
    REQUIRE(fsb5_refusal(fsb5_bank_bytes(one)).empty());
    CHECK(fsb5_refusal(fsb5_bank_bytes(one, st::kFsb5Version + 1)).find("version") != std::string::npos);
    CHECK(fsb5_refusal(fsb5_bank_bytes(one, 0)).find("version") != std::string::npos);
    CHECK(fsb5_refusal(fsb5_bank_bytes(one, st::kFsb5Version, st::kFsb5VorbisFormat - 1)).find("format") != std::string::npos);
}

TEST_CASE("stagetour fsb5: bytes that are not a whole bank are refused") {
    const std::vector<Fsb5BankStream> one = {{"drums", 100, 1, 8, {}}};
    std::vector<uint8_t> wrong_magic = fsb5_bank_bytes(one);
    wrong_magic[3] = '4';
    CHECK(fsb5_refusal(wrong_magic).find("FSB5") != std::string::npos);
    std::vector<uint8_t> cut = fsb5_bank_bytes(one);
    cut.pop_back();
    CHECK(fsb5_refusal(cut).find("bytes") != std::string::npos);
    CHECK_FALSE(fsb5_refusal({}).empty());
}

TEST_CASE("stagetour fsb5: each stream's packets, setup id, layer count and seek table come back") {
    // Every byte of the data section holds its own position in that section,
    // so a place the reader gives back can be checked by the byte found there.
    std::vector<uint8_t> data(128);
    for (size_t k = 0; k < data.size(); ++k) data[k] = static_cast<uint8_t>(k);
    std::vector<Fsb5BankStream> streams;
    streams.push_back({"drums", 5000, 1, 9, {{0x0B, fsb5_setup_chunk(0x69EF6302, {{0, 0}, {4096, 16}})}}, 32});
    streams.push_back({"song", 9000, 1, 9, {{0x0B, fsb5_setup_chunk(0x12345678, {{8192, 16}})}}, 64});
    streams.push_back({"vocals", 9000, 1, 9, {{0x0B, fsb5_setup_chunk(0x12345678, {})}}, 96});
    const std::vector<uint8_t> bank = fsb5_bank_with_data(streams, data);
    const std::vector<st::Fsb5Stream> got = st::read_fsb5_streams(bank);
    REQUIRE(got.size() == 3);

    // "drums" holds data bytes 32 to 63 and "song" bytes 64 to 95; "vocals",
    // the last stream, runs to the end of the data section, bytes 96 to 127.
    REQUIRE(got[0].data_offset < bank.size());
    REQUIRE(got[1].data_offset < bank.size());
    REQUIRE(got[2].data_offset < bank.size());
    CHECK(bank[got[0].data_offset] == 32);
    CHECK(got[0].data_size == 32);
    CHECK(bank[got[1].data_offset] == 64);
    CHECK(got[1].data_size == 32);
    CHECK(bank[got[2].data_offset] == 96);
    CHECK(got[2].data_size == 32);
    CHECK(got[2].data_offset + got[2].data_size == bank.size());

    CHECK(got[0].setup_id == std::optional<uint32_t>{0x69EF6302});
    CHECK(got[1].setup_id == std::optional<uint32_t>{0x12345678});
    CHECK(got[0].layers == 1);
    CHECK(got[1].layers == 1);

    // Each seek offset counts from the start of its own stream's packets, and
    // comes back as a place in the whole bank. Neither stream starts the data
    // section, so a reader that counted from the section's start would land
    // on data bytes 0, 16 and 16 instead.
    REQUIRE(got[0].seek.size() == 2);
    CHECK(got[0].seek[0].sample == 0);
    REQUIRE(got[0].seek[0].offset < bank.size());
    CHECK(bank[got[0].seek[0].offset] == 32);
    CHECK(got[0].seek[1].sample == 4096);
    REQUIRE(got[0].seek[1].offset < bank.size());
    CHECK(bank[got[0].seek[1].offset] == 48);
    REQUIRE(got[1].seek.size() == 1);
    CHECK(got[1].seek[0].sample == 8192);
    REQUIRE(got[1].seek[0].offset < bank.size());
    CHECK(bank[got[1].seek[0].offset] == 80);
    CHECK(got[2].seek.empty());
}

TEST_CASE("stagetour fsb5: a stream whose packets do not lie inside the data section is refused") {
    // The first stream would end where the second starts, past the 64 bytes
    // of data the bank holds.
    const std::vector<Fsb5BankStream> past = {{"drums", 100, 1, 8, {}, 0}, {"song", 100, 1, 8, {}, 128}};
    CHECK(fsb5_refusal(fsb5_bank_bytes(past)).find("stream 0's data runs past the bank") != std::string::npos);
    // The last stream starts after the data section ends.
    const std::vector<Fsb5BankStream> late = {{"drums", 100, 1, 8, {}, 96}};
    CHECK(fsb5_refusal(fsb5_bank_bytes(late)).find("stream 0's data does not end after it starts") !=
          std::string::npos);
    // Two streams start at the same place, so the first holds no bytes.
    const std::vector<Fsb5BankStream> same = {{"drums", 100, 1, 8, {}, 32}, {"song", 100, 1, 8, {}, 32}};
    CHECK(fsb5_refusal(fsb5_bank_bytes(same)).find("stream 0's data does not end after it starts") !=
          std::string::npos);
    // A seek table that claims two entries in a chunk that holds one.
    std::vector<uint8_t> short_table = fsb5_setup_chunk(0x69EF6302, {{0, 0}});
    short_table[4] = 16;
    const std::vector<Fsb5BankStream> cut = {{"drums", 100, 1, 8, {{0x0B, short_table}}, 0}};
    CHECK(fsb5_refusal(fsb5_bank_bytes(cut)).find("stream 0's seek table runs past its chunk") != std::string::npos);
}

TEST_CASE("stagetour fsb5: a stream with no setup chunk has no setup id and no seek table") {
    const std::vector<Fsb5BankStream> one = {{"drums", 100, 1, 8, {}, 0}};
    const std::vector<st::Fsb5Stream> got = st::read_fsb5_streams(fsb5_bank_bytes(one));
    REQUIRE(got.size() == 1);
    CHECK_FALSE(got[0].setup_id.has_value());
    CHECK(got[0].seek.empty());
    CHECK(got[0].layers == 1);
}

TEST_CASE("stagetour fsb5: a layer chunk of 2 gives a layer count of 2") {
    // One channel in the mode word (code 0), two layers: the channel count is
    // multiplied by the layer count, as the reader's source does.
    const std::vector<Fsb5BankStream> one = {{"drums", 100, 0, 8, {{0x0E, fsb5_u32_bytes(2)}}, 0}};
    const std::vector<st::Fsb5Stream> got = st::read_fsb5_streams(fsb5_bank_bytes(one));
    REQUIRE(got.size() == 1);
    CHECK(got[0].layers == 2);
    CHECK(got[0].channels == 2);
}
