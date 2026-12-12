// Finding the user's own Stage Tour install from their Steam folder. Hydra
// ships no Stage Tour data; it reads the game's files where Steam put them
// (docs/stage-tour/README.md, "How Hydra will get the songs").

#ifndef HYDRA_STAGETOUR_INSTALL_H
#define HYDRA_STAGETOUR_INSTALL_H

#include <string>
#include <string_view>
#include <utility>

namespace hydra::stagetour {

// Stage Tour's Steam app id. Steam names the game's app manifest after it.
inline constexpr std::string_view kStageTourAppId = "4452700";

// What found an install: Steam's library list (find_install), or a folder the
// user chose (find_user_install with a chosen folder), whichever way that
// folder's build id was read.
enum class InstallSource { SteamLibrary, ChosenFolder };

// What find_install found: the game's install folder, or why there is none.
struct InstallSearch {
    // The game's install folder, UTF-8. Empty when it was not found.
    std::string folder;
    // Why it was not found, in words a person can act on, naming the file or
    // folder that was missing or wrong. Empty when it was found.
    std::string reason;
    // The installed build's identity, which a game update changes. From
    // find_install it is the app manifest's buildid, Steam's number for the
    // build, and a manifest with no build id is reported as not found. From
    // find_user_install on a chosen folder outside a Steam library it is a
    // fingerprint of GameAssembly.dll (stagetour/song_file.h). Never empty for
    // an install that was found.
    std::string build_id;
    // What found the install. Read only when found().
    InstallSource found_by = InstallSource::SteamLibrary;

    bool found() const { return !folder.empty(); }

    // The answer for an install not found, saying `why`.
    static InstallSearch not_found(std::string why) {
        InstallSearch none;
        none.reason = std::move(why);
        return none;
    }
};

// Finds Stage Tour in the Steam install at `steam_folder` (UTF-8). It reads
// Steam's library list, finds the listed library whose steamapps folder holds
// the game's app manifest, and returns that library's folder for the install
// folder the manifest names. The first such library in the list's order wins.
// It reads files only and never writes.
InstallSearch find_install(const std::string& steam_folder);

// The build id Steam's app manifest records for the install folder
// `install_folder` (UTF-8), read as find_install reads it. Only a folder that
// sits in a Steam library has one: the folder must be
// <library>\steamapps\common\<name>, that library's steamapps folder must hold
// Stage Tour's app manifest, and the manifest's install folder must be <name>
// (compared ignoring ASCII case). Empty in every other case, and when that
// manifest cannot be read or names no build id. It reads files only.
std::string steam_build_id_for_folder(const std::string& install_folder);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_INSTALL_H
