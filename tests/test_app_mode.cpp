// AppState's two modes (ui/app_state.h, "the two modes"): Hydra opens in the
// mode used last, which hydra_ui.ini keeps, a first start opens in Clone
// Hero, Stage Tour opens with no store when no install is found, and Stage
// Tour starts no dmleaderboards comparison. A chosen Stage Tour folder opens
// its store, and a Stage Tour store that fails to open goes back to Clone
// Hero. Each test writes its own made-up Steam folder or install folder for
// the install search to read; no file here holds Stage Tour data.

#include "doctest.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/config.h"
#include "app/stagetour_song.h"  // find_stage_tour_install
#include "app/user_messages.h"  // library_scan_blocked_notice, ini_file_tool_text
#include "app_state_fixtures.h"    // seeded_store, kChartCount
#include "audio_chart_fixtures.h"  // write_text_file
#include "core/strutil.h"          // replace_all
#include "core/winstr.h"           // join_folder, os_path
#include "db_file_util.h"          // exec_on_file
#include "doors/background_jobs_door.h"
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "stagetour/install.h"    // find_install, kStageTourAppId
#include "stagetour/song_file.h"  // find_user_install
#include "stagetour_install_folder.h"
#include "temp_util.h"
#include "testdata_dirs.h"  // resource_root
#include "ui/app_shell.h"
#include "ui/app_state.h"
#include "ui/library_parts.h"  // announce_other_library_scan, scan_done_text

namespace detail = hydra::ui::detail;
using hydra::app::GameMode;
using hydra::ui::AppState;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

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
              // These tests find their install through the Steam seam
              // (set_steam_folder_for_test), which only an empty folder
              // override lets through (search_stage_tour_install).
              o.stagetour_install_folder.clear();
          }) {}
};

// Points Stage Tour's database into a folder of `paths` that does not exist,
// so its open fails, for as long as this lives.
struct UnopenableStageTourDb {
    ScopedPathOverrides overrides;
    explicit UnopenableStageTourDb(const ModePaths& paths)
        : overrides([&](hydra::app::PathOverrides& o) {
              o.stagetour_db_path = hydra::join_folder(hydra::join_folder(paths.folder.path, "missing"),
                                                       "hydra_stagetour.db");
          }) {}
};

// Asks the app to switch to `mode`, lets one tick() start the switch's open,
// and waits for that open (AppState::wait_store_open).
void switch_and_wait(AppState& app, GameMode mode) {
    REQUIRE(app.set_game_mode(mode));
    app.tick(0.0);
    app.wait_store_open();
}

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
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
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
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    CHECK(app.status_is_problem());
    CHECK(app.status_message() == search.reason);
    app.dismiss_status();
    app.start_batch(false);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Batch));
    CHECK_FALSE(app.batch_confirm_pending);
    CHECK(app.status_is_problem());
    CHECK(app.status_message() == search.reason);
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

// Each game has its own status line, and the open line is the open game's
// (AppState::status_line). It fails if the two games share one line: Clone
// Hero's problem would then still be the open line on Stage Tour's tab, and
// news written to Stage Tour's line would be on Clone Hero's.
TEST_CASE("app mode: each game keeps its own status line across a switch") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_status_per_game");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    const std::string problem = "Clone Hero's own problem.";
    app.set_problem(problem);

    // Stage Tour's tab: Clone Hero's problem is not the open line, and it
    // stays on Clone Hero's own line.
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    REQUIRE(app.game_mode() == GameMode::StageTour);
    CHECK(app.status_message() != problem);
    CHECK(app.status_line(GameMode::CloneHero).message == problem);
    CHECK(app.status_line(GameMode::CloneHero).is_problem);

    // Home again: the problem is the open line, still a problem.
    REQUIRE(app.set_game_mode(GameMode::CloneHero));
    app.tick(0.0);
    app.wait_store_open();
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    CHECK(app.status_message() == problem);
    CHECK(app.status_is_problem());

    // News on Stage Tour's line leaves Clone Hero's line empty.
    app.dismiss_status();
    const std::string news = "Stage Tour's own news.";
    app.set_status(GameMode::StageTour, news);
    CHECK(app.status_message().empty());
    CHECK_FALSE(app.status_is_problem());
    CHECK(app.status_line(GameMode::StageTour).message == news);
    CHECK_FALSE(app.status_line(GameMode::StageTour).is_problem);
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
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::DmReport));
    CHECK_FALSE(app.dm_report.window_open);
    app.request_dm_report();
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::DmReport));
}

