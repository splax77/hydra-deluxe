// The Stage Tour main task, clicked end to end in the real UI: switch to Stage
// Tour, read the Game folder window, scan, open a song and let its analysis
// run, read Paths, Preview and Stars, and open it in the Path Builder. The
// install is one the test writes into its scratch folder, read through the
// pass-through decryptor; nothing here comes from the game (GC4). Every
// expected value is the engine's stored record or the owner function that
// builds the label, never a typed copy of what the screen says.

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "uitest_harness.h"

#include "../stagetour_install.h"  // after the harness: its Windows headers come first
#include "imgui_internal.h"        // ImGuiItemStatusFlags_Checked

#include "app/config.h"             // GameMode, game_rules, database_file_name
#include "app/launch.h"             // the sibling seams, path_builder_args, kPathBuilderExe
#include "app/path_view.h"          // stage_tour_base_score_line
#include "app/preview_view.h"       // PreviewScore, PreviewScoreBox
#include "app/stagetour_song.h"     // set_stage_tour_decrypt_for_test
#include "core/model.h"             // group_thousands, counted
#include "core/stars.h"             // star_cutoffs, path_stars
#include "core/strutil.h"           // replace_all
#include "core/winstr.h"            // join_folder, file_exists_utf8, read_file_bytes
#include "stagetour/install.h"      // kStageTourAppId
#include "stagetour/package.h"
#include "stagetour/song_file.h"    // install_files, SongSource
#include "store/record_store.h"     // record_of
#include "ui/details_parts.h"       // kOpenInPathBuilderLabel
#include "ui/library_parts.h"       // kSafePathsName
#include "ui/preview_controller.h"

namespace uitest {

namespace {

namespace st = hydra::stagetour;
using hydra::app::GameMode;

// The Game folder window's title, which is also its window name. It is
// private to library_toolbar.cpp (kGameFolderModalId there), so the test
// names it as a window ref the way a script would.
constexpr const char* kGameFolderWindow = "//Stage Tour game folder";

// The songs the made-up package holds and its manifest lists. The test opens
// the first; the second makes the package's and the library's counts more
// than one.
struct MadeUpSong {
    const char* id;
    const char* title;
};
constexpr MadeUpSong kSongs[] = {{"song_a", "Snare Song"}, {"song_b", "Second Snare Song"}};

// Text as the bytes a file holds; the shared text writer
// (audiochart::write_text_file) asserts through doctest, which this runner
// does not link.
using testtemp::bytes_of;

// The package for stinstall::write_install: the shared builder, with a
// manifest that lists every song of kSongs.
std::vector<uint8_t> package_listing_made_up_songs(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    std::string manifest = R"({"Songs": {)";
    std::vector<std::string> ids;
    for (const MadeUpSong& song : kSongs) {
        if (!ids.empty()) manifest += ", ";
        manifest += std::string("\"") + song.id + R"(": {"Song": {"Name": ")" + song.title +
                    R"(", "Artist": "Test Band", "SongLength": 30}})";
        ids.push_back(song.id);
    }
    manifest += "}}";
    return stinstall::package_with_manifest(manifest, ids, song_file, key_md5);
}

// The song both made-up songs share: a snare every quarter note for 16
// measures, two Stage Power phrases, then one fill after them. Stage Tour
// takes fills only from the chart (GameRules::fill_source), so the fill is
// what lets the best path activate and the Activations line show at all.
std::vector<uint8_t> song_with_fill() {
    const int64_t beat = stchart::kUsPerQuarter;
    stchart::Chart chart;
    for (int64_t n = 0; n < 64; ++n) chart.notes[3].push_back({n * beat, stchart::kSnare});
    chart.sp = {{8 * beat, 12 * beat}, {24 * beat, 28 * beat}};
    chart.fills = {{36 * beat, 40 * beat}};
    return stchart::song_file(chart);
}

// A made-up Steam folder under `root`, laid out as Steam lays one out: its
// library list names the Steam folder as the one library, whose steamapps
// folder holds Stage Tour's app manifest and the install folder it names.
// The install holds every file stagetour::install_files names: the package
// and key files from stinstall::write_install, and the two DLLs as
// placeholders, because only the pass-through decryptor reads songs here.
// Returns the Steam folder.
std::string write_steam_with_install(const std::string& root) {
    const std::string steam = hydra::join_folder(root, "Steam");
    const std::string apps = hydra::join_folder(steam, "steamapps");
    const std::string install_dir = "STAGE TOUR";
    const std::string app_id(st::kStageTourAppId);
    stinstall::write_in_new_folder(
        hydra::join_folder(apps, "libraryfolders.vdf"),
        bytes_of("\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + hydra::replace_all(steam, "\\", "\\\\") +
                 "\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n}\n"));
    stinstall::write_in_new_folder(hydra::join_folder(apps, "appmanifest_" + app_id + ".acf"),
                                   bytes_of("\"AppState\"\n{\n\t\"appid\"\t\t\"" + app_id + "\"\n\t\"installdir\"\t\t\"" +
                                            install_dir + "\"\n\t\"buildid\"\t\t\"1\"\n}\n"));
    const std::string install = hydra::join_folder(hydra::join_folder(apps, "common"), install_dir);
    stinstall::write_install(install, song_with_fill(), package_listing_made_up_songs);
    const st::InstallFiles files = st::install_files(install);
    for (const std::string& dll : {files.decryptor_dll, files.fmod_dll})
        stinstall::write_in_new_folder(dll, bytes_of("placeholder"));
    return steam;
}

// Clone Hero's database as files: hydra.db with its -wal and -shm, each its
// bytes or nullopt when the file is not there.
std::vector<std::optional<std::vector<uint8_t>>> database_files(const Harness& h) {
    std::vector<std::optional<std::vector<uint8_t>>> out;
    for (const char* suffix : {"", "-wal", "-shm"}) {
        const std::string path = h.db_path + suffix;
        out.push_back(hydra::file_exists_utf8(path) ? std::optional(hydra::read_file_bytes(path)) : std::nullopt);
    }
    return out;
}

// Clicks the toolbar's mode segment `label` and waits until the app is in
// `mode` with that mode's store open.
void switch_mode(ImGuiTestContext* ctx, const char* label, GameMode mode) {
    Harness& h = harness(ctx);
    ctx->SetRef("//Hydra");
    ctx->ItemClick(label);
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->game_mode() == mode && !h.app->mode_switch_pending() && h.app->store_ready();
    }, 30));
}

