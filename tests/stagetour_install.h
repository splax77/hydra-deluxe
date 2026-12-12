// Writes made-up Stage Tour install folders for the tests to open through
// stagetour::SongSource: a package holding one song, and the two game files
// its key comes from (stagetour_bytes.h builds the bytes). Nothing here comes
// from the game (GC4).

#ifndef HYDRA_TESTS_STAGETOUR_INSTALL_H
#define HYDRA_TESTS_STAGETOUR_INSTALL_H

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "temp_util.h"

namespace stinstall {

// A package whose one song, "song_a", has `song_file` as both its chart blob
// and its audio blob, stored plain for the pass-through decryptor, and names
// `key_md5` as its key.
inline std::vector<uint8_t> package_with_song(const std::vector<uint8_t>& song_file,
                                              const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = hydra::stagetour::kPackageMagic;
    p.version = hydra::stagetour::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest = {'{', '}'};
    const int32_t length = static_cast<int32_t>(song_file.size());
    p.songs.push_back({"song_a", key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the blobs go
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    p.songs[0].chart.position = at;
    p.songs[0].audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// testtemp::write_bytes, after making the file's folder: an install's files
// sit in folders the test has not made yet.
inline void write_in_new_folder(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories(hydra::os_path(path).parent_path());
    testtemp::write_bytes(path, bytes);
}

// Writes an install folder's three song files under `folder`: a package whose
// one song, "song_a", holds `song`, stored plain (read it with the
// pass-through decryptor), and the two key-asset files the song's key comes
// from. The key asset's MD5 is the key reader's own answer, which the package
// then names.
inline void write_install(const std::string& folder, const std::vector<uint8_t>& song) {
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes({"songkey"}, {});
    const std::vector<uint8_t> res = stbytes::resources_assets_bytes({{"songkey", {9, 8, 7, 6}}}, 8);
    const hydra::stagetour::KeyAssets keys = hydra::stagetour::read_key_assets(ggm, res);
    REQUIRE(keys.assets.size() == 1);
    const hydra::stagetour::InstallFiles files = hydra::stagetour::install_files(folder);
    write_in_new_folder(files.package, package_with_song(song, keys.assets[0].md5));
    write_in_new_folder(hydra::join_folder(files.data_folder, "globalgamemanagers"), ggm);
    write_in_new_folder(hydra::join_folder(files.data_folder, "resources.assets"), res);
}

}  // namespace stinstall

#endif