// While a switch from Clone Hero waits, the toolbar still draws the
// comparison's button (dm_comparison_shown), and no route starts one. It
// fails if the button's check follows the wait, or if the wait lets a
// comparison start.
TEST_CASE("app mode: a waiting switch from Clone Hero keeps the comparison's button and starts none") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_dm_waiting_switch");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.dm_comparison_shown());
    REQUIRE(app.dm_comparison_offered());
    // No tick: the switch waits with Clone Hero still the open mode.
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    REQUIRE(app.mode_switch_pending());
    REQUIRE(app.game_mode() == GameMode::CloneHero);

    CHECK(app.dm_comparison_shown());
    CHECK_FALSE(app.dm_comparison_offered());
    app.start_dm_report("123", "Someone");
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::DmReport));
    CHECK_FALSE(app.dm_report.window_open);
}

// The install search reads Steam's library list and, in a test, the
// PathOverrides install folder; never a folder from the settings file. A
// Stage Tour file that still names a real install in an old stage_tour_folder
// line leaves the mode with no install when Steam lists none. If the search
// read that line, the switch would find the install and this would fail.
TEST_CASE("app mode: the Stage Tour install search reads no folder from the settings file") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_no_folder_setting");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    const std::string folder = hydra::join_folder(paths.folder.path, "Stage Tour Copy");
    stfolder::write_placeholder_install(folder);  // outside any Steam library
    const hydra::stagetour::InstallSearch search = hydra::stagetour::find_user_install(folder);
    REQUIRE(search.found());
    {
        std::ofstream ini(hydra::os_path(hydra::app::ini_path(GameMode::StageTour)));
        ini << "stage_tour_folder=" << folder << "\n";
    }

    AppState app;
    app.wait_store_open();
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    app.wait_store_open();
    CHECK(app.settings_error.empty());
    CHECK(app.stage_tour_without_install());
    CHECK(app.stage_tour_install().reason == hydra::stagetour::find_install(steam).reason);

    // The test's install folder is searched in place of Steam's list.
    REQUIRE(app.set_game_mode(GameMode::CloneHero));
    app.tick(0.0);
    app.wait_store_open();
    const ScopedPathOverrides install_override(
        [&](hydra::app::PathOverrides& o) { o.stagetour_install_folder = folder; });
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    app.wait_store_open();
    CHECK(app.store_ready());
    CHECK(app.stage_tour_install().folder == folder);
    CHECK(app.stage_tour_install().build_id == search.build_id);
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
    const UnopenableStageTourDb unopenable(paths);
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

namespace {

// The app keeps no mode of its own: its game_mode() is the process-wide open
// mode. So the two agree, and when the open mode changes, the app's answer
// changes with it; a copy kept by the app would stay behind. Called only
// while no job runs, since a job may read the open mode.
void check_one_mode_holder(const AppState& app, GameMode expected) {
    CHECK(app.game_mode() == expected);
    CHECK(app.game_mode() == hydra::app::game_mode());
    const GameMode other = expected == GameMode::CloneHero ? GameMode::StageTour : GameMode::CloneHero;
    hydra::app::set_game_mode(other);
    CHECK(app.game_mode() == other);
    hydra::app::set_game_mode(expected);
    CHECK(app.game_mode() == hydra::app::game_mode());
}

}  // namespace

