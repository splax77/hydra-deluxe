// Tests for the details window's two background loads and the Preview
// controller's no-audio fallback. The loads are real threads on real corpus
// charts; nothing here opens a window or a real audio device.

#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "analyzed_chart.h"  // analyzed_by_ten_scores: the changed-chart test's ghost path
#include "app/analysis.h"
#include "app/config.h"  // Settings: the Preview volume's owner
#include "chart_text.h"
#include "app/preview_source.h"  // resolve_preview_stems: the no-audio test's finder
#include "app/preview_view.h"
#include "app/song_length.h"  // kSongEndPadMs
#include "app/stagetour_song.h"  // open_stage_tour_songs
#include "app/user_messages.h"  // plain_error: the asset failure's sentence
#include "audio/device.h"
#include "audio/frames.h"  // frames_of_ms: the reopen tests' frame counts
#include "audio_chart_fixtures.h"
#include "audio_util.h"  // fixture_path
#include "core/error_kind.h"  // KindedError, ErrorKind::PreviewAssets
#include "core/winstr.h"
#include "corpus_util.h"
#include "doors/preview_activation_door.h"  // PreviewActivationTestDoor
#include "doors/preview_song_key_door.h"
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "doors/track_instant_door.h"  // TrackInstantTestDoor
#include "parse/song.h"
#include "render/track_state.h"
#include "scoped_game_mode.h"
#include "scratch_paths.h"  // ScopedPathOverrides
#include "stagetour/song_file.h"  // Decrypt
#include "stagetour_chart_bytes.h"  // stchart::Chart, song_file
#include "stagetour_install.h"      // stinstall::write_listed_install
#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"
#include "store/record_store.h"
#include "store_file_fixtures.h"  // StoreFile
#include "temp_util.h"
#include "app/config.h"
#include "ui/library_jobs.h"  // ViewJob
#include "ui/preview_controller.h"
#include "ui/preview_load_job.h"
#include "wait_util.h"  // wait_finished
#include "warp_util.h"

using hydra::Difficulty;
using hydra::kTestFillRule;
using hydra::store::ChartLibraryEntry;
using hydra::ui::ViewJob;
using hydra::ui::PreviewController;
using hydra::ui::PreviewLoadJob;
using hydra::ui::PreviewOverlayKey;
using testwait::wait_finished;
using testwait::wait_until;
using testwait::wait_until_or_gone;

namespace {

// Polls until the first load has landed (loading()).
void wait_loaded(PreviewController& pc) {
    wait_until(
        [&] {
            pc.poll();
            return !pc.loading();
        },
        "the Preview's first load to land");
}

// Polls until every Preview thread is done (busy(), finding 109).
void settle(PreviewController& pc) {
    testwait::poll_until_idle(pc, "every Preview thread to finish");
}

// Polls until the overlay drawn is `path_key`'s (shows_path), or a failed
// build set the error and nothing more will land. It fails at once when every
// Preview thread is done (busy() after the poll) and neither came: no job is
// left to build that overlay, so it can no longer land.
void wait_for_path(PreviewController& pc, const std::string& path_key) {
    wait_until_or_gone(
        [&] {
            pc.poll();
            return pc.shows_path(path_key) || pc.has_error();
        },
        [&] { return !pc.busy(); }, "the overlay for " + path_key + " to land",
        "every Preview thread finished without drawing that overlay or setting an error, so "
        "nothing is left to draw it");
}

// An audio device factory that fails as a PC with no device would, so
// nothing real opens.
PreviewController::AudioDeviceFactory no_device_factory() {
    return [](int, int, PreviewController::AudioSource)
               -> std::unique_ptr<hydra::audio::PreviewAudioDevice> {
        throw std::runtime_error("no device in tests");
    };
}

// The entry the scan would make (corpus::scanned_entry), without its
// fingerprint: its md5 is the file's own hash, so the Preview hashes the file,
// takes the chart as unchanged and draws the path it is given.
ChartLibraryEntry entry_for(const std::string& notespath) {
    ChartLibraryEntry e = corpus::scanned_entry(notespath);
    e.sig = hydra::store::ChartFingerprint();
    return e;
}

// A copy of every file in the folder holding `notespath`, in the scratch
// folder `tag`, so a test may edit the copy. Returns the copy's chart file. A
// folder chart needs a song.ini to be scanned, so one is written when the
// folder has none.
std::string copy_chart_folder(const std::string& notespath, const std::string& tag) {
    const std::string dir = testtemp::temp_dir(tag);
    std::filesystem::copy(hydra::os_path(hydra::parent_folder(notespath)), hydra::os_path(dir),
                          std::filesystem::copy_options::recursive |
                              std::filesystem::copy_options::overwrite_existing);
    const std::string ini = dir + "\\song.ini";
    if (!std::filesystem::exists(hydra::os_path(ini)))
        audiochart::write_text_file(ini, "[song]\nname = Preview changed-chart test\n");
    return hydra::join_folder(dir, notespath.substr(notespath.rfind('\\') + 1));
}

// The library row the store lists for the one chart in `notespath`'s folder,
// once the scan (discover_charts) found it and the library was written. Its
// md5 and fingerprint are the scan's own.
ChartLibraryEntry listed_entry(const std::string& notespath) {
    auto [items, errors] = hydra::app::discover_charts({hydra::parent_folder(notespath)});
    REQUIRE(errors.empty());
    REQUIRE(items.size() == 1);
    const ChartLibraryEntry& scanned = items[0];
    hydra::store::RecordStore db = hydra::store::RecordStoreTestDoor::open(":memory:");
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(db, {scanned});
    const std::vector<ChartLibraryEntry> listed = db.list_chart_library(0, -1);
    REQUIRE(listed.size() == 1);
    return listed[0];
}

// Edits the chart file at `notespath` after its scan, so its md5, its size
// and so its fingerprint change while its notes stay the same. A .chart's
// song is renamed in its [Song] section, as a chart editor's save would. A
// newline at a .chart's end would not do: that is a line outside every
// section, which the .chart reader refuses (ChartParser::load_sections). A
// .mid gets one byte more at its end, where its chunk walk ends at a chunk
// header cut short (parse/midi.cpp).
void edit_chart_file(const std::string& notespath) {
    std::vector<uint8_t> bytes = hydra::read_file_bytes(notespath);
    if (hydra::chart_format_of(notespath) == hydra::ChartFormat::Chart) {
        const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        const size_t song = text.find("[Song]");
        REQUIRE(song != std::string_view::npos);
        const std::string_view name = "Name = \"";
        const size_t at = text.find(name, song);
        REQUIRE(at != std::string_view::npos);
        const std::string_view added = "Edited ";
        const uint8_t* first = reinterpret_cast<const uint8_t*>(added.data());
        bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(at + name.size()), first,
                     first + added.size());
    } else {
        bytes.push_back('\n');
    }
    std::FILE* f = hydra::fopen_utf8(notespath, L"wb");
    REQUIRE(f != nullptr);
    REQUIRE(std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size());
    std::fclose(f);
}

// The chart folders with audio (chart_with_audio, short_chart_with_long_audio)
// and their helpers live in audio_chart_fixtures.h.
using audiochart::chart_with_audio;
using audiochart::copy_file_utf8;
using audiochart::short_chart_with_long_audio;

// Every field of two timelines, instant by instant: each field TrackInstant
// and TrackGem declare (render/track_state.h), in their declared order.
void check_same_track(const hydra::render::TrackState& got,
                      const hydra::render::TrackState& want) {
    const auto& g = got.instants();
    const auto& w = want.instants();
    REQUIRE(g.size() == w.size());
    for (size_t i = 0; i < g.size(); ++i) {
        CAPTURE(i);
        CHECK(g[i].t == w[i].t);
        CHECK(g[i].notes.size() == w[i].notes.size());
        if (g[i].notes.size() != w[i].notes.size()) continue;
        for (size_t n = 0; n < g[i].notes.size(); ++n) {
            CHECK(g[i].notes[n].kick == w[i].notes[n].kick);
            CHECK(g[i].notes[n].pad == w[i].notes[n].pad);
            CHECK(g[i].notes[n].cymbal == w[i].notes[n].cymbal);
            CHECK(g[i].notes[n].velocity == w[i].notes[n].velocity);
        }
        CHECK(g[i].overdrive == w[i].overdrive);
        CHECK(g[i].solo == w[i].solo);
        CHECK(g[i].drum_lane_red == w[i].drum_lane_red);
        CHECK(g[i].drum_lane_yellow == w[i].drum_lane_yellow);
        CHECK(g[i].drum_lane_blue == w[i].drum_lane_blue);
        CHECK(g[i].drum_lane_green == w[i].drum_lane_green);
        CHECK(g[i].fill == w[i].fill);
        CHECK(g[i].fill_taken == w[i].fill_taken);
        CHECK(g[i].fill_ghost == w[i].fill_ghost);
        CHECK(g[i].sp_active == w[i].sp_active);
        CHECK(g[i].fill_lane == w[i].fill_lane);
        CHECK(hydra::render::TrackInstantTestDoor::lane_pad(g[i]) ==
              hydra::render::TrackInstantTestDoor::lane_pad(w[i]));
        CHECK(g[i].beat == w[i].beat);
    }
}

// Every field of two scenes' notes, note by note: each field PreviewNote
// declares (app/preview_view.h), in its declared order.
void check_same_notes(const std::vector<hydra::app::PreviewNote>& got,
                      const std::vector<hydra::app::PreviewNote>& want) {
    REQUIRE(got.size() == want.size());
    for (size_t i = 0; i < got.size(); ++i) {
        CAPTURE(i);
        CHECK(got[i].tick == want[i].tick);
        CHECK(got[i].ms == want[i].ms);
        CHECK(got[i].measure == want[i].measure);
        CHECK(got[i].lane == want[i].lane);
        CHECK(got[i].cymbal == want[i].cymbal);
        CHECK(got[i].ghost == want[i].ghost);
        CHECK(got[i].accent == want[i].accent);
        CHECK(got[i].double_kick == want[i].double_kick);
    }
}

// Every field of two scenes' fills, fill by fill: each field PreviewFill and
// its PreviewSpan declare (app/preview_view.h), in their declared order.
void check_same_fills(const std::vector<hydra::app::PreviewFill>& got,
                      const std::vector<hydra::app::PreviewFill>& want) {
    REQUIRE(got.size() == want.size());
    for (size_t i = 0; i < got.size(); ++i) {
        CAPTURE(i);
        CHECK(got[i].span.start_tick == want[i].span.start_tick);
        CHECK(got[i].span.end_tick == want[i].span.end_tick);
        CHECK(got[i].span.start_ms == want[i].span.start_ms);
        CHECK(got[i].span.end_ms == want[i].span.end_ms);
        CHECK(got[i].chord_tick == want[i].chord_tick);
        CHECK(got[i].state == want[i].state);
    }
}

