#include "core/registry.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cwchar>

namespace hydra {

std::optional<std::wstring> read_registry_text(RegistryRoot root, const std::wstring& subkey,
                                               const std::wstring& value_name, RegistryView view) {
    const HKEY hive = root == RegistryRoot::LocalMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    const REGSAM access = KEY_QUERY_VALUE | (view == RegistryView::Wide64 ? KEY_WOW64_64KEY : 0);
    HKEY key = nullptr;
    if (RegOpenKeyExW(hive, subkey.c_str(), 0, access, &key) != ERROR_SUCCESS) return std::nullopt;
    const wchar_t* const name = value_name.c_str();
    DWORD bytes = 0;
    std::wstring value;
    // The first call asks the size, the second reads the text. A value that
    // changed size between the two reads as missing.
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) == ERROR_SUCCESS &&
        bytes >= sizeof(wchar_t)) {
        value.resize(bytes / sizeof(wchar_t));
        if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, value.data(), &bytes) ==
            ERROR_SUCCESS)
            value.resize(wcsnlen(value.c_str(), value.size()));
        else
            value.clear();
    }
    RegCloseKey(key);
    if (value.empty()) return std::nullopt;
    return value;
}

}  // namespace hydra