TEST_CASE("app mode: the app's mode is the process-wide open mode at every start and switch") {
    const CloneHeroAfter reset;

    SUBCASE("a start in Clone Hero, then a switch each way") {
        ModePaths paths("app_mode_one_holder_switch");
        const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
        const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        check_one_mode_holder(app, GameMode::CloneHero);

        switch_and_wait(app, GameMode::StageTour);
        REQUIRE(app.store_ready());
        check_one_mode_holder(app, GameMode::StageTour);

        switch_and_wait(app, GameMode::CloneHero);
        REQUIRE(app.store_ready());
        check_one_mode_holder(app, GameMode::CloneHero);
    }
    SUBCASE("a start in Stage Tour") {
        ModePaths paths("app_mode_one_holder_start_st");
        const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
        const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        hydra::ui::remember_game_mode(GameMode::StageTour);
        // A new process opens with the open mode at its default.
        hydra::app::set_game_mode(GameMode::CloneHero);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        check_one_mode_holder(app, GameMode::StageTour);
    }
    SUBCASE("a switch to Stage Tour with no install") {
        ModePaths paths("app_mode_one_holder_no_install");
        const std::string steam = write_steam_without_stage_tour(paths.folder.path);
        const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        REQUIRE(app.set_game_mode(GameMode::StageTour));
        app.tick(0.0);
        REQUIRE(app.stage_tour_without_install());
        check_one_mode_holder(app, GameMode::StageTour);
    }
    SUBCASE("a failed Stage Tour open, after a switch and at a start") {
        ModePaths paths("app_mode_one_holder_open_fails");
        const UnopenableStageTourDb unopenable(paths);
        const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
        const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        {
            AppState app;
            app.wait_store_open();
            REQUIRE(app.store_ready());
            switch_and_wait(app, GameMode::StageTour);
            REQUIRE(app.stage_tour_open_error() != nullptr);
            check_one_mode_holder(app, GameMode::CloneHero);
        }
        hydra::ui::remember_game_mode(GameMode::StageTour);
        hydra::app::set_game_mode(GameMode::CloneHero);
        {
            AppState app;
            app.wait_store_open();
            REQUIRE(app.stage_tour_open_error() != nullptr);
            check_one_mode_holder(app, GameMode::CloneHero);
        }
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

// ---- a switch keeps the old mode until the new one is ready ----------------

namespace {

// Holds every store open built while it lives, at the open's first report,
// for as long as hold() is in force; a closing app's cancel lets it go too.
// Declare it before the app: a held job reads it until the app has gone.
struct HeldOpens {
    std::atomic<bool> holding{false};
    ScopedHook gate;
    HeldOpens()
        : gate(hydra::ui::set_store_open_gate_for_test,
               [this](const hydra::ui::StoreOpenProgress&, const std::function<bool()>& cancelled) {
                   testwait::wait_until([&] { return !holding.load() || cancelled(); },
                                        "the test to let the open go on");
               }) {}
    void hold() { holding = true; }
    void release() { holding = false; }
};

// Each library row's chart hash, in the model's order.
std::vector<std::string> row_hashes(const AppState& app) {
    std::vector<std::string> hashes;
    for (const hydra::ui::LibraryRow& row : app.library.rows()) hashes.push_back(row.entry.md5.text());
    return hashes;
}

// What the open mode shows before a switch, to check it is still there.
struct OldMode {
    GameMode mode;
    const hydra::store::RecordStore* store;
    std::vector<std::string> chartfolders;
    std::string view_difficulty;
    std::vector<std::string> rows;
};

OldMode old_mode_of(const AppState& app) {
    return {app.game_mode(), app.store.get(), app.settings.chartfolders,
            app.settings.view_difficulty, row_hashes(app)};
}

// The mode, the database object, the settings and the library are all still
// the ones `old` saw.
void check_still_old(const AppState& app, const OldMode& old) {
    CHECK(app.game_mode() == old.mode);
    CHECK(hydra::app::game_mode() == old.mode);
    CHECK(app.store.get() == old.store);
    CHECK(app.settings.chartfolders == old.chartfolders);
    CHECK(app.settings.view_difficulty == old.view_difficulty);
    CHECK(row_hashes(app) == old.rows);
}

// Frames ticked while an open is held. Nothing moves until the open is let
// go, so any count shows the same; several show it is not one lucky frame.
constexpr int kHeldTicks = 5;

}  // namespace

TEST_CASE("app mode: a switch keeps the old mode's store, settings and library until the new open is collected") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_switch_keeps_old");
    seeded_store(paths.clone_hero.db).reset();
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    // Stage Tour's settings name a chart folder Clone Hero's do not, so the
    // two modes' settings differ.
    const std::string st_folder = hydra::join_folder(paths.folder.path, "Stage Tour charts");
    {
        std::ofstream ini(hydra::os_path(hydra::app::ini_path(GameMode::StageTour)));
        ini << "chartfolder=" << st_folder << "\n";
    }
    const std::vector<std::string> st_folders{st_folder};
    HeldOpens held;

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    const OldMode old = old_mode_of(app);
    REQUIRE(old.rows.size() == static_cast<size_t>(kChartCount));
    REQUIRE(old.chartfolders != st_folders);

    held.hold();
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    // The click changes none of them, and starts no open.
    check_still_old(app, old);
    CHECK(app.mode_switch_pending());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));

    for (int i = 0; i < kHeldTicks; ++i) {
        app.tick(0.0);
        check_still_old(app, old);
        CHECK(app.mode_switch_pending());
        REQUIRE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
        // The mode to start in is saved once the new open has started,
        // before it finishes.
        CHECK(hydra::ui::saved_game_mode() == GameMode::StageTour);
    }

    held.release();
    testwait::wait_until(
        [&] { return BackgroundJobsTestDoor::jobs(app).finished(JobKind::StoreOpen); },
        "the Stage Tour open to finish");
    app.tick(0.0);
    // All four are the new mode's together.
    CHECK_FALSE(app.mode_switch_pending());
    CHECK(app.game_mode() == GameMode::StageTour);
    CHECK(hydra::app::game_mode() == GameMode::StageTour);
    CHECK(app.store_ready());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
    CHECK(app.settings.chartfolders == st_folders);
    // Stage Tour's database is new, so it holds none of Clone Hero's charts.
    CHECK(app.library.rows().empty());
}

