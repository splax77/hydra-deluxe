// Scans a Stage Tour package a test wrote with stagetour_bytes.h, through the
// pass-through decryptor, and gives the library entries the real scan makes.
// The library list and library screen tests share it.

#ifndef HYDRA_TESTS_STAGETOUR_SCAN_H
#define HYDRA_TESTS_STAGETOUR_SCAN_H

#include <cstdint>
#include <vector>

#include "app/stagetour_library.h"  // scan_stage_tour_package
#include "core/winstr.h"            // ByteSource, memory_byte_source
#include "stagetour/decryptor.h"    // PassThroughDecryptor
#include "stagetour/key_assets.h"   // KeyAsset, KeyAssets
#include "stagetour_bytes.h"

namespace stscan {

// The entries scan_stage_tour_package makes for `p`. The one key asset it is
// given carries the manifest key MD5 that `p` names.
inline std::vector<hydra::store::ChartLibraryEntry> scan_test_package(const stbytes::Package& p) {
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    hydra::stagetour::KeyAsset key;
    key.name = "manifest key";
    key.data = {1, 2, 3};
    key.md5 = p.manifest_key_asset_md5;
    hydra::stagetour::KeyAssets keys;
    keys.assets.push_back(key);
    hydra::stagetour::PassThroughDecryptor decryptor(src);
    return hydra::app::scan_stage_tour_package(src, keys, decryptor, "27266962").entries;
}

}  // namespace stscan

#endif  // HYDRA_TESTS_STAGETOUR_SCAN_H
