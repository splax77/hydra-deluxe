#include "stagetour/key_assets.h"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include "core/bounds.h"
#include "core/little_endian.h"
#include "core/winstr.h"

namespace hydra::stagetour {

namespace {

// How globalgamemanagers' resource list spells the folder the game loads
// (Resources.LoadAll("TestFolder")): lower case, each entry the folder, a
// slash and the asset's name.
constexpr std::string_view kFolderPrefix = "testfolder/";

std::string_view as_text(const std::vector<uint8_t>& bytes) {
    return std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

// A stored string's length: the four bytes just before its first byte, when
// the string starts far enough in for them to be there.
bool length_before(const std::vector<uint8_t>& bytes, size_t at, uint32_t* length) {
    if (at < 4) return false;
    *length = core::read_le_u32(bytes.data() + at - 4);
    return true;
}

}  // namespace

std::vector<std::string> key_asset_names(const std::vector<uint8_t>& globalgamemanagers) {
    // Each entry of the resource list is a stored string (its length, then its
    // bytes) that starts with the folder prefix; the rest of it is the name.
    const std::string_view text = as_text(globalgamemanagers);
    std::vector<std::string> names;
    for (size_t at = text.find(kFolderPrefix); at != std::string_view::npos;
         at = text.find(kFolderPrefix, at + 1)) {
        uint32_t length = 0;
        if (!length_before(globalgamemanagers, at, &length)) continue;
        if (length <= kFolderPrefix.size() || !core::fits(text.size(), at, length)) continue;
        names.emplace_back(text.substr(at + kFolderPrefix.size(), length - kFolderPrefix.size()));
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

KeyAssets read_key_assets(const std::vector<uint8_t>& globalgamemanagers,
                          const std::vector<uint8_t>& resources_assets) {
    // resources.assets stores a text asset as its name (length, bytes), zero
    // bytes up to the next multiple of four, then its data (length, bytes).
    const std::string_view text = as_text(resources_assets);
    KeyAssets out;
    for (const std::string& name : key_asset_names(globalgamemanagers)) {
        // The name counts only where its own length sits just before it; the
        // same letters inside some longer string do not.
        std::vector<size_t> hits;
        for (size_t at = text.find(name); at != std::string_view::npos; at = text.find(name, at + 1)) {
            uint32_t length = 0;
            if (length_before(resources_assets, at, &length) && length == name.size())
                hits.push_back(at);
        }
        if (hits.size() != 1) {
            out.problems.push_back("The key asset \"" + name + "\" is in resources.assets " +
                                   std::to_string(hits.size()) + " times, not once.");
            continue;
        }
        const uint64_t data_length_at = (static_cast<uint64_t>(hits[0]) + name.size() + 3) & ~uint64_t{3};
        if (!core::fits(resources_assets, data_length_at, 4)) {
            out.problems.push_back("The key asset \"" + name +
                                   "\" ends resources.assets before its data starts.");
            continue;
        }
        const uint32_t data_length = core::read_le_u32(resources_assets.data() + data_length_at);
        if (!core::fits(resources_assets, data_length_at + 4, data_length)) {
            out.problems.push_back("The key asset \"" + name +
                                   "\" runs past the end of resources.assets.");
            continue;
        }
        const auto first = resources_assets.begin() + static_cast<std::ptrdiff_t>(data_length_at + 4);
        out.assets.push_back({name, std::vector<uint8_t>(first, first + data_length)});
    }
    return out;
}

KeyAssets read_key_assets_files(const std::string& data_folder_utf8) {
    return read_key_assets(read_file_bytes(join_folder(data_folder_utf8, "globalgamemanagers")),
                           read_file_bytes(join_folder(data_folder_utf8, "resources.assets")));
}

}  // namespace hydra::stagetour