// Every field of two scenes' activations, one by one: each field
// PreviewActivation declares (app/preview_view.h), in its declared order.
void check_same_activations(const std::vector<hydra::app::PreviewActivation>& got,
                            const std::vector<hydra::app::PreviewActivation>& want) {
    REQUIRE(got.size() == want.size());
    for (size_t i = 0; i < got.size(); ++i) {
        CAPTURE(i);
        const hydra::app::PreviewActivation& g = got[i];
        const hydra::app::PreviewActivation& w = want[i];
        CHECK(g.tick == w.tick);
        CHECK(g.ms == w.ms);
        CHECK(g.skipped_fill_ticks == w.skipped_fill_ticks);
        CHECK(g.taken_fill == w.taken_fill);
        using hydra::app::PreviewActivationTestDoor;
        CHECK(PreviewActivationTestDoor::has_sp_end(g) == PreviewActivationTestDoor::has_sp_end(w));
        CHECK(g.sp_end_tick == w.sp_end_tick);
        CHECK(PreviewActivationTestDoor::sp_end_ms(g) == PreviewActivationTestDoor::sp_end_ms(w));
        CHECK(g.sp_end_changes == w.sp_end_changes);
        CHECK(g.bank_rise_ticks == w.bank_rise_ticks);
        CHECK(g.lane == w.lane);
        CHECK(g.has_lane == w.has_lane);
        CHECK(g.measure == w.measure);
        CHECK(g.chord == w.chord);
        CHECK(g.notation == w.notation);
    }
}

// The settings every analysis in this file runs with.
hydra::app::AnalysisSettings analysis_settings() {
    hydra::app::AnalysisSettings settings;
    settings.depth_mode = hydra::DepthMode::Scores;
    settings.depth_value = 2;
    settings.ms_filter = 10.0;
    return settings;
}

// `chart` analyzed with analysis_settings(); the test stops unless Hydra
// found a path on it.
hydra::app::AnalysisResult analyze_with_paths(const std::string& chart) {
    hydra::app::AnalysisResult analyzed = hydra::app::analyze_chart_file(chart, analysis_settings());
    REQUIRE_FALSE(analyzed.record.paths.empty());
    return analyzed;
}

// A corpus chart Hydra finds at least one path on, and its best path.
struct AnalyzedChart {
    std::string chart;
    hydra::Path best;
};
AnalyzedChart first_chart_with_a_path() {
    const corpus::ChartWithPaths found = corpus::first_chart_with_paths(analysis_settings());
    return {found.chart, found.result.record.best_path()};
}

}  // namespace

// The load job builds the highway timeline on its worker so the UI thread
// only moves it into the renderer. It must be exactly the timeline the
// renderer would have built from the job's scene, for the pro-drums setting
// the job was started with.
TEST_CASE("the Preview load builds the highway timeline on its worker") {
    const AnalyzedChart a = first_chart_with_a_path();
    for (bool pro : {true, false}) {
        CAPTURE(pro);
        PreviewLoadJob job(entry_for(a.chart), {Difficulty::Expert, pro, true}, kTestFillRule, a.best,
                           4);
        job.start();
        wait_finished(job);
        CHECK(job.ok());
        if (!job.ok()) continue;
        PreviewLoadJob::Result r = job.take_result();
        const hydra::render::TrackStateOptions opts = hydra::ui::track_options(pro);
        CHECK(r.track_opts == opts);
        CHECK_FALSE(r.track_state.instants().empty());
        check_same_track(r.track_state, hydra::render::build_track_state(r.scene, opts));
    }
}

// The beat lines stop where playback stops, at the song's length, even when
// the music plays on (D266). The song's length is the stated song_length plus
// app::kSongEndPadMs (D255). The chart's audio is the 5 s sine. The chart is
// 600 BPM, so a beat line falls every 100 ms, and each stated length below
// puts the song's end on one.
namespace {

// Writes a song.ini stating a `stated_ms` length beside `notes`.
void state_song_length(const std::string& notes, int stated_ms) {
    audiochart::write_text_file(hydra::parent_folder(notes) + "\\song.ini",
                                "[song]\nsong_length = " + std::to_string(stated_ms) + "\n");
}

// The song's length for a song.ini stating `stated_ms`: the stated length
// plus the pad the game adds (app::kSongEndPadMs, D255).
double song_end_for_stated(int stated_ms) {
    return static_cast<double>(stated_ms) + hydra::app::kSongEndPadMs;
}

// Loads `notes` with a song.ini stating `stated_ms`, and checks the beat-line
// rule on the scene the job hands back. The end is the stated length plus the
// pad, the same end the analysis saves. No line runs past it. The last line
// is exactly on it, since the end falls on a beat. The renderer's timeline is
// built from that same scene.
void check_beats_end_at_song_length(const std::string& notes, int stated_ms) {
    state_song_length(notes, stated_ms);
    PreviewLoadJob job(entry_for(notes), {Difficulty::Expert, true, true}, kTestFillRule,
                       std::nullopt, 4);
    job.start();
    wait_finished(job);
    REQUIRE(job.ok());
    PreviewLoadJob::Result r = job.take_result();
    const double song_end_ms = song_end_for_stated(stated_ms);
    CHECK(r.scene.song_length_ms == song_end_ms);
    REQUIRE(r.song_length_ms.has_value());
    CHECK(*r.song_length_ms == song_end_ms);
    CHECK(hydra::app::analysis_song_length(std::nullopt, notes, r.song).ms() == song_end_ms);
    REQUIRE_FALSE(r.scene.beats.empty());
    for (const hydra::app::PreviewBeat& b : r.scene.beats) CHECK(b.ms <= r.scene.song_length_ms);
    CHECK(r.scene.beats.back().ms == doctest::Approx(song_end_ms));
    check_same_track(r.track_state, hydra::render::build_track_state(r.scene, r.track_opts));
}

}  // namespace

TEST_CASE("the Preview load stops the beat lines at the song's length, not the audio's end") {
    SUBCASE("the audio outlasts the song") {
        // A stated 3 s ends the song a second before the 5 s sine stops.
        check_beats_end_at_song_length(short_chart_with_long_audio("prevctl_grid_len"), 3000);
    }

    SUBCASE("the song's length and the audio's end agree") {
        // A stated 4 s ends the song where the 5 s sine stops.
        check_beats_end_at_song_length(short_chart_with_long_audio("prevctl_grid_agree"), 4000);
    }
}

// The same for a path change: the overlay job hands back the timeline built
// from its own scene with the options it was given. The first job builds the
// path-free base itself; a second one given that base only lays the overlay
// over it, and gets the same scene and timeline. The overlay is the one
// app::build_preview_scene lays for the path: one activation for each of the
// path's own.
TEST_CASE("the Preview overlay job builds the highway timeline on its worker") {
    const AnalyzedChart a = first_chart_with_a_path();
    // An overlay with no activation in it could not show the path was laid.
    REQUIRE_FALSE(a.best.walk_activations().empty());
    PreviewLoadJob load(entry_for(a.chart), {Difficulty::Expert, true, true}, kTestFillRule, std::nullopt, 4);
    load.start();
    wait_finished(load);
    REQUIRE(load.ok());
    auto song = std::make_shared<const hydra::Song>(load.take_result().song);
    const hydra::app::PreviewScene want =
        hydra::app::build_preview_scene(*song, &a.best, 4, hydra::core::default_rules());
    std::shared_ptr<const hydra::ui::PreviewSceneBase> pro_base;
    for (bool pro : {true, false}) {
        CAPTURE(pro);
        const hydra::render::TrackStateOptions opts = hydra::ui::track_options(pro);
        // A base built for the other pro setting is not reused. No song
        // length is passed.
        hydra::ui::PreviewSceneJob job(song, pro ? nullptr : pro_base, a.best, 4,
                                       hydra::core::default_rules(), "key", opts, std::nullopt);
        job.start();
        wait_finished(job);
        CHECK(job.ok());
        if (!job.ok()) continue;
        hydra::ui::PreviewSceneJob::Output out = job.take_output();
        CHECK(out.track_opts == opts);
        CHECK(out.scene.activations.size() == a.best.walk_activations().size());
        check_same_activations(out.scene.activations, want.activations);
        check_same_track(out.track_state, hydra::render::build_track_state(out.scene, opts));
        CHECK(out.base != nullptr);
        if (out.base == nullptr) continue;
        CHECK(out.base != pro_base);
        CHECK(out.base->track_opts == opts);
        CHECK(out.base->scene.activations.empty());
        if (pro) pro_base = out.base;

        // The next path change: the base is shared, not rebuilt.
        hydra::ui::PreviewSceneJob again(song, out.base, a.best, 4,
                                         hydra::core::default_rules(), "key", opts, std::nullopt);
        again.start();
        wait_finished(again);
        CHECK(again.ok());
        if (!again.ok()) continue;
        hydra::ui::PreviewSceneJob::Output out2 = again.take_output();
        CHECK(out2.base == out.base);
        check_same_activations(out2.scene.activations, out.scene.activations);
        check_same_track(out2.track_state, out.track_state);
    }
}

