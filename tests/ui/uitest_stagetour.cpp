// The Stage Tour main task, clicked end to end in the real UI: switch to Stage
// Tour, check its toolbar has no folder button, scan, open a song and let its analysis
// run, read Paths, Preview and Stars, and open it in the Path Builder. The
// install is one the test writes into its scratch folder, read through the
// pass-through decryptor; nothing here comes from the game (GC4). Every
// expected value is the engine's stored record or the owner function that
// builds the label, never a typed copy of what the screen says.

#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "uitest_harness.h"

#include "../stagetour_install.h"  // after the harness: its Windows headers come first
#include "imgui_internal.h"        // ImGuiItemStatusFlags_Checked

#include "app/config.h"             // GameMode, game_rules, database_file_name
#include "app/display_format.h"     // kAverageMultiplierLabel
#include "app/launch.h"             // the sibling seams, path_builder_args, kPathBuilderExe
#include "app/path_view.h"          // chart_counts_text, PathButtonView, kBestAllZeroLabel
#include "app/preview_source.h"     // resolve_stagetour_preview_stems
#include "app/preview_view.h"       // PreviewScore, PreviewScoreBox
#include "app/stagetour_song.h"     // set_stage_tour_decrypt_for_test
#include "core/model.h"             // group_thousands, counted, format_ms, badge_timings
#include "core/note_window.h"       // squeeze_window_ends, WindowEnds
#include "core/stars.h"             // star_cutoffs, path_stars
#include "core/strutil.h"           // replace_all
#include "core/timing.h"            // kSpActivationBars, sp_bars_to_measures
#include "core/winstr.h"            // join_folder, file_exists_utf8, read_file_bytes
#include "parse/song.h"             // difficulty_name
#include "stagetour/install.h"      // kStageTourAppId
#include "stagetour/package.h"
#include "stagetour/song_file.h"    // install_files, SongSource
#include "store/record_store.h"     // record_of
#include "ui/details_parts.h"       // kOpenInPathBuilderLabel, star_factor_text
#include "ui/theme.h"               // kBestPathColor
#include "ui/library_model.h"       // LibraryRow, library_cell_text, kColumnAlbum
#include "ui/library_parts.h"       // kSafePathsName
#include "ui/preview_controller.h"
#include "ui/preview_panel.h"       // kSongAudioUnreadLine

namespace uitest {

namespace {

namespace st = hydra::stagetour;
using hydra::app::GameMode;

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
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(),
                                                       std::vector<MadeUpSong>(std::begin(kSongs), std::end(kSongs)));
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

