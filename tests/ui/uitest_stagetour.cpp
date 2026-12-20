// The Stage Tour main task, clicked end to end in the real UI: switch to Stage
// Tour, check its toolbar has no folder button, scan, open a song and let its analysis
// run, read Paths, Preview and Stars, and open it in the Path Builder. The
// install is one the test writes into its scratch folder, read through the
// pass-through decryptor; nothing here comes from the game (GC4). Every
// expected value is the engine's stored record or the owner function that
// builds the label, never a typed copy of what the screen says.

#include <algorithm>  // find
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>  // strstr
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "uitest_harness.h"

#include "../doors/background_jobs_door.h"
#include "../doors/progress_delay_door.h"
#include "../stagetour_install.h"  // after the harness: its Windows headers come first
#include "../wait_util.h"          // testwait::kWaitCap
#include "imgui_internal.h"        // ImGuiItemStatusFlags_Checked

#include "app/config.h"             // GameMode, game_rules, database_file_name
#include "app/display_format.h"     // kAverageMultiplierLabel
#include "app/launch.h"             // the sibling seams, path_builder_args, kPathBuilderExe
#include "app/path_view.h"          // build_activations, PathsTabCache, PathButtonView, kBestAllZeroLabel
#include "app/preview_source.h"     // resolve_stagetour_preview_stems
#include "app/preview_view.h"       // PreviewScore, PreviewScoreBox
#include "app/stagetour_song.h"     // set_stage_tour_decrypt_for_test, open_stage_tour_songs
#include "audio/device.h"           // PreviewAudioDevice
#include "core/app_version.h"       // running_version, version_text
#include "core/model.h"             // group_thousands, counted, format_ms, badge_timings
#include "core/note_window.h"       // squeeze_window_ends, WindowEnds
#include "core/stars.h"             // star_cutoffs, path_stars
#include "core/strutil.h"           // replace_all
#include "core/timing.h"            // kSpActivationBars, sp_bars_to_measures
#include "core/winstr.h"            // join_folder, file_exists_utf8, read_file_bytes
#include "parse/song.h"             // difficulty_name
#include "stagetour/install.h"      // kStageTourAppId
#include "stagetour/package.h"
#include "stagetour/song_file.h"    // install_files, Decrypt
#include "store/chart_hash.h"       // ChartHash
#include "store/record_store.h"     // record_of
#include "ui/details_parts.h"       // kOpenInPathBuilderLabel, star_factor_text
#include "ui/theme.h"               // kBestPathColor, kDisabledButtonColor
#include "ui/library_jobs.h"        // StoreOpenProgress
#include "ui/library_model.h"       // LibraryRow, library_cell_text, kColumnAlbum
#include "ui/library_parts.h"       // kSafePathsName, kFoldersModalId
#include "ui/preview_controller.h"
#include "ui/preview_panel.h"       // kSongAudioUnreadLine