// The controller warms the base after a load with this job: the path-free
// scene and the timeline built from it, for the options and the song length
// it was given. A scene job that has no base yet builds one the same way, so
// the beat lines still stop at the song's length after a path change. With
// no song.ini the length is the one app::analysis_song_length works out from
// the notes, though the sine plays on to 5 s; the last beat line is the one
// app::build_preview_base draws for that length.
TEST_CASE("the Preview base job builds the path-free scene and timeline") {
    const std::string notes = short_chart_with_long_audio();
    PreviewLoadJob load(entry_for(notes), {Difficulty::Expert, true, true}, kTestFillRule,
                        std::nullopt, 4);
    load.start();
    wait_finished(load);
    REQUIRE(load.ok());
    PreviewLoadJob::Result r = load.take_result();
    REQUIRE(r.song_length_ms.has_value());
    CHECK(*r.song_length_ms == hydra::app::analysis_song_length(std::nullopt, notes, r.song).ms());
    auto song = std::make_shared<const hydra::Song>(std::move(r.song));
    for (bool pro : {true, false}) {
        CAPTURE(pro);
        const hydra::render::TrackStateOptions opts = hydra::ui::track_options(pro);
        hydra::ui::PreviewBaseJob job(song, opts, r.song_length_ms);
        job.start();
        wait_finished(job);
        CHECK(job.ok());
        std::shared_ptr<const hydra::ui::PreviewSceneBase> base = job.take_base();
        CHECK(base != nullptr);
        if (base == nullptr) continue;
        CHECK(base->track_opts == opts);
        const hydra::app::PreviewScene want =
            hydra::app::build_preview_base(*song, r.song_length_ms);
        check_same_notes(base->scene.notes, want.notes);
        check_same_fills(base->scene.fills, want.fills);
        CHECK(base->scene.activations.empty());
        CHECK(base->scene.sp_meter.segments.empty());
        CHECK_FALSE(want.beats.empty());
        if (want.beats.empty()) continue;
        const int64_t last_beat_tick = want.beats.back().tick;
        CHECK(want.beats.back().ms <= *r.song_length_ms);  // no line past the song's end
        CHECK_FALSE(base->scene.beats.empty());
        if (base->scene.beats.empty()) continue;
        CHECK(base->scene.beats.back().tick == last_beat_tick);
        check_same_track(base->track_state, hydra::render::build_track_state(want, opts));

        hydra::ui::PreviewSceneJob scene_job(song, nullptr, std::nullopt, 4,
                                             hydra::core::default_rules(), "key", opts,
                                             r.song_length_ms);
        scene_job.start();
        wait_finished(scene_job);
        CHECK(scene_job.ok());
        if (!scene_job.ok()) continue;
        const hydra::ui::PreviewSceneJob::Output out = scene_job.take_output();
        CHECK(out.base != nullptr);
        if (out.base == nullptr) continue;
        CHECK_FALSE(out.base->scene.beats.empty());
        if (out.base->scene.beats.empty()) continue;
        CHECK(out.base->scene.beats.back().tick == last_beat_tick);
        CHECK_FALSE(out.scene.beats.empty());
        if (out.scene.beats.empty()) continue;
        CHECK(out.scene.beats.back().tick == last_beat_tick);
    }
}

// The Preview's view settings become highway options in one place
// (finding R7.16). What the Pro Drums option does to the highway: with it on
// the scene's cymbals draw as cymbals, and with it off every pad draws as a
// tom, so the timeline holds no cymbal and loses no gem. The corpus's Deftones
// chart marks cymbals on its Expert drums (N 66 to 68 in its notes.chart).
TEST_CASE("track_options: Pro Drums off draws every pad as a tom") {
    using hydra::ui::track_options;
    const std::string chart = corpus::chart_named("Deftones - My Own Summer");
    REQUIRE_FALSE(chart.empty());
    PreviewLoadJob job(entry_for(chart), {Difficulty::Expert, true, true}, kTestFillRule,
                       std::nullopt, 4);
    job.start();
    wait_finished(job);
    REQUIRE(job.ok());
    PreviewLoadJob::Result r = job.take_result();
    bool scene_has_cymbal = false;
    for (const hydra::app::PreviewNote& n : r.scene.notes)
        if (n.cymbal) scene_has_cymbal = true;
    REQUIRE(scene_has_cymbal);

    // {gems, cymbal gems} on the timeline built with Pro Drums `pro`.
    const auto gems_and_cymbals = [&r](bool pro) {
        const hydra::render::TrackState track =
            hydra::render::build_track_state(r.scene, track_options(pro));
        std::pair<size_t, size_t> counts{0, 0};
        for (const hydra::render::TrackInstant& inst : track.instants())
            for (const hydra::render::TrackGem& g : inst.notes) {
                ++counts.first;
                if (g.cymbal) ++counts.second;
            }
        return counts;
    };
    const std::pair<size_t, size_t> pro = gems_and_cymbals(true);
    const std::pair<size_t, size_t> toms = gems_and_cymbals(false);
    CHECK(pro.second > 0);
    CHECK(toms.second == 0);
    CHECK(toms.first == pro.first);
}

// Closing the details window joins the load's thread on the UI thread. A
// job that ignored its cancel flag ran its whole parse, decode and mix first.
TEST_CASE("a cancelled Preview load stops before decoding") {
    PreviewLoadJob job(entry_for(corpus::first_chart_with_suffix(".chart")),
                       {Difficulty::Expert, true, true}, kTestFillRule, std::nullopt, 4);
    job.cancel();  // the window closed before the worker got going
    job.start();
    wait_finished(job);
    CHECK(job.outcome() == hydra::ui::JobOutcome::Cancelled);
    CHECK(job.message().empty());  // a cancel is the user's own click: no message
    CHECK(job.progress().step == PreviewLoadJob::Step::Reading);
}

// The click's job analyzes the chart, counts its Dynamics and saves the
// record (ViewJob::run); a cancel before it got going stops it before any of
// the three: no analysis, no count, no search progress and nothing in the
// store.
TEST_CASE("a cancelled click job stops before counting") {
    const hydra::store::ChartLibraryEntry entry =
        entry_for(corpus::first_chart_with_suffix(".chart"));
    const hydra::app::Settings settings;
    // Before the job, which writes to it on its thread and must not outlive it.
    const hydra::test::StoreFile file("preview_cancelled_click_job");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(file.path);
    REQUIRE(hydra::store::RecordStoreTestDoor::record_count(store) == 0);
    ViewJob job(entry, settings.profile(), settings.to_analysis_settings(),
                /*analysis_off=*/false, /*generation=*/0, store);
    job.cancel();
    job.start();
    wait_finished(job);
    CHECK_FALSE(job.ok());
    CHECK(job.progress() < 0.0f);  // the search never reported a tick
    hydra::ui::ViewOutcome out = job.take_outcome();
    CHECK_FALSE(out.analysis.has_value());
    CHECK_FALSE(out.dynamics.has_value());
    CHECK_FALSE(out.wrote_hash);
    CHECK_FALSE(out.wrote_save);
    CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == 0);
}

// The Preview's look is the renderer's 3d-config.json and nothing else
// (finding 220): there is no default-built struct behind it. Only the first
// render builds the renderer, so asking before then fails loudly.
TEST_CASE("preview_config: asked before the first render it fails loudly") {
    PreviewController pc(nullptr, nullptr);
    CHECK_THROWS_AS(pc.preview_config(), std::logic_error);
}

// Finding 193: a missing Preview file reads its kind's sentence, the one D51
// call 25 chose, and the raw text stays for the details line. The sentence is
// the one app::plain_error gives every PreviewAssets error; the detail names
// the asset folder the renderer looked in, here one that does not exist.
TEST_CASE("a Preview asset failure reads its kind's sentence, with the raw text as its detail") {
    const std::string missing_dir = testtemp::temp_path("no_preview_assets", "");
    const ScopedPathOverrides no_assets(
        [&missing_dir](hydra::app::PathOverrides& o) { o.asset_dir = missing_dir; });
    PreviewController pc(nullptr, nullptr);
    CHECK(pc.render(64, 64) == nullptr);
    CHECK(pc.error() ==
          hydra::app::plain_error(hydra::KindedError(hydra::ErrorKind::PreviewAssets, "")));
    CHECK(pc.error_detail().find(missing_dir) != std::string::npos);
    CHECK(pc.error_detail() != pc.error());
}

