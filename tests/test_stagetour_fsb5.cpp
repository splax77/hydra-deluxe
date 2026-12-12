// Tests for stagetour/fsb5_reader: reading each stream's name, sample rate,
// channel count and length from the header of a Stage Tour song's sound bank.
// No Stage Tour file ships in the repo, so every test writes its own bank
// header, in the layout the reader's file names as its source, and checks the
// reader gives back what it wrote.

#include "doctest.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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
};

void fsb5_put_u32(std::vector<uint8_t>& out, uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void fsb5_put_u64(std::vector<uint8_t>& out, uint64_t v) {
    fsb5_put_u32(out, static_cast<uint32_t>(v));
    fsb5_put_u32(out, static_cast<uint32_t>(v >> 32));
}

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
        const uint64_t mode = (s.frames << 34) | (s.channel_code << 5) | (s.rate_code << 1) |
                              (s.chunks.empty() ? 0u : 1u);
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
                       {{0x02, fsb5_u32_bytes(32000)}, {0x01, std::vector<uint8_t>{1}}}});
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