namespace uitest {

// Defined in uitest_batch_reports.cpp.
bool batch_search(ImGuiTestContext* ctx, const std::string& search);
void dismiss_done(ImGuiTestContext* ctx);
std::vector<ImGuiTable*> batch_confirm_tables(ImGuiTestContext* ctx);
// Defined in uitest_preview.cpp.
hydra::ui::PreviewController* open_sine_chart_details(ImGuiTestContext* ctx, const char* tag,
                                                      const std::string& file_name,
                                                      const std::vector<uint8_t>& stem);

namespace {

namespace st = hydra::stagetour;
using hydra::app::GameMode;
using hydra::ui::BackgroundJobsTestDoor;  // the background jobs, asked through the tests' door
using hydra::ui::JobKind;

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
// manifest (stinstall::manifest_listing) that lists every song of `songs`.
std::vector<uint8_t> package_listing(const std::vector<MadeUpSong>& songs, const std::vector<uint8_t>& song_file,
                                     const stbytes::Bytes16& key_md5) {
    std::vector<stinstall::ListedSong> listed;
    std::vector<std::string> ids;
    for (const MadeUpSong& song : songs) {
        listed.push_back({song.id, song.title, "Test Band"});
        ids.push_back(song.id);
    }
    return stinstall::package_with_manifest(stinstall::manifest_listing(listed, song_file), ids, song_file,
                                            key_md5);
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
// Every song of `songs` holds `song_file`. `manifest`, when given, is the
// package's manifest text in place of package_listing's. Returns the Steam
// folder.
std::string write_steam_with_install(const std::string& root, const std::vector<uint8_t>& song_file,
                                     const std::vector<MadeUpSong>& songs, const std::string& manifest = "") {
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
    stinstall::write_install(install, song_file,
                             [&songs, &manifest](const std::vector<uint8_t>& song, const stbytes::Bytes16& key_md5) {
                                 if (manifest.empty()) return package_listing(songs, song, key_md5);
                                 std::vector<std::string> ids;
                                 for (const MadeUpSong& s : songs) ids.push_back(s.id);
                                 return stinstall::package_with_manifest(manifest, ids, song, key_md5);
                             });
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

// The longest a test waits for a switch's open, in seconds.
constexpr double kSwitchWaitSeconds = 30;

// Waits out any scan asked for or running, such as the startup open's: the
// mode buttons are greyed until it ends. Its news leaves the status line,
// which would fade on its own clock and move what is under it.
void wait_open_scan(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    IM_CHECK(wait_until(ctx, [&] {
        return !h.app->request_scan && !BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan);
    }, kSwitchWaitSeconds));
    if (!h.app->status_is_problem()) h.app->dismiss_status();
    ctx->Yield(2);
}

// Clicks the toolbar's mode segment `label` and waits until the app is in
// `mode` with that mode's store open and no scan asked for or running. A
// switch's open asks for no scan, so a test that needs the new mode's rows
// scans after it.
void switch_mode(ImGuiTestContext* ctx, const char* label, GameMode mode) {
    Harness& h = harness(ctx);
    wait_open_scan(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    ctx->ItemClick(label);
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->game_mode() == mode && !h.app->mode_switch_pending() && h.app->store_ready();
    }, kSwitchWaitSeconds));
    wait_open_scan(ctx);
}

// Whether the open settings panel's checkbox `ref` is ticked.
bool ticked(ImGuiTestContext* ctx, const char* ref) {
    return (ctx->ItemInfo(ref).StatusFlags & ImGuiItemStatusFlags_Checked) != 0;
}

void test_stage_tour_main_task(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(),
                                                       std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)));
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
    const bool clone_hero_safe_paths = h.app->settings.safe_paths;

    // ---- Stage Tour, found through Steam ----
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    const st::InstallSearch install = h.app->stage_tour_install();
    IM_CHECK_NO_RET(install.found());
    // Stage Tour's settings file was absent (reset_app), and opened with the
    // defaults and no error.
    IM_CHECK_NO_RET(h.app->settings_error.empty());
    IM_CHECK_NO_RET(h.app->rules_error.empty());
    if (ctx->IsError()) return;
    // GC2: Clone Hero's store is closed now. Its files stay as they are until
    // the app goes back to Clone Hero.
    const auto clone_hero_db = database_files(h);

    // ---- The toolbar has no folder button ----
    // Hydra finds Stage Tour only through Steam, so Stage Tour's toolbar has
    // neither Clone Hero's folder button nor one of its own. Scan library is
    // found under the same ref, so the missing buttons are not a wrong ref.
    // The check fails if the toolbar draws a "Game folder..." button again.
    ctx->Yield();
    IM_CHECK_NO_RET(ctx->ItemExists("Scan library"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("Game folder..."));
    if (ctx->IsError()) return;

    // ---- The analysis settings: GC7 and the first half of GC3 ----
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    // Stage Tour keeps Safe paths, and its rules hold the cap and the song
    // speed but no fill setting.
    IM_CHECK_NO_RET(ctx->ItemExists("**/##safepaths"));
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kSafePathsName));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/##songspeed"));
    if (ctx->IsError()) return;
    // The cap row, named in Stage Tour's words, never Clone Hero's.
    IM_CHECK_NO_RET(ctx->ItemExists("**/##spcap"));
    IM_CHECK_NO_RET(on_screen(h, hydra::app::cap_name(GameMode::StageTour)));
    IM_CHECK_NO_RET(!on_screen(h, hydra::app::cap_name(GameMode::CloneHero)));
    if (ctx->IsError()) return;
    // A cap typed into the row is the one the confirm box shows, in the same
    // unit, and Reset to defaults puts it back.
    {
        const int cap = hydra::app::Settings::defaults(GameMode::StageTour).sp_cap + 1;
        ctx->ItemInputValue("**/##spcap", cap);
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.sp_cap == cap; }, 5));
        if (ctx->IsError()) return;
        std::string cap_line;
        for (const hydra::ui::detail::BatchConfirmLine& line :
             hydra::ui::detail::batch_confirm_lines(h.app->settings, GameMode::StageTour))
            if (line.setting == hydra::app::AnalysisSetting::SpCap) cap_line = line.value;
        IM_CHECK_NO_RET(cap_line.rfind(hydra::app::bars_text(cap), 0) == 0);
        if (ctx->IsError()) return;
        ctx->ItemClick("**/Reset to defaults");
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.sp_cap == hydra::kCloneHeroSpCap; }, 5));
        if (ctx->IsError()) return;
    }
    IM_CHECK_NO_RET(!ctx->ItemExists("**/##legacyfills"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/##earlyfillwindow"));
    // The panel shows its rows only, as Clone Hero's does: no note is drawn
    // under them. Each of the three notes Stage Tour's panel used to print is
    // named by a phrase built from the owners its words came from. The note on
    // the extra difficulties now sits in the Difficulty row's (?), which shows
    // only on hover (difficulty_help_text); the speed range is in the Song
    // speed row's (?) (song_speed_help_text), which never says "as the game's
    // menu allows". The check fails if any of the three is drawn again.
    {
        const std::vector<hydra::Difficulty>& offered = hydra::app::offered_difficulties(GameMode::StageTour);
        IM_CHECK(!offered.empty());
        if (ctx->IsError()) return;
        const hydra::GameRules& rules = hydra::app::game_rules(GameMode::StageTour);
        const std::string difficulty_note = std::string("offers ") + hydra::difficulty_name(offered.back()) +
                                            " to " + hydra::difficulty_name(offered.front());
        const std::string speed_note = std::to_string(rules.min_speed_percent) + "% to " +
                                       std::to_string(rules.max_speed_percent) + "%, as the game's menu allows";
        const std::string fills_note =
            "Hitting a fill's activation note starts " + hydra::app::power_name(GameMode::StageTour);
        IM_CHECK_NO_RET(!on_screen(h, difficulty_note));
        IM_CHECK_NO_RET(!on_screen(h, speed_note));
        IM_CHECK_NO_RET(!on_screen(h, fills_note));
    }
    // A change to Stage Tour's Safe paths, which Clone Hero's must not see.
    const bool stage_tour_safe_paths = h.app->settings.safe_paths;
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##safepaths");
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(h.app->settings.safe_paths, !stage_tour_safe_paths);
    if (ctx->IsError()) return;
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
    IM_CHECK(h.app->open_song_entry().has_value() && h.app->viewed.record.has_value() &&
             h.app->viewed.reading.has_value());
    if (ctx->IsError()) return;
    const hydra::HydraRecord& record = *h.app->viewed.record;
    const hydra::store::ChartHash song_id = h.app->open_song_entry()->md5;
    IM_CHECK_STR_EQ_NO_RET(song_id.text().c_str(), song.id);
    // The click's analysis is what Stage Tour's store now holds for the song.
    const hydra::store::RecordLookup stored = h.app->store->lookup_one(song_id, h.app->settings.profile());
    IM_CHECK_NO_RET(stored.status == hydra::store::RecordStatus::Ready);
    IM_CHECK_NO_RET(stored.record == hydra::store::record_of(song_id, record));
    IM_CHECK(!record.paths.empty());
    if (ctx->IsError()) return;
    const hydra::Path& best = record.best_path();

    // ---- Paths: the best score and the best path's activations ----
    IM_CHECK(record.optimal_score().has_value());
    if (ctx->IsError()) return;
    const std::string optimal = hydra::group_thousands(*record.optimal_score());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, optimal); }, 5));
    IM_CHECK_NO_RET(on_screen(h, best.pathstring()));
    // The Activations line the tab drew is the one Clone Hero's line gives
    // for the same path (build_activations): the count and what is left over,
    // with no fact after it.
    {
        const hydra::app::PathsTabCache::Details* drawn = h.app->details_ui.paths_tab.built_details();
        const hydra::Path* shown_path = h.app->details_ui.selected_path;
        IM_CHECK(drawn != nullptr && shown_path != nullptr && h.app->viewed.chords.has_value());
        if (ctx->IsError()) return;
        const std::string& line = drawn->activations.summary;
        const hydra::app::ActivationsView clone_hero =
            hydra::app::build_activations(*shown_path, record, nullptr, *h.app->viewed.chords, GameMode::CloneHero);
        IM_CHECK_NO_RET(!line.empty());
        IM_CHECK_STR_EQ_NO_RET(line.c_str(), clone_hero.summary.c_str());
        IM_CHECK_NO_RET(on_screen(h, line));
        IM_CHECK_NO_RET(!on_screen(h, line + hydra::app::kFactSeparator));
    }

    // ---- Preview: GC8 ----
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Preview");
    IM_CHECK(wait_until(ctx, [&] {
        return h.app->preview && !h.app->preview->loading() && h.app->preview->score_box().shown;
    }, 60));
    if (ctx->IsError()) return;
    hydra::ui::PreviewController& pc = *h.app->preview;
    IM_CHECK_NO_RET(!pc.has_error());
    IM_CHECK_NO_RET(!pc.scene().notes.empty());
    // The made-up install stores the song file as its audio blob, which is no
    // sound bank, so the whole song's sound failed and the Preview says so
    // under the highway, with the chart still drawn and no fatal error. The
    // line is the panel's constant; the reason (shown on hover, which this
    // runner does not read) is the audio half's own on the same install. The
    // test fails if the line is missing, if song_audio_error differs from the
    // audio half's reason, or if the highway or the notes are gone. A healthy
    // Stage Tour song needs a real sound bank, which this install lacks, so
    // that case is the live check's.
    {
        std::string reason;
        {
            // The install the Preview's load read from: the place the app
            // hands its Preview (AppState::stage_tour_finder), opened through
            // the one install opener under that same key, so this reads the
            // app's held install and does not replace it.
            const hydra::ui::StageTourPlace place = h.app->stage_tour_finder()();
            const std::shared_ptr<hydra::app::StageTourSongs> songs =
                hydra::app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id);
            reason = hydra::app::resolve_stagetour_preview_stems(*songs, song_id.text()).error;
        }
        IM_CHECK_NO_RET(!reason.empty());
        IM_CHECK_STR_EQ_NO_RET(pc.song_audio_error().c_str(), reason.c_str());
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, hydra::ui::kSongAudioUnreadLine); }, 5));
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(ctx->ItemExists("**/##highway_image"));
        IM_CHECK_NO_RET(!pc.has_error());
        IM_CHECK_NO_RET(!pc.has_audio());
        if (ctx->IsError()) return;
    }
    // Ready only when the Preview's replay of the path reaches the stored
    // total (PreviewScore).
    IM_CHECK_NO_RET(pc.scene().score.state == hydra::app::PreviewScore::State::Ready);
    // At the song's end the box reads the shown path's stored total, and the
    // stars that path earns under Stage Tour's rules.
    const hydra::Path* shown = record.all_paths().front();
    pc.seek_ms(pc.playback_end_ms());
    const hydra::app::PreviewScoreBox end = pc.score_box();
    IM_CHECK_NO_RET(end.available);
    IM_CHECK_STR_EQ_NO_RET(end.score.c_str(), hydra::group_thousands(shown->totalscore()).c_str());
    IM_CHECK_EQ_NO_RET(end.stars, hydra::path_stars(*shown, hydra::app::game_rules(GameMode::StageTour)));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, end.score));

    // ---- Stars: the cutoffs under Stage Tour's rules ----
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Stars");
    ctx->Yield(3);
    {
        const hydra::StarCutoffs sc = hydra::star_cutoffs(best, hydra::app::game_rules(GameMode::StageTour));
        IM_CHECK_NO_RET(on_screen(h, hydra::group_thousands(sc.chart_base_score)));
        // Each star's cutoff, in star order.
        const std::string text = visible_text(h);
        size_t at = 0;
        for (int stars = 1; stars <= sc.star_count; ++stars) {
            at = text.find(hydra::group_thousands(sc.cutoffs[stars - 1]), at);
            IM_CHECK_NO_RET(at != std::string::npos);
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
        if (ctx->IsError()) return;
        ctx->Yield(2);
        ctx->ItemClick(hydra::ui::detail::kOpenInPathBuilderLabel);
        ctx->Yield(2);
        IM_CHECK_EQ(launches.size(), size_t{1});
        if (ctx->IsError()) return;
        const hydra::app::PathBuilderSong expected{GameMode::StageTour, song_id.text()};
        IM_CHECK_STR_EQ_NO_RET(launches[0].first.c_str(), hydra::app::kPathBuilderExe);
        IM_CHECK_NO_RET(launches[0].second == hydra::app::path_builder_args(expected));
        // And the builder reads that line back as this Stage Tour song.
        const hydra::app::PathBuilderArgs read = hydra::app::read_path_builder_args(launches[0].second);
        IM_CHECK_NO_RET(read.error.empty());
        IM_CHECK_NO_RET(read.song == std::optional<hydra::app::PathBuilderSong>(expected));
        IM_CHECK_NO_RET(!h.app->status_is_problem());
    }

    // ---- GC2: nothing Stage Tour reached Clone Hero's database ----
    IM_CHECK_NO_RET(database_files(h) == clone_hero_db);

    // ---- Back to Clone Hero: the second half of GC3 ----
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    // Clone Hero's own rules are back, and its Safe paths is as it was before
    // Stage Tour's changed.
    IM_CHECK_NO_RET(ctx->ItemExists("**/##spcap"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/##legacyfills"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/##earlyfillwindow"));
    if (ctx->IsError()) return;
    IM_CHECK_EQ_NO_RET(ticked(ctx, "**/##safepaths"), clone_hero_safe_paths);
    IM_CHECK_EQ_NO_RET(h.app->settings.safe_paths, clone_hero_safe_paths);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// ---- The Paths and Stars tabs, drawn as Clone Hero draws them ----

// The Stage Tour song the Paths tab cases open: stinstall::late_rich_fills_chart
// says what it holds and why its best path squeezes a phrase chord.
std::vector<uint8_t> song_with_late_rich_fills() { return stchart::song_file(stinstall::late_rich_fills_chart()); }

// Whether any gold is drawn in the Paths tab's details column above its first
// activation row: the timeline strip's marks (render_timeline in
// paths_tab.cpp), the only gold there.
bool timeline_drawn(ImGuiTestContext* ctx) {
    ImGuiWindow* details = window_named("##pathdetails");
    if (!details || !ctx->ItemExists("**/##act1")) return false;
    const float row_top = ctx->ItemInfo("**/##act1").RectFull.Min.y;
    const ImU32 gold = ImGui::GetColorU32(hydra::ui::kBestPathColor);
    for (const ImDrawVert& v : details->DrawList->VtxBuffer)
        if (v.col == gold && v.pos.y < row_top) return true;
    return false;
}

// Stage Tour's Paths tab draws everything Clone Hero's draws, for the user's
// choice "Show them, as Clone Hero does": the best all-0 path, each path's
// timing, the Effective figures switch, Expand all, the timeline strip, Copy
// path and "Hide backend rows beyond". It draws no Multiplier squeeze line,
// because no Stage Tour chord can have one (can_have_multiplier_squeeze). Its
// Stars tab draws Clone Hero's layout with Stage Tour's own factors
// (GameRules::star_multipliers) and cutoffs (star_cutoffs). Every expected
// text is the view the tab drew, the engine's record or the owner that words
// it; "1.75" is Stage Tour's third factor, which must not be cut to one
// decimal.
void test_stage_tour_paths_and_stars(ImGuiTestContext* ctx) {
    using Group = hydra::app::PathButtonView::Group;
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"paths_song", "Paths Tab Song"};
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_late_rich_fills(), {song});
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_titled(ctx, song.title, song.title);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);  // lands on Paths
    if (ctx->IsError()) return;
    IM_CHECK(h.app->viewed.record.has_value() && !h.app->viewed.record->paths.empty());
    if (ctx->IsError()) return;
    ctx->Yield(2);

    // ---- The path list, as the tab drew it ----
    const hydra::app::PathButtonsView& list = h.app->details_ui.paths_tab.buttons(
        *h.app->viewed.record, h.app->record_generation.n, h.app->settings.depth_mode, h.app->settings.depth_value);
    bool has_allzero = false;
    bool has_timing = false;
    for (const hydra::app::PathButtonView& b : list.buttons) {
        IM_CHECK_NO_RET(on_screen(h, b.title));
        if (!b.timing.empty()) {
            has_timing = true;
            IM_CHECK_NO_RET(on_screen(h, b.timing));
        }
        if (!b.fold.empty()) IM_CHECK_NO_RET(on_screen(h, b.fold));
        if (b.group == Group::AllZero) has_allzero = true;
    }
    // The song is built so the list holds an all-0 path of its own, and so
    // the best path's Stage Power ends dead on a phrase chord, which it
    // squeezes in or out at 0 ms (song_with_late_rich_fills says how) and so
    // shows a timing; without them this case would check nothing.
    IM_CHECK_NO_RET(has_allzero);
    IM_CHECK_NO_RET(has_timing);
    IM_CHECK_NO_RET(on_screen(h, hydra::app::kBestAllZeroLabel));

    // ---- The activations' controls, the folds and the footer ----
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Effective figures"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Expand all"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Copy path"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Hide backend rows beyond##backendlimit"));
    IM_CHECK_NO_RET(on_screen(h, "Hide backend rows beyond"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(timeline_drawn(ctx));
    // No Multiplier squeeze line: neither the fold nor the grey heading an
    // empty one draws.
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Multiplier squeeze##mult"));
    IM_CHECK_NO_RET(!on_screen(h, "Multiplier squeeze"));

    // ---- The squeeze's safe or short tag ----
    // The user's words: "why is there no safe/short badge? i never asked for
    // that to be removed". The shown path's first squeeze the engine gives a
    // row for (squeeze_window_ends), its activation opened: the squeeze's
    // badge carries a tag that starts with the row's safe sum as format_ms
    // writes it and is short exactly when the row is (WindowEnds::is_short),
    // the tag is on screen, and Stage Tour draws no Dynamic Hit Window row.
    {
        const hydra::Path* path = h.app->details_ui.selected_path;
        IM_CHECK(path != nullptr && h.app->viewed.chords.has_value());
        if (ctx->IsError()) return;
        std::vector<hydra::Activation> acts;
        for (const hydra::Activation& act : path->walk_activations()) acts.push_back(act);
        const hydra::SongTiming* timing = h.app->viewed.timing ? &*h.app->viewed.timing : nullptr;
        size_t found_act = acts.size();
        size_t found_k = 0;
        std::optional<hydra::WindowEnds> row;
        for (size_t i = 0; i < acts.size() && !row; ++i)
            for (size_t k = 0; k < acts[i].sqinouts.size() && !row; ++k) {
                row = hydra::squeeze_window_ends(acts[i], k, *h.app->viewed.chords, timing,
                                                 h.app->settings.rules.sqout_rule);
                if (row) {
                    found_act = i;
                    found_k = k;
                }
            }
        // The song is built so the best path's last activation squeezes a
        // phrase chord (song_with_late_rich_fills); without a row this case
        // would check nothing.
        IM_CHECK(row.has_value());
        if (ctx->IsError()) return;
        const hydra::app::PathsTabCache::Details* d = h.app->details_ui.paths_tab.built_details();
        IM_CHECK(d != nullptr && d->activations.acts.size() == acts.size());
        if (ctx->IsError()) return;
        // A click on an open row closes it, so only a closed row is clicked.
        const hydra::app::PathsTabUi& ui = h.app->details_ui.paths_tab.ui();
        if (found_act >= ui.act_open.size() || !ui.act_open[found_act]) {
            const std::string row_ref = "**/##act" + std::to_string(d->activations.acts[found_act].number);
            ctx->ItemClick(row_ref.c_str());
            ctx->Yield(2);
        }
        const hydra::app::PathsTabCache::Details* open = h.app->details_ui.paths_tab.built_details();
        IM_CHECK(open != nullptr && open->activations.acts.size() == acts.size());
        if (ctx->IsError()) return;
        // The squeeze's badge: the badges run one per badge_timings entry, and
        // that list keeps the squeezes in sqinouts order.
        const std::vector<hydra::ActivationTiming> timings = acts[found_act].badge_timings();
        const hydra::app::ActivationRowView& av = open->activations.acts[found_act];
        IM_CHECK_EQ(av.badges.size(), timings.size());
        if (ctx->IsError()) return;
        size_t badge = timings.size();
        for (size_t b = 0, squeeze = 0; b < timings.size() && badge == timings.size(); ++b)
            if (timings[b].part != hydra::TimingPart::EarlyFill && squeeze++ == found_k) badge = b;
        IM_CHECK(badge < timings.size());
        if (ctx->IsError()) return;
        const std::optional<hydra::app::BadgeTag>& tag = av.badges[badge].tag;
        IM_CHECK(tag.has_value());
        if (ctx->IsError()) return;
        IM_CHECK_EQ_NO_RET(tag->is_short, row->is_short());
        const std::string figure = hydra::format_ms(std::fabs(row->safe_ms));
        IM_CHECK_NO_RET(tag->text.substr(0, figure.size()) == figure);
        IM_CHECK_NO_RET(on_screen(h, tag->text));
        IM_CHECK_NO_RET(!on_screen(h, hydra::app::kDynamicHitWindowLabel));
    }

    // ---- Stars: Clone Hero's layout, Stage Tour's factors ----
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Stars");
    ctx->Yield(3);
    const hydra::GameRules& game = hydra::app::game_rules(GameMode::StageTour);
    const hydra::StarCutoffs sc = hydra::star_cutoffs(h.app->viewed.record->best_path(), game);
    IM_CHECK_EQ_NO_RET(sc.star_count, game.star_count);
    const std::string text = visible_text(h);
    IM_CHECK_NO_RET(text.find(hydra::group_thousands(sc.chart_base_score)) != std::string::npos);
    const size_t table_at = text.find(hydra::app::kAverageMultiplierLabel);
    IM_CHECK_NO_RET(table_at != std::string::npos);
    IM_CHECK_NO_RET(text.find("Cutoff", table_at) != std::string::npos);
    IM_CHECK_NO_RET(text.find("1.75", table_at) != std::string::npos);
    if (ctx->IsError()) return;
    // Each of the game's rows, in order: its number, or Gold for the last
    // one, then its factor and its cutoff.
    size_t at = table_at;
    for (int stars = 1; stars <= sc.star_count; ++stars) {
        at = text.find(hydra::app::star_row_text(stars, game), at);
        IM_CHECK_NO_RET(at != std::string::npos);
        if (ctx->IsError()) return;
        at = text.find(hydra::ui::detail::star_factor_text(game.star_multipliers[stars - 1]), at);
        IM_CHECK_NO_RET(at != std::string::npos);
        if (ctx->IsError()) return;
        at = text.find(hydra::group_thousands(sc.cutoffs[stars - 1]), at);
        IM_CHECK_NO_RET(at != std::string::npos);
        if (ctx->IsError()) return;
    }
    IM_CHECK_NO_RET(text.find("Gold", table_at) != std::string::npos);
    // The headline words the best path's count under the same rules.
    IM_CHECK_NO_RET(on_screen(h, "Optimal path" + std::string(hydra::app::kFactSeparator) +
                                     hydra::app::star_count_text(
                                         hydra::path_stars(h.app->viewed.record->best_path(), game), game)));
    if (ctx->IsError()) return;

    // ---- The search reads stars: under the open game, and again on a switch ----
    h.app->set_search("stars:6");
    IM_CHECK_EQ_NO_RET(h.app->library.query().errors.size(), size_t{1});
    h.app->set_search("stars:gold");
    IM_CHECK_NO_RET(h.app->library.query().errors.empty());
    IM_CHECK_NO_RET(h.app->library.query().stars == std::optional<int>(game.star_count));
    ctx->SetRef("//Hydra");
    switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
    if (ctx->IsError()) return;
    IM_CHECK_STR_EQ_NO_RET(h.app->search.c_str(), "stars:gold");
    IM_CHECK_EQ_NO_RET(h.app->library.query().errors.size(), size_t{1});
    IM_CHECK_NO_RET(!h.app->library.query().stars.has_value());
    h.app->set_search("");
}

// Stage Tour on a made-up install of one song, switched to and scanned: the
// Steam folder `steam` (write_steam_with_install) is found through the Steam
// seam and its songs read through the pass-through decryptor, both seams set
// while this lives. It checks the library holds that one row. A test checks
// ctx->IsError() after making one.
struct OneSongStageTour {
    ScopedHook steam_seam;
    ScopedHook decrypt_seam;

    OneSongStageTour(ImGuiTestContext* ctx, const std::string& steam)
        : steam_seam(hydra::ui::set_steam_folder_for_test, steam),
          decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough) {
        switch_mode(ctx, "Stage Tour", GameMode::StageTour);
        if (ctx->IsError()) return;
        scan_library(ctx);
        if (ctx->IsError()) return;
        IM_CHECK_EQ_NO_RET(harness(ctx).app->library.rows().size(), size_t{1});
    }
};

