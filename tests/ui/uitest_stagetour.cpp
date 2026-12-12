// The Stage Tour main task, clicked end to end in the real UI: switch to Stage
// Tour, read the Game folder window, scan, open a song and let its analysis
// run, read Paths, Preview and Stars, and open it in the Path Builder. The
// install is one the test writes into its scratch folder, read through the
// pass-through decryptor; nothing here comes from the game (GC4). Every
// expected value is the engine's stored record or the owner function that
// builds the label, never a typed copy of what the screen says.

#include <cstdint>
#include <fstream>
#include <iterator>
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
#include "app/stagetour_library.h"  // scan_stage_tour_package, library_listed_line
#include "core/model.h"             // group_thousands
#include "core/stars.h"             // star_cutoffs, path_stars
#include "core/strutil.h"           // replace_all
#include "core/winstr.h"            // join_folder, os_path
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

std::vector<uint8_t> bytes_of(const std::string& text) { return {text.begin(), text.end()}; }

// A package holding kSongs, each with `song_file` as its chart and audio
// blobs, stored plain for the pass-through decryptor, and a manifest that
// lists them all.
std::vector<uint8_t> package_with_songs(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = key_md5;
    p.manifest_salt = stbytes::bytes16(0x20);
    std::string manifest = R"({"Songs": {)";
    const int32_t length = static_cast<int32_t>(song_file.size());
    for (const MadeUpSong& song : kSongs) {
        if (manifest.back() != '{') manifest += ", ";
        manifest += std::string("\"") + song.id + R"(": {"Song": {"Name": ")" + song.title +
                    R"(", "Artist": "Test Band", "SongLength": 30}})";
        p.songs.push_back({song.id, key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    }
    manifest += "}}";
    p.manifest = bytes_of(manifest);
    // Every blob is the same bytes, right after the index.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    for (stbytes::Song& s : p.songs) s.chart.position = s.audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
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
    stinstall::write_install(install, stinstall::snare_song_file(), package_with_songs);
    const st::InstallFiles files = st::install_files(install);
    for (const std::string& dll : {files.decryptor_dll, files.fmod_dll})
        stinstall::write_in_new_folder(dll, bytes_of("placeholder"));
    return steam;
}

// A file's bytes, or nullopt when there is no such file.
std::optional<std::vector<uint8_t>> file_bytes(const std::string& path) {
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    if (!f) return std::nullopt;
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

// Clone Hero's database as files: hydra.db with its -wal and -shm.
std::vector<std::optional<std::vector<uint8_t>>> database_files(const Harness& h) {
    std::vector<std::optional<std::vector<uint8_t>>> out;
    for (const char* suffix : {"", "-wal", "-shm"}) out.push_back(file_bytes(h.db_path + suffix));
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
    const std::string steam = write_steam_with_install(hydra::join_folder(h.temp_dir, "stagetour"));
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::ui::set_stage_tour_decrypt_for_test, st::SongSource::Decrypt::PassThrough);
    const bool clone_hero_safe_paths = h.app->settings.safe_paths;

    // ---- Stage Tour, found through Steam ----
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    const st::InstallSearch install = h.app->stage_tour_install();
    IM_CHECK(install.found());
    if (ctx->IsError()) return;
    // GC2: Clone Hero's store is closed now. Its files stay as they are until
    // the app goes back to Clone Hero.
    const auto clone_hero_db = database_files(h);

    // ---- The Game folder window ----
    ctx->ItemClick("Game folder...");
    {
        // "In the library": the library's count beside the songs the game
        // hides, as the scan's own reader finds them in this install.
        st::SongSource source(install.folder, st::SongSource::Decrypt::PassThrough);
        const std::vector<hydra::app::HiddenSong> hidden =
            hydra::app::scan_stage_tour_package(source.package(), source.keys(), source.decryptor(), install.build_id)
                .hidden;
        const std::string listed = hydra::app::library_listed_line(h.app->library.rows().size(), hidden);
        IM_CHECK(wait_until(ctx, [&] { return on_screen(h, listed); }, 5));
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
        const std::string builder_dir = hydra::join_folder(h.temp_dir, "builder");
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
