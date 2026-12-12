// AppState's two modes (ui/app_state.h, "the two modes"): Hydra opens in the
// mode used last, which hydra_ui.ini keeps, a first start opens in Clone
// Hero, Stage Tour opens with no store when no install is found, and Stage
// Tour starts no dmleaderboards comparison. A chosen Stage Tour folder opens
// its store, and a Stage Tour store that fails to open goes back to Clone
// Hero. Each test writes its own made-up Steam folder or install folder for
// the install search to read; no file here holds Stage Tour data.

#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>

#include "app/config.h"
#include "audio_chart_fixtures.h"  // write_text_file
#include "core/strutil.h"          // replace_all
#include "core/winstr.h"           // join_folder, os_path
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "stagetour/install.h"    // find_install, kStageTourAppId
#include "stagetour/song_file.h"  // find_user_install, install_files
#include "temp_util.h"
#include "testdata_dirs.h"  // resource_root
#include "ui/app_shell.h"
#include "ui/app_state.h"

using hydra::app::GameMode;
using hydra::ui::AppState;

namespace {

// Puts the open mode and the remembered one back to Clone Hero, as a fresh
// process has them, however the test ends: both are process-wide, and the
// next test's AppState opens in the remembered one. Declare it first, so it
// runs after the ImGui context and the app have gone.
struct CloneHeroAfter {
    ~CloneHeroAfter() {
        hydra::app::set_game_mode(GameMode::CloneHero);
        hydra::ui::remember_game_mode(GameMode::CloneHero);
    }
};

// A scratch folder for one test, empty at the start and removed at the end.
struct ScratchFolder {
    std::string path;
    explicit ScratchFolder(const std::string& tag) : path(testtemp::temp_dir(tag)) {
        testtemp::remove_dir(path);
        std::filesystem::create_directories(hydra::os_path(path));
    }
    ~ScratchFolder() { testtemp::remove_dir(path); }
    ScratchFolder(const ScratchFolder&) = delete;
    ScratchFolder& operator=(const ScratchFolder&) = delete;
};

// A made-up Steam folder inside `root`, laid out the way Steam lays one out:
// its library list names the Steam folder itself as the one library, whose
// steamapps folder holds Stage Tour's app manifest (with `build_id`) and the
// install folder the manifest names. Returns the Steam folder.
std::string write_steam_with_stage_tour(const std::string& root, const std::string& build_id) {
    const std::string steam = hydra::join_folder(root, "Steam");
    const std::string apps = hydra::join_folder(steam, "steamapps");
    std::filesystem::create_directories(
        hydra::os_path(hydra::join_folder(hydra::join_folder(apps, "common"), "STAGE TOUR")));
    audiochart::write_text_file(
        hydra::join_folder(apps, "libraryfolders.vdf"),
        "\"libraryfolders\"\n{\n"
        "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + hydra::replace_all(steam, "\\", "\\\\") + "\"\n"
        "\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
        "}\n");
    const std::string app_id(hydra::stagetour::kStageTourAppId);
    audiochart::write_text_file(
        hydra::join_folder(apps, "appmanifest_" + app_id + ".acf"),
        "\"AppState\"\n{\n"
        "\t\"appid\"\t\t\"" + app_id + "\"\n"
        "\t\"installdir\"\t\t\"STAGE TOUR\"\n"
        "\t\"buildid\"\t\t\"" + build_id + "\"\n"
        "}\n");
    return steam;
}

// ImGui set up on the hydra_ui.ini at `ini_file`, as Hydra.exe sets it up
// before it builds its AppState (install_placement_handler reads the
// [Hydra] sections). Shutting down writes the file, as Hydra's exit does.
struct ImGuiOnUiIni {
    explicit ImGuiOnUiIni(const std::string& ini_file) {
        hydra::ui::ImGuiSetupOptions opts;
        opts.dpi_scale = 1.0f;
        opts.ini_file = ini_file;
        opts.resource_dir = corpus::resource_root();
        opts.before_ini_load = hydra::ui::install_placement_handler;
        hydra::ui::setup_imgui(opts);
    }
    ~ImGuiOnUiIni() { hydra::ui::shutdown_imgui(); }
    ImGuiOnUiIni(const ImGuiOnUiIni&) = delete;
    ImGuiOnUiIni& operator=(const ImGuiOnUiIni&) = delete;
};

// The paths one test's app reads and writes: Clone Hero's settings, database
// and rules file (ScratchPaths), and Stage Tour's settings and database,
// all in scratch.
struct ModePaths {
    ScratchFolder folder;
    ScratchPaths clone_hero;
    ScopedPathOverrides stage_tour;
    explicit ModePaths(const std::string& tag)
        : folder(tag),
          clone_hero(tag),
          stage_tour([this](hydra::app::PathOverrides& o) {
              o.stagetour_db_path = hydra::join_folder(folder.path, "hydra_stagetour.db");
              o.stagetour_ini_path = hydra::join_folder(folder.path, "hydra_stagetour_settings.ini");
          }) {}
};

// A hydra_ui.ini as a Clone Hero Hydra that has run before leaves it: its
// [Hydra][Layout] section in format_layout's text. ImGui's shutdown writes
// the file only once it was read from disk, so the test starts from one.
std::string write_clone_hero_ui_ini(const std::string& folder) {
    const std::string ini = hydra::join_folder(folder, "hydra_ui.ini");
    std::ofstream f(hydra::os_path(ini));
    f << "[Hydra][Layout]\n" << hydra::ui::format_layout(hydra::ui::Layout{}) << "\n";
    return ini;
}

}  // namespace