// ---- The library scan fills Hydra's chart store ----

// The app's Stage Tour library scan stores a current copy of every chart the
// package holds, the song the game does not list included. So after the scan,
// a read of each song in the package index through the install the app holds
// (StageTourSongs::song_file) is served from the store: the install's
// charts-decrypted and decryptor-opens counts stay where the scan left them,
// and each read gives the song file the install holds. The store starts
// absent, so nothing an earlier test stored can answer for the scan. The
// hidden song is read by nothing but the scan, so it pins the scan even if
// something after it reads the listed song. It fails if the scan job stops
// going through the filling StageTourSongs::scan, or if that scan skips a song
// the game hides.
void test_stage_tour_scan_fills_store(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong listed{"store_listed", "Stored Listed Song"};
    const MadeUpSong hidden{"store_hidden", "Stored Hidden Song"};
    const std::vector<uint8_t> song_file = song_with_fill();
    // The manifest lists the first song only; the package holds both.
    const std::string manifest = stinstall::manifest_listing({{listed.id, listed.title, "Test Band"}}, song_file);
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_file, {listed, hidden}, manifest);
    const std::string store_folder = hydra::app::stage_tour_chart_folder();
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::u8path(store_folder), ec);
    IM_CHECK_NO_RET(!hydra::is_directory_utf8(store_folder));
    if (ctx->IsError()) return;

    const OneSongStageTour stage_tour(ctx, steam);  // the listed song's one row
    if (ctx->IsError()) return;
    // The install the scan read: the place the app hands its jobs
    // (AppState::stage_tour_finder), opened through the one install opener
    // under that same key, so this is the app's held install.
    const hydra::ui::StageTourPlace place = h.app->stage_tour_finder()();
    const std::shared_ptr<hydra::app::StageTourSongs> songs =
        hydra::app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id);
    IM_CHECK_EQ_NO_RET(songs->index().songs.size(), size_t{2});
    if (ctx->IsError()) return;
    const uint64_t opens = songs->decryptor_opens();
    const uint64_t decrypted = songs->charts_decrypted();
    for (const st::PackageSong& s : songs->index().songs) IM_CHECK_NO_RET(songs->song_file(s.id) == song_file);
    IM_CHECK_EQ_NO_RET(songs->charts_decrypted(), decrypted);
    IM_CHECK_EQ_NO_RET(songs->decryptor_opens(), opens);
}

// ---- The scan strip in Stage Tour ----

// Scan library in Stage Tour starts a scan, and its strip counts no folders,
// because Stage Tour's songs sit in none. The scan is held before it reads
// anything, so it has no count to show yet: the strip draws its time and
// Cancel. It fails if the strip shows Clone Hero's folders line, or if the
// click starts no scan.
void test_stage_tour_scan_strip(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"strip_song", "Scan Strip Song"};
    const OneSongStageTour stage_tour(ctx, write_steam_with_install(h.stagetour_dir, song_with_fill(), {song}));
    if (ctx->IsError()) return;
    ScanHold hold;
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Scan library");
    ctx->Yield(3);
    IM_CHECK_RETV(h.app->scan_running(), );
    const hydra::ui::ScanProgress p = *BackgroundJobsTestDoor::jobs(*h.app).scan_snapshot();
    IM_CHECK_NO_RET(p.phase == hydra::ui::ScanProgress::Phase::Enumerating);
    ImGuiWindow* strip = ctx->WindowInfo("//Hydra/##scanstrip").Window;
    IM_CHECK_RETV(strip != nullptr && strip->WasActive, );
    IM_CHECK_NO_RET(text_drawn(h, " elapsed"));
    IM_CHECK_NO_RET(!on_screen(h, hydra::ui::detail::scan_folders_found_text(p.folders_seen)));
    IM_CHECK_STR_EQ_NO_RET(
        hydra::ui::detail::scan_strip_line(p, hydra::app::game_rules(GameMode::StageTour)).c_str(), "");
    hold.release();
    wait_open_scan(ctx);
    IM_CHECK_NO_RET(h.app->last_scan.has_value() && h.app->last_scan->charts_found == 1);
}

// ---- The startup's scan of the library the window does not have open ----

// "auto scan both libraries on startup" (session
// e9d7e7c6-8e21-4827-88e2-8b996d90625e). A start in Clone Hero scans Stage
// Tour's library too, and that scan's strip is worded in Stage Tour's words
// (no folders line), shows its elapsed time and Cancel, and keeps the mode
// buttons greyed while it runs. "Stage Tour tab only" (session
// 89dc36b0-da5b-44ab-a547-79f1d61fcc9e): once it ends, its done sentence goes
// on Stage Tour's own status line and shows only on Stage Tour's tab, with its
// fade timed from the first time that tab draws it. Clone Hero starts with no
// chart folder, so the one scan is Stage Tour's, which the test holds to read
// the strip. It fails if the strip shows Clone Hero's folders line, if the
// switch stays enabled, if the sentence is drawn on Clone Hero's tab or sits
// on Clone Hero's line (one status line shared by both tabs fails here, after
// the switch back), if Stage Tour's tab does not draw it, or if Stage Tour's
// tab does not draw it again when reopened inside its fade.
void test_other_library_scan_strip(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"other_strip_song", "Other Strip Song"};
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(), {song});
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
    h.app.reset();
    hydra::app::Settings s = hydra::app::Settings::load_file(h.ini_path);
    s.chartfolders.clear();
    IM_CHECK_NO_RET(s.save_file(h.ini_path));
    ScanHold hold;
    start_app(h, /*search_installs=*/true);
    h.app->set_render_device(h.device.Get(), h.context.Get());
    h.app->wait_store_open();
    IM_CHECK_RETV(!h.app->store_open_failed(), );
    IM_CHECK_RETV(h.app->game_mode() == GameMode::CloneHero, );
    IM_CHECK_RETV(wait_until(ctx, [&] { return h.app->other_library_scan_held(); }, kSwitchWaitSeconds), );
    IM_CHECK_RETV(wait_until(ctx, [&] { return hold.held() == 1; }, kSwitchWaitSeconds), );
    ctx->Yield(3);

    // Clone Hero's own scan is not what runs.
    IM_CHECK_NO_RET(!h.app->scan_running());
    IM_CHECK_NO_RET(h.app->other_library_scan().has_value());
    IM_CHECK_NO_RET(h.app->other_library_scan()->mode == GameMode::StageTour);
    const std::optional<hydra::ui::ScanProgress> p = h.app->other_library_scan_progress();
    IM_CHECK_RETV(p.has_value(), );
    IM_CHECK_NO_RET(text_drawn(h, " elapsed"));
    IM_CHECK_NO_RET(!on_screen(h, hydra::ui::detail::scan_folders_found_text(p->folders_seen)));
    IM_CHECK_NO_RET(!h.app->can_switch_mode());

    hold.release();
    const std::string done =
        hydra::ui::detail::scan_done_text(1, hydra::app::game_rules(GameMode::StageTour));
    IM_CHECK_RETV(wait_until(ctx, [&] { return !h.app->other_library_scan_held(); }, kSwitchWaitSeconds), );
    ctx->Yield(3);
    IM_CHECK_NO_RET(h.app->can_switch_mode());
    // Clone Hero's tab, frames after the scan was collected: the sentence is
    // on Stage Tour's line, not Clone Hero's, and not drawn.
    IM_CHECK_NO_RET(h.app->status_message() != done);
    IM_CHECK_NO_RET(h.app->status_line(GameMode::StageTour).message == done);
    IM_CHECK_NO_RET(!text_drawn(h, done));
    // Said once: the result is let go with the sentence.
    IM_CHECK_NO_RET(!h.app->other_library_scan()->result.has_value());

    // Stage Tour's tab draws it.
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Stage Tour");
    IM_CHECK_RETV(wait_until(ctx, [&] { return text_drawn(h, done); }, kSwitchWaitSeconds), );
    IM_CHECK_NO_RET(h.app->game_mode() == GameMode::StageTour);
    IM_CHECK_NO_RET(h.app->status_message() == done);
    IM_CHECK_NO_RET(!h.app->status_is_problem());

    // Back on Clone Hero's tab, the sentence is neither drawn nor on its line.
    ctx->ItemClick("Clone Hero");
    IM_CHECK_RETV(wait_until(ctx, [&] { return h.app->game_mode() == GameMode::CloneHero && h.app->can_switch_mode(); },
                             kSwitchWaitSeconds), );
    ctx->Yield(3);
    IM_CHECK_NO_RET(!text_drawn(h, done));
    IM_CHECK_NO_RET(h.app->status_message() != done);

    // Stage Tour's tab again, still inside the fade that started when it was
    // first drawn: drawn again. A failure of the first check means the
    // switches took longer than the fade, not that the line was lost.
    IM_CHECK_RETV(ImGui::GetTime() - h.app->library_ui.status_fade(GameMode::StageTour).shown_at <
                      hydra::ui::AppState::kStatusFadeSeconds, );
    ctx->ItemClick("Stage Tour");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return text_drawn(h, done); }, kSwitchWaitSeconds));
    IM_CHECK_NO_RET(h.app->game_mode() == GameMode::StageTour);
}