namespace {

// Writes Clone Hero settings whose one chart folder is a new empty folder in
// `paths`, so a scan is allowed and finds nothing to read.
void save_settings_with_empty_chart_folder(const ModePaths& paths) {
    const std::string folder = hydra::join_folder(paths.folder.path, "Charts");
    std::filesystem::create_directories(hydra::os_path(folder));
    hydra::app::Settings s;
    s.chartfolders = {folder};
    REQUIRE(s.save());
}

// Writes Clone Hero settings whose chart folders are `folders`. Saved under
// the open mode, so call it while Clone Hero is open.
void save_clone_hero_chart_folders(std::vector<std::string> folders) {
    REQUIRE(hydra::app::game_mode() == GameMode::CloneHero);
    hydra::app::Settings s;
    s.chartfolders = std::move(folders);
    REQUIRE(s.save());
}

// What the window's frames do with the startup's scans: the main window
// starts the open library's asked-for scan (library_view's request_scan),
// tick_library collects it, and tick() starts the other library's scan and
// collects it.
void run_startup_scans(AppState& app) {
    if (app.request_scan) {
        app.request_scan = false;
        app.start_scan();
    }
    testwait::wait_until(
        [&] {
            app.tick_library(0.0);
            return !app.scan_held();
        },
        "the open library's startup scan to be collected");
    testwait::wait_until(
        [&] {
            app.tick(0.0);
            return app.other_library_scan().has_value() && !app.other_library_scan_held();
        },
        "the other library's startup scan to start and be collected");
}

// A start in Stage Tour whose Clone Hero library is one corpus song's folder,
// for as long as this lives: a made-up Steam folder with Stage Tour in it,
// Clone Hero's settings naming that folder, and Stage Tour remembered as the
// mode used last. The scan of that folder finds exactly that one chart.
struct StageTourStartWithOneCloneHeroSong {
    std::string steam;
    ScopedHook steam_seam;
    explicit StageTourStartWithOneCloneHeroSong(const ModePaths& paths)
        : steam(write_steam_with_stage_tour(paths.folder.path, "27266962")),
          steam_seam(hydra::ui::set_steam_folder_for_test, steam) {
        const std::string notes = corpus::burnout_notes();
        const std::string song_folder = notes.substr(0, notes.rfind('/'));
        save_clone_hero_chart_folders({song_folder});
        hydra::ui::remember_game_mode(GameMode::StageTour);
        // A new process opens with the open mode at its default.
        hydra::app::set_game_mode(GameMode::CloneHero);
    }
};

// Waits for `app`'s startup open, which a StageTourStartWithOneCloneHeroSong
// puts in Stage Tour, and runs the startup's two scans, so the other
// library's scan is recorded.
void open_stage_tour_and_run_startup_scans(AppState& app) {
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::StageTour);
    run_startup_scans(app);
    REQUIRE(app.other_library_scan().has_value());
}

}  // namespace

// "why does the auto scan trigger every time i switch between clone hero and
// stage tour? i asked for one scan at startup" (session
// a505b79b-415b-4b61-a1ae-a62148a29284). The window's startup open asks for a
// scan; a mode switch's open, either way, asks for none, even on a library an
// older Hydra scanned. The swap drops the old mode's request, so a request
// seen after a switch could only be the new open's own.
TEST_CASE("app mode: the startup open asks for a scan, and a switch's open asks for none") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_switch_scans");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    save_settings_with_empty_chart_folder(paths);
    SUBCASE("a current library") {}
    SUBCASE("a Clone Hero library an older Hydra scanned") {
        // The song-list stamp row an older Hydra left in its file, which
        // decides nothing.
        seeded_store(paths.clone_hero.db).reset();
        hydra::test::exec_on_file(
            paths.clone_hero.db,
            "INSERT OR REPLACE INTO meta (key, value) VALUES ('chart_meta_version', '5')");
    }

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    CHECK(app.request_scan);
    CHECK(app.scan_started_by_open);
    CHECK_FALSE(app.scan_for_older_version);
    // The startup's scans, both libraries', end before the switches.
    run_startup_scans(app);

    for (const GameMode mode : {GameMode::StageTour, GameMode::CloneHero}) {
        switch_and_wait(app, mode);
        REQUIRE(app.store_ready());
        REQUIRE(app.game_mode() == mode);
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        CHECK_FALSE(app.scan_for_older_version);
    }
}

// A start whose saved mode is Stage Tour, with a Stage Tour store that fails
// to open, goes back to Clone Hero through the switch's steps
// (AppState::begin_mode_switch). That Clone Hero open is still the window's
// startup open, so it asks for the scan.
TEST_CASE("app mode: a failed Stage Tour start's Clone Hero open asks for the startup's scan") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_failed_start_scans");
    const UnopenableStageTourDb unopenable(paths);
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    save_settings_with_empty_chart_folder(paths);
    hydra::ui::remember_game_mode(GameMode::StageTour);
    // A new process opens with the open mode at its default.
    hydra::app::set_game_mode(GameMode::CloneHero);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.stage_tour_open_error() != nullptr);
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    CHECK(app.request_scan);
    CHECK(app.scan_started_by_open);
    CHECK_FALSE(app.scan_for_older_version);
}