// Whether the open settings panel's checkbox `ref` is ticked.
bool ticked(ImGuiTestContext* ctx, const char* ref) {
    return (ctx->ItemInfo(ref).StatusFlags & ImGuiItemStatusFlags_Checked) != 0;
}

void test_stage_tour_main_task(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const std::string steam = write_steam_with_install(h.stagetour_dir);
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::SongSource::Decrypt::PassThrough);
    const bool clone_hero_safe_paths = h.app->settings.safe_paths;

    // ---- Stage Tour, found through Steam ----
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    const st::InstallSearch install = h.app->stage_tour_install();
    IM_CHECK(install.found());
    // Stage Tour's settings file was absent (reset_app), and opened with the
    // defaults and no error.
    IM_CHECK(h.app->settings_error.empty());
    IM_CHECK(h.app->rules_error.empty());
    if (ctx->IsError()) return;
    // GC2: Clone Hero's store is closed now. Its files stay as they are until
    // the app goes back to Clone Hero.
    const auto clone_hero_db = database_files(h);

    // ---- The Game folder window ----
    // The store's open reads the install's hidden songs and AppState keeps
    // them; the window leaves its "In the library" row out until they arrive.
    IM_CHECK(wait_until(ctx, [&] { return h.app->stage_tour_hidden_songs() != nullptr; }, 30));
    if (ctx->IsError()) return;
    ctx->ItemClick("Game folder...");
    {
        // "Song package": the song count of the package's own index.
        const st::PackageIndex index = st::read_package_index_file(st::install_files(install.folder).package);
        IM_CHECK(wait_until(ctx, [&] {
            return on_screen(h, hydra::counted(static_cast<int64_t>(index.songs.size()), "song", "songs"));
        }, 5));
        // "In the library": the window's own owner of the row, on the list
        // AppState keeps, with the library's count.
        const auto listed = [&] {
            return hydra::ui::detail::library_row_value(h.app->stage_tour_hidden_songs(), h.app->library.rows().size());
        };
        IM_CHECK(listed().has_value());
        if (ctx->IsError()) return;
        IM_CHECK(wait_until(ctx, [&] { return on_screen(h, *listed()); }, 5));
        // "Results kept in": both modes' database files, Stage Tour's apart
        // from Clone Hero's.
        IM_CHECK(on_screen(h, std::string(hydra::app::database_file_name(GameMode::StageTour))));
        IM_CHECK(on_screen(h, std::string(hydra::app::database_file_name(GameMode::CloneHero))));
        // "Found by": Steam's library list, naming Stage Tour's app.
        IM_CHECK(on_screen(h, std::string(st::kStageTourAppId)));
    }
    ctx->ItemClick((std::string(kGameFolderWindow) + "/Close").c_str());
    ctx->SetRef("//Hydra");
    if (ctx->IsError()) return;

    // ---- The analysis settings: GC7 and the first half of GC3 ----
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    // Stage Tour keeps Safe paths, and its rules hold only the song speed.
    IM_CHECK(ctx->ItemExists("**/##safepaths"));
    IM_CHECK(on_screen(h, hydra::ui::detail::kSafePathsName));
    IM_CHECK(ctx->ItemExists("**/##songspeed"));
    IM_CHECK(!ctx->ItemExists("**/##spcap"));
    IM_CHECK(!ctx->ItemExists("**/##legacyfills"));
    IM_CHECK(!ctx->ItemExists("**/##earlyfillwindow"));
    // A change to Stage Tour's Safe paths, which Clone Hero's must not see.
    const bool stage_tour_safe_paths = h.app->settings.safe_paths;
    ctx->ItemClick("**/##safepaths");
    ctx->Yield(2);
    IM_CHECK_EQ(h.app->settings.safe_paths, !stage_tour_safe_paths);
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // ---- Scan, open a song, its analysis ----
    scan_library(ctx);
    if (ctx->IsError()) return;
    const MadeUpSong& song = kSongs[0];
    open_titled(ctx, song.title, song.title);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);  // lands on Paths
    if (ctx->IsError()) return;
    IM_CHECK(h.app->selected.has_value() && h.app->viewed.record.has_value() && h.app->viewed.reading.has_value());
    if (ctx->IsError()) return;
    const hydra::HydraRecord& record = *h.app->viewed.record;
    const std::string song_id = h.app->selected->md5;
    IM_CHECK_STR_EQ(song_id.c_str(), song.id);
    // The click's analysis is what Stage Tour's store now holds for the song.
    const hydra::store::RecordLookup stored = h.app->store->lookup_one(song_id, h.app->settings.profile());
    IM_CHECK(stored.status == hydra::store::RecordStatus::Ready);
    IM_CHECK(stored.record == hydra::store::record_of(song_id, record));
    IM_CHECK(!record.paths.empty());
    if (ctx->IsError()) return;
    const hydra::Path& best = record.best_path();

    // ---- Paths: the best score and the best path's activations ----
    IM_CHECK(record.optimal_score().has_value());
    if (ctx->IsError()) return;
    const std::string optimal = hydra::group_thousands(*record.optimal_score());
    IM_CHECK(wait_until(ctx, [&] { return on_screen(h, optimal); }, 5));
    IM_CHECK(on_screen(h, best.pathstring()));
    // The Activations line names the chart's fills and Stage Power phrases in
    // Stage Tour's words (app::chart_counts_text, over app::power_name).
    IM_CHECK(h.app->viewed.chart_counts.has_value());
    if (ctx->IsError()) return;
    IM_CHECK(on_screen(h, hydra::app::chart_counts_text(*h.app->viewed.chart_counts, GameMode::StageTour)));

    // ---- Preview: GC8 ----
    ctx->ItemClick("##DetailsTabs/Preview");
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->preview && !h.app->preview->loading() && h.app->preview->score_box().shown;
    }, 60));
    if (ctx->IsError()) return;
    hydra::ui::PreviewController& pc = *h.app->preview;
    IM_CHECK(!pc.has_error());
    IM_CHECK(!pc.scene().notes.empty());
    // Ready only when the Preview's replay of the path reaches the stored
    // total (PreviewScore).
    IM_CHECK(pc.scene().score.state == hydra::app::PreviewScore::State::Ready);
    // At the song's end the box reads the shown path's stored total, and the
    // stars that path earns under Stage Tour's rules.
    const hydra::Path* shown = record.all_paths().front();
    pc.seek_ms(pc.playback_end_ms());
    const hydra::app::PreviewScoreBox end = pc.score_box();
    IM_CHECK(end.available);
    IM_CHECK_STR_EQ(end.score.c_str(), hydra::group_thousands(shown->totalscore()).c_str());
    IM_CHECK_EQ(end.stars, hydra::path_stars(*shown, hydra::app::game_rules(GameMode::StageTour)));
    ctx->Yield(2);
    IM_CHECK(on_screen(h, end.score));

    // ---- Stars: the cutoffs under Stage Tour's rules ----
    ctx->ItemClick("##DetailsTabs/Stars");
    ctx->Yield(3);
    IM_CHECK(on_screen(h, hydra::app::stage_tour_base_score_line(best, *h.app->viewed.reading)));
    {
        const hydra::StarCutoffs sc = hydra::star_cutoffs(best, hydra::app::game_rules(GameMode::StageTour));
        // Each star's cutoff, in star order.
        const std::string text = visible_text(h);
        size_t at = 0;
        for (int stars = 1; stars <= sc.star_count; ++stars) {
            at = text.find(hydra::group_thousands(sc.cutoffs[stars - 1]), at);
            IM_CHECK(at != std::string::npos);
            if (ctx->IsError()) return;
        }
    }

    // ---- Open in Path Builder ----
    {
        // A file named after the builder in a scratch folder, so the button
        // is on; the launch seam records what would start in place of
        // starting it.
        const std::string builder_dir = hydra::join_folder(h.stagetour_dir, "builder");
        stinstall::write_in_new_folder(hydra::join_folder(builder_dir, hydra::app::kPathBuilderExe), {});
        std::vector<std::pair<std::string, std::vector<std::string>>> launches;
        ScopedHook dir_seam(hydra::app::set_sibling_dir_for_test, std::optional<std::string>(builder_dir));
        ScopedHook launch_seam(hydra::app::set_sibling_launch_for_test,
                               [&launches](const std::string& name, const std::vector<std::string>& args) {
                                   launches.emplace_back(name, args);
                               });
        ctx->Yield(2);
        ctx->ItemClick(hydra::ui::detail::kOpenInPathBuilderLabel);
        ctx->Yield(2);
        IM_CHECK_EQ(launches.size(), size_t{1});
        if (ctx->IsError()) return;
        const hydra::app::PathBuilderSong expected{GameMode::StageTour, song_id};
        IM_CHECK_STR_EQ(launches[0].first.c_str(), hydra::app::kPathBuilderExe);
        IM_CHECK(launches[0].second == hydra::app::path_builder_args(expected));
        // And the builder reads that line back as this Stage Tour song.
        const hydra::app::PathBuilderArgs read = hydra::app::read_path_builder_args(launches[0].second);
        IM_CHECK(read.error.empty());
        IM_CHECK(read.song == std::optional<hydra::app::PathBuilderSong>(expected));
        IM_CHECK(!h.app->status_is_problem);
    }

    // ---- GC2: nothing Stage Tour reached Clone Hero's database ----
    IM_CHECK(database_files(h) == clone_hero_db);

    // ---- Back to Clone Hero: the second half of GC3 ----
    ctx->SetRef("//Hydra");
    switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    // Clone Hero's own rules are back, and its Safe paths is as it was before
    // Stage Tour's changed.
    IM_CHECK(ctx->ItemExists("**/##spcap"));
    IM_CHECK(ctx->ItemExists("**/##legacyfills"));
    IM_CHECK(ctx->ItemExists("**/##earlyfillwindow"));
    IM_CHECK_EQ(ticked(ctx, "**/##safepaths"), clone_hero_safe_paths);
    IM_CHECK_EQ(h.app->settings.safe_paths, clone_hero_safe_paths);
    close_settings_panel(ctx);
}

}  // namespace

const std::vector<TestEntry>& stagetour_tests() {
    static const std::vector<TestEntry> tests = {
        {"stage-tour-main-task", test_stage_tour_main_task},
    };
    return tests;
}

}  // namespace uitest