// Only the real window's live session searches the real install at start
// (searches_real_install). A headless live session (hydra_uitest --live, the
// MCP server's headless mode) and a checked-in test keep the folder that never
// exists, so the startup's Stage Tour scan finds no install even with a Steam
// tree the test wrote in reach. test_other_library_scan_strip shows the same
// tree is found when the start searches. It fails if a headless live start
// searches for the install.
void test_headless_live_start_searches_no_install(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"headless_live_song", "Headless Live Song"};
    // Not in h.stagetour_dir: the reset below removes that folder, and the
    // tree must still be there for a search to find it.
    const std::string steam = write_steam_with_install(hydra::join_folder(h.temp_dir, "headless live steam"),
                                                       song_with_fill(), {song});
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    const bool live_before = h.live;
    h.live = true;
    IM_CHECK_NO_RET(!searches_real_install(h));
    reset_app(h);
    h.live = live_before;
    IM_CHECK_RETV(wait_until(ctx, [&] { return h.app->other_library_scan().has_value(); },
                             kSwitchWaitSeconds), );
    IM_CHECK_NO_RET(h.app->other_library_scan()->mode == GameMode::StageTour);
    IM_CHECK_NO_RET(h.app->other_library_scan()->skip ==
                    hydra::ui::AppState::OtherLibraryScanSkip::NoStageTourInstall);
    IM_CHECK_NO_RET(!h.app->other_library_scan_held());
}

// ---- The library's Album and Charter columns ----

// Stage Tour's library table draws Album and Charter, filled from the game's
// song list, for the user's choice "Add Album and Charter", and both make way
// for the song panel as Clone Hero's do. Each cell's expected text is the
// library's own (library_cell_text), and the manifest names an album and
// charters whose words are neither header's.
void test_stage_tour_album_charter(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"album_song", "Album Column Song"};
    const std::string manifest = std::string(R"({"Songs": {")") + song.id + R"(": {"Song": {"Name": ")" + song.title +
                                 R"(", "Artist": "Test Band", "Album": "Night Tapes"},)" +
                                 R"( "Chart": {"Author": ["Pat Example", "Lee Example"]}}}})";
    const OneSongStageTour stage_tour(ctx,
                                      write_steam_with_install(h.stagetour_dir, song_with_fill(), {song}, manifest));
    if (ctx->IsError()) return;
    const hydra::ui::LibraryRow& row = h.app->library.rows().front();
    const std::string album = hydra::ui::library_cell_text(row, hydra::ui::kColumnAlbum);
    const std::string charter = hydra::ui::library_cell_text(row, hydra::ui::kColumnCharter);
    IM_CHECK_NO_RET(!album.empty() && !charter.empty());
    if (ctx->IsError()) return;

    // The song panel is closed: both headers and both cells are drawn.
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, "Album") && on_screen(h, "Charter"); }, 5));
    IM_CHECK_NO_RET(on_screen(h, album));
    // A charter too wide for its cell is drawn cut straight to the screen,
    // leaving no text behind (draw_cut_text, ui/widgets.h), and its full text
    // shows only in the tooltip the cut cell carries. So, as the library
    // test's folder_under_title does for a cut folder, the mouse rests on the
    // row's Charter cell while the frame's text is read, and is put back after.
    // A charter that fits is in the frame's text either way. With no song
    // open and Album shown the row is one line (render_table's title_line and
    // artist_line, ui/library_table.cpp), so the mouse rests at its middle.
    if (ctx->IsError()) return;
    const ImGuiTestItemInfo charter_header = ctx->ItemInfo("//Hydra/**/Charter");
    const ImGuiTestItemInfo song_row = ctx->ItemInfo(("//Hydra/**/" + escape_ref(row.title)).c_str());
    if (ctx->IsError()) return;
    const ImVec2 back = ImGui::GetIO().MousePos;
    ctx->MouseMoveToPos(ImVec2(charter_header.RectFull.GetCenter().x, song_row.RectFull.GetCenter().y));
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, charter); }, 5));
    if (ctx->IsError()) return;
    if (ImGui::IsMousePosValid(&back)) ctx->MouseMoveToPos(back);

    // The song panel opens: both columns make way, and the album goes under
    // the artist.
    open_titled(ctx, song.title, song.title);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !on_screen(h, "Charter"); }, 5));
    IM_CHECK_NO_RET(on_screen(h, album));
}

// The open game's library table, found by the id render_table gives it
// (library_table_id) through its scrolling child window.
ImGuiTable* open_library_table(const Harness& h) {
    const char* id = hydra::ui::detail::library_table_id(*h.app);
    ImGuiContext& g = *ImGui::GetCurrentContext();
    for (int i = 0; i < g.Tables.GetMapSize(); ++i)
        if (ImGuiTable* t = g.Tables.TryGetMapData(i))
            if (t->InnerWindow && std::strstr(t->InnerWindow->Name, id)) return t;
    return nullptr;
}

// Stage Tour's library rows are one line unless a song is open, as Clone
// Hero's are. With no song open and Album shown, a row is one text line of
// the table's font and no length is drawn under its title. With a song open,
// the rows are two lines tall and the length the scan read (length_line)
// sits under the title. It fails if the install's rows are two lines with
// no song open.
void test_stage_tour_row_height(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const MadeUpSong song{"row_song", "Row Height Song"};
    const OneSongStageTour stage_tour(ctx, write_steam_with_install(h.stagetour_dir, song_with_fill(), {song}));
    if (ctx->IsError()) return;
    // Copies: the rows may reload while the song opens.
    const std::string title = h.app->library.rows().front().title;
    const std::string artist = h.app->library.rows().front().artist;
    const std::string length = hydra::ui::length_line(h.app->library.rows().front());
    IM_CHECK_NO_RET(!title.empty() && !artist.empty() && !length.empty());
    if (ctx->IsError()) return;
    // Whether the frame's text holds the length after the row's title and
    // before its artist: the Title cell's second line. The library is drawn
    // before the song panel, so the panel's own length comes after the row.
    const auto length_under_title = [&] {
        const std::string all = visible_text(h);
        const size_t title_at = all.find(title);
        if (title_at == std::string::npos) return false;
        const size_t artist_at = all.find(artist, title_at + title.size());
        const size_t length_at = all.find(length, title_at + title.size());
        return artist_at != std::string::npos && length_at != std::string::npos && length_at < artist_at;
    };

    // No song open, Album shown: one line, and no length under the title.
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, "Album") && on_screen(h, title); }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->details_open());
    ImGuiTable* table = open_library_table(h);
    IM_CHECK_RETV(table != nullptr, );
    // The line height of the font the table's rows are drawn in.
    const float line_h = table->InnerWindow->FontRefSize;
    IM_CHECK_EQ_NO_RET(table->RowMinHeight, line_h);
    IM_CHECK_NO_RET(!length_under_title());
    const float closed_h = table->RowMinHeight;

    // A song open: two lines, with the length under the title.
    if (ctx->IsError()) return;
    open_titled(ctx, title, title);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return table->RowMinHeight > closed_h; }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_GE_NO_RET(table->RowMinHeight, line_h * 2.0f);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, length_under_title, 5));
}

// A Stage Tour settings file Hydra refuses opens Stage Tour on Stage Tour's
// own defaults (Settings::defaults), with the file's error, not on a bare
// Settings.
void test_stage_tour_bad_settings_file(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(),
                                                       std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)));
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
    // The case tells the two apart only while Stage Tour's defaults differ
    // from a bare Settings.
    const hydra::app::Settings stage_tour_defaults = hydra::app::Settings::defaults(GameMode::StageTour);
    IM_CHECK_NO_RET(stage_tour_defaults.view_difficulty != hydra::app::Settings{}.view_difficulty);
    if (ctx->IsError()) return;
    // A line with no '=' is one the settings reader refuses.
    testtemp::write_bytes(h.stagetour_ini_path, bytes_of("not a setting\n"));

    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!h.app->settings_error.empty());
    IM_CHECK_STR_EQ_NO_RET(h.app->settings.view_difficulty.c_str(), stage_tour_defaults.view_difficulty.c_str());
}

// ---- The window while a mode switch waits for the new mode's store ----

// The made-up Stage Tour install of kSongs, found through the Steam seam and
// read through the pass-through decryptor while this lives, so a switch to
// Stage Tour opens Stage Tour's store.
struct StageTourInstalled {
    ScopedHook steam_seam;
    ScopedHook decrypt_seam;

    explicit StageTourInstalled(Harness& h)
        : steam_seam(hydra::ui::set_steam_folder_for_test,
                     write_steam_with_install(h.stagetour_dir, song_with_fill(),
                                              std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)))),
          decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough) {}
};

// Every label a store open's box can show on a library file that needs no
// upgrade: StoreOpenProgress::label for each step.
std::vector<std::string> open_labels() {
    using Step = hydra::ui::StoreOpenProgress::Step;
    std::vector<std::string> out;
    for (Step step : {Step::Opening, Step::ConvertingRecords, Step::ReadingSavedPaths, Step::ReadingCharts,
                      Step::ReadingResults}) {
        hydra::ui::StoreOpenProgress p;
        p.step = step;
        out.push_back(p.label());
    }
    return out;
}

// Whether the last frame drew any of open_labels().
bool open_box_on_screen(Harness& h) {
    for (const std::string& label : open_labels())
        if (on_screen(h, label)) return true;
    return false;
}

// The shortest title among the library's rows: the least likely to be cut
// in its cell, so a frame that draws the row holds the whole title.
std::string shortest_title(const hydra::ui::AppState& app) {
    std::string out;
    for (const hydra::ui::LibraryRow& row : app.library.rows())
        if (!row.title.empty() && (out.empty() || row.title.size() < out.size())) out = row.title;
    return out;
}

// Whether the app is in `mode` with nothing left of a switch: that mode's
// store open, or for Stage Tour with no install, no store to open.
bool switched_to(const Harness& h, GameMode mode) {
    return h.app->game_mode() == mode && !h.app->mode_switch_pending() &&
           (h.app->store_ready() || h.app->stage_tour_without_install());
}

// `s` as the bytes Settings::save_file writes, through a scratch file beside
// the harness's settings file. Two settings that save the same bytes hold the
// same values.
std::vector<uint8_t> saved_bytes(const Harness& h, const hydra::app::Settings& s) {
    const std::string path = h.ini_path + ".compare";
    if (!s.save_file(path, GameMode::CloneHero)) return {};
    return hydra::read_file_bytes(path);
}