// "auto scan both libraries on startup" (session
// e9d7e7c6-8e21-4827-88e2-8b996d90625e). A start in Clone Hero scans Stage
// Tour's library into Stage Tour's own file once Clone Hero's scan is done,
// and "just dont allow the switch between clone hero and stage tour while scan
// is running" (session 93a6503e-0e41-4a8e-b603-67b5c62faad5) holds for it too.
TEST_CASE("app mode: a Clone Hero start scans Stage Tour's library too, and no switch starts meanwhile") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_start_scans_stage_tour");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    save_settings_with_empty_chart_folder(paths);
    const std::string stage_tour_db = hydra::app::db_path(GameMode::StageTour);
    REQUIRE_FALSE(std::filesystem::exists(hydra::os_path(stage_tour_db)));

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    // Nothing of Stage Tour's starts before Clone Hero's own scan is done.
    app.tick(0.0);
    CHECK_FALSE(app.other_library_scan().has_value());
    CHECK_FALSE(app.other_library_scan_held());
    REQUIRE(app.request_scan);
    app.request_scan = false;
    app.start_scan();
    testwait::wait_until(
        [&] {
            app.tick_library(0.0);
            return !app.scan_held();
        },
        "Clone Hero's startup scan to be collected");

    std::atomic<bool> let_go{false};
    {
        const ScopedHook hold(hydra::ui::set_scan_hold_for_test, [&let_go] {
            testwait::wait_until([&let_go] { return let_go.load(); }, "the test to let the scan go on");
        });
        app.tick(0.0);
    }
    REQUIRE(app.other_library_scan().has_value());
    CHECK(app.other_library_scan()->mode == GameMode::StageTour);
    CHECK(app.other_library_scan()->skip == AppState::OtherLibraryScanSkip::None);
    REQUIRE(app.other_library_scan_held());
    // The open library's slot is free: this scan holds a store of its own.
    CHECK_FALSE(app.scan_held());
    CHECK_FALSE(app.can_switch_mode());
    app.dismiss_status();
    CHECK_FALSE(app.set_game_mode(GameMode::StageTour));
    CHECK(app.status_message() == AppState::kScanRunningStatus);
    CHECK(app.game_mode() == GameMode::CloneHero);

    let_go = true;
    testwait::wait_until(
        [&] {
            app.tick(0.0);
            return !app.other_library_scan_held();
        },
        "Stage Tour's startup scan to be collected");
    REQUIRE(app.other_library_scan()->result.has_value());
    CHECK(app.other_library_scan()->result->finished);
    CHECK_FALSE(app.other_library_scan()->result->cancelled);
    // The scan opened Stage Tour's own file, not Clone Hero's.
    CHECK(std::filesystem::exists(hydra::os_path(stage_tour_db)));
    CHECK(app.can_switch_mode());

    // "Stage Tour tab only" (session 89dc36b0-da5b-44ab-a547-79f1d61fcc9e):
    // on Clone Hero's tab Stage Tour's result is not shown, and it is kept
    // for Stage Tour's tab. (This install has no package file, so its scan
    // ends with errors and leaves a strip, not a status line; the status-line
    // call is tested where the scan ends clean.)
    CHECK(app.other_library_scan_result_to_show() == nullptr);
    REQUIRE(app.other_library_scan()->result.has_value());
    switch_and_wait(app, GameMode::StageTour);
    REQUIRE(app.game_mode() == GameMode::StageTour);
    REQUIRE(app.other_library_scan()->result.has_value());
    CHECK(app.other_library_scan_result_to_show() == &*app.other_library_scan()->result);
}

// The same from a start in Stage Tour: Clone Hero's library is scanned into
// its own file, and the switch to Clone Hero, which starts no scan, opens the
// rows that scan wrote.
TEST_CASE("app mode: a Stage Tour start scans Clone Hero's library too, and the switch opens its rows") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_start_scans_clone_hero");
    const StageTourStartWithOneCloneHeroSong start(paths);

    AppState app;
    open_stage_tour_and_run_startup_scans(app);

    const AppState::OtherLibraryScan& other = *app.other_library_scan();
    CHECK(other.mode == GameMode::CloneHero);
    CHECK(other.skip == AppState::OtherLibraryScanSkip::None);
    REQUIRE(other.result.has_value());
    CHECK(other.result->finished);
    CHECK(other.result->errors.empty());
    CHECK(other.result->charts_found == 1);

    switch_and_wait(app, GameMode::CloneHero);
    REQUIRE(app.store_ready());
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    CHECK_FALSE(app.request_scan);
    // The rows are the startup scan's: the switch scanned nothing.
    CHECK(app.library.rows().size() == static_cast<size_t>(other.result->charts_found));
}