TEST_CASE("app mode: a first start opens in Clone Hero, and a restart opens in the mode used last") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_restart");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    const std::string ui_ini = write_clone_hero_ui_ini(paths.folder.path);

    {
        const ImGuiOnUiIni imgui(ui_ini);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK(app.game_mode() == GameMode::CloneHero);
        CHECK(hydra::app::game_mode() == GameMode::CloneHero);

        REQUIRE(app.set_game_mode(GameMode::StageTour));
        app.tick(0.0);
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK_FALSE(app.mode_switch_pending());
        CHECK(app.game_mode() == GameMode::StageTour);
        CHECK(hydra::app::game_mode() == GameMode::StageTour);
        // The store that opened is Stage Tour's own file.
        CHECK(std::filesystem::exists(hydra::os_path(hydra::app::db_path(GameMode::StageTour))));
    }  // the app closes, then ImGui's shutdown writes hydra_ui.ini

    // A new process opens with the open mode at its default.
    hydra::app::set_game_mode(GameMode::CloneHero);
    {
        const ImGuiOnUiIni imgui(ui_ini);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK(app.game_mode() == GameMode::StageTour);
        CHECK(hydra::app::game_mode() == GameMode::StageTour);

        // Back to Clone Hero, which the next start then opens in.
        REQUIRE(app.set_game_mode(GameMode::CloneHero));
        app.tick(0.0);
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK(app.game_mode() == GameMode::CloneHero);
    }

    hydra::app::set_game_mode(GameMode::CloneHero);
    {
        const ImGuiOnUiIni imgui(ui_ini);
        AppState app;
        app.wait_store_open();
        CHECK(app.game_mode() == GameMode::CloneHero);
    }
}

namespace {

// A Steam folder with no library list, so the install search finds nothing.
std::string write_steam_without_stage_tour(const std::string& root) {
    const std::string steam = hydra::join_folder(root, "Steam");
    std::filesystem::create_directories(hydra::os_path(steam));
    return steam;
}

// What Stage Tour mode with no install must look like, however it was
// reached: no store, an empty library, the search's own reason, and scans and
// analyses refused with that reason.
void check_stage_tour_without_install(AppState& app, const hydra::stagetour::InstallSearch& search,
                                      const std::string& stage_tour_db) {
    CHECK(app.game_mode() == GameMode::StageTour);
    CHECK(hydra::app::game_mode() == GameMode::StageTour);
    CHECK_FALSE(app.mode_switch_pending());
    CHECK(app.stage_tour_without_install());
    CHECK(app.main_window_ready());
    CHECK_FALSE(app.store_ready());
    CHECK(app.store_open_job == nullptr);
    CHECK_FALSE(app.store_open_failed());
    CHECK(app.library.rows().empty());
    CHECK_FALSE(app.stage_tour_install().found());
    CHECK(app.stage_tour_install().reason == search.reason);
    // No store file was made: a store opens only for an install's build id.
    CHECK_FALSE(std::filesystem::exists(hydra::os_path(stage_tour_db)));

    CHECK_FALSE(app.can_scan());
    CHECK_FALSE(app.can_analyze());
    app.dismiss_status();
    app.start_scan();
    CHECK(app.scan_job == nullptr);
    CHECK(app.status_is_problem);
    CHECK(app.status_message == search.reason);
    app.dismiss_status();
    app.start_batch(false);
    CHECK(app.batch_job == nullptr);
    CHECK_FALSE(app.batch_confirm_pending);
    CHECK(app.status_is_problem);
    CHECK(app.status_message == search.reason);
    // Reads of the absent store answer nothing.
    app.reload_library();
    app.refresh_library_summaries();
    CHECK(app.library_matches().empty());
    CHECK(app.library.rows().empty());
}

}  // namespace