// The colours of every vertex the item `ref` drew inside its rectangle last
// frame, read from its window's draw list.
std::set<ImU32> drawn_colours(ImGuiTestContext* ctx, const char* ref) {
    std::set<ImU32> out;
    const ImGuiTestItemInfo info = ctx->ItemInfo(ref);
    if (info.ID == 0 || info.Window == nullptr) return out;
    for (const ImDrawVert& v : info.Window->DrawList->VtxBuffer)
        if (info.RectFull.Contains(v.pos)) out.insert(v.col);
    return out;
}

// Rests the mouse in the main window's top-left corner, inside its padding,
// where it hovers no control, so no control draws its hovered colour.
void mouse_to_corner(ImGuiTestContext* ctx) {
    ImGuiWindow* main = ctx->GetWindowByRef("//Hydra");
    if (main == nullptr) return;
    ctx->MouseMoveToPos(ImVec2(main->Pos.x + 2.0f, main->Pos.y + 2.0f));
}

// While a switch to Stage Tour waits on its held open, nothing on the window
// answers: a library row, typing in the search box, the analysis settings,
// "Manage folders..." and a row of the open path report each leave no song
// open, the search as it was, the settings as they were, no dialog on screen
// and no selection. Once the open is let go, Stage Tour has no song selected.
// It fails if any one of those controls gets through the lock (run_frame).
void test_mode_switch_locks_the_window(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    // A path report on the first chart, its window shut for now: in this
    // runner a report window draws over the main window.
    const std::string first = "\"" + h.app->library_row_at(0).title + "\"";
    IM_CHECK_RETV(batch_search(ctx, first), );
    dismiss_done(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_RETV(h.app->path_report.result != nullptr && !h.app->path_report.result->paths.empty(), );
    IM_CHECK_RETV(!h.app->path_report.window_open, );
    const StageTourInstalled install(h);
    const std::string search_before = h.app->search;
    const std::vector<uint8_t> settings_before = saved_bytes(h, h.app->settings);
    IM_CHECK_RETV(!settings_before.empty(), );
    const int folder_count = static_cast<int>(h.app->settings.chartfolders.size());

    OpenGate gate(OpenHold::LibraryRead);
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Stage Tour");
    IM_CHECK_RETV(wait_until(ctx, [&] { return gate.started() > 0; }, 30), );
    IM_CHECK_RETV(h.app->mode_switch_pending() && h.app->game_mode() == GameMode::CloneHero, );

    // After each try: nothing changed, and the switch still waits.
    const auto nothing_got_through = [&](const char* what) {
        ctx->Yield(2);
        const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        const bool through = h.app->open_song_entry().has_value() || h.app->details_open() ||
                             h.app->search != search_before || saved_bytes(h, h.app->settings) != settings_before ||
                             window_named(hydra::ui::detail::kFoldersModalId) != nullptr || popup;
        if (through) IM_ERRORF("the lock let a control through: %s", what);
        IM_CHECK_NO_RET(h.app->mode_switch_pending());
    };

    // The search still narrows the table to the report's chart, so the row
    // clicked is the first one the table shows.
    ctx->SetRef("//Hydra");
    IM_CHECK_RETV(h.app->library_shown_count() > 0, );
    const std::string row = library_row_ref(*h.app, h.app->library_view_order()[0]);
    IM_CHECK_RETV(!row.empty(), );
    ctx->ItemClick(row.c_str());
    nothing_got_through("a library row");
    if (ctx->IsError()) return;

    ctx->SetRef("//Hydra");
    ctx->ItemClick("**/##search");
    ctx->KeyCharsAppend("zzqx");
    nothing_got_through("typing in the search box");
    if (ctx->IsError()) return;

    ctx->SetRef("//Hydra");
    const bool column_was_open = h.app->library_ui.settings_column_open;
    ctx->ItemClick("###analysissettings");
    ctx->Yield(2);
    // The click neither opens nor folds the settings column.
    if (h.app->library_ui.settings_column_open != column_was_open)
        IM_ERRORF("the lock let a control through: %s", "the analysis settings button");
    // Had the column opened, a box on it is what an edit would click.
    if (ImGuiWindow* column = settings_column(ctx)) {
        ctx->SetRef(column);
        ctx->ItemClick("**/##prodrums");
    }
    nothing_got_through("a box on the analysis settings");
    if (ctx->IsError()) return;

    ctx->SetRef("//Hydra");
    ctx->ItemClick(("Manage folders... (" + std::to_string(folder_count) + ")").c_str());
    nothing_got_through("Manage folders...");
    if (ctx->IsError()) return;

    // The path report's window shown over the locked window, and its first
    // row clicked.
    h.app->show_path_report();
    ctx->Yield(3);
    ImGuiWindow* report = window_named("###pathreport");
    IM_CHECK_RETV(report != nullptr, );
    ctx->SetRef(report);
    ctx->ItemClick("**/1");
    nothing_got_through("a row of the path report");
    if (ctx->IsError()) return;
    h.app->close_path_report();

    gate.open();
    IM_CHECK_RETV(wait_until(ctx, [&] { return switched_to(h, GameMode::StageTour); }, 30), );
    IM_CHECK_NO_RET(!h.app->open_song_entry().has_value());
}

// A switch whose open runs past the progress delay (ProgressDelay) shows the
// open's box, with the same label StoreOpenProgress::label gives, over the old
// mode's library; no frame drawn before that delay shows it. A switch whose
// open is let go at once shows it on no frame drawn before the delay. The
// switch is started between frames through AppState::set_game_mode, the
// mode button's one call, so each frame after it is stepped and read here.
// It fails if a slow switch shows no box, or if a box shows before the delay.
void test_mode_switch_slow_open_box(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const std::string old_title = shortest_title(*h.app);
    IM_CHECK_RETV(!old_title.empty(), );
    const StageTourInstalled install(h);
    constexpr double kDelay = hydra::ui::ProgressDelayTestDoor::seconds();
    // Each frame-by-frame loop below gives up after the shared wait cap. The
    // open runs on a job thread, so the cap is a real-work limit (WaitLimit).
    const auto cap_limit = [] {
        return WaitLimit(WaitKind::RealWork,
                         std::chrono::duration<double>(testwait::kWaitCap).count());
    };

    // A frame drawn while the open had run less than the delay: the open's
    // time is read after the frame, so it is at least what it was when the
    // frame was drawn.
    const auto drawn_before_delay = [&] {
        hydra::ui::BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(*h.app);
        return jobs.held(JobKind::StoreOpen) && jobs.store_open_elapsed_s() < kDelay;
    };

    // ---- Held: no box before the delay, then the box over the old library ----
    {
        OpenGate gate(OpenHold::LibraryRead);
        IM_CHECK_RETV(h.app->set_game_mode(GameMode::StageTour), );
        const WaitLimit held_limit = cap_limit();
        int frames = 0;
        for (; !held_limit.run_out() && !(h.app->store_open_shown() && gate.started() > 0); ++frames) {
            ctx->Yield();
            if (ctx->IsError()) return;
            if (drawn_before_delay() && open_box_on_screen(h)) {
                IM_ERRORF("frame %d of a held switch shows the open's box before %.2f s", frames, kDelay);
                return;
            }
        }
        IM_CHECK_RETV(!held_limit.run_out(), );
        const std::string label = h.app->store_open_progress().label();
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, label) && on_screen(h, old_title); }, 10));
        IM_CHECK_NO_RET(h.app->game_mode() == GameMode::CloneHero && h.app->mode_switch_pending());
        if (ctx->IsError()) return;
        gate.open();
        IM_CHECK_RETV(wait_until(ctx, [&] { return switched_to(h, GameMode::StageTour); }, 30), );
    }

    // ---- Let go at once: no box on any frame drawn before the delay ----
    wait_open_scan(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_RETV(h.app->set_game_mode(GameMode::CloneHero), );
    const WaitLimit fast_limit = cap_limit();
    int frames = 0;
    for (; !fast_limit.run_out() && !switched_to(h, GameMode::CloneHero); ++frames) {
        ctx->Yield();
        if (ctx->IsError()) return;
        if (drawn_before_delay() && open_box_on_screen(h)) {
            IM_ERRORF("frame %d of a fast switch shows the open's box before %.2f s", frames, kDelay);
            return;
        }
    }
    IM_CHECK_NO_RET(!fast_limit.run_out());
    ctx->Yield();
    IM_CHECK_NO_RET(!open_box_on_screen(h));
}

// While a switch waits on its held open, the lock adds no look: "Scan
// library", "Analyze library..." and the clicked mode's button draw in the
// theme's disabled button colour (kDisabledButtonColor) through their own
// checks, and the open mode's button, the analysis settings button, "Manage
// folders..." and the search box draw the colours they drew with no switch
// waiting, and so does "Compare with dmleaderboards...". It fails if the lock
// greys the whole window, or if the three stay live.
void test_mode_switch_lock_look(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const StageTourInstalled install(h);
    const ImU32 grey = ImGui::GetColorU32(hydra::ui::kDisabledButtonColor);
    const std::string manage = "Manage folders... (" + std::to_string(h.app->settings.chartfolders.size()) + ")";
    const std::vector<std::string> greyed = {"Stage Tour", "Scan library", "Analyze library..."};
    const std::vector<std::string> unchanged = {"Clone Hero", "###analysissettings", manage, "**/##search",
                                                "Compare with dmleaderboards..."};

    const auto colours = [&](const std::vector<std::string>& refs) {
        ctx->SetRef("//Hydra");
        std::vector<std::set<ImU32>> out;
        for (const std::string& ref : refs) out.push_back(drawn_colours(ctx, ref.c_str()));
        return out;
    };

    mouse_to_corner(ctx);
    ctx->Yield(2);
    const std::vector<std::set<ImU32>> greyed_before = colours(greyed);
    const std::vector<std::set<ImU32>> unchanged_before = colours(unchanged);
    if (ctx->IsError()) return;
    for (size_t i = 0; i < greyed.size(); ++i) {
        IM_CHECK_NO_RET(!greyed_before[i].empty());
        IM_CHECK_NO_RET(greyed_before[i].count(grey) == 0);
    }
    for (const std::set<ImU32>& drawn : unchanged_before) IM_CHECK_NO_RET(!drawn.empty());
    if (ctx->IsError()) return;

    OpenGate gate(OpenHold::LibraryRead);
    IM_CHECK_RETV(h.app->set_game_mode(GameMode::StageTour), );
    IM_CHECK_RETV(wait_until(ctx, [&] { return gate.started() > 0; }, 30), );
    IM_CHECK_RETV(h.app->mode_switch_pending() && h.app->game_mode() == GameMode::CloneHero, );
    mouse_to_corner(ctx);
    ctx->Yield(2);
    const std::vector<std::set<ImU32>> greyed_during = colours(greyed);
    const std::vector<std::set<ImU32>> unchanged_during = colours(unchanged);
    if (ctx->IsError()) return;
    for (size_t i = 0; i < greyed.size(); ++i)
        if (greyed_during[i].count(grey) == 0) IM_ERRORF("\"%s\" stays live while a switch waits", greyed[i].c_str());
    for (size_t i = 0; i < unchanged.size(); ++i)
        if (unchanged_during[i] != unchanged_before[i])
            IM_ERRORF("\"%s\" changes its look while a switch waits", unchanged[i].c_str());
    if (ctx->IsError()) return;

    gate.open();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return switched_to(h, GameMode::StageTour); }, 30));
}

// Every control the toolbar row can draw in either mode, then the library
// header's search box, its clear button and the open library's chips, each
// as a ref under //Hydra. The chips' refs carry the counts the library holds
// now (chip_label), so a later frame is looked up under the same counts.
std::vector<std::string> toolbar_and_header_refs(const hydra::ui::AppState& app) {
    std::vector<std::string> refs = {"Clone Hero",
                                     "Stage Tour",
                                     "Manage folders... (" + std::to_string(app.settings.chartfolders.size()) + ")",
                                     "Scan library",
                                     "Analyze library...",
                                     "Compare with dmleaderboards...",
                                     "###analysissettings",
                                     "Open path report",
                                     "Building path report...",
                                     "**/##search",
                                     "**/X##clearsearch"};
    using hydra::ui::StatusChip;
    for (StatusChip chip : {StatusChip::All, StatusChip::NotAnalyzed, StatusChip::Stale, StatusChip::Analyzed,
                            StatusChip::CantAnalyze})
        refs.push_back("**/" + hydra::ui::chip_label(chip, app.library.counts().of(chip)));
    return refs;
}