// "you're defending the stage tour message showing in the clone hero tab?"
// and "Stage Tour tab only" (session 89dc36b0-da5b-44ab-a547-79f1d61fcc9e).
// The other library's finished scan says nothing on the open library's tab:
// its done sentence goes on its own game's status line, which only that
// game's tab draws, and the result is let go with it. This start is Stage
// Tour's, and Clone Hero's scan finds one chart with no problem, so its news
// goes to the status line rather than to a strip. It fails if the sentence
// lands on the open (Stage Tour) line, or is lost before Clone Hero's tab opens.
TEST_CASE("app mode: the other library's scan result shows only on its own game's tab") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_other_scan_own_tab");
    const StageTourStartWithOneCloneHeroSong start(paths);

    AppState app;
    open_stage_tour_and_run_startup_scans(app);
    REQUIRE(app.other_library_scan()->mode == GameMode::CloneHero);
    REQUIRE(app.other_library_scan()->result.has_value());
    REQUIRE_FALSE(app.other_library_scan()->result->cancelled);
    REQUIRE(app.other_library_scan()->result->errors.empty());
    const int charts_found = app.other_library_scan()->result->charts_found;

    // Stage Tour's tab, over more than one frame's call: the sentence goes on
    // Clone Hero's own line in Clone Hero's words, the open (Stage Tour) line
    // stays empty, and the result is let go with it.
    app.dismiss_status();
    CHECK(app.other_library_scan_result_to_show() == nullptr);
    detail::announce_other_library_scan(app);
    detail::announce_other_library_scan(app);
    const std::string said =
        detail::scan_done_text(charts_found, hydra::app::game_rules(GameMode::CloneHero));
    CHECK(app.status_message().empty());
    CHECK(app.status_line(GameMode::CloneHero).message == said);
    CHECK_FALSE(app.status_line(GameMode::CloneHero).is_problem);
    CHECK_FALSE(app.other_library_scan()->result.has_value());

    // Clone Hero's tab: its line is the open line, with the sentence on it.
    switch_and_wait(app, GameMode::CloneHero);
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    CHECK(app.status_message() == said);
    CHECK_FALSE(app.status_is_problem());
}