namespace {

// short_chart_with_long_audio's chart (the sine runs 5 s) with a song.ini
// stating a `stated_ms` length.
std::string long_audio_chart_stating(const std::string& tag, int stated_ms) {
    const std::string notes = short_chart_with_long_audio(tag);
    state_song_length(notes, stated_ms);
    return notes;
}

// A controller with no audio device, opened on `notes` and loaded.
void open_and_load(PreviewController& pc, const std::string& notes) {
    pc.set_audio_device_factory(no_device_factory());
    pc.open(entry_for(notes), {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "",4);
    wait_loaded(pc);
    REQUIRE(pc.has_audio());
}

}  // namespace

// D95 call 4: closing the Preview frees its GPU render targets, and the next
// open draws again.
TEST_CASE("closing the Preview frees its render targets; reopening draws again (WARP)") {
    Microsoft::WRL::ComPtr<ID3D11Device> dev;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
    REQUIRE(warp::make_device(dev, ctx));
    const ScopedPathOverrides assets(
        [](hydra::app::PathOverrides& o) { o.asset_dir = HYDRA_ASSET_DIR; });
    const std::string notes = short_chart_with_long_audio("prevctl_release");
    PreviewController pc(dev.Get(), ctx.Get());
    open_and_load(pc, notes);
    ID3D11ShaderResourceView* srv = pc.render(64, 64);
    REQUIRE(srv != nullptr);

    // Hold the shown texture: once freed, this is its only reference.
    Microsoft::WRL::ComPtr<ID3D11Resource> shown;
    srv->GetResource(&shown);
    pc.close();
    shown->AddRef();
    CHECK(shown->Release() == 1);  // Release returns the count left

    open_and_load(pc, notes);
    CHECK(pc.render(64, 64) != nullptr);
}

// The scrubber ends at the song's length (D255): the length the song.ini
// states plus app::kSongEndPadMs, here short of the audio's 5 s end. The
// slider's range is playback_end_ms(), so a drag to its right end seeks
// there, and the thumb follows the playhead.
TEST_CASE("scrub marks: the Preview's scrubber ends at the song's length") {
    const int stated_ms = 3000;  // ends the song before the 5 s sine stops
    const double song_end_ms = song_end_for_stated(stated_ms);
    PreviewController pc(nullptr, nullptr);
    open_and_load(pc, long_audio_chart_stating("prevctl_scrub_len", stated_ms));

    CHECK(pc.playback_end_ms() == doctest::Approx(song_end_ms));  // the slider's right end
    pc.seek_ms(pc.playback_end_ms());                              // a drag to that end
    CHECK(pc.position_ms() == doctest::Approx(song_end_ms));

    // Halfway between the last note and the end: in the tail, where the
    // thumb still follows the playhead.
    const double in_tail = (hydra::app::last_note_ms(pc.scene()) + song_end_ms) / 2.0;
    REQUIRE(in_tail > hydra::app::last_note_ms(pc.scene()));
    pc.seek_ms(in_tail);
    CHECK(hydra::app::scrub_thumb_ms(pc.position_ms(), pc.playback_end_ms()) ==
          doctest::Approx(in_tail));
}

// A song.ini stating a length past the 5 s of audio: the song's length (the
// stated length plus app::kSongEndPadMs) runs past the audio, and playback
// and the scrubber both end there (D255, the user's answer 5).
TEST_CASE("scrub marks: a stated length past the audio ends playback and the scrubber there") {
    const int stated_ms = 9000;  // past the 5 s sine's end
    PreviewController pc(nullptr, nullptr);
    open_and_load(pc, long_audio_chart_stating("prevctl_scrub_past", stated_ms));

    CHECK(pc.playback_end_ms() == doctest::Approx(song_end_for_stated(stated_ms)));
    pc.seek_ms(pc.playback_end_ms());
    CHECK(hydra::app::scrub_thumb_ms(pc.position_ms(), pc.playback_end_ms()) ==
          doctest::Approx(pc.playback_end_ms()));
}

// One end for the whole Preview (D255, the user's answer 5): the song's
// length (the stated length plus app::kSongEndPadMs), though the sine runs
// on. Playback, a jump past the end, the time box's total and the scrubber's
// edge all stop there. The time box's total is the one app::build_time_box
// writes for that length.
TEST_CASE("the Preview's playback, time box and scrubber all end at the song's length") {
    const int stated_ms = 3000;  // ends the song before the 5 s sine stops
    const double song_end_ms = song_end_for_stated(stated_ms);
    PreviewController pc(nullptr, nullptr);
    open_and_load(pc, long_audio_chart_stating("prevctl_jump_len", stated_ms));

    CHECK(pc.playback_end_ms() == doctest::Approx(song_end_ms));
    // The part after the playhead's clock: where playback ends.
    const auto total = [](const std::string& stamp) { return stamp.substr(stamp.rfind(" / ")); };
    const std::string want =
        hydra::app::build_time_box(hydra::app::PreviewScene{}, 0.0, song_end_ms).timestamp;
    CHECK(total(pc.time_box().timestamp) == total(want));
    // A jump far past any end the song could have.
    pc.jump_ms(song_end_ms + 60000.0);
    CHECK(pc.position_ms() == doctest::Approx(song_end_ms));
}

// Picking another path with the Preview open stays off the UI thread: the new
// overlay builds on a job and lands on a later poll().
TEST_CASE("switching paths builds the new overlay off the UI thread") {
    using namespace hydra;
    using namespace hydra::app;
    const corpus::ChartWithPaths found = corpus::first_chart_with_paths(analysis_settings());
    const std::string& chart = found.chart;
    const Path& best = found.result.record.best_path();
    const std::string best_key = path_overlay_key(&best);

    PreviewController pc(nullptr, nullptr);
    pc.open(entry_for(chart), {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "",4);
    wait_loaded(pc);
    const PreviewOverlayKey before = pc.overlay_path_key();

    // open() returns at once: the old overlay is still up, and nothing reloads.
    pc.open(entry_for(chart), {Difficulty::Expert, true, true}, kTestFillRule, &best, best_key,4);
    CHECK(pc.overlay_path_key() == before);
    CHECK_FALSE(pc.loading());

    // The new overlay lands on a later poll.
    wait_for_path(pc, best_key);
    CHECK_FALSE(pc.has_error());
    CHECK(pc.shows_path(best_key));
}

// "Is the drawn overlay the selected path's?" is the controller's to answer
// (finding 340): the same path at another SP cap still is, before and after
// the rebuild for the new cap lands; another path is not.
TEST_CASE("shows_path: the same path at another cap, and a different path") {
    using namespace hydra;
    using namespace hydra::app;
    const std::string chart = chart_with_audio();
    const AnalysisResult analyzed = analyze_with_paths(chart);
    const Path& best = analyzed.record.best_path();
    const std::string best_key = path_overlay_key(&best);
    // Another path's key: the best one's with its last character changed.
    std::string other_key = best_key;
    REQUIRE_FALSE(other_key.empty());
    other_key.back() = other_key.back() == 'x' ? 'y' : 'x';

    PreviewController pc(nullptr, nullptr);
    pc.set_audio_device_factory(no_device_factory());
    const ChartLibraryEntry entry = entry_for(chart);
    pc.open(entry, {Difficulty::Expert, true, true}, kTestFillRule, &best, best_key,4);
    wait_for_path(pc, best_key);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.shows_path(best_key));
    CHECK_FALSE(pc.shows_path(other_key));
    CHECK_FALSE(pc.shows_path(""));
    const PreviewOverlayKey at_cap4 = pc.overlay_path_key();

    // The same path at cap 1: the cap-4 overlay stays up until the rebuild
    // lands, and both are this path's.
    pc.open(entry, {Difficulty::Expert, true, true}, kTestFillRule, &best, best_key,1);
    CHECK(pc.overlay_path_key() == at_cap4);
    CHECK(pc.shows_path(best_key));
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.overlay_path_key() != at_cap4);  // the cap-1 overlay is in
    CHECK(pc.shows_path(best_key));
    CHECK_FALSE(pc.shows_path(other_key));
}

// A ghost path set on an open chart lands on a later poll as the scene's
// ghost_fills, beside the drawn path, which stays drawn; clearing it brings
// back the overlay built with no ghost. The ghost here is the drawn path
// itself, so its fills are the ones the drawn path's activations stand on
// (PreviewActivation::taken_fill): apply_preview_overlay names both by one
// rule.
TEST_CASE("set_ghost_path: the ghost's fills land on the scene, and clearing it empties them") {
    using namespace hydra;
    using namespace hydra::app;
    const AnalyzedChart found = first_chart_with_a_path();
    const Path& ghost = found.best;
    const std::string best_key = path_overlay_key(&found.best);

    PreviewController pc(nullptr, nullptr);
    pc.set_audio_device_factory(no_device_factory());
    const ChartLibraryEntry entry = entry_for(found.chart);
    const ChartReading reading{Difficulty::Expert, true, true};
    pc.set_ghost_path(&ghost);  // nothing is open: no ghost is kept
    pc.open(entry, reading, kTestFillRule, &found.best, best_key, 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.scene().ghost_fills.empty());
    const PreviewOverlayKey no_ghost = pc.overlay_path_key();
    // The fills the path's activations stand on, in activation order.
    std::vector<size_t> taken;
    for (const PreviewActivation& a : pc.scene().activations)
        if (a.taken_fill) taken.push_back(*a.taken_fill);
    // A ghost that stands on no fill would leave ghost_fills empty either way.
    REQUIRE_FALSE(taken.empty());

    // No ghost to clear: nothing builds.
    pc.set_ghost_path(nullptr);
    CHECK_FALSE(pc.busy());

    // The old overlay stays up until the ghost's lands.
    pc.set_ghost_path(&ghost);
    CHECK(pc.overlay_path_key() == no_ghost);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.scene().ghost_fills == taken);
    CHECK(pc.overlay_path_key() != no_ghost);
    CHECK(pc.shows_path(best_key));
    CHECK_FALSE(pc.scene().activations.empty());

    // The same ghost again is a no-op.
    pc.set_ghost_path(&ghost);
    CHECK_FALSE(pc.busy());

    pc.set_ghost_path(nullptr);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.scene().ghost_fills.empty());
    CHECK(pc.overlay_path_key() == no_ghost);
    CHECK(pc.shows_path(best_key));

    // close() drops the ghost: the next open draws none.
    pc.set_ghost_path(&ghost);
    settle(pc);
    pc.close();
    pc.open(entry, reading, kTestFillRule, &found.best, best_key, 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.scene().ghost_fills.empty());
    CHECK(pc.overlay_path_key() == no_ghost);
}

// A ghost path is a record's path like the drawn one, so a chart file that
// changed since its record hides it the same way (drawn_path, finding 126).
TEST_CASE("set_ghost_path: a changed chart draws no ghost, as it draws no path") {
    using namespace hydra;
    using namespace hydra::app;
    const Path& ghost = corpus::analyzed_by_ten_scores().record.best_path();
    const AnalyzedChart found = first_chart_with_a_path();
    const std::string best_key = path_overlay_key(&found.best);

    for (const bool changed : {true, false}) {
        CAPTURE(changed);
        const std::string chart = copy_chart_folder(
            found.chart, changed ? "prevctl_ghost_edited" : "prevctl_ghost_same");
        const ChartLibraryEntry entry = listed_entry(chart);
        if (changed) edit_chart_file(chart);
        PreviewController pc(nullptr, nullptr);
        pc.set_audio_device_factory(no_device_factory());
        pc.open(entry, {Difficulty::Expert, true, true}, kTestFillRule, &found.best, best_key, 4);
        wait_loaded(pc);
        CHECK_FALSE(pc.has_error());
        CHECK(pc.chart_changed() == changed);
        pc.set_ghost_path(&ghost);
        settle(pc);
        CHECK_FALSE(pc.has_error());
        CHECK(pc.scene().ghost_fills.empty() == changed);
        CHECK(pc.scene().activations.empty() == changed);
    }
}

namespace {

// Puts one of the device's process-wide test switches (set_headless,
// set_start_fails) back as it was when the test ends.
struct AudioSwitchRestore {
    bool (*set)(bool);
    bool old;
    ~AudioSwitchRestore() { set(old); }
};

// What a headless device factory saw: how many times the Preview asked for a
// device, the newest device it built (valid only while the Preview holds a
// device), and the source and format that device was given.
struct DeviceSpy {
    // Calls past this many throw, as a device that will not open does.
    int opens_allowed = INT_MAX;
    int calls = 0;
    hydra::audio::PreviewAudioDevice* newest = nullptr;
    PreviewController::AudioSource source;
    int channels = 0;
    int sample_rate = 0;
};

// A factory that builds a real PreviewAudioDevice, headless under
// set_headless(true) so nothing real opens, and tells `spy` about it. A test
// that counts opens needs a device that opens, because poll() tries a failed
// one again on every call.
PreviewController::AudioDeviceFactory headless_device_factory(DeviceSpy& spy) {
    return [&spy](int channels, int sample_rate, PreviewController::AudioSource source)
               -> std::unique_ptr<hydra::audio::PreviewAudioDevice> {
        ++spy.calls;
        if (spy.calls > spy.opens_allowed) throw std::runtime_error("no device in tests");
        auto device =
            std::make_unique<hydra::audio::PreviewAudioDevice>(channels, sample_rate, source);
        spy.newest = device.get();
        spy.source = std::move(source);
        spy.channels = channels;
        spy.sample_rate = sample_rate;
        return device;
    };
}

// A chart with Expert and Hard drums, the last note at 2 s (tick 3840 at 600
// BPM, 192 ticks a beat), and 5 s of audio.
std::string expert_and_hard_chart_with_audio(const std::string& tag) {
    const std::string dir = testtemp::temp_dir(tag);
    using namespace testchart;
    const std::string notes = line(0, "N 1 0") + line(1920, "N 2 0") + line(3840, "N 1 0");
    audiochart::write_text_file(
        dir + "\\notes.chart",
        chart_text(section("ExpertDrums", notes) + section("HardDrums", notes), 192, "",
                   line(0, "TS 4") + line(0, "B 600000")));
    copy_file_utf8(testaudio::fixture_path("sine220.ogg"), dir + "\\song.ogg");
    return dir + "\\notes.chart";
}

}  // namespace