TEST_CASE("app mode: with no Stage Tour install the switch goes through and the mode holds no store") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_no_install");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    const hydra::stagetour::InstallSearch search = hydra::stagetour::find_install(steam);
    REQUIRE_FALSE(search.found());

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    check_stage_tour_without_install(app, search,
                                     hydra::join_folder(paths.folder.path, "hydra_stagetour.db"));

    // The mode can be left again: back to Clone Hero, whose store opens.
    CHECK(app.can_switch_mode());
    REQUIRE(app.set_game_mode(GameMode::CloneHero));
    app.tick(0.0);
    app.wait_store_open();
    CHECK(app.game_mode() == GameMode::CloneHero);
    CHECK(app.store_ready());
    CHECK_FALSE(app.stage_tour_without_install());
}

TEST_CASE("app mode: a start whose saved mode is Stage Tour opens in it with no install found") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_start_no_install");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    const hydra::stagetour::InstallSearch search = hydra::stagetour::find_install(steam);
    REQUIRE_FALSE(search.found());
    const std::string ui_ini = hydra::join_folder(paths.folder.path, "hydra_ui.ini");
    {
        std::ofstream f(hydra::os_path(ui_ini));
        f << "[Hydra][Layout]\n" << hydra::ui::format_layout(hydra::ui::Layout{})
          << "GameMode=StageTour\n\n";
    }

    const ImGuiOnUiIni imgui(ui_ini);
    AppState app;
    check_stage_tour_without_install(app, search,
                                     hydra::join_folder(paths.folder.path, "hydra_stagetour.db"));
}

TEST_CASE("app mode: a Clone Hero session leaves no mode line in hydra_ui.ini") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_ini_clone_hero");
    const std::string ui_ini = write_clone_hero_ui_ini(paths.folder.path);
    {
        const ImGuiOnUiIni imgui(ui_ini);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
    }
    std::ifstream in(hydra::os_path(ui_ini));
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK_FALSE(text.empty());
    CHECK(text.find("GameMode") == std::string::npos);
}

TEST_CASE("app mode: Stage Tour starts no dmleaderboards comparison") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_no_dm");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::StageTour);

    CHECK_FALSE(app.dm_comparison_offered());
    app.start_dm_report("123", "Someone");
    CHECK(app.dm_report_job == nullptr);
    CHECK_FALSE(app.dm_report.window_open);
    app.request_dm_report();
    CHECK(app.dm_report_job == nullptr);
}

namespace {

// An install folder outside any Steam library, at `folder`: every file
// stagetour::install_files names, plus GameAssembly.dll, which its build id
// is read from. The files hold placeholder text.
void write_install_outside_steam(const std::string& folder) {
    const hydra::stagetour::InstallFiles files = hydra::stagetour::install_files(folder);
    std::filesystem::create_directories(hydra::os_path(files.data_folder));
    for (const std::string& file : {files.package, files.decryptor_dll, files.fmod_dll}) {
        std::filesystem::create_directories(hydra::os_path(file).parent_path());
        audiochart::write_text_file(file, "placeholder");
    }
    audiochart::write_text_file(hydra::join_folder(folder, "GameAssembly.dll"), "placeholder");
}

}  // namespace