// A side that cannot be scanned at all is recorded with its reason, and no
// scan starts for it. Each case is its own branch of
// AppState::start_other_library_scan.
TEST_CASE("app mode: the startup records why the other library could not be scanned") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_start_scan_skips");

    SUBCASE("Stage Tour with no install found") {
        const std::string no_install = hydra::join_folder(paths.folder.path, "no install here");
        const ScopedPathOverrides install(
            [&](hydra::app::PathOverrides& o) { o.stagetour_install_folder = no_install; });
        save_settings_with_empty_chart_folder(paths);
        const hydra::stagetour::InstallSearch search = hydra::app::find_stage_tour_install();
        REQUIRE_FALSE(search.found());

        AppState app;
        app.wait_store_open();
        REQUIRE(app.game_mode() == GameMode::CloneHero);
        run_startup_scans(app);
        REQUIRE(app.other_library_scan().has_value());
        CHECK(app.other_library_scan()->mode == GameMode::StageTour);
        CHECK(app.other_library_scan()->skip == AppState::OtherLibraryScanSkip::NoStageTourInstall);
        CHECK(app.other_library_scan()->reason == search.reason);
        CHECK_FALSE(app.other_library_scan()->result.has_value());
        CHECK_FALSE(std::filesystem::exists(hydra::os_path(hydra::app::db_path(GameMode::StageTour))));
        // No install is no library to scan: the startup shows nothing for it.
        CHECK_FALSE(app.status_is_problem());
    }

    SUBCASE("Clone Hero with no chart folder, or one that does not exist") {
        const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
        const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        const std::string missing = hydra::join_folder(paths.folder.path, "no such folder");
        std::vector<std::string> folders;
        AppState::OtherLibraryScanSkip expected = AppState::OtherLibraryScanSkip::None;
        std::string expected_reason;
        // The status line's problem the skip must show; empty for a skip
        // that is no failure (no library on that side), which shows nothing.
        std::string expected_problem;
        bool refused_settings = false;
        SUBCASE("no chart folder") { expected = AppState::OtherLibraryScanSkip::NoChartFolders; }
        SUBCASE("a missing chart folder") {
            folders = {missing};
            expected = AppState::OtherLibraryScanSkip::MissingChartFolder;
            // The open library's scan refuses on the same answer.
            REQUIRE(hydra::app::first_missing_chart_folder(folders).has_value());
            expected_reason = *hydra::app::first_missing_chart_folder(folders);
            // The same sentence the open library's own refused scan shows.
            expected_problem =
                hydra::app::library_scan_blocked_notice(expected_reason, hydra::app::ScanAsker::User);
        }
        SUBCASE("a refused settings file") {
            refused_settings = true;
            expected = AppState::OtherLibraryScanSkip::SettingsFileError;
        }
        save_clone_hero_chart_folders(folders);
        if (refused_settings) {
            // A file Settings::load_file refuses (pbtest_window.cpp's
            // test_bad_settings_refused writes the same bytes); the try below
            // requires the refusal.
            {
                std::ofstream ini(hydra::os_path(hydra::app::ini_path(GameMode::CloneHero)),
                                  std::ios::trunc);
                ini << "preview_volume=7\nsp_cap=banana\n";
            }
            try {
                hydra::app::Settings::load_file(hydra::app::ini_path(GameMode::CloneHero),
                                                GameMode::CloneHero);
                FAIL("the Clone Hero settings file was not refused");
            } catch (const hydra::app::SettingsFileError& e) {
                expected_reason = hydra::app::plain_error_detail(e);
            }
            // The file named is Clone Hero's own, the side the startup could
            // not scan.
            expected_problem = hydra::app::ini_file_tool_text(
                hydra::app::settings_file_name(GameMode::CloneHero), std::runtime_error(expected_reason));
        }
        hydra::ui::remember_game_mode(GameMode::StageTour);
        hydra::app::set_game_mode(GameMode::CloneHero);

        AppState app;
        app.wait_store_open();
        REQUIRE(app.game_mode() == GameMode::StageTour);
        run_startup_scans(app);
        REQUIRE(app.other_library_scan().has_value());
        CHECK(app.other_library_scan()->mode == GameMode::CloneHero);
        CHECK(app.other_library_scan()->skip == expected);
        CHECK(app.other_library_scan()->reason == expected_reason);
        CHECK_FALSE(app.other_library_scan()->result.has_value());
        CHECK(app.can_switch_mode());
        // A failure fails loudly, on the problem line of the game whose
        // library could not be scanned (Clone Hero's, not the open Stage Tour
        // line); no library on that side shows nothing.
        const AppState::StatusLine& skipped = app.status_line(GameMode::CloneHero);
        CHECK(skipped.is_problem == !expected_problem.empty());
        if (!expected_problem.empty()) CHECK(skipped.message == expected_problem);
        CHECK_FALSE(app.status_is_problem());
        // The open library's own settings stay as they loaded.
        CHECK(app.settings_error.empty());
    }
}

// "the preview never breaks silently, it always fails loudly" (session
// e9d7e7c6-8e21-4827-88e2-8b996d90625e). The open library's own problem and
// the other library's both stay, each on its own game's problem line: the
// other library's startup failure never replaces or joins the open one's. It
// fails if the other library's failure lands on the open line.
TEST_CASE("app mode: the other library's failure stays on its own game's problem line") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_two_problems");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    // The open library's: Clone Hero's chart folder does not exist.
    const std::vector<std::string> folders = {hydra::join_folder(paths.folder.path, "no such folder")};
    const std::optional<std::string> missing = hydra::app::first_missing_chart_folder(folders);
    REQUIRE(missing.has_value());
    save_clone_hero_chart_folders(folders);
    // The other library's: Stage Tour's settings file is refused.
    {
        std::ofstream ini(hydra::os_path(hydra::app::ini_path(GameMode::StageTour)), std::ios::trunc);
        ini << "preview_volume=7\nsp_cap=banana\n";
    }
    std::string refusal;
    try {
        hydra::app::Settings::load_file(hydra::app::ini_path(GameMode::StageTour), GameMode::StageTour);
        FAIL("the Stage Tour settings file was not refused");
    } catch (const hydra::app::SettingsFileError& e) {
        refusal = hydra::app::plain_error_detail(e);
    }
    const std::string open_problem =
        hydra::app::library_scan_blocked_notice(*missing, hydra::app::ScanAsker::User);
    const std::string other_problem = hydra::app::ini_file_tool_text(
        hydra::app::settings_file_name(GameMode::StageTour), std::runtime_error(refusal));

    AppState app;
    app.wait_store_open();
    REQUIRE(app.game_mode() == GameMode::CloneHero);
    CHECK(app.status_is_problem());
    CHECK(app.status_message() == open_problem);

    run_startup_scans(app);
    REQUIRE(app.other_library_scan().has_value());
    CHECK(app.other_library_scan()->skip == AppState::OtherLibraryScanSkip::SettingsFileError);
    CHECK(app.status_is_problem());
    CHECK(app.status_message() == open_problem);
    CHECK(app.status_line(GameMode::StageTour).is_problem);
    CHECK(app.status_line(GameMode::StageTour).message == other_problem);
}

