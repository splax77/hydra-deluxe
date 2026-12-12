// Where Steam is installed, as Steam itself records it in the registry. The
// Stage Tour install finder (stagetour/install.h) starts from this folder.

#ifndef HYDRA_STAGETOUR_STEAM_FOLDER_H
#define HYDRA_STAGETOUR_STEAM_FOLDER_H

#include <string>

namespace hydra::stagetour {

// What steam_folder found: Steam's folder, or why there is none.
struct SteamFolderSearch {
    // Steam's folder, UTF-8, exactly as Steam wrote it. Empty when it was
    // not found.
    std::string folder;
    // Why it was not found, in words a person can act on, naming the
    // registry value that was missing. Empty when it was found.
    std::string reason;

    bool found() const { return !folder.empty(); }
};

// Steam's folder: the SteamPath value under HKEY_CURRENT_USER\Software\Valve\Steam.
// There is no fallback folder: when Steam recorded none, the answer is "not
// found" and the reason.
SteamFolderSearch steam_folder();

// steam_folder, reading SteamPath under HKEY_CURRENT_USER\<subkey> instead,
// so a test can read a value it wrote under a scratch key.
SteamFolderSearch steam_folder_under(const std::wstring& subkey);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_STEAM_FOLDER_H
