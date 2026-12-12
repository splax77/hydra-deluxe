// The Path Builder on a Stage Tour song, opened the way the main app launches
// it: the command line app::path_builder_args writes for the song, read by
// PbApp::open_command_line as the builder's main() reads it. The song comes
// from an install the test writes into its scratch folder (stagetour_install.h),
// found through the Stage Tour settings' chosen folder and read undecrypted
// (pathbuilder::set_stage_tour_decrypt_for_test). Nothing here comes from the
// game. The expected score is the main app's own analysis of the same song:
// app::stage_tour_item_analyzer, which its batch and its click both run.

// First: its Windows headers come before the test engine's, which undefine
// their Yield() macro (uitest_engine.h says why).
#include "pbtest_harness.h"

#include <cstdint>
#include <exception>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "imgui_te_context.h"

#include "../scratch_settings.h"
#include "../stagetour_install.h"

#include "app/config.h"             // Settings, GameMode
#include "app/launch.h"             // path_builder_args, read_path_builder_args
#include "app/stagetour_library.h"  // scan_stage_tour_package
#include "app/stagetour_song.h"     // require_stage_tour_install, find_listed_song, stage_tour_item_analyzer
#include "core/game_rules.h"        // kStageTourRules
#include "core/model.h"             // group_thousands
#include "core/winstr.h"            // join_folder
#include "pathbuilder/pb_state.h"   // OpenChart, set_stage_tour_decrypt_for_test
#include "stagetour/install.h"      // InstallSearch
#include "stagetour/package.h"      // kPackageMagic, kPackageVersion
#include "stagetour/song_file.h"    // install_files, SongSource

namespace pbtest {

namespace {

namespace app = hydra::app;
namespace st = hydra::stagetour;

// The one song of the test's install, by its id.
constexpr const char* kSongId = "snare_song";

// A package whose manifest lists kSongId, and which holds that song with
// `song_file` as its chart blob and its audio blob. Everything is stored
// plain for the pass-through decryptor and names `key_md5` as its key.
std::vector<uint8_t> package_listing_song(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = key_md5;
    p.manifest_salt = stbytes::bytes16(0x20);
    const std::string manifest =
        std::string(R"({"Songs": {")") + kSongId + R"(": {"Song": {"Name": "Snare Song"}}}})";
    p.manifest.assign(manifest.begin(), manifest.end());
    const int32_t length = static_cast<int32_t>(song_file.size());
    p.songs.push_back({kSongId, key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the blobs go
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    p.songs[0].chart.position = p.songs[0].audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// The install at `folder`: the song files stinstall::write_install writes,
// and empty files for the rest of what the install search asks for
// (st::install_files' two DLLs and the game's GameAssembly.dll). The search
// only asks that they are there, and the pass-through decryptor never loads
// a DLL.
void write_test_install(const std::string& folder) {
    stinstall::write_install(folder, stinstall::snare_song_file(), package_listing_song);
    const st::InstallFiles files = st::install_files(folder);
    for (const std::string& file : {files.decryptor_dll, files.fmod_dll, hydra::join_folder(folder, "GameAssembly.dll")})
        stinstall::write_in_new_folder(file, {});
}

// The best path's total the main app stores for kSongId under `settings`:
// the install the settings name (app::require_stage_tour_install), whose
// scan lists the song, analyzed by the main app's analyzer
// (app::stage_tour_item_analyzer). None when the scan does not list it.
// Throws what those throw.
std::optional<int64_t> main_app_best_total(const app::Settings& settings) {
    const st::InstallSearch found = app::require_stage_tour_install(settings);
    st::SongSource source(found.folder, st::SongSource::Decrypt::PassThrough);
    const app::StageTourScan scan =
        app::scan_stage_tour_package(source.package(), source.keys(), source.decryptor(), found.build_id);
    const auto* listed = app::find_listed_song(scan.entries, kSongId);
    if (!listed) return std::nullopt;
    std::mutex source_lock;
    const auto result = app::stage_tour_item_analyzer(source, source_lock)(*listed, settings.batch_run().settings, {});
    return result.record.best_path().totalscore();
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
    // The GUI tests' settings, with the install as the chosen folder.
    app::Settings settings = scratch_settings();
    settings.stage_tour_folder = folder;
    IM_CHECK_RETV(settings.save_file(h.stage_tour_ini_path, app::GameMode::StageTour), );

    std::optional<int64_t> expected;
    try {
        expected = main_app_best_total(settings);
    } catch (const std::exception& e) {
        IM_ERRORF("the main app's analysis of the song failed: %s", e.what());
        return;
    }
    IM_CHECK_RETV(expected.has_value(), );

    hydra::pathbuilder::set_stage_tour_decrypt_for_test(st::SongSource::Decrypt::PassThrough);
    const std::vector<std::string> line = app::path_builder_args({app::GameMode::StageTour, kSongId});
    h.app->open_command_line(app::read_path_builder_args(line));
    IM_CHECK_RETV(wait_idle(ctx), );
    IM_CHECK_STR_EQ(h.app->state.error().c_str(), "");
    const hydra::pathbuilder::OpenChart* chart = h.app->state.chart();
    IM_CHECK_RETV(chart != nullptr, );

    // The song was read under Stage Tour's rules.
    IM_CHECK(chart->song.game_rules == &hydra::kStageTourRules);
    IM_CHECK_RETV(chart->has_star_power() && !chart->record.paths.empty(), );

    // The builder's best path totals what the main app's analysis does.
    IM_CHECK_EQ(chart->record.best_path().totalscore(), *expected);
    // The frame that draws the opened song asks for the decision list's best
    // finish, which fills the head's best scores; once it is in, the screen
    // shows that total.
    ctx->Yield(2);
    IM_CHECK_RETV(wait_idle(ctx), );
    ctx->Yield(2);
    IM_CHECK(on_screen(h, hydra::group_thousands(*expected)));
}

}  // namespace

void register_stagetour_tests(Harness& h) {
    uitest::register_test(h, "stage-tour-command-line", test_stage_tour_command_line);
}

}  // namespace pbtest