// "just dont allow the switch between clone hero and stage tour while scan is
// running" (session 93a6503e-0e41-4a8e-b603-67b5c62faad5). The scan runs on.
TEST_CASE("app mode: no switch starts while a scan runs, and the scan is not cancelled") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_switch_during_scan");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    save_settings_with_empty_chart_folder(paths);
    std::atomic<bool> let_go{false};
    const ScopedHook hold(hydra::ui::set_scan_hold_for_test, [&let_go] {
        testwait::wait_until([&let_go] { return let_go.load(); }, "the test to let the scan go on");
    });

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.can_switch_mode());
    app.start_scan();
    REQUIRE(app.scan_running());

    CHECK_FALSE(app.can_switch_mode());
    CHECK_FALSE(app.set_game_mode(GameMode::StageTour));
    CHECK(app.status_message() == AppState::kScanRunningStatus);
    CHECK_FALSE(app.status_is_problem());
    for (int i = 0; i < kHeldTicks; ++i) {
        app.tick(0.0);
        app.tick_library(0.0);
        CHECK_FALSE(app.mode_switch_pending());
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
        CHECK(app.game_mode() == GameMode::CloneHero);
        CHECK(app.scan_running());
    }

    let_go = true;
    testwait::wait_until([&] { return !app.scan_running(); }, "the scan to finish");
    app.tick_library(0.0);
    REQUIRE_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    REQUIRE(app.last_scan.has_value());
    CHECK_FALSE(app.last_scan->cancelled);
    switch_and_wait(app, GameMode::StageTour);
    CHECK(app.game_mode() == GameMode::StageTour);
    // The old mode's scan says nothing about the new mode's library.
    CHECK_FALSE(app.last_scan.has_value());
}

TEST_CASE("app mode: a Stage Tour open that fails on a switch leaves Clone Hero's store and library in place") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_switch_fails_keeps_old");
    seeded_store(paths.clone_hero.db).reset();
    const UnopenableStageTourDb unopenable(paths);
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    const OldMode old = old_mode_of(app);
    REQUIRE(old.rows.size() == static_cast<size_t>(kChartCount));

    switch_and_wait(app, GameMode::StageTour);
    check_still_old(app, old);
    CHECK_FALSE(app.mode_switch_pending());
    CHECK(app.stage_tour_open_error() != nullptr);
    CHECK(hydra::ui::saved_game_mode() == GameMode::CloneHero);
    CHECK_FALSE(app.store_open_failed());
}

TEST_CASE("app mode: a Clone Hero open that fails on a switch back from Stage Tour still closes Hydra") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_switch_back_fails");
    const std::string steam = write_steam_with_stage_tour(paths.folder.path, "27266962");
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    switch_and_wait(app, GameMode::StageTour);
    REQUIRE(app.game_mode() == GameMode::StageTour);
    REQUIRE(app.store_ready());

    // Clone Hero's database now in a folder that does not exist.
    const ScopedPathOverrides unopenable([&](hydra::app::PathOverrides& o) {
        o.db_path = hydra::join_folder(hydra::join_folder(paths.folder.path, "missing"), "hydra.db");
    });
    switch_and_wait(app, GameMode::CloneHero);
    CHECK(app.store_open_failed());
    CHECK(app.stage_tour_open_error() == nullptr);
}

TEST_CASE("app mode: a switch away from Stage Tour with no install keeps the main window up while Clone Hero opens") {
    const CloneHeroAfter reset;
    ModePaths paths("app_mode_no_install_switch_back");
    const std::string steam = write_steam_without_stage_tour(paths.folder.path);
    const ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    HeldOpens held;

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE(app.set_game_mode(GameMode::StageTour));
    app.tick(0.0);
    REQUIRE(app.stage_tour_without_install());

    held.hold();
    REQUIRE(app.set_game_mode(GameMode::CloneHero));
    for (int i = 0; i < kHeldTicks; ++i) {
        app.tick(0.0);
        REQUIRE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
        CHECK(app.main_window_ready());
        CHECK(app.game_mode() == GameMode::StageTour);
        CHECK(app.mode_switch_pending());
    }

    held.release();
    testwait::wait_until(
        [&] { return BackgroundJobsTestDoor::jobs(app).finished(JobKind::StoreOpen); },
        "the Clone Hero open to finish");
    app.tick(0.0);
    CHECK(app.game_mode() == GameMode::CloneHero);
    CHECK(app.store_ready());
    CHECK(app.main_window_ready());
    CHECK_FALSE(app.mode_switch_pending());
}
