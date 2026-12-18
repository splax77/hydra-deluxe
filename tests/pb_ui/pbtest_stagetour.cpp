// The Path Builder on a Stage Tour song, opened the way the main app launches
// it: the command line app::path_builder_args writes for the song, read by
// PbApp::open_command_line as the builder's main() reads it. The song comes
// from an install the test writes into its scratch folder (stagetour_install.h),
// found through the Stage Tour settings' chosen folder and read undecrypted
// (app::set_stage_tour_decrypt_for_test). Its scan is saved first as Stage
// Tour's library in the harness's database, where the builder reads the
// song's row. Nothing here comes from the game. The expected score is the main app's own analysis of the same song:
// app::stage_tour_item_analyzer, which its batch and its click both run.

// First: its Windows headers come before the test engine's, which undefine
// their Yield() macro (uitest_engine.h says why).
#include "pbtest_harness.h"

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "imgui_te_context.h"

#include "../scratch_settings.h"
#include "../stagetour_install.h"

#include "app/analysis.h"           // save_scan_as_library
#include "app/config.h"             // Settings, GameMode, db_path
#include "app/launch.h"             // path_builder_args, read_path_builder_args
#include "app/stagetour_library.h"  // StageTourScan
#include "app/stagetour_song.h"     // set_stage_tour_decrypt_for_test, require_stage_tour_install, open_stage_tour_songs, find_listed_song, stage_tour_item_analyzer
#include "core/game_rules.h"        // kStageTourRules
#include "core/model.h"             // group_thousands
#include "core/rules.h"             // RulesStamp
#include "core/winstr.h"            // join_folder
#include "parse/stagetour_chart.h"  // kChartVersion
#include "pathbuilder/pb_state.h"   // OpenChart
#include "stagetour/install.h"      // InstallSearch
#include "stagetour/package.h"      // kPackageMagic, kPackageVersion
#include "stagetour/song_file.h"    // install_files, Decrypt
#include "store/record_store.h"     // RecordStore
#include "store/stored_versions.h"  // StoreResults
#include "../doors/record_store_door.h"  // RecordStoreTestDoor