// With a chart open on the Preview tab, each of difficulty, Pro Drums, 2x Bass
// and Note Shuffle picks another song (D48, Q22; D104 item 1). Once the first
// load is done, a mode change reloads only the notes: the audio is not opened
// again, the playhead stays where it was, and playing stays playing.
TEST_CASE("a mode change on the open chart reloads only the notes and keeps the playhead") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    pc.set_audio_device_factory(headless_device_factory(spy));
    const ChartLibraryEntry entry = entry_for(expert_and_hard_chart_with_audio("prevctl_modes"));
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "",4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    REQUIRE(pc.has_audio());
    REQUIRE(spy.calls == 1);

    // The same chart in the same mode is a no-op: nothing reloads.
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "",4);
    CHECK_FALSE(pc.busy());

    struct Mode {
        std::string what;
        bool pro;
        bool bass2x;
        Difficulty difficulty;
        bool noteshuffle;
    };
    const Mode modes[] = {
        {"difficulty", true, false, Difficulty::Hard, false},
        {"Pro Drums", false, false, Difficulty::Hard, false},
        {"2x Bass", false, true, Difficulty::Hard, false},
        {"Note Shuffle", false, true, Difficulty::Hard, true},
    };
    for (const Mode& m : modes) {
        CAPTURE(m.what);
        // Paused: the playhead stays exactly where it was.
        pc.pause();
        pc.seek_ms(1500.0);
        pc.open(entry, {m.difficulty, m.pro, m.bass2x, m.noteshuffle}, kTestFillRule, nullptr, "",4);
        CHECK_FALSE(pc.loading());  // the old highway stays up, no loading bar
        CHECK(pc.busy());           // the notes job runs
        settle(pc);
        INFO(pc.error_detail());
        CHECK_FALSE(pc.has_error());
        CHECK_FALSE(pc.playing());
        CHECK(pc.position_ms() == doctest::Approx(1500.0));
        CHECK(pc.has_audio());
    }

    // Playing: it keeps playing through a mode change, from about where it was.
    pc.seek_ms(1500.0);
    pc.play();
    REQUIRE(pc.playing());
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "",4);
    settle(pc);
    CHECK_FALSE(pc.has_error());
    CHECK(pc.playing());
    CHECK(pc.position_ms() >= 1500.0);
    pc.pause();

    // Five mode changes, and the audio was opened only by the first load.
    CHECK(spy.calls == 1);
}

// A mode the chart has no notes in fails as the first load would ("Preview
// failed: ..."), but keeps the audio and the spot: the Preview pauses where
// it is. Switching back clears the error and lands on the same spot, paused.
TEST_CASE("a mode with no notes pauses the Preview in place; switching back clears it") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    pc.set_audio_device_factory(headless_device_factory(spy));
    // Expert notes only, and 5 s of audio.
    const ChartLibraryEntry entry = entry_for(short_chart_with_long_audio("prevctl_nonotes"));
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "",4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    REQUIRE(pc.has_audio());

    pc.seek_ms(400.0);
    pc.play();
    pc.open(entry, {Difficulty::Hard, true, false}, kTestFillRule, nullptr, "",4);
    settle(pc);
    CHECK(pc.has_error());
    CHECK_FALSE(pc.playing());
    CHECK(pc.has_audio());
    const double stopped_at = pc.position_ms();
    CHECK(stopped_at >= 400.0);

    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "",4);
    CHECK_FALSE(pc.has_error());  // cleared as the reload starts
    settle(pc);
    CHECK_FALSE(pc.has_error());
    CHECK_FALSE(pc.playing());
    CHECK(pc.position_ms() == doctest::Approx(stopped_at));
    CHECK(spy.calls == 1);
}

namespace {

// What the Preview draws for one mode of a chart: its notes, and the SP
// gauge's readout with the playhead at the song's end.
struct ModeDrawn {
    std::vector<hydra::app::PreviewNote> notes;
    std::string readout;
};

// What `pc` draws now, once every thread is done, with the playhead moved to
// the song's end.
ModeDrawn drawn_at_end(PreviewController& pc) {
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    pc.seek_ms(pc.playback_end_ms());
    return {pc.scene().notes, pc.sp_meter_readout()};
}

// What a fresh Preview draws for `entry` opened in `difficulty` alone.
ModeDrawn drawn_alone(const ChartLibraryEntry& entry, Difficulty difficulty) {
    PreviewController pc(nullptr, nullptr);
    pc.open(entry, {difficulty, true, false}, kTestFillRule, nullptr, "", 4);
    return drawn_at_end(pc);
}

}  // namespace

// Two mode changes in a row: the second one's notes are the ones drawn, not
// the first one's. Hard and Medium mark a different number of Star Power
// phrases, so their notes and the SP gauge's readout at the song's end tell
// them apart. What each draws is what a Preview opened in that mode alone
// draws.
TEST_CASE("a second mode change during a notes reload wins") {
    const std::string dir = testtemp::temp_dir("prevctl_twomodes");
    using namespace testchart;
    audiochart::write_text_file(
        dir + "\\notes.chart",
        chart_text(section("ExpertDrums", line(0, "N 1 0") + line(960, "N 1 0")) +
                       section("HardDrums",
                               line(0, "N 1 0") + line(0, "S 2 1") + line(1920, "N 1 0")) +
                       section("MediumDrums", line(0, "N 1 0") + line(0, "S 2 1") +
                                                  line(2880, "N 1 0") + line(2880, "S 2 1")),
                   192, "", line(0, "TS 4") + line(0, "B 600000")));
    const ChartLibraryEntry entry = entry_for(dir + "\\notes.chart");
    const ModeDrawn hard = drawn_alone(entry, Difficulty::Hard);
    const ModeDrawn medium = drawn_alone(entry, Difficulty::Medium);
    // The readout tells the two modes apart.
    REQUIRE(hard.readout != medium.readout);

    PreviewController pc(nullptr, nullptr);
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());

    pc.open(entry, {Difficulty::Hard, true, false}, kTestFillRule, nullptr, "", 4);
    pc.open(entry, {Difficulty::Medium, true, false}, kTestFillRule, nullptr, "", 4);
    const ModeDrawn last = drawn_at_end(pc);
    check_same_notes(last.notes, medium.notes);
    CHECK(last.readout == medium.readout);
    CHECK(last.readout != hard.readout);
}

namespace {

// What the Preview draws from its one scene, as the panel reads it
// (render_preview_panel): the overlay's identity, whether the activation
// jumps work, the scrubber's marks and whether a gauge is drawn, plus how
// many scenes have gone up so far.
struct DrawnPicture {
    PreviewOverlayKey overlay;
    bool activations = false;
    std::vector<double> marks;
    bool gauge = false;
    int swaps = 0;
};

DrawnPicture drawn_picture(const PreviewController& pc) {
    return {pc.overlay_path_key(), pc.has_activations(), pc.scrub_marks(), pc.has_sp_gauge(),
            pc.scene_swap_count()};
}

void check_same_picture(const PreviewController& pc, const DrawnPicture& want) {
    const DrawnPicture got = drawn_picture(pc);
    CHECK(got.overlay == want.overlay);
    CHECK(got.activations == want.activations);
    CHECK(got.marks == want.marks);
    CHECK(got.gauge == want.gauge);
    CHECK(got.swaps == want.swaps);
}

// The reading the Preview first shows (analysis_settings()'s) and another one
// of the same chart, with Pro Drums flipped.
hydra::ChartReading shown_reading() { return analysis_settings().reading(); }
hydra::ChartReading other_reading() {
    hydra::ChartReading r = shown_reading();
    r.prodrums = !r.prodrums;
    return r;
}

// How many times a test sends the not-ready request while it checks the
// picture: enough polls for any job the request could start to land.
constexpr int kHeldPasses = 30;

// A chart with audio open on `pc` with its best path drawn, every Preview
// thread done, and then held: kHeldPasses not-ready requests for
// other_reading() with no path, the way the Preview tab asks while the song
// analyzes again (AppState::view_holds_space). Each pass checks the picture
// is the one from before the requests and nothing runs. Returns that
// picture.
DrawnPicture open_and_hold(PreviewController& pc, const ChartLibraryEntry& entry,
                           const hydra::Path& best) {
    const std::string best_key = hydra::app::path_overlay_key(&best);
    pc.set_audio_device_factory(no_device_factory());
    pc.open(entry, shown_reading(), kTestFillRule, &best, best_key, 4);
    wait_for_path(pc, best_key);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    REQUIRE(pc.has_activations());
    const DrawnPicture before = drawn_picture(pc);
    for (int pass = 0; pass < kHeldPasses; ++pass) {
        CAPTURE(pass);
        pc.open(entry, other_reading(), kTestFillRule, nullptr, "", 4,
                hydra::core::default_rules(), /*result_pending=*/true);
        pc.poll();
        check_same_picture(pc, before);
        CHECK_FALSE(pc.busy());
    }
    return before;
}

// `chart` analyzed as analysis_settings() does, under other_reading(); the
// test stops unless Hydra found a path with an activation on it.
hydra::Path best_path_for_other_reading(const std::string& chart) {
    hydra::app::AnalysisSettings settings = analysis_settings();
    settings.reading() = other_reading();
    const hydra::app::AnalysisResult analyzed = hydra::app::analyze_chart_file(chart, settings);
    REQUIRE_FALSE(analyzed.record.paths.empty());
    const hydra::Path& best = analyzed.record.best_path();
    REQUIRE_FALSE(best.walk_activations().empty());
    return best;
}

}  // namespace

// While the open song analyzes again, the Preview tab marks its request not
// ready, and the request carries no path (the result was dropped). The
// Preview keeps the picture it has: same overlay, same marks, same gauge, no
// job started and no scene swapped.
TEST_CASE("a request marked not-ready keeps the Preview's picture") {
    const std::string chart = chart_with_audio();
    const hydra::app::AnalysisResult analyzed = analyze_with_paths(chart);
    PreviewController pc(nullptr, nullptr);
    open_and_hold(pc, entry_for(chart), analyzed.record.best_path());
}