// The two panes under the toolbar (render_library_and_panel): the library and
// the song panel, each a child window of //Hydra.
const std::vector<std::string> kPaneRefs = {"//Hydra/##library", "//Hydra/##songpanel"};

// The rectangle each of `refs`, then each of kPaneRefs, had on the last
// frames, or nullopt for one no recent frame drew.
std::vector<std::optional<ImRect>> drawn_rects(ImGuiTestContext* ctx, const std::vector<std::string>& refs) {
    ctx->SetRef("//Hydra");
    std::vector<std::optional<ImRect>> out;
    for (const std::string& ref : refs) {
        const ImGuiTestItemInfo info = ctx->ItemInfo(ref.c_str(), ImGuiTestOpFlags_NoError);
        out.push_back(info.ID != 0 ? std::optional<ImRect>(info.RectFull) : std::nullopt);
    }
    for (const std::string& ref : kPaneRefs) {
        ImGuiWindow* pane = ctx->WindowInfo(ref.c_str(), ImGuiTestOpFlags_NoError).Window;
        out.push_back(pane != nullptr && pane->WasActive ? std::optional<ImRect>(pane->Rect()) : std::nullopt);
    }
    return out;
}

// Whether `held`, the text of a frame drawn while a switch waits, is `click`,
// the text of the click's own frame (the last one drawn as the user left it):
// the same text, or that text with one stretch added in one place that holds
// a store open's label (open_labels). That stretch is the open's box, which a
// switch's open shows once it runs past its delay (render_store_open_box).
// The greyed look of a locked control adds no text.
bool held_text_matches(const std::string& click, const std::string& held) {
    if (held == click) return true;
    if (held.size() <= click.size()) return false;
    const size_t n = click.size();
    const size_t added = held.size() - n;
    size_t prefix = 0;
    while (prefix < n && click[prefix] == held[prefix]) ++prefix;
    size_t suffix = 0;
    while (suffix < n && click[n - 1 - suffix] == held[held.size() - 1 - suffix]) ++suffix;
    if (prefix + suffix < n) return false;
    // Each place the stretch can sit so that the rest is `click`, whole.
    for (size_t at = n - suffix; at <= prefix; ++at) {
        const std::string stretch = held.substr(at, added);
        for (const std::string& label : open_labels())
            if (stretch.find(label) != std::string::npos) return true;
    }
    return false;
}

// Fails the test unless every frame of `frames` that a switch from `from`
// drew before its swap shows the text of the click's own frame
// (held_text_matches). The click's frame is the first one drawn with the
// switch waiting; at least one frame must follow it before the swap.
void expect_frames_held(const std::vector<RecordedFrame>& frames, GameMode from, const char* label) {
    size_t click = 0;
    while (click < frames.size() && !frames[click].switch_pending) ++click;
    if (click == frames.size()) {
        IM_ERRORF("switch to %s: no frame was recorded with the switch waiting", label);
        return;
    }
    size_t held = 0;
    for (size_t i = click + 1; i < frames.size() && frames[i].switch_pending && frames[i].mode == from; ++i) {
        ++held;
        const std::string& a = frames[click].text;
        const std::string& b = frames[i].text;
        if (held_text_matches(a, b)) continue;
        size_t at = 0;
        while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
        const size_t from_at = at > 40 ? at - 40 : 0;
        IM_ERRORF("switch to %s: held frame %zu of the wait draws other text than the click's frame, from "
                  "character %zu. The click's frame: \"...%s...\"; the held frame: \"...%s...\"",
                  label, held, at, a.substr(from_at, 160).c_str(), b.substr(from_at, 160).c_str());
        return;
    }
    if (held == 0) IM_ERRORF("switch to %s: no frame was drawn between the click and the swap", label);
}

// One held switch: the rectangles of toolbar_and_header_refs and of the two
// panes on the frames before a click on the mode segment `label`, then on
// frames drawn while the switch waits. Each control or pane drawn before the
// click is drawn on the held frames with the same rectangle, and each one not
// drawn before is not drawn then either. The path report button's two labels
// are two refs, so a label that changes is one that vanishes and one that
// appears. `must_draw` names refs the frames before the click must draw, so
// the check covers them. With `report`, a path report build is held under it
// at the click: the held frames are read once while the switch waits for that
// stopped build to let go of the old store, then `report` lets it go and they
// are read again while the new mode's open is held. Every frame drawn from
// the click until the swap is recorded (FrameRecorder) and must show the
// click's own frame's text (expect_frames_held), the open's box apart. Lets
// the open go, waits for the switch, and checks the song panel is gone after
// the swap.
void expect_toolbar_stays(ImGuiTestContext* ctx, const char* label, GameMode to,
                          const std::vector<std::string>& must_draw, ReportHold* report = nullptr) {
    Harness& h = harness(ctx);
    const GameMode from = h.app->game_mode();
    // A status line under the toolbar fades on its own clock and moves the
    // library header when it goes, so none is left to fade during the wait.
    h.app->dismiss_status();
    mouse_to_corner(ctx);
    ctx->Yield(3);
    const std::vector<std::string> item_refs = toolbar_and_header_refs(*h.app);
    const std::vector<std::optional<ImRect>> before = drawn_rects(ctx, item_refs);
    // The names of `before`'s entries, in its order.
    std::vector<std::string> refs = item_refs;
    refs.insert(refs.end(), kPaneRefs.begin(), kPaneRefs.end());
    if (ctx->IsError()) return;
    for (const std::string& ref : must_draw) {
        const size_t i = static_cast<size_t>(std::find(refs.begin(), refs.end(), ref) - refs.begin());
        if (i >= refs.size() || !before[i].has_value())
            IM_ERRORF("\"%s\" is not drawn before the click to %s", ref.c_str(), label);
    }
    if (ctx->IsError()) return;

    const auto expect_held = [&](const char* while_what) {
        // More than the frames the test engine keeps an item it last saw, so
        // a control the held frames no longer draw reads as not drawn.
        mouse_to_corner(ctx);
        ctx->Yield(3);
        IM_CHECK_RETV(h.app->mode_switch_pending() && h.app->game_mode() == from, );
        const std::vector<std::optional<ImRect>> held = drawn_rects(ctx, item_refs);
        if (ctx->IsError()) return;
        for (size_t i = 0; i < refs.size(); ++i) {
            const char* ref = refs[i].c_str();
            if (before[i].has_value() && !held[i].has_value()) {
                IM_ERRORF("switch to %s: \"%s\" vanishes while %s", label, ref, while_what);
            } else if (!before[i].has_value() && held[i].has_value()) {
                IM_ERRORF("switch to %s: \"%s\" appears while %s", label, ref, while_what);
            } else if (before[i].has_value()) {
                const ImRect& a = *before[i];
                const ImRect& b = *held[i];
                if (a.Min.x != b.Min.x || a.Min.y != b.Min.y || a.Max.x != b.Max.x || a.Max.y != b.Max.y)
                    IM_ERRORF("switch to %s: \"%s\" moves from (%.1f,%.1f)-(%.1f,%.1f) to (%.1f,%.1f)-(%.1f,%.1f) "
                              "while %s",
                              label, ref, a.Min.x, a.Min.y, a.Max.x, a.Max.y, b.Min.x, b.Min.y, b.Max.x, b.Max.y,
                              while_what);
            }
        }
    };

    OpenGate gate(OpenHold::LibraryRead);
    std::optional<FrameRecorder> recorder;
    recorder.emplace(h);
    ctx->SetRef("//Hydra");
    ctx->ItemClick(label);
    if (report != nullptr) {
        // The stopped build still holds the old store, so the new mode's
        // open has not started.
        IM_CHECK_RETV(h.app->mode_switch_pending() && gate.started() == 0, );
        expect_held("the stopped path report still holds the old library");
        if (ctx->IsError()) return;
        report->release();
    }
    IM_CHECK_RETV(wait_until(ctx, [&] { return gate.started() > 0; }, kSwitchWaitSeconds), );
    expect_held("the new library opens");
    if (ctx->IsError()) return;

    gate.open();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return switched_to(h, to); }, kSwitchWaitSeconds));
    if (ctx->IsError()) return;
    expect_frames_held(recorder->frames(), from, label);
    recorder.reset();
    if (ctx->IsError()) return;
    // At the swap the old mode's song goes with it.
    ctx->Yield(3);
    ImGuiWindow* panel = ctx->WindowInfo("//Hydra/##songpanel", ImGuiTestOpFlags_NoError).Window;
    IM_CHECK_NO_RET(!h.app->details_open() && (panel == nullptr || !panel->WasActive));
    if (ctx->IsError()) return;
    wait_open_scan(ctx);  // the next switch's buttons are on again
}

// While a switch waits on its held open, in each direction, every control the
// toolbar row and the library header drew on the frames before the click is
// drawn at the same place and size, and nothing new is drawn there
// (expect_toolbar_stays). Both modes' libraries are scanned first, so each
// side draws its header and its path report button. A third switch, from
// Clone Hero again, starts with a song open and analyzing (its progress box
// on screen, the analysis held by a ViewGate) and a path report building:
// its library pane, its song panel and "Building path report..." keep their
// place and size until the swap, and the song panel is gone after it. In all
// three, every frame of the wait draws the click's frame's text, the open's
// box apart. It fails if a control such as "Compare with dmleaderboards..."
// stops being drawn while a switch from Clone Hero waits, so the controls
// after it slide left; if the click closes the song panel, so the library
// pane widens; if the report button reads "Open path report" once the click
// has stopped the build; if any control appears, vanishes or moves before
// the swap; or if any held frame's text differs, as when the analysis box
// goes once the click cancels its job, its dots move on, or it reads
// "Cancelling...".
void test_mode_switch_toolbar_stays(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const StageTourInstalled install(h);
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
    if (ctx->IsError()) return;

    expect_toolbar_stays(ctx, "Stage Tour", GameMode::StageTour,
                         {"Clone Hero", "Stage Tour", "Scan library", "Compare with dmleaderboards...",
                          "###analysissettings", "**/##search"});
    if (ctx->IsError()) return;
    expect_toolbar_stays(ctx, "Clone Hero", GameMode::CloneHero,
                         {"Clone Hero", "Stage Tour", "Scan library", "###analysissettings", "**/##search"});
    if (ctx->IsError()) return;

    // A song open and analyzing, its analysis held until its progress box
    // shows, and a path report build held before it reads the store. With
    // the confirm threshold at 0 the report asks before analyzing, and its
    // Cancel builds from what is stored, so no batch runs.
    ViewGate analysis;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    IM_CHECK_RETV(wait_until(ctx, [&] { return h.app->view_progress_shown(); }, kSwitchWaitSeconds), );
    ReportHold report;
    h.app->report_confirm_above = 0;
    h.app->request_path_report();
    if (h.app->path_report_awaits_confirm()) h.app->cancel_path_report();
    h.app->report_confirm_above = hydra::ui::AppState::kReportConfirmAbove;
    IM_CHECK_RETV(BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::Report), );
    expect_toolbar_stays(ctx, "Stage Tour", GameMode::StageTour,
                         {"Stage Tour", "Building path report...", "//Hydra/##library", "//Hydra/##songpanel"},
                         &report);
}

