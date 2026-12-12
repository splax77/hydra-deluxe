#include "stagetour/steam_folder.h"

#include <optional>

#include "core/registry.h"
#include "core/winstr.h"

namespace hydra::stagetour {

namespace {

// Where Steam records its own folder.
constexpr const wchar_t* kSteamKey = L"Software\\Valve\\Steam";
constexpr const wchar_t* kSteamPathValue = L"SteamPath";

}  // namespace

SteamFolderSearch steam_folder() { return steam_folder_under(kSteamKey); }

SteamFolderSearch steam_folder_under(const std::wstring& subkey) {
    SteamFolderSearch out;
    const std::optional<std::wstring> value =
        read_registry_text(RegistryRoot::CurrentUser, subkey, kSteamPathValue);
    if (value) {
        out.folder = wide_to_utf8(*value);
    } else {
        out.reason = "Steam's folder is not in the registry: HKEY_CURRENT_USER\\" +
                     wide_to_utf8(subkey) + " has no " + wide_to_utf8(kSteamPathValue) +
                     " text. Check that Steam is installed.";
    }
    return out;
}

}  // namespace hydra::stagetour