namespace pbtest {

namespace {

namespace app = hydra::app;
namespace st = hydra::stagetour;

// The one song of the test's install, by its id.
constexpr const char* kSongId = "snare_song";

// The install at `folder`: the song files stinstall::write_install writes,
// around a package whose manifest lists kSongId and which holds that song,
// and empty files for the rest of what the install search asks for
// (st::install_files' two DLLs and the game's GameAssembly.dll). The search
// only asks that they are there, and the pass-through decryptor never loads
// a DLL.
void write_test_install(const std::string& folder) {
    stinstall::write_install(folder, stinstall::snare_song_file(),
                             [&](const std::vector<uint8_t>& song, const stbytes::Bytes16& key) {
                                 return stinstall::package_with_manifest(
                                     stinstall::manifest_listing({{kSongId, "Snare Song", ""}}, song), {kSongId},
                                     song, key);
                             });
    const st::InstallFiles files = st::install_files(folder);
    for (const std::string& file : {files.decryptor_dll, files.fmod_dll, hydra::join_folder(folder, "GameAssembly.dll")})
        stinstall::write_in_new_folder(file, {});
}

// The best path's total the main app stores for kSongId under `settings`:
// the user's install (app::require_stage_tour_install), opened as the main
// app opens it (app::open_stage_tour_songs), whose scan lists the song,
// analyzed by the main app's analyzer (app::stage_tour_item_analyzer). None
// when the scan does not list it. Throws what those throw.
std::optional<int64_t> main_app_best_total(const app::Settings& settings) {
    const st::InstallSearch found = app::require_stage_tour_install();
    const std::shared_ptr<app::StageTourSongs> songs =
        app::open_stage_tour_songs(found.folder, st::Decrypt::PassThrough, found.build_id);
    const app::StageTourScan scan = songs->scan();
    const auto* listed = app::find_listed_song(scan.entries, kSongId);
    if (!listed) return std::nullopt;
    const auto result = app::stage_tour_item_analyzer(songs)(*listed, settings.batch_run().settings, {});
    return result.record.best_path().totalscore();
}

// Saves the user's install's scan as Stage Tour's library
// (app::save_scan_as_library) in the database at app::db_path, the harness's
// own file, as Scan library does; the builder reads the song's row from it.
// Throws the save's problem line, or what the open and the scan throw.
void save_stage_tour_library(const app::Settings& settings) {
    const st::InstallSearch found = app::require_stage_tour_install();
    const app::StageTourScan scan =
        app::open_stage_tour_songs(found.folder, st::Decrypt::PassThrough, found.build_id)->scan();
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(
        app::db_path(app::GameMode::StageTour), hydra::core::RulesStamp::of(settings.rules), {},
        hydra::store::StoreResults::stage_tour());
    if (const std::optional<std::string> problem = app::save_scan_as_library(store, scan.entries))
        throw std::runtime_error(*problem);
}

// The main app launches the builder on a Stage Tour song with the line
// app::path_builder_args writes for it. The builder opens
// that song from the install under Stage Tour's rules, and its score is the
// one the main app's own analysis of the song gives: the record's best path
// totals it, and the screen shows it.
void test_stage_tour_command_line(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    h.chart_arg.clear();
    reset_app(h);

    const std::string folder = h.temp_dir + "\\stage_tour_install";
    try {
        write_test_install(folder);
    } catch (const std::exception& e) {
        IM_ERRORF("could not write the test's install: %s", e.what());
        return;
    }
    // The install is the test's install folder (PathOverrides) until the
    // test ends; the GUI tests' settings are saved as Stage Tour's.
    struct InstallOverride {
        app::PathOverrides previous = app::path_overrides();
        explicit InstallOverride(const std::string& install) {
            app::PathOverrides next = previous;
            next.stagetour_install_folder = install;
            app::set_path_overrides(next);
        }
        ~InstallOverride() { app::set_path_overrides(previous); }
    } install_override(folder);
    const app::Settings settings = scratch_settings();
    IM_CHECK_RETV(settings.save_file(h.stage_tour_ini_path, app::GameMode::StageTour), );

    std::optional<int64_t> expected;
    try {
        expected = main_app_best_total(settings);
    } catch (const std::exception& e) {
        IM_ERRORF("the main app's analysis of the song failed: %s", e.what());
        return;
    }
    try {
        save_stage_tour_library(settings);
    } catch (const std::exception& e) {
        IM_ERRORF("could not save the install's scan as Stage Tour's library: %s", e.what());
        return;
    }
    IM_CHECK_RETV(expected.has_value(), );

    hydra::app::set_stage_tour_decrypt_for_test(st::Decrypt::PassThrough);
    const std::vector<std::string> line = app::path_builder_args({app::GameMode::StageTour, kSongId});
    h.app->open_command_line(app::read_path_builder_args(line));
    IM_CHECK_RETV(wait_idle(ctx), );
    IM_CHECK_STR_EQ_NO_RET(h.app->state.error().c_str(), "");
    const hydra::pathbuilder::OpenChart* chart = h.app->state.chart();
    IM_CHECK_RETV(chart != nullptr, );

    // The song was read under Stage Tour's rules.
    IM_CHECK_NO_RET(chart->song.game_rules == &hydra::kStageTourRules);
    IM_CHECK_RETV(chart->has_star_power() && !chart->record.paths.empty(), );

    // The builder's best path totals what the main app's analysis does.
    IM_CHECK_EQ_NO_RET(chart->record.best_path().totalscore(), *expected);
    // The frame that draws the opened song asks for the decision list's best
    // finish, which fills the head's best scores; once it is in, the screen
    // shows that total.
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_RETV(wait_idle(ctx), );
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, hydra::group_thousands(*expected)));
}

}  // namespace

void register_stagetour_tests(Harness& h) {
    uitest::register_test(h, "stage-tour-command-line", test_stage_tour_command_line);
}

}  // namespace pbtest