TEST_CASE("app mode: choosing a Stage Tour folder saves it and opens the store for the install in it") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_choose_folder");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    REQUIRE(app.stage_tour_without_install());

    // A folder that is not an install: refused with the search's reason, and
    // the mode still holds no store.
    const std::string not_install = hydra::join_folder(paths.folder.path, "Not An Install");
    std::filesystem::create_directories(hydra::os_path(not_install));
    CHECK_FALSE(app.choose_stage_tour_folder(not_install));
    app.wait_store_open();
    CHECK(app.stage_tour_without_install());
    CHECK(app.stage_tour_install().reason == hydra::stagetour::find_user_install(not_install).reason);

    // A real install: found, saved in the Stage Tour settings, and its store
    // opens for the install's build id.
    const std::string folder = hydra::join_folder(paths.folder.path, "Stage Tour Copy");
    write_install_outside_steam(folder);
    const hydra::stagetour::InstallSearch search = hydra::stagetour::find_user_install(folder);
    REQUIRE(search.found());
    CHECK(app.choose_stage_tour_folder(folder));
    app.wait_store_open();
    CHECK(app.store_ready());
    CHECK_FALSE(app.stage_tour_without_install());
    CHECK(app.game_mode() == GameMode::StageTour);
    CHECK(app.stage_tour_install().folder == folder);
    CHECK(app.stage_tour_install().build_id == search.build_id);
    CHECK(app.settings.stage_tour_folder == folder);
    CHECK(hydra::app::Settings::load_file(hydra::app::ini_path(GameMode::StageTour), GameMode::StageTour)
              .stage_tour_folder == folder);

    // Searching again finds the same install, which keeps its open store.
    const hydra::store::RecordStore* open_store = app.store.get();
    app.search_stage_tour_install_again();
    CHECK(app.store.get() == open_store);
    CHECK(app.stage_tour_install().folder == folder);

    // Back in Clone Hero the call is refused and saves nothing.
    REQUIRE(app.set_game_mode(GameMode::CloneHero));
    app.tick(0.0);
    app.wait_store_open();
    CHECK_FALSE(app.choose_stage_tour_folder(not_install));
    CHECK(hydra::app::Settings::load_file(hydra::app::ini_path(GameMode::StageTour), GameMode::StageTour)
              .stage_tour_folder == folder);
}

namespace {

// What the app must look like once a Stage Tour store failed to open: back in
// Clone Hero, which it remembers, with Clone Hero's store open, Hydra not
// closing, and the failure waiting to be shown once.
void check_back_in_clone_hero(AppState& app) {
    CHECK(app.game_mode() == GameMode::CloneHero);
    CHECK(hydra::app::game_mode() == GameMode::CloneHero);
    CHECK(hydra::ui::saved_game_mode() == GameMode::CloneHero);
    CHECK_FALSE(app.mode_switch_pending());
    CHECK(app.store_ready());
    CHECK_FALSE(app.store_open_failed());
    CHECK(app.stage_tour_open_error() != nullptr);
    app.stage_tour_open_error_shown();
    CHECK(app.stage_tour_open_error() == nullptr);
}

}  // namespace

TEST_CASE("app mode: a Stage Tour store that fails to open goes back to Clone Hero") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_stage_tour_open_fails");
    // Stage Tour's database in a folder that does not exist, so its open fails.
    const ScopedPathOverrides unopenable([&](hydra::app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(hydra::join_folder(paths.folder.path, "missing"),
                                                 "hydra_stagetour.db");
    });
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    SUBCASE("after a switch") {
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        REQUIRE(app.set_game_mode(GameMode::StageTour));
        app.tick(0.0);
        app.wait_store_open();
        check_back_in_clone_hero(app);
    }
    SUBCASE("at a start whose saved mode is Stage Tour") {
        const std::string ui_ini = hydra::join_folder(paths.folder.path, "hydra_ui.ini");
        {
            std::ofstream f(hydra::os_path(ui_ini));
            f << "[Hydra][Layout]\n" << hydra::ui::format_layout(hydra::ui::Layout{})
              << "GameMode=StageTour\n\n";
        }
        const ImGuiOnUiIni imgui(ui_ini);
        AppState app;
        app.wait_store_open();
        check_back_in_clone_hero(app);
    }
}

TEST_CASE("app mode: a Clone Hero store that fails to open still closes Hydra") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_clone_hero_open_fails");
    const ScopedPathOverrides unopenable([&](hydra::app::PathOverrides& o) {
        o.db_path = hydra::join_folder(hydra::join_folder(paths.folder.path, "missing"), "hydra.db");
    });

    AppState app;
    app.wait_store_open();
    CHECK(app.game_mode() == GameMode::CloneHero);
    CHECK(app.store_open_failed());
    CHECK(app.stage_tour_open_error() == nullptr);
    CHECK_FALSE(app.store_ready());
}