// A Preview that plays when the user clicks the other mode plays on while the
// switch waits, as it would with no switch, and closes at the swap. The song
// is a scratch chart with the test sine as its audio
// (open_sine_chart_details), so the Preview holds a sound device; the factory
// below counts the devices it opens. On every frame from the click until the
// switch's held open starts, the Preview plays. With the open held, the
// transport button reads "Pause" and no "Play" is drawn, and the playhead has
// moved on from where it was at the click. Then the device stops by itself,
// as in preview-audio-loss, and the next frames open a fresh one that runs,
// so the sound stays on while the switch waits. After the swap the Preview is
// closed, still, and holds no device. It fails if the click pauses the
// Preview (playing() turns false and the button reads "Play"), if its clock
// stops while the switch waits, if a device that stops during the wait is not
// replaced, or if the swap leaves the Preview open or playing.
void test_mode_switch_preview_plays(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    hydra::ui::PreviewController* made = open_sine_chart_details(ctx, "switch_plays", "", {});
    if (made == nullptr) return;
    hydra::ui::PreviewController& pc = *made;
    // How many devices the factory built, and the newest. `newest` is the
    // controller's to free, so it is read only while has_audio_device() says
    // the controller still holds it.
    struct Devices {
        int built = 0;
        hydra::audio::PreviewAudioDevice* newest = nullptr;
    };
    auto devices = std::make_shared<Devices>();
    pc.set_audio_device_factory(
        [devices](int channels, int sample_rate, hydra::ui::PreviewController::AudioSource source) {
            auto device =
                std::make_unique<hydra::audio::PreviewAudioDevice>(channels, sample_rate, std::move(source));
            ++devices->built;
            devices->newest = device.get();
            return device;
        });
    ctx->ItemClick("##DetailsTabs/Preview");
    // The Preview tests' own wait for a load (open_preview).
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return pc.active() && !pc.busy(); }, 120));
    IM_CHECK_STR_EQ_NO_RET(pc.error().c_str(), "");
    IM_CHECK_NO_RET(pc.has_audio());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Play");
    IM_CHECK_NO_RET(pc.playing());
    IM_CHECK_NO_RET(pc.has_audio_device() && devices->newest->running());
    if (ctx->IsError()) return;

    const StageTourInstalled install(h);
    OpenGate gate(OpenHold::LibraryRead);
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Stage Tour");
    IM_CHECK_RETV(h.app->mode_switch_pending() && h.app->game_mode() == GameMode::CloneHero, );
    IM_CHECK_NO_RET(pc.playing());
    if (ctx->IsError()) return;
    const double at_click = pc.position_ms();
    // Every frame until the held open starts: wait_until asks once a frame.
    size_t stopped_frames = 0;
    IM_CHECK_RETV(wait_until(ctx, [&] {
        if (!pc.playing()) ++stopped_frames;
        return stopped_frames > 0 || gate.started() > 0;
    }, kSwitchWaitSeconds), );
    if (stopped_frames > 0)
        IM_ERRORF("the Preview stopped playing while the switch to Stage Tour waited, %.0f ms in",
                  pc.position_ms());
    if (ctx->IsError()) return;

    // More than the frames the test engine keeps an item it last saw
    // (expect_toolbar_stays), so a button the held frames no longer draw
    // reads as not drawn.
    mouse_to_corner(ctx);
    ctx->Yield(3);
    IM_CHECK_RETV(h.app->mode_switch_pending() && h.app->game_mode() == GameMode::CloneHero, );
    IM_CHECK_NO_RET(pc.playing());
    IM_CHECK_NO_RET(ctx->ItemExists("**/Pause"));
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Play"));
    IM_CHECK_GT_NO_RET(pc.position_ms(), at_click);
    if (ctx->IsError()) return;

    // The device stops by itself while the switch waits. The next frame's
    // Preview tab sees it and opens a fresh one (keep_sound_on).
    const int built_before_stop = devices->built;
    devices->newest->stop_for_test();
    ctx->Yield(2);
    IM_CHECK_RETV(h.app->mode_switch_pending(), );
    IM_CHECK_GT_NO_RET(devices->built, built_before_stop);
    IM_CHECK_NO_RET(pc.has_audio_device() && devices->newest->running());
    IM_CHECK_NO_RET(pc.playing());
    if (ctx->IsError()) return;

    gate.open();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return switched_to(h, GameMode::StageTour); }, kSwitchWaitSeconds));
    if (ctx->IsError()) return;
    // At the swap the old mode's song goes, and its Preview with it.
    IM_CHECK_NO_RET(!pc.active());
    IM_CHECK_NO_RET(!pc.playing());
    IM_CHECK_NO_RET(!pc.has_audio_device());
}

// A switch clicked while a path report still builds cancels and parks that
// build, and the new mode's store opens only once its thread has ended. The
// frame loop draws on every frame until the switch has moved the store in. It
// fails if the loop waits while only a parked job works, which would leave the
// switch standing until the mouse moves.
void test_mode_switch_keeps_drawing(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const StageTourInstalled install(h);
    ReportHold report;
    // A threshold of 0 makes the report ask before it analyzes; its Cancel
    // builds from what is stored, so no batch runs.
    h.app->report_confirm_above = 0;
    h.app->request_path_report();
    if (h.app->path_report_awaits_confirm()) h.app->cancel_path_report();
    h.app->report_confirm_above = hydra::ui::AppState::kReportConfirmAbove;
    IM_CHECK(BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::Report));

    ctx->SetRef("//Hydra");
    ctx->ItemClick("Stage Tour");
    IM_CHECK(h.app->mode_switch_pending());
    IM_CHECK_EQ(BackgroundJobsTestDoor::parked_reports(*h.app).size(), (size_t)1);
    IM_CHECK(!h.app->any_job_running());  // the case: only the parked build works

    // Each decision made while the switch waits, read as it is made.
    size_t waiting = 0, held_back = 0;
    h.hooks.frame_paced = [&](const hydra::ui::FrameDecision& d) {
        if (!h.app->mode_switch_pending()) return;
        ++waiting;
        if (!d.draw) ++held_back;
    };
    ctx->Yield(30);
    const bool still_waiting = h.app->mode_switch_pending();
    report.release();
    const bool moved =
        wait_until(ctx, [&] { return switched_to(h, GameMode::StageTour); }, kSwitchWaitSeconds);
    h.hooks.frame_paced = nullptr;
    IM_CHECK(still_waiting);
    IM_CHECK(moved);
    IM_CHECK_GT(waiting, (size_t)0);
    IM_CHECK_EQ(held_back, (size_t)0);
}

// ---- Every frame of a switch between Clone Hero and Stage Tour ----

// The toolbar's scan button label (render_actions_row). The startup screen
// draws no toolbar, so a frame without it is not the main window.
constexpr const char* kToolbarScanLabel = "Scan library";

// A mode's library as a switch's frames must show it: strings any one of
// which, in a frame's text, says that mode's library is drawn.
struct ShownLibrary {
    GameMode mode = GameMode::CloneHero;
    std::vector<std::string> marks;
};

// The first frame of a recording that breaks a rule of first_broken_frame.
struct BrokenFrame {
    size_t frame = 0;  // its index in the recording
    int rule = 0;      // the rule it breaks; 0 when nothing was recorded
    std::string reason;
};

bool holds_any(const std::string& text, const std::vector<std::string>& marks) {
    for (const std::string& mark : marks)
        if (text.find(mark) != std::string::npos) return true;
    return false;
}

// The first frame of `frames`, a recording of a switch from `from` to `to`,
// that breaks one of these rules, or nullopt when none does:
//  1. The frame draws the toolbar (kToolbarScanLabel). A startup-screen frame
//     breaks this.
//  2. The frame draws a mark of the library of the mode the app says it is in
//     on that frame. A blank frame, a frame with an empty library and a frame
//     whose mode and library disagree break this.
//  3. Once a frame has drawn a mark of `to`, no later frame draws a mark of
//     `from`. It holds only for a switch between two modes.
// An empty recording is broken as rule 0, so a recorder that kept nothing
// can never pass.
std::optional<BrokenFrame> first_broken_frame(const std::vector<RecordedFrame>& frames, const ShownLibrary& from,
                                              const ShownLibrary& to) {
    if (frames.empty()) return BrokenFrame{0, 0, "no frame was recorded"};
    bool to_drawn = false;
    for (size_t i = 0; i < frames.size(); ++i) {
        const RecordedFrame& f = frames[i];
        const auto broken = [&](int rule, const std::string& why) {
            return BrokenFrame{i, rule,
                               "frame " + std::to_string(i + 1) + " of " + std::to_string(frames.size()) + " (" +
                                   hydra::app::game_name(f.mode) + (f.switch_pending ? ", switch waiting" : "") +
                                   "): " + why + ". The frame drew: \"" + f.text + "\""};
        };
        if (f.text.find(kToolbarScanLabel) == std::string::npos)
            return broken(1, std::string("no \"") + kToolbarScanLabel + "\": the main window was not drawn");
        const ShownLibrary* own = f.mode == to.mode ? &to : f.mode == from.mode ? &from : nullptr;
        if (own == nullptr || !holds_any(f.text, own->marks))
            return broken(2, "nothing from the library of the mode the app is in");
        if (from.mode == to.mode) continue;
        if (to_drawn && holds_any(f.text, from.marks))
            return broken(3, "the old mode's library came back after the new one was drawn");
        if (holds_any(f.text, to.marks)) to_drawn = true;
    }
    return std::nullopt;
}

// Fails the test with first_broken_frame's reason when `frames` breaks a rule.
// `what` names the switch.
void expect_every_frame_shown(const std::vector<RecordedFrame>& frames, const ShownLibrary& from,
                              const ShownLibrary& to, const std::string& what) {
    if (const std::optional<BrokenFrame> broken = first_broken_frame(frames, from, to))
        IM_ERRORF("%s: rule %d: %s", what.c_str(), broken->rule, broken->reason.c_str());
}

// The Title cells of the open mode's library, as the table draws them.
std::vector<std::string> drawn_titles(const hydra::ui::AppState& app) {
    std::vector<std::string> out;
    for (const hydra::ui::LibraryRow& row : app.library.rows())
        out.push_back(hydra::ui::library_cell_text(row, hydra::ui::kColumnTitle));
    return out;
}

// The titles of `titles` that `other`, a settled frame of the other mode's
// screen, does not hold. A title the other screen holds anyway, as part of
// some other text, says nothing about which library is drawn.
std::vector<std::string> titles_absent_from(const std::vector<std::string>& titles, const std::string& other) {
    std::vector<std::string> out;
    for (const std::string& title : titles)
        if (!title.empty() && other.find(title) == std::string::npos) out.push_back(title);
    return out;
}

// Every frame from just before a click on the mode segment `label` until the
// app has switched to `mode` (switched_to), and the one frame wait_until draws
// after that. With `hold`, an OpenGate holds the switch's open at the library
// read until at least one frame has been drawn while it is held, so every run
// has a wait to draw through, not only a slow machine's. A test checks
// ctx->IsError() after it.
std::vector<RecordedFrame> record_switch(ImGuiTestContext* ctx, const char* label, GameMode mode, bool hold) {
    Harness& h = harness(ctx);
    wait_open_scan(ctx);
    if (ctx->IsError()) return {};
    std::optional<OpenGate> gate;
    if (hold) gate.emplace(OpenHold::LibraryRead);
    FrameRecorder recorder(h);
    ctx->SetRef("//Hydra");
    ctx->ItemClick(label);
    if (hold) {
        IM_CHECK_RETV(wait_until(ctx, [&] { return gate->started() > 0; }, kSwitchWaitSeconds), recorder.frames());
        const size_t held_at = recorder.frames().size();
        ctx->Yield();
        IM_CHECK_RETV(recorder.frames().size() > held_at, recorder.frames());
        gate->open();
    }
    IM_CHECK_RETV(wait_until(ctx, [&] { return switched_to(h, mode); }, kSwitchWaitSeconds), recorder.frames());
    return recorder.frames();
}

