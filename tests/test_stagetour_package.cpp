// Tests for stagetour/package and stagetour/key_assets: reading Stage Tour's
// song package index and its key assets. No Stage Tour file ships in the repo
// (GC4), so every test writes its own input with stagetour_bytes.h and checks
// the readers give back what it wrote.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour_bytes.h"
#include "temp_util.h"

namespace st = hydra::stagetour;

namespace {

// A package of two songs. The manifest is larger than the first piece the
// reader asks for, so the index sits past it. The second song's id is long
// enough to need two length bytes and holds a non-ASCII letter, and one audio
// position lies past 4 GB.
stbytes::Package two_song_package() {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest.assign(hydra::kFirstPieceRead + 5000, 0x5A);
    p.songs.push_back({"song_one", stbytes::bytes16(0x30),
                       {stbytes::bytes16(0x40), 4096, 8192},
                       {stbytes::bytes16(0x50), 5000000000LL, 1600000}});
    p.songs.push_back({std::string(150, 'x') + "caf\xC3\xA9", stbytes::bytes16(0x60),
                       {stbytes::bytes16(0x70), 12288, 32},
                       {stbytes::bytes16(0x80), 16384, 48}});
    return p;
}

// The message read_package_index throws for `bytes`, or empty when it throws
// nothing.
std::string package_refusal(const std::vector<uint8_t>& bytes) {
    try {
        st::read_package_index(hydra::memory_byte_source(bytes));
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

void check_blob(const st::PackageBlob& got, const stbytes::Blob& wrote) {
    CHECK(got.salt == wrote.salt);
    CHECK(got.position == wrote.position);
    CHECK(got.cipher_length == wrote.cipher_length);
}

}  // namespace

TEST_CASE("stagetour package: the index gives back each song's id, key asset, salts, positions and lengths") {
    const stbytes::Package p = two_song_package();
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    testtemp::ScopedFile file("stagetour_pac", ".pac");
    testtemp::write_bytes(file.path, bytes);

    const st::PackageIndex index = st::read_package_index_file(file.path);

    CHECK(index.manifest_key_asset_md5 == p.manifest_key_asset_md5);
    CHECK(index.manifest_salt == p.manifest_salt);
    CHECK(index.manifest_length == static_cast<int32_t>(p.manifest.size()));
    // The manifest's position points at the manifest bytes the test wrote.
    REQUIRE(index.manifest_position + p.manifest.size() <= bytes.size());
    CHECK(std::vector<uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(index.manifest_position),
                               bytes.begin() + static_cast<std::ptrdiff_t>(index.manifest_position +
                                                                           p.manifest.size())) ==
          p.manifest);

    REQUIRE(index.songs.size() == p.songs.size());
    for (size_t i = 0; i < p.songs.size(); ++i) {
        CAPTURE(i);
        CHECK(index.songs[i].id == p.songs[i].id);
        CHECK(index.songs[i].key_asset_md5 == p.songs[i].key_asset_md5);
        check_blob(index.songs[i].chart, p.songs[i].chart);
        check_blob(index.songs[i].audio, p.songs[i].audio);
    }
}

TEST_CASE("stagetour package: another version is refused with a message naming both versions") {
    stbytes::Package p = two_song_package();
    p.version = st::kPackageVersion + 1;
    const std::string message = package_refusal(stbytes::package_bytes(p));
    CHECK(message.find(std::to_string(p.version)) != std::string::npos);
    CHECK(message.find(std::to_string(st::kPackageVersion)) != std::string::npos);
}

TEST_CASE("stagetour package: another magic is refused with a message naming both versions") {
    stbytes::Package p = two_song_package();
    p.magic = st::kPackageMagic + 1;
    p.version = st::kPackageVersion - 1;
    const std::string message = package_refusal(stbytes::package_bytes(p));
    REQUIRE_FALSE(message.empty());
    CHECK(message.find(std::to_string(p.version)) != std::string::npos);
    CHECK(message.find(std::to_string(st::kPackageVersion)) != std::string::npos);
}

TEST_CASE("stagetour package: the right magic and version alone are not refused") {
    // The two refusals above come from the header, not from the rest of the
    // package: the same package with the game's magic and version reads.
    CHECK(package_refusal(stbytes::package_bytes(two_song_package())).empty());
}

TEST_CASE("stagetour package: a package that ends inside its index is refused") {
    std::vector<uint8_t> bytes = stbytes::package_bytes(two_song_package());
    bytes.resize(bytes.size() - 3);  // cuts the last song's audio length short
    CHECK_FALSE(package_refusal(bytes).empty());
}

TEST_CASE("stagetour key assets: the names are the folder's entries, sorted, each once") {
    // "levels/testfolder/decoy" holds the folder's name but is not one of its
    // entries, so it is no key asset.
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes(
        {"c", "b asset (1)", "a-key", "c"}, {"levels/testfolder/decoy", "otherfolder/x"});
    CHECK(st::key_asset_names(ggm) == std::vector<std::string>{"a-key", "b asset (1)", "c"});
}

TEST_CASE("stagetour key assets: each listed asset's data comes back, and a missing one is named") {
    const std::vector<stbytes::TextAsset> wrote = {
        {"a-key", {1, 2, 3, 4, 5}},
        {"b asset (1)", std::vector<uint8_t>(300, 0x42)},
        {"c", {0x99}},
    };
    // An asset whose name holds "a-key" among other letters, written first:
    // the reader must not take its data for a-key's.
    std::vector<stbytes::TextAsset> in_file = {{"xx a-key", {7, 7, 7}}};
    in_file.insert(in_file.end(), wrote.begin(), wrote.end());

    const std::string data = testtemp::temp_dir("stagetour_keys");
    testtemp::write_bytes(hydra::join_folder(data, "globalgamemanagers"),
                          stbytes::globalgamemanagers_bytes({"a-key", "b asset (1)", "c", "missing"}, {}));
    testtemp::write_bytes(hydra::join_folder(data, "resources.assets"),
                          stbytes::resources_assets_bytes(in_file, 13));

    const st::KeyAssets read = st::read_key_assets_files(data);
    testtemp::remove_dir(data);

    REQUIRE(read.assets.size() == wrote.size());
    for (size_t i = 0; i < wrote.size(); ++i) {
        CAPTURE(i);
        CHECK(read.assets[i].name == wrote[i].name);
        CHECK(read.assets[i].data == wrote[i].data);
    }
    REQUIRE(read.problems.size() == 1);
    CHECK(read.problems[0].find("\"missing\"") != std::string::npos);
}
