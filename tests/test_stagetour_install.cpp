// Tests for stagetour/install.{h,cpp}: finding the Stage Tour install from a
// Steam folder. Each test writes its own made-up Steam folder tree in a scratch
// folder, laid out the way Steam lays out a real one: a library list in the
// Steam folder, and each library's own steamapps folder holding its app
// manifests and its games. No file here holds Stage Tour data.

#include "doctest.h"

#include <filesystem>
#include <string>

#include "audio_chart_fixtures.h"  // write_text_file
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
        audiochart::write_text_file(join_folder(steamapps(steam), "libraryfolders.vdf"),
            "\"libraryfolders\"\n{\n"
            "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + escaped(steam) + "\"\n"
            "\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
            "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + escaped(second_library) + "\"\n"
            "\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
            "}\n");
    }

    // Stage Tour installed in `library`: its app manifest, naming
    // kInstallDirName as its install folder, and that folder. Returns the
    // install folder's path.
    std::string install_game(const std::string& library) const {
        write_manifest(library, "\t\"installdir\"\t\t\"" + kInstallDirName + "\"\n"
                                "\t\"buildid\"\t\t\"27266962\"\n");
        const std::string folder = join_folder(join_folder(steamapps(library), "common"), kInstallDirName);
        make_dir(folder);
        return folder;
    }

    // Stage Tour's app manifest in `library`, holding its app id and then
    // `more_fields`. Returns the manifest's path.
    std::string write_manifest(const std::string& library, const std::string& more_fields) const {
        const std::string manifest = join_folder(steamapps(library), manifest_name());
        audiochart::write_text_file(manifest,
            "\"AppState\"\n{\n"
            "\t\"appid\"\t\t\"" + std::string(kStageTourAppId) + "\"\n" + more_fields + "}\n");
        return manifest;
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
    const std::string installed = tree.install_game(holder);

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.folder);
    CAPTURE(result.reason);
    CHECK(result.found());
    CHECK(same_folder(result.folder, installed));
    CHECK(result.reason.empty());
}

TEST_CASE("find_install reads the build id the app manifest gives") {
    SteamTree tree("stagetour_install_build_id");
    tree.write_library_list();
    // A manifest laid out as Steam writes one: the build id sits among the
    // app's other fields, after the install folder.
    const std::string build_id = "27266962";
    tree.write_manifest(tree.second_library, "\t\"installdir\"\t\t\"" + kInstallDirName + "\"\n"
                                             "\t\"buildid\"\t\t\"" + build_id + "\"\n");
    make_dir(join_folder(join_folder(steamapps(tree.second_library), "common"), kInstallDirName));

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    REQUIRE(result.found());
    CHECK(result.build_id == build_id);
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

TEST_CASE("find_install reports not found, naming the manifest, when the manifest names no install folder") {
    SteamTree tree("stagetour_install_no_installdir");
    tree.write_library_list();
    const std::string manifest = tree.write_manifest(tree.second_library, "");

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.reason.find(manifest) != std::string::npos);
}

TEST_CASE("find_install reports not found, naming the manifest, when the manifest names no build id") {
    SteamTree tree("stagetour_install_no_buildid");
    tree.write_library_list();
    const std::string manifest =
        tree.write_manifest(tree.second_library, "\t\"installdir\"\t\t\"" + kInstallDirName + "\"\n");
    make_dir(join_folder(join_folder(steamapps(tree.second_library), "common"), kInstallDirName));

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.build_id.empty());
    CHECK(result.reason.find(manifest) != std::string::npos);
    CHECK(result.reason.find("build id") != std::string::npos);
}

TEST_CASE("find_install reports not found, naming the library list, when the folder has none") {
    SteamTree tree("stagetour_install_no_list");
    tree.install_game(tree.steam);

    const InstallSearch result = find_install(tree.steam);
    CAPTURE(result.reason);
    CHECK_FALSE(result.found());
    CHECK(result.folder.empty());
    CHECK(result.reason.find(join_folder(steamapps(tree.steam), "libraryfolders.vdf")) !=
          std::string::npos);
}
