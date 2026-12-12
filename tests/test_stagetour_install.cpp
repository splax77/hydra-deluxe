// Tests for stagetour/install.{h,cpp}: finding the Stage Tour install from a
// Steam folder. Each test writes its own made-up Steam folder tree in a scratch
// folder, laid out the way Steam lays out a real one: a library list in the
// Steam folder, and each library's own steamapps folder holding its app
// manifests and its games. No file here holds Stage Tour data.

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "stagetour/install.h"
#include "temp_util.h"

using namespace hydra;
using namespace hydra::stagetour;

namespace {

// The install folder name the test's app manifest gives. Any name works; this
// one is used nowhere else, so a found folder carrying it came from the
// manifest.
const std::string kInstallDirName = "Folder Named By The Manifest";

void put(const std::string& path, const std::string& text) {
    testtemp::write_bytes(path, std::vector<uint8_t>(text.begin(), text.end()));
}

void make_dir(const std::string& path) { std::filesystem::create_directories(os_path(path)); }

std::string steamapps(const std::string& library) { return join_folder(library, "steamapps"); }

// The file name Steam gives Stage Tour's app manifest.
std::string manifest_name() { return "appmanifest_" + std::string(kStageTourAppId) + ".acf"; }

// A made-up Steam install in a fresh scratch folder. The Steam folder is the
// first library, as Steam lists it, and a second library sits beside it. Both
// are in Steam's library list, written with each backslash doubled, as Steam
// writes it.
struct SteamTree {
    std::string root;
    std::string steam;
    std::string second_library;

    explicit SteamTree(const std::string& tag)
        : root(testtemp::temp_dir(tag)),
          steam(join_folder(root, "Steam")),
          second_library(join_folder(root, "SteamLibrary")) {
        clear();
        make_dir(steamapps(steam));
        make_dir(steamapps(second_library));
    }
    ~SteamTree() { clear(); }

    SteamTree(const SteamTree&) = delete;
    SteamTree& operator=(const SteamTree&) = delete;

    void write_library_list() const {
        put(join_folder(steamapps(steam), "libraryfolders.vdf"),
            "\"libraryfolders\"\n{\n"
            "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + escaped(steam) + "\"\n"
            "\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
            "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + escaped(second_library) + "\"\n"
            "\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
            "}\n");
    }

    // Stage Tour's app manifest in `library`, naming kInstallDirName as its
    // install folder. The install folder itself is made too when
    // `make_install_folder` is set. Returns the install folder's path.
    std::string install_game(const std::string& library, bool make_install_folder) const {
        put(join_folder(steamapps(library), manifest_name()),
            "\"AppState\"\n{\n"
            "\t\"appid\"\t\t\"" + std::string(kStageTourAppId) + "\"\n"
            "\t\"installdir\"\t\t\"" + kInstallDirName + "\"\n"
            "}\n");
        const std::string folder = join_folder(join_folder(steamapps(library), "common"), kInstallDirName);
        if (make_install_folder) make_dir(folder);
        return folder;
    }

private:
    static std::string escaped(const std::string& path) { return replace_all(path, "\\", "\\\\"); }
    void clear() const { testtemp::remove_dir(root); }
};

}  // namespace

TEST_CASE("find_install returns the install folder in the library that holds the app manifest") {
    SteamTree tree("stagetour_install_found");
    tree.write_library_list();

    // The manifest sits in one library or the other; the finder follows it
    // there either way.
    std::string holder;
    SUBCASE("the second library holds the game") { holder = tree.second_library; }
    SUBCASE("the Steam folder's own library holds the game") { holder = tree.steam; }
    CAPTURE(holder);
    const std::string installed = tree.install_game(holder, true);

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.folder);
    CAPTURE(result.reason);
    CHECK(result.found());
    CHECK(same_folder(result.folder, installed));
    CHECK(result.reason.empty());
}

TEST_CASE("find_install reports not found, naming the app manifest, when no library holds it") {
    SteamTree tree("stagetour_install_no_manifest");
    tree.write_library_list();

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.reason.find(manifest_name()) != std::string::npos);
}

TEST_CASE("find_install reports not found, naming the manifest, when its install folder is missing") {
    SteamTree tree("stagetour_install_no_folder");
    tree.write_library_list();
    tree.install_game(tree.second_library, false);

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.reason.find(join_folder(steamapps(tree.second_library), manifest_name())) !=
          std::string::npos);
}

TEST_CASE("find_install reports not found, naming the library list, when the folder has none") {
    SteamTree tree("stagetour_install_no_list");
    tree.install_game(tree.steam, true);

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.reason.find(join_folder(steamapps(tree.steam), "libraryfolders.vdf")) !=
          std::string::npos);
}
