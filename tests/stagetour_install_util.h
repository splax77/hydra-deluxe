// Writes a made-up Stage Tour install folder for a test to read: a package the
// test builds (stagetour_bytes.h) and the two key-asset files its songs' key
// comes from. Nothing here comes from the game (GC4).

#ifndef HYDRA_TESTS_STAGETOUR_INSTALL_UTIL_H
#define HYDRA_TESTS_STAGETOUR_INSTALL_UTIL_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "doctest.h"

#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "temp_util.h"

#include "core/winstr.h"
#include "stagetour/key_assets.h"
#include "stagetour/song_file.h"

namespace stinstall {

// A snare every quarter note for 16 measures, at Expert, with two Star Power
// phrases of four notes each so the engine has activations to place.
inline std::vector<uint8_t> snare_song_file() {
    stchart::Chart c;
    const int64_t quarter = stchart::kUsPerQuarter;
    for (int beat = 0; beat < 64; ++beat) c.notes[3].push_back({beat * quarter, stchart::kSnare});
    c.sp = {{8 * quarter, 12 * quarter}, {24 * quarter, 28 * quarter}};
    return stchart::song_file(c);
}

// testtemp::write_bytes, after making the file's folder: an install's files
// sit in folders the test has not made yet.
inline void write_in_new_folder(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories(hydra::os_path(path).parent_path());
    testtemp::write_bytes(path, bytes);
}

// Writes an install folder's three song files under `folder`: the package
// `make_package` builds around `song_file`, and the two key-asset files. The key
// asset's MD5 is the key reader's own answer, handed to `make_package` for the
// package to name.
inline void write_install(const std::string& folder, const std::vector<uint8_t>& song_file,
                          const std::function<std::vector<uint8_t>(const std::vector<uint8_t>&,
                                                                   const stbytes::Bytes16&)>& make_package) {
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes({"songkey"}, {});
    const std::vector<uint8_t> res = stbytes::resources_assets_bytes({{"songkey", {9, 8, 7, 6}}}, 8);
    const hydra::stagetour::KeyAssets keys = hydra::stagetour::read_key_assets(ggm, res);
    REQUIRE(keys.assets.size() == 1);
    const hydra::stagetour::InstallFiles files = hydra::stagetour::install_files(folder);
    write_in_new_folder(files.package, make_package(song_file, keys.assets[0].md5));
    write_in_new_folder(hydra::join_folder(files.data_folder, "globalgamemanagers"), ggm);
    write_in_new_folder(hydra::join_folder(files.data_folder, "resources.assets"), res);
}

}  // namespace stinstall

#endif  // HYDRA_TESTS_STAGETOUR_INSTALL_UTIL_H