// No frame of a switch between Clone Hero and Stage Tour draws the startup
// screen or an empty library: every frame draws the toolbar and the library
// of the mode the app is in on that frame, and once the new mode's library is
// drawn the old one never comes back (first_broken_frame). The frames are
// every frame the app draws (FrameRecorder), the click's own included.
//
// It records the four switches of the user's video (to Stage Tour, back, to
// Stage Tour, back) as fast as the opens run, the same four with each open
// held, and a switch to Stage Tour with no install and back, the way back
// held. Stage Tour with no install has no store to open, so its library is
// empty and the sentence it draws there is true: that sentence is its mark.
//
// The checker is first shown to catch both bad kinds of frame on real code
// that draws them: a start with its open held draws the startup screen (rule
// 1), and a start on an empty Clone Hero library, its own scan held, draws the
// empty-library sentence (rule 2). Without them a checker that never fails would pass.
//
// It fails if a click finishes the switch inside its own frame (that frame
// draws the empty library), or if any frame of a switch draws the startup
// screen.
void test_mode_switch_every_frame(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);

    // ---- Two real bad frames: a held start, then an empty library ----
    std::vector<RecordedFrame> held_start;
    std::vector<RecordedFrame> empty_start;
    {
        OpenGate gate(OpenHold::LibraryRead);  // before reset_app: the open starts in AppState's constructor
        // The open's own scan would fill the library, so it waits until the
        // empty one's frame is recorded.
        ScanHold scan;
        reset_app(h, "", /*wait_store=*/false);
        {
            FrameRecorder recorder(h);
            IM_CHECK(wait_until(ctx, [&] { return gate.started() > 0; }, kSwitchWaitSeconds));
            const size_t held_at = recorder.frames().size();
            ctx->Yield();
            IM_CHECK(recorder.frames().size() > held_at);
            held_start = recorder.frames();
        }
        gate.open();
        IM_CHECK(wait_until(ctx, [&] { return h.app->store_ready(); }, kSwitchWaitSeconds));
        IM_CHECK(h.app->library.rows().empty());
        FrameRecorder recorder(h);
        ctx->Yield();
        empty_start = recorder.frames();
        scan.release();
    }

    // ---- Clone Hero's library, scanned from the test charts ----
    scan_library(ctx);
    if (ctx->IsError()) return;
    const std::vector<std::string> clone_hero_titles = drawn_titles(*h.app);
    {
        const ShownLibrary clone_hero{GameMode::CloneHero, clone_hero_titles};
        const std::optional<BrokenFrame> startup = first_broken_frame(held_start, clone_hero, clone_hero);
        IM_CHECK_NO_RET(startup.has_value() && startup->rule == 1);
        const std::optional<BrokenFrame> empty = first_broken_frame(empty_start, clone_hero, clone_hero);
        IM_CHECK_NO_RET(empty.has_value() && empty->rule == 2);
        if (ctx->IsError()) return;
    }

    // ---- Stage Tour's library, scanned from a made-up install ----
    {
        const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(),
                                                           std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)));
        ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
        switch_mode(ctx, "Stage Tour", GameMode::StageTour);
        if (ctx->IsError()) return;
        scan_library(ctx);
        if (ctx->IsError()) return;
        const std::vector<std::string> stage_tour_titles = drawn_titles(*h.app);
        const std::string stage_tour_screen = h.frame_text.text;
        switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
        if (ctx->IsError()) return;
        const std::string clone_hero_screen = h.frame_text.text;
        const ShownLibrary clone_hero{GameMode::CloneHero, titles_absent_from(clone_hero_titles, stage_tour_screen)};
        const ShownLibrary stage_tour{GameMode::StageTour, titles_absent_from(stage_tour_titles, clone_hero_screen)};
        IM_CHECK(!clone_hero.marks.empty());
        IM_CHECK(!stage_tour.marks.empty());

        // ---- The video's four switches, then the same four held ----
        struct Switch {
            const char* label;
            const ShownLibrary* from;
            const ShownLibrary* to;
        };
        const Switch video[] = {{"Stage Tour", &clone_hero, &stage_tour},
                                {"Clone Hero", &stage_tour, &clone_hero},
                                {"Stage Tour", &clone_hero, &stage_tour},
                                {"Clone Hero", &stage_tour, &clone_hero}};
        for (const bool hold : {false, true}) {
            int n = 0;
            for (const Switch& s : video) {
                ++n;
                const std::vector<RecordedFrame> frames = record_switch(ctx, s.label, s.to->mode, hold);
                if (ctx->IsError()) return;
                expect_every_frame_shown(frames, *s.from, *s.to,
                                         "switch " + std::to_string(n) + " of the video's, to " + s.label +
                                             (hold ? ", its open held" : ""));
                if (ctx->IsError()) return;
            }
        }
    }

    // ---- Stage Tour with no install, and back ----
    const std::string no_install = hydra::join_folder(hydra::join_folder(h.stagetour_dir, "no install"), "Steam");
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(no_install), ec);
    IM_CHECK(!st::find_install(no_install).found());
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, no_install);
    const std::vector<RecordedFrame> to_stage_tour = record_switch(ctx, "Stage Tour", GameMode::StageTour, false);
    if (ctx->IsError()) return;
    IM_CHECK(h.app->stage_tour_without_install());
    // The sentence Stage Tour's empty library draws, read while Stage Tour is
    // the open mode, because empty_library_message reads the open mode.
    const ShownLibrary empty_stage_tour{GameMode::StageTour,
                                        {hydra::ui::detail::empty_library_message(h.app->settings)}};
    const ShownLibrary clone_hero{GameMode::CloneHero, titles_absent_from(clone_hero_titles, h.frame_text.text)};
    IM_CHECK(!clone_hero.marks.empty());
    expect_every_frame_shown(to_stage_tour, clone_hero, empty_stage_tour, "switch to Stage Tour with no install");
    if (ctx->IsError()) return;
    const std::vector<RecordedFrame> back = record_switch(ctx, "Clone Hero", GameMode::CloneHero, true);
    if (ctx->IsError()) return;
    expect_every_frame_shown(back, empty_stage_tour, clone_hero,
                             "switch from Stage Tour with no install to Clone Hero, its open held");
}

// The one-time Safe paths switch reaches a file a game switch loads
// (app::adopt_running_version, run by AppState::start_mode_switch_open before
// the new mode's store opens): Stage Tour's file holds Safe paths off
// and either an old version or no version line, as an earlier release left
// it. The switch turns it on and saves the running version; the user's
// untick after that survives switching back and forth.
void test_stage_tour_safe_paths_switch(ImGuiTestContext* ctx) {
    using hydra::app::Settings;
    Harness& h = harness(ctx);
    const std::string running = hydra::core::version_text(hydra::core::running_version());
    for (const bool with_version : {true, false}) {
        reset_app(h);
        const std::string steam = write_steam_with_install(
            h.stagetour_dir, song_with_fill(), std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)));
        ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
        ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::Decrypt::PassThrough);
        {
            Settings old = Settings::defaults(GameMode::StageTour);
            old.safe_paths = false;
            if (with_version) old.last_run_version = "0.0.1";
            IM_CHECK_NO_RET(old.save_file(h.stagetour_ini_path, GameMode::StageTour));
            const Settings written = Settings::load_file(h.stagetour_ini_path, GameMode::StageTour);
            IM_CHECK_NO_RET(!written.safe_paths);
            IM_CHECK_NO_RET(written.last_run_version == old.last_run_version);
        }
        if (ctx->IsError()) return;

        switch_mode(ctx, "Stage Tour", GameMode::StageTour);
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(h.app->settings_error.empty());
        IM_CHECK_NO_RET(h.app->settings.safe_paths);
        {
            const Settings saved = Settings::load_file(h.stagetour_ini_path, GameMode::StageTour);
            IM_CHECK_NO_RET(saved.safe_paths);
            IM_CHECK_NO_RET(saved.last_run_version == running);
        }
        if (ctx->IsError()) return;

        // The user's own untick, made after the switch, stays.
        open_settings_panel(ctx);
        if (ctx->IsError()) return;
        ctx->ItemUncheck("**/##safepaths");
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.safe_paths; }, 5));
        if (ctx->IsError()) return;
        close_settings_panel(ctx);
        if (ctx->IsError()) return;
        switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
        if (ctx->IsError()) return;
        switch_mode(ctx, "Stage Tour", GameMode::StageTour);
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(!h.app->settings.safe_paths);
        IM_CHECK_NO_RET(!Settings::load_file(h.stagetour_ini_path, GameMode::StageTour).safe_paths);
        if (ctx->IsError()) return;
        // Clone Hero is left where the next test expects it.
        switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
        if (ctx->IsError()) return;
    }
}

// T2-A5: the settings column's boxes stay put when the game changes. The
// Difficulty list starts as far from the column's left edge in Stage Tour as
// in Clone Hero, and Stage Tour's name column is as wide as every setting's
// name in either game (fails if the column is fitted to the open game's
// names).
void test_settings_grid_both_games(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const StageTourInstalled install(h);
    IM_CHECK_NO_RET(h.app->game_mode() == GameMode::CloneHero);
    if (ctx->IsError()) return;

    const auto difficulty_offset = [ctx]() {
        const ImGuiWindow* column = settings_column(ctx);
        IM_CHECK_RETV(column != nullptr, 0.0f);
        return ctx->ItemInfo(settings_control(ctx, "##prodrums", "##difficulty")).RectFull.Min.x - column->Pos.x;
    };
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    const float clone_hero_offset = difficulty_offset();
    if (ctx->IsError()) return;

    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_EQ_NO_RET(difficulty_offset(), clone_hero_offset);
    const std::vector<ImGuiTable*> tables = settings_form_tables(ctx);
    IM_CHECK_EQ_NO_RET(tables.size(), size_t{1});
    if (ctx->IsError() || tables.empty()) return;
    // The name column is the form's second.
    const float name_w = tables.front()->Columns[1].WidthGiven;
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour})
        for (const hydra::app::AnalysisField& field : hydra::app::kAnalysisFields) {
            const std::string name = hydra::ui::detail::setting_name(field.setting, game);
            ctx->LogInfo("name %s", name.c_str());
            IM_CHECK_GE_NO_RET(name_w, ImGui::CalcTextSize(name.c_str()).x);
        }
    if (ctx->IsError()) return;

    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    // Clone Hero is left where the next test expects it.
    switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
}

// T3-A5: the Analyze library confirm's names keep the width of the widest
// name in either game. The box opens in the game whose own widest name is
// the narrower of the two, and every settings table in it has a name column
// at least as wide as the other game's widest name (fails if the column is
// fitted to the open game's names).
void test_batch_confirm_names_both_games(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const StageTourInstalled install(h);
    IM_CHECK_NO_RET(h.app->game_mode() == GameMode::CloneHero);
    if (ctx->IsError()) return;
    // Each game's widest name in the box, measured as the box draws it.
    const auto widest_name = [](GameMode game) {
        float widest = 0.0f;
        for (const std::string& name : hydra::ui::detail::batch_confirm_names(game))
            widest = std::max(widest, ImGui::CalcTextSize(name.c_str()).x);
        return widest;
    };
    const float clone_hero_widest = widest_name(GameMode::CloneHero);
    const float stage_tour_widest = widest_name(GameMode::StageTour);
    ctx->LogInfo("widest name: Clone Hero %.1f, Stage Tour %.1f", clone_hero_widest, stage_tour_widest);
    // With the two equal, a column fitted to either game's names would pass,
    // so the test could not tell them apart.
    IM_CHECK_NO_RET(clone_hero_widest != stage_tour_widest);
    if (ctx->IsError()) return;
    const GameMode open = clone_hero_widest < stage_tour_widest ? GameMode::CloneHero : GameMode::StageTour;
    const float other_widest = std::max(clone_hero_widest, stage_tour_widest);

    if (open == GameMode::StageTour) switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    if (ctx->IsError()) return;
    const std::vector<ImGuiTable*> tables = batch_confirm_tables(ctx);
    IM_CHECK_NO_RET(!tables.empty());
    for (const ImGuiTable* t : tables)
        IM_CHECK_GE_NO_RET(t->Columns[0].WidthGiven, other_widest);
    if (ctx->IsError()) return;

    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);
    if (ctx->IsError()) return;
    // Clone Hero is left where the next test expects it.
    if (open == GameMode::StageTour) switch_mode(ctx, "Clone Hero", GameMode::CloneHero);
}

}  // namespace

const std::vector<TestEntry>& stagetour_tests() {
    static const std::vector<TestEntry> tests = {
        {"stage-tour-main-task", test_stage_tour_main_task},
        {"stage-tour-paths-and-stars", test_stage_tour_paths_and_stars},
        {"stage-tour-scan-fills-store", test_stage_tour_scan_fills_store},
        {"stage-tour-scan-strip", test_stage_tour_scan_strip},
        {"other-library-scan-strip", test_other_library_scan_strip},
        {"headless-live-start-searches-no-install", test_headless_live_start_searches_no_install},
        {"stage-tour-album-charter", test_stage_tour_album_charter},
        {"stage-tour-row-height", test_stage_tour_row_height},
        {"stage-tour-bad-settings-file", test_stage_tour_bad_settings_file},
        {"mode-switch-locks-the-window", test_mode_switch_locks_the_window},
        {"mode-switch-slow-open-box", test_mode_switch_slow_open_box},
        {"mode-switch-lock-look", test_mode_switch_lock_look},
        {"mode-switch-toolbar-stays", test_mode_switch_toolbar_stays},
        {"mode-switch-preview-plays", test_mode_switch_preview_plays},
        {"mode-switch-keeps-drawing", test_mode_switch_keeps_drawing},
        {"mode-switch-every-frame", test_mode_switch_every_frame},
        {"stage-tour-safe-paths-switch", test_stage_tour_safe_paths_switch},
        {"settings-grid-both-games", test_settings_grid_both_games},
        {"batch-confirm-names-both-games", test_batch_confirm_names_both_games},
    };
    return tests;
}

}  // namespace uitest