// When the new result lands, the Preview's next request carries the new
// reading and its path together. The new notes go up with the path drawn on
// them, in one swap: no pass shows them with no path.
TEST_CASE("a held Preview swaps the new notes and the new path in once") {
    const std::string chart = chart_with_audio();
    const hydra::app::AnalysisResult analyzed = analyze_with_paths(chart);
    const hydra::Path new_best = best_path_for_other_reading(chart);
    const std::string new_key = hydra::app::path_overlay_key(&new_best);
    const ChartLibraryEntry entry = entry_for(chart);
    PreviewController pc(nullptr, nullptr);
    const DrawnPicture before = open_and_hold(pc, entry, analyzed.record.best_path());

    pc.open(entry, other_reading(), kTestFillRule, &new_best, new_key, 4);
    wait_until(
        [&] {
            pc.poll();
            CHECK(pc.has_activations());
            // The notes reload clears the identity while the old scene stays
            // drawn (start_notes_job); nothing else may be drawn.
            const PreviewOverlayKey& now = pc.overlay_path_key();
            CHECK((now == before.overlay || now.empty() || pc.shows_path(new_key)));
            return !pc.busy();
        },
        "the held Preview's new notes to land");
    CHECK_FALSE(pc.has_error());
    CHECK(pc.scene_swap_count() == before.swaps + 1);
    CHECK(pc.shows_path(new_key));
}

// A held change that moves only the path request (another path, another SP
// cap) lays the new overlay over the notes already there: the old overlay
// stays up until the new one is ready, in one swap.
TEST_CASE("a held Preview swaps a new path and cap in once") {
    const std::string chart = chart_with_audio();
    const hydra::app::AnalysisResult analyzed = analyze_with_paths(chart);
    // The last path the engine kept, at another cap: the overlay's identity
    // changes even when the engine kept only one path.
    const hydra::Path& new_path = analyzed.record.paths.back();
    const std::string new_key = hydra::app::path_overlay_key(&new_path);
    const ChartLibraryEntry entry = entry_for(chart);
    PreviewController pc(nullptr, nullptr);
    const DrawnPicture before = open_and_hold(pc, entry, analyzed.record.best_path());

    pc.open(entry, shown_reading(), kTestFillRule, &new_path, new_key, 1);
    PreviewOverlayKey new_overlay;
    wait_until(
        [&] {
            pc.poll();
            CHECK(pc.has_activations());
            const PreviewOverlayKey& now = pc.overlay_path_key();
            if (now != before.overlay) {
                CHECK(pc.shows_path(new_key));
                if (new_overlay.empty()) new_overlay = now;
                CHECK(now == new_overlay);
            }
            return !pc.busy();
        },
        "the held Preview's new overlay to land");
    CHECK_FALSE(pc.has_error());
    CHECK(pc.overlay_path_key() != before.overlay);
    CHECK(pc.scene_swap_count() == before.swaps + 1);
    CHECK(pc.shows_path(new_key));
}

// The mark holds only a picture of this chart. With nothing open, or another
// chart open, a not-ready request loads from the start as before, so the
// Preview tab is never left empty.
TEST_CASE("a not-ready request with no picture of this chart loads as before") {
    const ChartLibraryEntry entry = entry_for(chart_with_audio());
    PreviewController pc(nullptr, nullptr);
    pc.set_audio_device_factory(no_device_factory());
    pc.open(entry, shown_reading(), kTestFillRule, nullptr, "", 4, hydra::core::default_rules(),
            /*result_pending=*/true);
    CHECK(pc.full_load_count() == 1);
    CHECK(pc.loading());
    settle(pc);
    REQUIRE_FALSE(pc.has_error());

    const ChartLibraryEntry another =
        entry_for(expert_and_hard_chart_with_audio("prevctl_hold_another"));
    REQUIRE(another.md5 != entry.md5);
    pc.open(another, shown_reading(), kTestFillRule, nullptr, "", 4, hydra::core::default_rules(),
            /*result_pending=*/true);
    CHECK(pc.full_load_count() == 2);
    CHECK(pc.loading());
    settle(pc);
}

