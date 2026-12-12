// Reading one text value from the Windows registry. The one place Hydra reads
// the registry: Hydra's own install check (app/config.cpp) and Steam's folder
// for Stage Tour (stagetour/steam_folder.cpp) both ask here.

#ifndef HYDRA_CORE_REGISTRY_H
#define HYDRA_CORE_REGISTRY_H

#include <optional>
#include <string>

namespace hydra {

// The registry hive a key sits under. Named here so this header needs no
// windows.h.
enum class RegistryRoot { LocalMachine, CurrentUser };

// Which view of the registry a key is opened in. Default is the view of the
// running exe; Wide64 is the 64-bit view (KEY_WOW64_64KEY), where a 64-bit
// installer writes its keys.
enum class RegistryView { Default, Wide64 };

// The text of the plain string value (REG_SZ) `value_name` under
// `root\subkey`, as Windows stores it. Nothing when the key or the value is
// missing, the value is of another type, or it is empty.
std::optional<std::wstring> read_registry_text(RegistryRoot root, const std::wstring& subkey,
                                               const std::wstring& value_name,
                                               RegistryView view = RegistryView::Default);

}  // namespace hydra

#endif  // HYDRA_CORE_REGISTRY_H
