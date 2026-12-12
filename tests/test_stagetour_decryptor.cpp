// Tests for stagetour/decryptor: the decryptor interface, through its
// pass-through implementation. The real one calls the user's own
// AssetLoading.dll, which no test may hold (GC4: no Stage Tour data in the
// repo), so hydra_stcheck checks it on a machine with the game installed.
// Every byte here is one the test wrote.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "stagetour/decryptor.h"

namespace st = hydra::stagetour;

namespace {

// A package stand-in: filler bytes, with a chart blob and an audio blob of
// their own patterns written at their positions. The audio blob is longer
// than two of read_whole_stream's pieces, so reading it whole takes several
// reads, and filler sits on both sides of each blob, so a read from the wrong
// place or of the wrong length gives other bytes.
struct TestPackage {
    std::vector<uint8_t> bytes;
    st::PackageSong song;
    st::KeyAsset key;
};

TestPackage test_package() {
    TestPackage p;
    p.song.id = "test_song";
    p.song.chart.position = 4096;
    p.song.chart.cipher_length = 8192;
    p.song.audio.position = 16384;
    p.song.audio.cipher_length = static_cast<int32_t>(2 * hydra::kFirstPieceRead + 70000);
    p.bytes.assign(static_cast<size_t>(p.song.audio.position + p.song.audio.cipher_length + 4096), 0xEE);
    for (int32_t i = 0; i < p.song.chart.cipher_length; ++i)
        p.bytes[static_cast<size_t>(p.song.chart.position + i)] = static_cast<uint8_t>(i * 7 + 3);
    for (int32_t i = 0; i < p.song.audio.cipher_length; ++i)
        p.bytes[static_cast<size_t>(p.song.audio.position + i)] = static_cast<uint8_t>(i * 13 + (i >> 8));
    p.key.name = "test key";
    p.key.data = {1, 2, 3, 4};
    return p;
}

// The bytes the package holds for `blob`.
std::vector<uint8_t> held(const TestPackage& p, const st::PackageBlob& blob) {
    auto first = p.bytes.begin() + static_cast<std::ptrdiff_t>(blob.position);
    return std::vector<uint8_t>(first, first + blob.cipher_length);
}

}  // namespace

TEST_CASE("stagetour decryptor: the pass-through gives back a chart blob and a whole audio stream unchanged") {
    const TestPackage p = test_package();
    const hydra::ByteSource src = hydra::memory_byte_source(p.bytes);
    st::PassThroughDecryptor pass(src);
    st::Decryptor& decryptor = pass;  // the interface the real decryptor fills too

    CHECK(decryptor.chart(p.song, p.key) == held(p, p.song.chart));
    CHECK(decryptor.audio(p.song, p.key) == held(p, p.song.audio));
}

TEST_CASE("stagetour decryptor: a whole-stream read stops where the stream comes back short") {
    const TestPackage p = test_package();
    const hydra::ByteSource src = hydra::memory_byte_source(p.bytes);
    st::PassThroughDecryptor pass(src);
    std::unique_ptr<st::AudioStream> stream = pass.open_audio(p.song, p.key);

    // Asked for more than the stream holds, the read ends at the stream's end.
    CHECK(st::read_whole_stream(*stream, p.song.audio.cipher_length + 5000) == held(p, p.song.audio));
}

TEST_CASE("stagetour decryptor: a stream longer than its limit is refused, never cut short") {
    const TestPackage p = test_package();
    const hydra::ByteSource src = hydra::memory_byte_source(p.bytes);
    st::PassThroughDecryptor pass(src);
    std::unique_ptr<st::AudioStream> stream = pass.open_audio(p.song, p.key);

    CHECK_THROWS_AS(st::read_whole_stream(*stream, p.song.audio.cipher_length - 10), std::runtime_error);
}

TEST_CASE("stagetour decryptor: a chart blob the package ends before is refused") {
    TestPackage p = test_package();
    p.song.chart.position = static_cast<int64_t>(p.bytes.size()) - 100;
    const hydra::ByteSource src = hydra::memory_byte_source(p.bytes);
    st::PassThroughDecryptor pass(src);

    CHECK_THROWS_AS(pass.chart(p.song, p.key), std::runtime_error);
}

TEST_CASE("stagetour decryptor: a song id outside ASCII is refused for the id hash") {
    CHECK_THROWS_AS(st::song_id_hash("caf\xC3\xA9"), std::runtime_error);
    CHECK_NOTHROW(st::song_id_hash("plain_ascii_id"));
}
