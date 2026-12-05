// Tests for what the build settings in CMakeLists.txt and CMakePresets.json
// leave inside the exes, and for which builds compile in unity batches.

#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

#include "core/winstr.h"  // read_file_text
#include "json.hpp"
#include "source_tree.h"  // sourcetree::root

namespace {

// The CodeView record a linker writes for /DEBUG: "RSDS", the .pdb's GUID and
// age, then the .pdb's path as a NUL-terminated string.
struct CodeViewRsds {
    std::uint32_t signature;
    GUID guid;
    std::uint32_t age;
    char path[1];
};

// The .pdb path this exe's debug directory stores, or "" when it has none.
std::string stored_pdb_path() {
    const auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    const auto* entries = reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(base + dir.VirtualAddress);
    const std::size_t count = dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY);
    for (std::size_t i = 0; i < count; ++i) {
        if (entries[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW || entries[i].AddressOfRawData == 0)
            continue;
        const auto* cv = reinterpret_cast<const CodeViewRsds*>(base + entries[i].AddressOfRawData);
        if (std::memcmp(&cv->signature, "RSDS", 4) == 0) return cv->path;
    }
    return "";
}

}  // namespace

// /PDBALTPATH in CMakeLists.txt makes each Release exe store only its .pdb's
// file name, which a debugger, the ASan symbolizer and the coverage tool look
// for beside the exe. Given as the linker's %_PDB%, the Visual Studio
// generator mangled it to "%%%hydra_tests.pdb%%%" (CMake issue 15865). Debug
// builds keep the full path, and the coverage tool rewrites the name, so
// neither has anything to check.
TEST_CASE("a Release exe stores its .pdb's bare file name") {
#if defined(NDEBUG) && !defined(HYDRA_COVERAGE)
    CHECK(stored_pdb_path() == "hydra_tests.pdb");
#else
    MESSAGE("Debug or coverage build: the stored .pdb name is not the linker's");
#endif
}

namespace {

// The CMAKE_UNITY_BUILD value the configure preset `name` ends up with: its
// own cacheVariables entry, else the first preset it inherits from that has
// one. "" when no preset in the chain sets it, or the preset is missing.
std::string unity_build_of(const nlohmann::json& presets, const std::string& name, int depth = 0) {
    if (depth > 16) return "";  // an inherits loop; CMake refuses one too
    for (const nlohmann::json& p : presets.at("configurePresets")) {
        if (p.value("name", "") != name) continue;
        if (p.contains("cacheVariables") && p["cacheVariables"].contains("CMAKE_UNITY_BUILD")) {
            const nlohmann::json& v = p["cacheVariables"]["CMAKE_UNITY_BUILD"];
            if (v.is_string()) return v.get<std::string>();
            if (v.is_object()) return v.value("value", "");
            return "";
        }
        if (!p.contains("inherits")) return "";
        const nlohmann::json& parents = p["inherits"];
        if (parents.is_string()) return unity_build_of(presets, parents.get<std::string>(), depth + 1);
        for (const nlohmann::json& parent : parents) {
            const std::string got = unity_build_of(presets, parent.get<std::string>(), depth + 1);
            if (!got.empty()) return got;
        }
        return "";
    }
    return "";
}

}  // namespace

// Everyday builds compile in unity batches and the installer's build (ship)
// file by file, the user's answer in the coverage build speed plan. The
// presets are the one switch, so CMakeLists.txt never names it.
TEST_CASE("unity batches: every preset but ship, and never from CMakeLists.txt") {
    const nlohmann::json presets = nlohmann::json::parse(
        hydra::read_file_text((sourcetree::root() / "CMakePresets.json").u8string()));
    const nlohmann::json& configure = presets.at("configurePresets");
    REQUIRE_FALSE(configure.empty());
    bool saw_ship = false, saw_default = false, saw_vs2022 = false;
    for (const nlohmann::json& p : configure) {
        const std::string name = p.at("name").get<std::string>();
        saw_ship = saw_ship || name == "ship";
        saw_default = saw_default || name == "default";
        saw_vs2022 = saw_vs2022 || name == "vs2022";
        CAPTURE(name);
        CHECK(unity_build_of(presets, name) == (name == "ship" ? "OFF" : "ON"));
    }
    CHECK(saw_ship);
    CHECK(saw_default);
    CHECK(saw_vs2022);

    const std::string cmake = hydra::read_file_text((sourcetree::root() / "CMakeLists.txt").u8string());
    CHECK(cmake.find("CMAKE_UNITY_BUILD") == std::string::npos);
}
