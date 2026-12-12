// Stage Tour's key assets: the small files the game hands its decryptor beside
// each encrypted blob. The game loads every text asset in its TestFolder
// resource folder and picks the one whose MD5 the package names for the blob
// (SongManager.LoadRoutine.<Begin>d__9.MoveNext). They ship inside the game's
// own files, so Hydra reads them from the user's install and never keeps a
// copy (docs/stage-tour/README.md, "Decryption").
//
// Two of the game's files hold them. globalgamemanagers lists each asset of
// the folder by name, and resources.assets holds each asset's name and data.

#ifndef HYDRA_STAGETOUR_KEY_ASSETS_H
#define HYDRA_STAGETOUR_KEY_ASSETS_H

#include <cstdint>
#include <string>
#include <vector>

namespace hydra::stagetour {

// One key asset: its name as globalgamemanagers lists it, and its bytes.
struct KeyAsset {
    std::string name;
    std::vector<uint8_t> data;
};

// What a read of the key assets found. Every listed name ends up in exactly
// one of the two lists: as an asset, or as a plain sentence saying why its
// data could not be read.
struct KeyAssets {
    std::vector<KeyAsset> assets;       // in name order
    std::vector<std::string> problems;  // one sentence per name not read
};

// The asset names globalgamemanagers lists in the key asset folder, sorted,
// each once.
std::vector<std::string> key_asset_names(const std::vector<uint8_t>& globalgamemanagers);

// Each listed asset's data, found in resources.assets by its name.
KeyAssets read_key_assets(const std::vector<uint8_t>& globalgamemanagers,
                          const std::vector<uint8_t>& resources_assets);

// read_key_assets on the two files inside the game's StageTour_Data folder.
// Throws std::runtime_error when either file cannot be read.
KeyAssets read_key_assets_files(const std::string& data_folder_utf8);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_KEY_ASSETS_H