// A re-analysis that ends with no result: the next request carries the new
// reading and no path. The hold ends with it, and the new reading's notes go
// up with no path, as a fresh Preview of that reading draws them.
TEST_CASE("a held Preview whose re-analysis brings no result shows the new notes with no path") {
    const std::string chart = chart_with_audio();
    const hydra::app::AnalysisResult analyzed = analyze_with_paths(chart);
    const ChartLibraryEntry entry = entry_for(chart);
    PreviewController pc(nullptr, nullptr);
    open_and_hold(pc, entry, analyzed.record.best_path());

    pc.open(entry, other_reading(), kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK_FALSE(pc.has_activations());
    CHECK(pc.scene().activations.empty());

    PreviewController fresh(nullptr, nullptr);
    fresh.set_audio_device_factory(no_device_factory());
    fresh.open(entry, other_reading(), kTestFillRule, nullptr, "", 4);
    settle(fresh);
    REQUIRE_FALSE(fresh.has_error());
    check_same_notes(pc.scene().notes, fresh.scene().notes);
}

// An edited chart that was not rescanned must not draw its record's path on
// the new notes (finding 126). The row is the scan's, and the file is edited
// after it: the fingerprint no longer matches, so the load hashes the file
// the way the scan does. A hash that is not the record's hides the path, and
// the panel says so (D51 call 18).
TEST_CASE("the Preview hides the path when the chart file changed since its record") {
    using namespace hydra;
    using namespace hydra::app;
    const std::string chart = chart_with_audio();
    const AnalysisResult analyzed = analyze_with_paths(chart);
    const Path& best = analyzed.record.best_path();
    const std::string best_key = path_overlay_key(&best);

    for (const bool changed : {true, false}) {
        CAPTURE(changed);
        const std::string copy =
            copy_chart_folder(chart, changed ? "prevctl_hide_edited" : "prevctl_hide_same");
        const ChartLibraryEntry entry = listed_entry(copy);
        if (changed) edit_chart_file(copy);
        PreviewController pc(nullptr, nullptr);
        pc.set_audio_device_factory(no_device_factory());
        pc.open(entry, {Difficulty::Expert, true, true}, kTestFillRule, &best, best_key,4);
        wait_loaded(pc);
        CHECK_FALSE(pc.has_error());
        CHECK(pc.chart_changed() == changed);
        CHECK(pc.scrub_marks().empty() == changed);
    }
}

// A 1 GB .sng costs seconds to hash, so the changed-chart check asks the
// rescan's own shortcut first: files app::chart_changed_since finds
// unchanged keep the scan's md5 and are not read again. The
// entry's md5 here is deliberately wrong; only a re-hash could notice that.
TEST_CASE("the Preview trusts the scan's fingerprint and does not re-hash an unchanged chart") {
    using namespace hydra;
    const std::string dir = testtemp::temp_dir("prevctl_sig");
    copy_file_utf8(corpus::first_chart_with_suffix(".chart"), dir + "\\notes.chart");
    std::FILE* ini = fopen_utf8(dir + "\\song.ini", L"wb");
    REQUIRE(ini != nullptr);
    std::fputs("[song]\nname = Fingerprint test\n", ini);
    std::fclose(ini);

    // The fingerprint and md5 come from the scan itself.
    auto [items, errors] = app::discover_charts({dir});
    REQUIRE(items.size() == 1);
    const ChartLibraryEntry& scanned = items[0];
    CHECK_FALSE(app::chart_changed_since(scanned.notespath, scanned.sig).has_value());
    CHECK(app::chart_changed_since(scanned.notespath, store::ChartFingerprint()).has_value());

    // The library list hands the Preview the same fingerprint the scan stored.
    store::RecordStore db = hydra::store::RecordStoreTestDoor::open(":memory:");
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(db, {scanned});
    const std::vector<ChartLibraryEntry> listed = db.list_chart_library(0, -1);
    REQUIRE(listed.size() == 1);
    CHECK(listed[0].sig == scanned.sig);

    // {fingerprint, expected chart_changed}: the scan's own fingerprint skips
    // the hash, so the wrong md5 goes unnoticed; a stale one or none hashes.
    const std::pair<store::ChartFingerprint, bool> cases[] = {
        {scanned.sig, false},
        {store::ChartFingerprint::from_text(scanned.sig.stored_text() + ":stale"), true},
        {store::ChartFingerprint(), true}};
    for (const auto& [sig, changed] : cases) {
        CAPTURE(sig.stored_text());
        ChartLibraryEntry entry = listed[0];
        entry.md5 = store::ChartHash::from_digest_hex("0123456789abcdef0123456789abcdef");
        entry.sig = sig;
        PreviewController pc(nullptr, nullptr);
        pc.set_audio_device_factory(no_device_factory());
        pc.open(entry, {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "",4);
        wait_loaded(pc);
        CHECK_FALSE(pc.has_error());
        CHECK(pc.chart_changed() == changed);
    }
}

// wait-idle in the GUI harness means every Preview thread is done, not only
// the first load: the base job and the overlay jobs count too (finding 109).
TEST_CASE("busy covers the overlay and base jobs, not only the first load") {
    const AnalyzedChart a = first_chart_with_a_path();
    const std::string best_key = hydra::app::path_overlay_key(&a.best);
    PreviewController pc(nullptr, nullptr);
    pc.open(entry_for(a.chart), {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "",4);
    wait_loaded(pc);

    pc.open(entry_for(a.chart), {Difficulty::Expert, true, true}, kTestFillRule, &a.best, best_key,4);
    CHECK(pc.busy());
    CHECK_FALSE(pc.loading());
    settle(pc);
    CHECK_FALSE(pc.has_error());
    CHECK(pc.shows_path(best_key));
}

// The Preview's volume is the setting's: its default and its range
// come from app::Settings, the owner (finding 72). The range's ends are read
// the way the panel's slider reads them: the owner's clamp of the lowest and
// highest int.
TEST_CASE("the Preview volume is the settings owner's: default and clamp") {
    using hydra::app::Settings;
    const int lowest = Settings::clamp(&Settings::preview_volume, INT_MIN);
    const int highest = Settings::clamp(&Settings::preview_volume, INT_MAX);
    REQUIRE(lowest < highest);
    PreviewController pc(nullptr, nullptr);
    CHECK(pc.volume_percent() == Settings{}.preview_volume);
    pc.set_volume(highest + 1);
    CHECK(pc.volume_percent() == highest);
    pc.set_volume(lowest - 1);
    CHECK(pc.volume_percent() == lowest);
    pc.set_volume(highest);
    CHECK(pc.volume_percent() == highest);
}

// What the Preview calls the same song (PreviewSongKey) is seen in what
// open() does: the same song again is a no-op, another reading or fill rule
// of the same chart reloads its notes, and another chart is a fresh load.
// Each part of the key is changed alone.
TEST_CASE("the Preview's song key: every part changed alone makes a different song") {
    using hydra::ChartReading;
    using hydra::FillDeadlineRule;
    PreviewController pc(nullptr, nullptr);
    pc.set_audio_device_factory(no_device_factory());
    const ChartLibraryEntry entry = entry_for(expert_and_hard_chart_with_audio("prevctl_key"));
    const ChartReading reading{Difficulty::Expert, true, false, false};
    pc.open(entry, reading, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());

    // The same song: nothing reloads.
    pc.open(entry, reading, kTestFillRule, nullptr, "", 4);
    CHECK_FALSE(pc.busy());

    struct Part {
        std::string what;
        ChartReading reading;
        FillDeadlineRule fills;
    };
    ChartReading hard = reading;
    hard.difficulty = Difficulty::Hard;
    ChartReading plain = reading;
    plain.prodrums = !reading.prodrums;
    ChartReading bass = reading;
    bass.bass2x = !reading.bass2x;
    ChartReading shuffled = reading;
    shuffled.noteshuffle = !reading.noteshuffle;
    const FillDeadlineRule other_fills = FillDeadlineRule::Ch10;
    REQUIRE(other_fills != kTestFillRule);
    const Part parts[] = {
        {"difficulty", hard, kTestFillRule},   {"Pro Drums", plain, kTestFillRule},
        {"2x Bass", bass, kTestFillRule},      {"Note Shuffle", shuffled, kTestFillRule},
        {"fill rule", reading, other_fills},
    };
    for (const Part& p : parts) {
        CAPTURE(p.what);
        pc.open(entry, p.reading, p.fills, nullptr, "", 4);
        CHECK_FALSE(pc.loading());  // the same chart: only its notes reload
        CHECK(pc.busy());
        settle(pc);
        CHECK_FALSE(pc.has_error());
        // Back to the first song for the next part.
        pc.open(entry, reading, kTestFillRule, nullptr, "", 4);
        settle(pc);
        CHECK_FALSE(pc.has_error());
    }

    // Another chart, so another md5: a fresh load from the start.
    const ChartLibraryEntry other = entry_for(short_chart_with_long_audio("prevctl_key_other"));
    REQUIRE(other.md5 != entry.md5);
    pc.open(other, reading, kTestFillRule, nullptr, "", 4);
    CHECK(pc.loading());
    settle(pc);
    CHECK_FALSE(pc.has_error());
}

// The Preview tab takes its key's fill rule from the "1.0 rules" setting
// (Settings::fill_rule), so ticking it reloads the notes under the other game
// version's fills, as another mode does.
TEST_CASE("the Preview's song key: the 1.0 fills setting makes a different song") {
    using hydra::FillDeadlineRule;
    using hydra::ui::PreviewSongKey;
    using hydra::ui::PreviewSongKeyTestDoor;
    const hydra::store::ChartHash md5 = hydra::store::ChartHash::from_digest_hex("prevctl");
    hydra::app::Settings s;
    s.fill_rule = FillDeadlineRule::Ch11;
    const PreviewSongKey off =
        PreviewSongKeyTestDoor::make(md5, s.reading(), s.fill_rule, hydra::app::GameMode::CloneHero);
    s.fill_rule = FillDeadlineRule::Ch10;
    const PreviewSongKey on =
        PreviewSongKeyTestDoor::make(md5, s.reading(), s.fill_rule, hydra::app::GameMode::CloneHero);
    CHECK(off.reading() == on.reading());
    CHECK(off != on);
    CHECK(off.fills() != on.fills());  // the keys differ in their fill rule alone
}

// A Stage Tour song's md5 is its song id, so the game keeps it apart from a
// Clone Hero chart with the same text there.
TEST_CASE("the Preview's song key: the game alone makes a different song") {
    using hydra::ui::PreviewSongKey;
    using hydra::ui::PreviewSongKeyTestDoor;
    const hydra::ChartReading reading{Difficulty::Expert, true, false, false};
    const PreviewSongKey ch = PreviewSongKeyTestDoor::make(
        hydra::store::ChartHash::from_digest_hex("song_a"), reading, kTestFillRule,
        hydra::app::GameMode::CloneHero);
    const PreviewSongKey st = PreviewSongKeyTestDoor::make(
        hydra::store::ChartHash::from_stage_tour_id("song_a"), reading, kTestFillRule,
        hydra::app::GameMode::StageTour);
    CHECK_FALSE(ch.same_chart(st));
    CHECK(ch != st);
}

namespace {

// The song's stated length for the reopen tests: its end lies past
// kReopenWaitMs, so no seek clamps the clock back, and before the 5 s sine
// stops.
constexpr int kReopenStatedMs = 3000;

// How long the clock plays before the device is stopped. The headless device
// pulls nothing, so the audio stays where play() put it while the clock moves
// this far ahead; half of it is the margin the place check below allows.
constexpr double kReopenWaitMs = 300.0;

// Opens a chart whose 5 s of audio outlasts its stated length, with `spy`'s
// factory, and waits for the first load.
void open_with_headless_device(PreviewController& pc, DeviceSpy& spy, const std::string& tag) {
    pc.set_audio_device_factory(headless_device_factory(spy));
    pc.open(entry_for(long_audio_chart_stating(tag, kReopenStatedMs)),
            {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "", 4);
    wait_loaded(pc);
    REQUIRE(pc.has_audio());
    REQUIRE(spy.calls == 1);
    REQUIRE(pc.has_audio_device());
    REQUIRE(spy.newest->running());
}

// Plays, and waits (wait_until's cap) for the clock to pass kReopenWaitMs.
void play_past_the_wait(PreviewController& pc) {
    pc.play();
    REQUIRE(pc.playing());
    wait_until([&] { return pc.position_ms() >= kReopenWaitMs; },
               "the Preview's clock to pass the reopen tests' wait");
}

// Pulls frames through `spy`'s source a second's worth at a time until it
// returns none (the playhead pauses itself at its end), and returns how many
// real frames it gave.
int64_t drain(const DeviceSpy& spy) {
    const int64_t chunk = spy.sample_rate;
    std::vector<float> buffer(static_cast<size_t>(chunk) * spy.channels);
    int64_t total = 0;
    for (;;) {
        const int64_t got = spy.source(buffer.data(), chunk);
        if (got <= 0) return total;
        total += got;
    }
}

// Stops the playing Preview's device, polls once, and checks the outcome of a
// reopen that fails: the factory was called a second time, no device is held,
// the warning line is set, and the Preview still plays on its clock from at
// or past where it was.
void check_failed_reopen_sets_warning(PreviewController& pc, const DeviceSpy& spy) {
    const double before_ms = pc.position_ms();
    spy.newest->stop_for_test();
    pc.poll();

    CHECK(spy.calls == 2);
    CHECK_FALSE(pc.has_audio_device());
    CHECK(pc.has_audio_warning());
    CHECK(pc.playing());
    CHECK(pc.position_ms() >= before_ms);
}

// Checks that the device the Preview just opened plays from the clock's
// place, `before_ms` being the clock read before the poll() that opened it.
// While no device ran, the audio did not move, so a new device left alone
// would play from behind the clock. Pulls every frame left from where the open
// put the audio, then every frame left from chart time 0, as a reference.
void check_audio_at_clock(PreviewController& pc, const DeviceSpy& spy, double before_ms) {
    const int64_t left_after_open = drain(spy);
    pc.seek_ms(0.0);
    const int64_t left_from_start = drain(spy);
    // Asked for: the frames from the clock's place to the audio's end, plus
    // half the wait. Audio moved to the clock's place runs out before that;
    // audio left where play() put it (chart time 0) still has all of them.
    const int64_t asked =
        left_from_start - hydra::audio::frames_of_ms(hydra::audio::PlayedMs{before_ms}, spy.sample_rate).count() +
        hydra::audio::frames_of_ms(hydra::audio::PlayedMs{kReopenWaitMs / 2.0}, spy.sample_rate).count();
    CAPTURE(left_after_open);
    CAPTURE(left_from_start);
    CHECK(left_after_open < asked);
}

// Checks the sound came back on the poll() just run: the factory was called
// `calls` times in all, a running device is held, the warning is gone, and
// the Preview still plays from at or past `before_ms` (the clock read before
// that poll), with the audio there too.
void check_device_back_at_clock(PreviewController& pc, const DeviceSpy& spy, int calls,
                                double before_ms) {
    CHECK(spy.calls == calls);
    REQUIRE(pc.has_audio_device());
    CHECK(spy.newest->running());
    CHECK_FALSE(pc.has_audio_warning());
    CHECK(pc.playing());
    CHECK(pc.position_ms() >= before_ms);
    check_audio_at_clock(pc, spy, before_ms);
}

// The device has failed and the Preview plays muted. Polls once with the
// factory allowed to open again, and checks the retry brought the sound back
// with one more factory call.
void check_retry_opens_device(PreviewController& pc, DeviceSpy& spy) {
    spy.opens_allowed = INT_MAX;
    const int calls_before = spy.calls;
    const double before_ms = pc.position_ms();
    pc.poll();
    check_device_back_at_clock(pc, spy, calls_before + 1, before_ms);
}

}  // namespace

// The sound device stops while the Preview plays (the user's ruling, "audio
// should never fail silently", docs/agents/rulings/ui-and-display.md): the
// next poll() opens a new device, the clock and the play state stay, and the
// audio is moved to the clock's place. While the device was stopped the audio
// did not move, so a new device left alone would play from behind the clock.
TEST_CASE("a stopped audio device is reopened at the clock's place, still playing") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    open_with_headless_device(pc, spy, "prevctl_reopen");
    play_past_the_wait(pc);

    // The clock's place before the reopen: the transport's seek runs after
    // this, so the audio lands at or past it.
    const double before_ms = pc.position_ms();
    spy.newest->stop_for_test();
    pc.poll();
    check_device_back_at_clock(pc, spy, 2, before_ms);
}

// The reopen cannot open a device: the factory throws on its second call. No
// device is held, the existing warning line is set, and the Preview still
// plays on its clock.
TEST_CASE("a stopped audio device whose reopen will not open sets the warning") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    spy.opens_allowed = 1;
    open_with_headless_device(pc, spy, "prevctl_reopen_noopen");
    play_past_the_wait(pc);

    check_failed_reopen_sets_warning(pc, spy);
}

// The reopen opens a device but its start() fails (set_start_fails): the
// other thrower the device has. The same outcome as a device that will not
// open.
TEST_CASE("a stopped audio device whose reopen will not start sets the warning") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    open_with_headless_device(pc, spy, "prevctl_reopen_nostart");
    play_past_the_wait(pc);

    const AudioSwitchRestore start_fails{hydra::audio::set_start_fails,
                                         hydra::audio::set_start_fails(true)};
    check_failed_reopen_sets_warning(pc, spy);
}

// The sound comes back after a reopen fails, as when the Windows audio
// service is still starting: every poll() tries a new device while none
// opens, the warning stays meanwhile, and the first one that opens plays at
// the clock's place and takes the warning away.
TEST_CASE("a stopped audio device whose reopen fails is tried again until one opens") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    spy.opens_allowed = 1;
    open_with_headless_device(pc, spy, "prevctl_retry_reopen");
    play_past_the_wait(pc);
    check_failed_reopen_sets_warning(pc, spy);

    pc.poll();
    CHECK(spy.calls == 3);
    CHECK_FALSE(pc.has_audio_device());
    CHECK(pc.has_audio_warning());

    check_retry_opens_device(pc, spy);
}

