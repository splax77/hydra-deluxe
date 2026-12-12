// Tests for stagetour::find_user_install given a folder the user chose
// (stagetour/song_file.h): the folder is the install when it holds the game's
// files, its build id comes from Steam's app manifest when the folder sits in
// a Steam library, and from GameAssembly.dll otherwise. Each test writes its
// own made-up folders in scratch; no file here holds Stage Tour data.

#include "doctest.h"

#include <filesystem>
#include <initializer_list>
#include <string>

#include "audio_chart_fixtures.h"  // write_text_file
#include "core/winstr.h"           // join_folder, os_path
#include "stagetour/install.h"     // kStageTourAppId
#include "stagetour/song_file.h"   // find_user_install, install_files
#include "stagetour_install_folder.h"
#include "temp_util.h"

using namespace hydra;
using namespace hydra::stagetour;

namespace {

// A scratch folder for one test, empty at the start and removed at the end.
struct Scratch {
    std::string path;
    explicit Scratch(const std::string& tag) : path(testtemp::temp_dir(tag)) {
        testtemp::remove_dir(path);
        std::filesystem::create_directories(os_path(path));
    }
    ~Scratch() { testtemp::remove_dir(path); }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
};

using stfolder::write_game_assembly;
using stfolder::write_placeholder_install;

// Stage Tour's app manifest in the Steam library `library`, naming
// `installdir` and `build_id`.
void write_manifest(const std::string& library, const std::string& installdir, const std::string& build_id) {
    const std::string app_id(kStageTourAppId);
    audiochart::write_text_file(
        join_folder(join_folder(library, "steamapps"), "appmanifest_" + app_id + ".acf"),
        "\"AppState\"\n{\n"
        "\t\"appid\"\t\t\"" + app_id + "\"\n"
        "\t\"installdir\"\t\t\"" + installdir + "\"\n"
        "\t\"buildid\"\t\t\"" + build_id + "\"\n"
        "}\n");
}

// `name`'s install folder inside the Steam library `library`.
std::string library_install(const std::string& library, const std::string& name) {
    return join_folder(join_folder(join_folder(library, "steamapps"), "common"), name);
}

}  // namespace

TEST_CASE("chosen folder: an install inside a Steam library takes the build id of that library's manifest") {
    const Scratch scratch("st_chosen_in_library");
    const std::string library = join_folder(scratch.path, "SecondLibrary");
    const std::string folder = library_install(library, "STAGE TOUR");
    write_placeholder_install(folder);
    write_manifest(library, "STAGE TOUR", "424242");

    const InstallSearch found = find_user_install(folder);
    REQUIRE(found.found());
    CHECK(found.reason.empty());
    CHECK(found.folder == folder);
    CHECK(found.build_id == "424242");
    // A trailing separator names the same folder.
    CHECK(find_user_install(folder + "\\").build_id == "424242");
}

TEST_CASE("chosen folder: a manifest that names another folder is not this folder's") {
    const Scratch scratch("st_chosen_other_manifest");
    const std::string library = join_folder(scratch.path, "SteamLibrary");
    const std::string folder = library_install(library, "Copied Stage Tour");
    write_placeholder_install(folder);
    write_manifest(library, "STAGE TOUR", "424242");

    const InstallSearch found = find_user_install(folder);
    REQUIRE(found.found());
    CHECK(found.build_id != "424242");
    CHECK(found.build_id == find_user_install(folder).build_id);
}

TEST_CASE("chosen folder: an install outside any Steam library takes its build id from GameAssembly.dll") {
    const Scratch scratch("st_chosen_outside");
    const std::string folder = join_folder(join_folder(scratch.path, "Games"), "Stage Tour");
    write_placeholder_install(folder);

    const InstallSearch first = find_user_install(folder);
    REQUIRE(first.found());
    CHECK(first.reason.empty());
    CHECK(first.folder == folder);
    CHECK_FALSE(first.build_id.empty());
    // Nothing changed: the same build id, so stored results stay current.
    CHECK(find_user_install(folder).build_id == first.build_id);

    // An update rewrites the game's code: the build id changes, so stored
    // results go Stale.
    write_game_assembly(folder, "the second build, a different size");
    const InstallSearch updated = find_user_install(folder);
    REQUIRE(updated.found());
    CHECK(updated.build_id != first.build_id);
}

TEST_CASE("chosen folder: a folder that is not an install says why") {
    const Scratch scratch("st_chosen_not_install");

    SUBCASE("the folder is not there") {
        const std::string folder = join_folder(scratch.path, "Nowhere");
        const InstallSearch search = find_user_install(folder);
        CHECK_FALSE(search.found());
        CHECK(search.build_id.empty());
        CHECK(search.reason.find(folder) != std::string::npos);
    }
    SUBCASE("the folder holds none of the game's files") {
        const std::string folder = join_folder(scratch.path, "Empty");
        std::filesystem::create_directories(os_path(folder));
        const InstallSearch search = find_user_install(folder);
        CHECK_FALSE(search.found());
        CHECK(search.reason.find(install_files(folder).data_folder) != std::string::npos);
    }
    SUBCASE("one of the game's files is missing") {
        const std::string folder = join_folder(scratch.path, "NoPackage");
        write_placeholder_install(folder);
        std::filesystem::remove(os_path(install_files(folder).package));
        const InstallSearch search = find_user_install(folder);
        CHECK_FALSE(search.found());
        CHECK(search.reason.find(install_files(folder).package) != std::string::npos);
    }
    SUBCASE("outside a Steam library, GameAssembly.dll is missing") {
        const std::string folder = join_folder(scratch.path, "NoAssembly");
        write_placeholder_install(folder);
        std::filesystem::remove(os_path(join_folder(folder, "GameAssembly.dll")));
        const InstallSearch search = find_user_install(folder);
        CHECK_FALSE(search.found());
        CHECK(search.reason.find("GameAssembly.dll") != std::string::npos);
    }
}
