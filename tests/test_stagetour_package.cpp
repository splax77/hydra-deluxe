// Tests for stagetour/package and stagetour/key_assets: reading Stage Tour's
// song package index and its key assets, and finding each song's key asset.
// No Stage Tour file ships in the repo (GC4), so every test writes its own
// input with stagetour_bytes.h and checks the readers give back what it
// wrote. No test hashes anything itself: an asset's expected MD5 is the one
// the reader reports.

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

TEST_CASE("stagetour package: another magic alone is refused, with the version Hydra reads named") {
    // The version is the game's, so only the magic can be what refuses it.
    stbytes::Package p = two_song_package();
    p.magic = st::kPackageMagic + 1;
    const std::string message = package_refusal(stbytes::package_bytes(p));
    REQUIRE_FALSE(message.empty());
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

namespace {

// Three key assets. "a-key" and "c-copy" hold the same bytes, so the same MD5.
// "b-key" starts with a-key's first 300 bytes and goes on past them, so its
// MD5 is a-key's only if the reader hashed less than the whole asset.
st::KeyAssets three_key_assets() {
    std::vector<uint8_t> a(300);
    for (size_t i = 0; i < a.size(); ++i) a[i] = static_cast<uint8_t>(i * 7);
    std::vector<uint8_t> b = a;
    b.push_back(0x01);
    const std::vector<stbytes::TextAsset> wrote = {{"a-key", a}, {"b-key", b}, {"c-copy", a}};
    return st::read_key_assets(stbytes::globalgamemanagers_bytes({"a-key", "b-key", "c-copy"}, {}),
                               stbytes::resources_assets_bytes(wrote, 5));
}

// A package whose songs name the MD5s in `md5s`, one song per MD5, with ids
// "song 0", "song 1" and so on, read back through the package reader.
st::PackageIndex package_naming(const std::vector<st::Md5>& md5s) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest = {1, 2, 3};
    for (size_t i = 0; i < md5s.size(); ++i)
        p.songs.push_back({"song " + std::to_string(i), md5s[i],
                           {stbytes::bytes16(0x40), 4096, 16},
                           {stbytes::bytes16(0x50), 8192, 16}});
    return st::read_package_index(hydra::memory_byte_source(stbytes::package_bytes(p)));
}

// The message song_key_assets throws for `index`, or empty when it throws
// nothing.
std::string key_asset_refusal(const st::PackageIndex& index, const st::KeyAssets& assets) {
    try {
        st::song_key_assets(index, assets);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

}  // namespace

TEST_CASE("stagetour key assets: each asset's MD5 is of its whole data, the same for the same bytes") {
    const st::KeyAssets read = three_key_assets();
    REQUIRE(read.problems.empty());
    REQUIRE(read.assets.size() == 3);
    const st::KeyAsset& a = read.assets[0];
    const st::KeyAsset& b = read.assets[1];
    const st::KeyAsset& c = read.assets[2];
    REQUIRE(a.name == "a-key");
    REQUIRE(b.name == "b-key");
    REQUIRE(c.name == "c-copy");
    CHECK(a.md5 == c.md5);  // the same bytes under another name
    CHECK(a.md5 != b.md5);  // one byte more at the end
    CHECK(a.md5 != st::Md5{});
}

TEST_CASE("stagetour key assets: each song gets the asset whose MD5 it names, not the one in its place") {
    const st::KeyAssets read = three_key_assets();
    REQUIRE(read.assets.size() == 3);
    const st::KeyAsset& a = read.assets[0];
    const st::KeyAsset& b = read.assets[1];
    // The songs name the assets in the other order, so an answer by position
    // gives the wrong asset to both.
    const st::PackageIndex index = package_naming({b.md5, a.md5});

    const std::vector<const st::KeyAsset*> got = st::song_key_assets(index, read);

    REQUIRE(got.size() == 2);
    REQUIRE(got[0] != nullptr);
    REQUIRE(got[1] != nullptr);
    CHECK(got[0]->name == "b-key");
    CHECK(got[0]->data == b.data);
    CHECK(got[1]->md5 == a.md5);
    CHECK(st::find_key_asset(read, b.md5) == got[0]);
}

TEST_CASE("stagetour key assets: a song naming an MD5 no asset has refuses the package, naming the song") {
    const st::KeyAssets read = three_key_assets();
    REQUIRE(read.assets.size() == 3);
    // An MD5 that is none of the assets': the first asset's with one byte
    // changed. It is checked against all three, so it cannot be one by chance.
    st::Md5 unknown = read.assets[0].md5;
    unknown[0] = static_cast<uint8_t>(unknown[0] ^ 0xFF);
    for (const st::KeyAsset& asset : read.assets) REQUIRE(asset.md5 != unknown);

    // The first song is fine, so the refusal comes from the second.
    const st::PackageIndex index = package_naming({read.assets[1].md5, unknown});
    CHECK(st::find_key_asset(read, unknown) == nullptr);
    const std::string message = key_asset_refusal(index, read);
    CHECK(message.find("\"song 1\"") != std::string::npos);
    CHECK(message.find("\"song 0\"") == std::string::npos);
}

TEST_CASE("stagetour key assets: a name that starts a longer listed name is read apart from it") {
    // "key" is the first three letters of "key-long". The longer one is
    // written first, so "key" appears inside it before its own stored name.
    const std::vector<stbytes::TextAsset> wrote = {
        {"key-long", {1, 2, 3, 4, 5, 6}},
        {"key", {9, 8}},
    };
    const st::KeyAssets read = st::read_key_assets(
        stbytes::globalgamemanagers_bytes({"key-long", "key"}, {}), stbytes::resources_assets_bytes(wrote, 6));

    CHECK(read.problems.empty());
    REQUIRE(read.assets.size() == 2);
    // The assets come in name order: "key" before "key-long".
    CHECK(read.assets[0].name == "key");
    CHECK(read.assets[0].data == wrote[1].data);
    CHECK(read.assets[1].name == "key-long");
    CHECK(read.assets[1].data == wrote[0].data);
}

TEST_CASE("stagetour key assets: a name stored twice is named as a problem and gives no asset") {
    const std::vector<stbytes::TextAsset> wrote = {
        {"twice", {1, 1, 1}},
        {"once", {2, 2}},
        {"twice", {3, 3, 3, 3}},
    };
    const st::KeyAssets read = st::read_key_assets(
        stbytes::globalgamemanagers_bytes({"twice", "once"}, {}), stbytes::resources_assets_bytes(wrote, 9));

    REQUIRE(read.assets.size() == 1);
    CHECK(read.assets[0].name == "once");
    CHECK(read.assets[0].data == wrote[1].data);
    REQUIRE(read.problems.size() == 1);
    CHECK(read.problems[0].find("\"twice\"") != std::string::npos);
    CHECK(read.problems[0].find(" 2 times") != std::string::npos);
}

TEST_CASE("stagetour key assets: a listed name the file lacks is named as a problem") {
    const std::vector<stbytes::TextAsset> wrote = {{"here", {4, 5, 6}}};
    const st::KeyAssets read = st::read_key_assets(
        stbytes::globalgamemanagers_bytes({"here", "gone"}, {}), stbytes::resources_assets_bytes(wrote, 3));

    REQUIRE(read.assets.size() == 1);
    CHECK(read.assets[0].name == "here");
    CHECK(read.assets[0].data == wrote[0].data);
    REQUIRE(read.problems.size() == 1);
    CHECK(read.problems[0].find("\"gone\"") != std::string::npos);
    CHECK(read.problems[0].find(" 0 times") != std::string::npos);
}