// The first load's device fails, and a later poll() opens one: the sound
// starts at the clock's place and the warning goes.
TEST_CASE("a first load whose audio device fails is tried again until one opens") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    spy.opens_allowed = 0;
    pc.set_audio_device_factory(headless_device_factory(spy));
    pc.open(entry_for(long_audio_chart_stating("prevctl_retry_first", kReopenStatedMs)),
            {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "", 4);
    wait_loaded(pc);
    REQUIRE(pc.has_audio());
    REQUIRE(spy.calls >= 1);
    CHECK_FALSE(pc.has_audio_device());
    CHECK(pc.has_audio_warning());

    play_past_the_wait(pc);
    check_retry_opens_device(pc, spy);
}

// A device that keeps running is never reopened, however many frames pass.
TEST_CASE("a running audio device is not reopened") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    open_with_headless_device(pc, spy, "prevctl_reopen_healthy");
    pc.play();
    REQUIRE(pc.playing());
    // A poll() on every wait step, as the Preview tab polls on every frame.
    wait_until(
        [&] {
            pc.poll();
            return pc.position_ms() >= kReopenWaitMs;
        },
        "the Preview's clock to pass the reopen tests' wait");

    CHECK(spy.calls == 1);
    REQUIRE(pc.has_audio_device());
    CHECK(spy.newest->running());
    CHECK_FALSE(pc.has_audio_warning());
}

// The device stops while the Preview is paused: it is reopened all the same,
// since nothing ties the check to playing, and the Preview stays paused where
// it was. The audio's place is not pulled here: a paused playhead gives no
// frames, and the next play() seeks the audio to the clock itself.
TEST_CASE("a stopped audio device is reopened while paused, and the Preview stays paused") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    open_with_headless_device(pc, spy, "prevctl_reopen_paused");
    play_past_the_wait(pc);
    pc.pause();
    REQUIRE_FALSE(pc.playing());

    const double paused_at_ms = pc.position_ms();
    spy.newest->stop_for_test();
    pc.poll();

    CHECK(spy.calls == 2);
    REQUIRE(pc.has_audio_device());
    CHECK(spy.newest->running());
    CHECK_FALSE(pc.has_audio_warning());
    CHECK_FALSE(pc.playing());
    CHECK(pc.position_ms() == doctest::Approx(paused_at_ms));
}

// The first load's device fails (no device at all, or a start that fails):
// the warning is set and no device is held, so the chart previews muted.
TEST_CASE("a first load whose audio device fails sets the warning and holds none") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    SUBCASE("the device will not open") {
        PreviewController pc(nullptr, nullptr);
        open_and_load(pc, long_audio_chart_stating("prevctl_warn_noopen", kReopenStatedMs));
        CHECK(pc.has_audio_warning());
        CHECK_FALSE(pc.has_audio_device());
    }
    SUBCASE("the device will not start") {
        const AudioSwitchRestore start_fails{hydra::audio::set_start_fails,
                                             hydra::audio::set_start_fails(true)};
        PreviewController pc(nullptr, nullptr);  // no factory: the default device, headless
        pc.open(entry_for(long_audio_chart_stating("prevctl_warn_nostart", kReopenStatedMs)),
                {Difficulty::Expert, true, true}, kTestFillRule, nullptr, "", 4);
        wait_loaded(pc);
        REQUIRE(pc.has_audio());
        CHECK(pc.has_audio_warning());
        CHECK_FALSE(pc.has_audio_device());
    }
}

namespace {

// A chart folder of expert_and_hard_chart_with_audio's (its song.ogg is the
// 5 s test sine) with `stem` written beside it as `file_name`, the stem's
// label being the file's name without its extension. Returns the chart file.
std::string chart_with_extra_stem(const std::string& tag, const std::string& file_name,
                                  const std::vector<uint8_t>& stem) {
    const std::string notes = expert_and_hard_chart_with_audio(tag);
    testtemp::write_bytes(hydra::join_folder(hydra::parent_folder(notes), file_name), stem);
    return notes;
}

}  // namespace

// A stem that will not open is skipped, and the Preview keeps its record: the
// stem's label and the opener's own reason. The rest of the song still plays,
// and nothing is a fatal error or a device warning. A close forgets it.
TEST_CASE("a stem that will not open is named as skipped, and the rest of the song still plays") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    pc.set_audio_device_factory(headless_device_factory(spy));
    const std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'a', 'u', 'd', 'i', 'o'};
    pc.open(entry_for(chart_with_extra_stem("prevctl_skipped_stem", "drums.ogg", junk)),
            {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.has_audio());
    CHECK_FALSE(pc.has_audio_warning());
    REQUIRE(pc.skipped_stems().size() == 1);
    CHECK(pc.skipped_stems()[0].label == "drums");
    // The reason is the opener's own refusal of those bytes, as its one plain
    // line.
    std::string refusal;
    try {
        hydra::audio::open_stem_reader(hydra::audio::StemBytes{junk, nullptr});
    } catch (const std::exception& e) {
        refusal = hydra::app::plain_error_line(e);
    }
    REQUIRE_FALSE(refusal.empty());
    CHECK(pc.skipped_stems()[0].error == refusal);
    CHECK(pc.stopped_stem_labels().empty());
    CHECK(pc.song_audio_error().empty());

    pc.close();
    CHECK(pc.skipped_stems().empty());
}

// A stem that opens but is damaged part-way plays up to the damage, then goes
// silent while the rest plays on. The Preview names it once the song has
// played past the damage, not before.
TEST_CASE("a stem that stops early is named once the song plays past its damage") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    pc.set_audio_device_factory(headless_device_factory(spy));
    pc.open(entry_for(chart_with_extra_stem("prevctl_stopped_stem", "drums.flac", testaudio::flac_cut_short())),
            {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    REQUIRE(pc.has_audio());
    REQUIRE(pc.has_audio_device());
    CHECK(pc.skipped_stems().empty());
    // Nothing has played yet, so nothing has stopped.
    CHECK(pc.stopped_stem_labels().empty());

    // Played to its end through the transport, pulled the way the device's
    // audio thread pulls it.
    pc.play();
    REQUIRE(drain(spy) > 0);
    CHECK(pc.stopped_stem_labels() == std::vector<std::string>{"drums"});
    CHECK(pc.skipped_stems().empty());
    CHECK(pc.song_audio_error().empty());
    CHECK_FALSE(pc.has_error());

    pc.close();
    CHECK(pc.stopped_stem_labels().empty());
}

// A Stage Tour song whose audio blob is no sound bank still previews: the
// chart loads and draws with no audio, the Preview keeps the audio half's
// reason as the whole song's sound failure, and nothing is a fatal error.
TEST_CASE("a Stage Tour song whose audio is not a sound bank names the whole song's sound, with no fatal error") {
    namespace st = hydra::stagetour;
    const std::string folder = testtemp::temp_dir("prevctl_stagetour_unread");
    // Stage Tour's database, and so the stored charts beside it, in the test's folder.
    const ScopedPathOverrides store_here([&](hydra::app::PathOverrides& o) {
        o.stagetour_db_path =
            hydra::join_folder(folder, std::string(hydra::app::database_file_name(hydra::app::GameMode::StageTour)));
    });
    stchart::Chart chart;
    for (int beat = 0; beat < 16; ++beat)
        chart.notes[3].push_back({beat * stchart::kUsPerQuarter, stchart::kSnare});
    // The install's audio blob holds the song file, which is no sound bank,
    // and its manifest lists the song, so the library scan below reads its row.
    stinstall::write_listed_install(folder, stchart::song_file(chart));
    // The reason the Preview must show: the audio half's own, on the same
    // install, opened as the Preview opens it (open_stage_tour_songs).
    const hydra::ui::StageTourPlace place{folder, st::Decrypt::PassThrough};
    const std::string reason = hydra::app::resolve_stagetour_preview_stems(
        *hydra::app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id), "song_a").error;
    REQUIRE_FALSE(reason.empty());

    const ScopedGameMode mode(hydra::app::GameMode::StageTour);
    PreviewController pc(nullptr, nullptr);
    pc.set_stage_tour_finder([place] { return place; });
    // The library scan's own entry for the song, with the manifest's length.
    const std::vector<ChartLibraryEntry> listed =
        hydra::app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id)->scan().entries;
    REQUIRE(listed.size() == 1);
    const ChartLibraryEntry& entry = listed[0];
    pc.open(entry, {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK_FALSE(pc.has_audio());
    CHECK_FALSE(pc.scene().notes.empty());
    CHECK(pc.song_audio_error() == reason);
    CHECK(pc.skipped_stems().empty());
    CHECK(pc.stopped_stem_labels().empty());
    CHECK_FALSE(pc.has_audio_warning());
}

// A chart with no audio at all (a corpus chart folder: notes.mid and song.ini,
// no audio file beside them) still previews with no sound, and the Preview
// says so (no_chart_audio) rather than playing silent with nothing said.
// Nothing failed to read, and nothing is a fatal error or a device warning.
TEST_CASE("a chart with no audio is flagged as having none, with no fatal error") {
    const AudioSwitchRestore headless{hydra::audio::set_headless, hydra::audio::set_headless(true)};
    const std::string chart = corpus::chart_named("Allister - Overrated");
    REQUIRE_FALSE(chart.empty());
    // The load's own finder, on the same chart, finds no audio for it.
    REQUIRE(hydra::app::resolve_preview_stems(chart, nullptr).empty());
    PreviewController pc(nullptr, nullptr);
    DeviceSpy spy;
    pc.set_audio_device_factory(headless_device_factory(spy));
    pc.open(entry_for(chart), {Difficulty::Expert, true, false}, kTestFillRule, nullptr, "", 4);
    settle(pc);
    REQUIRE_FALSE(pc.has_error());
    CHECK_FALSE(pc.has_audio());
    CHECK_FALSE(pc.scene().notes.empty());
    CHECK(pc.no_chart_audio());
    CHECK(pc.song_audio_error().empty());
    CHECK(pc.skipped_stems().empty());
    CHECK_FALSE(pc.has_audio_warning());

    pc.close();
    CHECK_FALSE(pc.no_chart_audio());
}
