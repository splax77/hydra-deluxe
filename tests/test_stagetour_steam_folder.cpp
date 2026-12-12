// Steam's folder, read from the registry (stagetour/steam_folder.h), and the
// shared registry reader under it (core/registry.h). A test cannot read the
// user's own Steam value, so each case writes its own value under a scratch
// key in HKEY_CURRENT_USER and deletes the key afterwards.
#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <optional>
#include <string>

#include "core/registry.h"
#include "core/winstr.h"
#include "stagetour/steam_folder.h"

namespace {

// A scratch key under HKEY_CURRENT_USER, named for this process so two runs
// never share one, deleted with everything under it when the scope ends.
struct ScratchKey {
    std::wstring subkey = L"Software\\HydraTests\\steam_folder_" + std::to_wstring(GetCurrentProcessId());
    HKEY key = nullptr;

    ScratchKey() {
        RegDeleteTreeW(HKEY_CURRENT_USER, subkey.c_str());
        REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key,
                                nullptr) == ERROR_SUCCESS);
    }
    ~ScratchKey() {
        if (key) RegCloseKey(key);
        RegDeleteTreeW(HKEY_CURRENT_USER, subkey.c_str());
        // The shared parent key goes too once nothing is under it. RegDeleteKeyW
        // refuses a key that still has subkeys, so another run's key stays.
        RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\HydraTests");
    }
    ScratchKey(const ScratchKey&) = delete;
    ScratchKey& operator=(const ScratchKey&) = delete;

    void set_text(const wchar_t* name, const std::wstring& text) const {
        const DWORD bytes = static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t));
        REQUIRE(RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(text.c_str()), bytes) ==
                ERROR_SUCCESS);
    }
    void set_number(const wchar_t* name, DWORD number) const {
        REQUIRE(RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&number),
                               sizeof(number)) == ERROR_SUCCESS);
    }
};

}  // namespace

TEST_CASE("steam folder: Steam's SteamPath value comes back as UTF-8, as Steam wrote it") {
    const ScratchKey scratch;
    // Steam's own form on this machine is forward slashes in lower case; the
    // non-ASCII letter checks the UTF-8 conversion.
    const std::wstring written = L"c:/program files (x86)/st\u00e9am";
    scratch.set_text(L"SteamPath", written);

    const hydra::stagetour::SteamFolderSearch found = hydra::stagetour::steam_folder_under(scratch.subkey);
    CHECK(found.found());
    CHECK(found.folder == hydra::wide_to_utf8(written));
    CHECK(found.reason.empty());
}

TEST_CASE("steam folder: no SteamPath value is not found, with the reason") {
    const ScratchKey scratch;
    scratch.set_text(L"SomethingElse", L"c:/elsewhere");

    const hydra::stagetour::SteamFolderSearch missing = hydra::stagetour::steam_folder_under(scratch.subkey);
    CHECK(!missing.found());
    CHECK(missing.folder.empty());
    // The reason names the value and the key it looked under.
    CHECK(missing.reason.find("SteamPath") != std::string::npos);
    CHECK(missing.reason.find(hydra::wide_to_utf8(scratch.subkey)) != std::string::npos);
}

TEST_CASE("steam folder: a key that does not exist is not found") {
    std::wstring subkey;
    {
        const ScratchKey scratch;
        subkey = scratch.subkey;
    }  // deleted here
    CHECK(!hydra::stagetour::steam_folder_under(subkey).found());
}

TEST_CASE("registry: only plain text that is not empty is read") {
    const ScratchKey scratch;
    scratch.set_text(L"Text", L"c:/a folder");
    scratch.set_text(L"Empty", L"");
    scratch.set_number(L"Number", 7);

    const auto read = [&](const wchar_t* name) {
        return hydra::read_registry_text(hydra::RegistryRoot::CurrentUser, scratch.subkey, name);
    };
    CHECK(read(L"Text") == std::optional<std::wstring>(L"c:/a folder"));
    CHECK(!read(L"Empty"));
    CHECK(!read(L"Number"));
    CHECK(!read(L"Missing"));
}