    // ---- The toolbar has no folder button ----
    // Hydra finds Stage Tour only through Steam, so Stage Tour's toolbar has
    // neither Clone Hero's folder button nor one of its own. Scan library is
    // found under the same ref, so the missing buttons are not a wrong ref.
    // The check fails if the toolbar draws a "Game folder..." button again.
    ctx->Yield();
    IM_CHECK(ctx->ItemExists("Scan library"));
    IM_CHECK(!ctx->ItemExists("Game folder..."));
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
        IM_CHECK(!on_screen(h, difficulty_note));
        IM_CHECK(!on_screen(h, speed_note));
        IM_CHECK(!on_screen(h, fills_note));
    }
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
            st::SongSource source(install.folder, st::SongSource::Decrypt::PassThrough);
            reason = hydra::app::resolve_stagetour_preview_stems(source, song_id).error;
        }
        IM_CHECK(!reason.empty());
        IM_CHECK_STR_EQ(pc.song_audio_error().c_str(), reason.c_str());
        IM_CHECK(wait_until(ctx, [&] { return on_screen(h, hydra::ui::kSongAudioUnreadLine); }, 5));
        IM_CHECK(ctx->ItemExists("**/##highway_image"));
        IM_CHECK(!pc.has_error());
        IM_CHECK(!pc.has_audio());
        if (ctx->IsError()) return;
    }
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
    {
        const hydra::StarCutoffs sc = hydra::star_cutoffs(best, hydra::app::game_rules(GameMode::StageTour));
        IM_CHECK(on_screen(h, hydra::group_thousands(sc.chart_base_score)));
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

// ---- The Paths and Stars tabs, drawn as Clone Hero draws them ----

// A song whose best all-0 path is far down the list. A snare on every beat,
// two Stage Power phrases at the start, then seven fills eight measures apart.
// After the first fill's activation note come only snares; after each later
// fill, more five-lane chords (kick and the four pads) than after the one
// before. Stage Tour pays every lane the same (GameRules::cymbal_bonus_points,
// dynamics_pay), so the more lanes Stage Power doubles, the higher the score,
// and the two phrases pay for one activation. Activating at the first fill,
// the all-0 path, scores lowest, below six paths that each pass fills over,
// so the default score range (kDefaultDepthValue) leaves it out of the list
// and the "Best all-0 path" section draws it (build_path_list).
//
// A third phrase, on the beat where the last fill's Stage Power ends, gives
// the best path a timing to show. A path shows a timing only when one of its
// activations holds a squeeze that needs hitting (Path::difficulty and
// Activation::hardest in core/model.cpp). The search adds a squeeze only where
// core::offered_phrase (core/sqout_chord.h) offers a phrase chord inside the
// squeeze window around an SP end (Engine::deactivation_type in
// search/engine.cpp). Where that end falls:
//  - The activation note is the last fill's last padded chord, the one on the
//    fill's end (GameRules::fill_landing, LastPaddedChordInside).
//  - Two phrases run Stage Power two SP bars from that note
//    (kSpActivationBars), counted in measures (sp_bars_to_measures in
//    core/timing.h, ScoreGraph::add_act_edge). Stage Tour drains by no other
//    rule in Hydra: GameRules holds no drain field.
// The third phrase holds only the chord on that end's beat. The graph collects
// it inside Stage Power and keeps the end as one the phrase can be squeezed
// out at (ScoreGraph::build in search/graph.cpp), so the activation squeezes
// it in or out at 0 ms: a timing that still needs hitting
// (timing_needs_hitting) and fits the default Path limit. Every earlier
// activation's Stage Power ends a fill gap or more before that chord, so the
// phrase is in no other end's window, and it comes after every fill, so it
// pays for no extra activation. The chart runs one more SP bar past it, so
// squeezing it in scores more than squeezing it out.
std::vector<uint8_t> song_with_late_rich_fills() {
    const int64_t beat = stchart::kUsPerQuarter;
    constexpr int64_t kFills = 7;
    constexpr int64_t kFirstFillEnd = 32;  // in beats
    constexpr int64_t kFillGap = 32;       // eight measures of 4/4
    constexpr int64_t kChordsPerFill = 2;  // the fill numbered i is followed by i * this many chords
    const uint8_t chord = stchart::kKick | stchart::kSnare | stchart::kYellowPad | stchart::kBluePad |
                          stchart::kGreenPad;
    stchart::Chart chart;
    // The chart's one time signature has quarter-note beats, so a measure is
    // its numerator in beats.
    const int64_t beats_per_measure = chart.sigs.front().numerator;
    const int64_t sp_beats = hydra::sp_bars_to_measures(hydra::kSpActivationBars) * beats_per_measure;
    const int64_t last_fill_end = kFirstFillEnd + (kFills - 1) * kFillGap;
    const int64_t squeeze_beat = last_fill_end + sp_beats;
    const int64_t beats = squeeze_beat + hydra::sp_bars_to_measures(1) * beats_per_measure;
    std::vector<uint8_t> lanes(static_cast<size_t>(beats), stchart::kSnare);
    chart.sp = {{4 * beat, 8 * beat}, {12 * beat, 16 * beat}, {squeeze_beat * beat, (squeeze_beat + 1) * beat}};
    for (int64_t i = 0; i < kFills; ++i) {
        const int64_t end = kFirstFillEnd + i * kFillGap;
        chart.fills.push_back({(end - 4) * beat, end * beat});
        for (int64_t k = 1; k <= i * kChordsPerFill; ++k) lanes[static_cast<size_t>(end + k)] = chord;
    }
    for (int64_t n = 0; n < beats; ++n) chart.notes[3].push_back({n * beat, lanes[static_cast<size_t>(n)]});
    return stchart::song_file(chart);
}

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
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::SongSource::Decrypt::PassThrough);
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
        IM_CHECK(on_screen(h, b.title));
        if (!b.timing.empty()) {
            has_timing = true;
            IM_CHECK(on_screen(h, b.timing));
        }
        if (!b.fold.empty()) IM_CHECK(on_screen(h, b.fold));
        if (b.group == Group::AllZero) has_allzero = true;
    }
    // The song is built so the list holds an all-0 path of its own, and so
    // the best path's Stage Power ends dead on a phrase chord, which it
    // squeezes in or out at 0 ms (song_with_late_rich_fills says how) and so
    // shows a timing; without them this case would check nothing.
    IM_CHECK(has_allzero);
    IM_CHECK(has_timing);
    IM_CHECK(on_screen(h, hydra::app::kBestAllZeroLabel));

    // ---- The activations' controls, the folds and the footer ----
    IM_CHECK(ctx->ItemExists("**/Effective figures"));
    IM_CHECK(ctx->ItemExists("**/Expand all"));
    IM_CHECK(ctx->ItemExists("**/Copy path"));
    IM_CHECK(ctx->ItemExists("**/Hide backend rows beyond##backendlimit"));
    IM_CHECK(on_screen(h, "Hide backend rows beyond"));
    IM_CHECK(timeline_drawn(ctx));
    // No Multiplier squeeze line: neither the fold nor the grey heading an
    // empty one draws.
    IM_CHECK(!ctx->ItemExists("**/Multiplier squeeze##mult"));
    IM_CHECK(!on_screen(h, "Multiplier squeeze"));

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
        IM_CHECK_EQ(tag->is_short, row->is_short());
        const std::string figure = hydra::format_ms(std::fabs(row->safe_ms));
        IM_CHECK(tag->text.compare(0, figure.size(), figure) == 0);
        IM_CHECK(on_screen(h, tag->text));
        IM_CHECK(!on_screen(h, hydra::app::kDynamicHitWindowLabel));
    }

    // ---- Stars: Clone Hero's layout, Stage Tour's factors ----
    ctx->ItemClick("##DetailsTabs/Stars");
    ctx->Yield(3);
    const hydra::GameRules& game = hydra::app::game_rules(GameMode::StageTour);
    const hydra::StarCutoffs sc = hydra::star_cutoffs(h.app->viewed.record->best_path(), game);
    IM_CHECK_EQ(sc.star_count, game.star_count);
    const std::string text = visible_text(h);
    IM_CHECK(text.find(hydra::group_thousands(sc.chart_base_score)) != std::string::npos);
    const size_t table_at = text.find(hydra::app::kAverageMultiplierLabel);
    IM_CHECK(table_at != std::string::npos);
    IM_CHECK(text.find("Cutoff", table_at) != std::string::npos);
    IM_CHECK(text.find("1.75", table_at) != std::string::npos);
    if (ctx->IsError()) return;
    // Each of the game's stars, in order: its number, its factor and its
    // cutoff, and no row past the game's last star.
    size_t at = table_at;
    for (int stars = 1; stars <= sc.star_count; ++stars) {
        at = text.find(hydra::ui::detail::star_factor_text(game.star_multipliers[stars - 1]), at);
        IM_CHECK(at != std::string::npos);
        if (ctx->IsError()) return;
        at = text.find(hydra::group_thousands(sc.cutoffs[stars - 1]), at);
        IM_CHECK(at != std::string::npos);
        if (ctx->IsError()) return;
    }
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
    const std::string steam = write_steam_with_install(h.stagetour_dir, song_with_fill(), {song}, manifest);
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, steam);
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::SongSource::Decrypt::PassThrough);
    switch_mode(ctx, "Stage Tour", GameMode::StageTour);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_EQ(h.app->library.rows().size(), size_t{1});
    if (ctx->IsError()) return;
    const hydra::ui::LibraryRow& row = h.app->library.rows().front();
    const std::string album = hydra::ui::library_cell_text(row, hydra::ui::kColumnAlbum);
    const std::string charter = hydra::ui::library_cell_text(row, hydra::ui::kColumnCharter);
    IM_CHECK(!album.empty() && !charter.empty());
    if (ctx->IsError()) return;

    // The song panel is closed: both headers and both cells are drawn.
    IM_CHECK(wait_until(ctx, [&] { return on_screen(h, "Album") && on_screen(h, "Charter"); }, 5));
    IM_CHECK(on_screen(h, album));
    // A charter too wide for its cell is drawn cut straight to the screen,
    // leaving no text behind (draw_cut_text, ui/widgets.h), and its full text
    // shows only in the tooltip the cut cell carries. So, as the library
    // test's folder_under_title does for a cut folder, the mouse rests on the
    // row's Charter cell while the frame's text is read, and is put back after.
    // A charter that fits is in the frame's text either way. The install's
    // table has two-line rows (render_table in ui/library_table.cpp) and the
    // cell's text and tooltip sit on the first line only, so the mouse rests
    // half a line below the row's top, not at its middle, which falls in the
    // gap between the lines.
    const ImGuiTestItemInfo charter_header = ctx->ItemInfo("//Hydra/**/Charter");
    const ImGuiTestItemInfo song_row = ctx->ItemInfo(("//Hydra/**/" + escape_ref(row.title)).c_str());
    if (ctx->IsError()) return;
    const ImVec2 back = ImGui::GetIO().MousePos;
    ctx->MouseMoveToPos(ImVec2(charter_header.RectFull.GetCenter().x, song_row.RectFull.Min.y + ImGui::GetTextLineHeight() * 0.5f));
    IM_CHECK(wait_until(ctx, [&] { return on_screen(h, charter); }, 5));
    if (ImGui::IsMousePosValid(&back)) ctx->MouseMoveToPos(back);

    // The song panel opens: both columns make way, and the album goes under
    // the artist.
    open_titled(ctx, song.title, song.title);
    if (ctx->IsError()) return;
    IM_CHECK(wait_until(ctx, [&] { return !on_screen(h, "Charter"); }, 5));
    IM_CHECK(on_screen(h, album));
}

}  // namespace

const std::vector<TestEntry>& stagetour_tests() {
    static const std::vector<TestEntry> tests = {
        {"stage-tour-main-task", test_stage_tour_main_task},
        {"stage-tour-paths-and-stars", test_stage_tour_paths_and_stars},
        {"stage-tour-album-charter", test_stage_tour_album_charter},
    };
    return tests;
}

}  // namespace uitest
