// The Preview's scene for a Stage Tour chart: where a fill starts drawing,
// which follows the stored path's meter (drawn_fill_start_tick in
// app/preview_view.cpp), and the flam flag on a flam note's gem. Clone Hero's
// fill windows are checked to stay as the chart places them, path or no path.
//
// Every chart here goes through the real reader (parse/stagetour_chart.h) or
// the shared early-fill fixture, and every path is the real search's.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "app/analysis.h"        // AnalysisSettings
#include "app/display_format.h"  // star_count_text, star_row_text, next_star_text
#include "app/preview_view.h"
#include "corpus_util.h"       // burnout_notes, song, analyzed
#include "scratch_settings.h"  // scratch_settings
#include "render/track_state.h"
#include "core/game_rules.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/stars.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "record_fixtures.h"  // early_fill_song, kEfFillA
#include "search/graph.h"
#include "search/pather.h"
#include "stagetour_chart_bytes.h"

using namespace hydra;

namespace {

constexpr size_t kExpert = 3;  // the Expert notes in stchart::Chart::notes
constexpr int64_t kBeatUs = 480'000;
constexpr int64_t kChartEndUs = 28'800'000;
constexpr int64_t kFirstPhraseUs = 480'000;
constexpr int64_t kFillStartUs = 9'120'000;
constexpr int64_t kFillEndUs = 9'600'000;
// A phrase covers start <= t < end, so a span this far either side of a
// note holds that note and no other.
constexpr int64_t kPhraseHalfUs = 10'000;

// A Stage Tour chart read by the real reader, Expert with Pro Drums: a snare
// on every beat up to kChartEndUs, one fill from kFillStartUs to kFillEndUs,
// a Stage Power phrase on the note at kFirstPhraseUs and a second on a note at
// `second_phrase_us`. Two phrases are what the meter needs to activate.
// `extra_us` adds a snare at each of its times, none of them on a beat.
stagetour::StageTourChart fill_chart(int64_t second_phrase_us, const std::vector<int64_t>& extra_us = {}) {
    stchart::Chart c;
    std::vector<stchart::Note>& notes = c.notes[kExpert];
    for (int64_t us = 0; us <= kChartEndUs; us += kBeatUs) notes.push_back({us, stchart::kSnare});
    for (int64_t us : extra_us) notes.push_back({us, stchart::kSnare});
    if (second_phrase_us % kBeatUs != 0) notes.push_back({second_phrase_us, stchart::kSnare});
    std::sort(notes.begin(), notes.end(),
              [](const stchart::Note& a, const stchart::Note& b) { return a.us < b.us; });
    for (int64_t us : {kFirstPhraseUs, second_phrase_us})
        c.sp.push_back({us - kPhraseHalfUs, us + kPhraseHalfUs});
    c.fills = {{kFillStartUs, kFillEndUs}};

    ChartReading reading;
    reading.difficulty = Difficulty::Expert;
    reading.prodrums = true;
    return stagetour::read_stagetour_chart(stchart::song_file(c), reading, core::default_rules(),
                                           kTestFillRule);
}

// The song's one fill chord.
const SongTimestamp& only_fill_chord(const Song& song) {
    const SongTimestamp* found = nullptr;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.activation_length.has_value()) {
            CHECK(found == nullptr);
            found = &ts;
        }
    REQUIRE(found != nullptr);
    return *found;
}

// The index in path's walk of the activation on `tick`.
size_t activation_on(const Path& path, int64_t tick) {
    const ActivationWalk acts = path.walk_activations();
    for (size_t i = 0; i < acts.size(); ++i)
        if (acts[i].timecode.ticks() == tick) return i;
    FAIL("the path does not activate on tick " << tick);
    return 0;
}

// What the analysed chart gives: the song, the fill's chord tick and chart
// start, the best path, and where that path's meter got ready for the fill
// (the stored arrivals, read through sp_ready_tick).
struct Analysed {
    Song song;
    int64_t chord = 0;
    int64_t chart_start = 0;
    Path path;
    int64_t meter_ready = 0;
};

Analysed analyse(int64_t second_phrase_us) {
    stagetour::StageTourChart chart = fill_chart(second_phrase_us);
    REQUIRE(chart.song.game_rules == &kStageTourRules);
    Analysed out{chart.song};
    const SongTimestamp& fill = only_fill_chord(out.song);
    out.chord = fill.timecode.ticks();
    out.chart_start = fill_start_tick(out.chord, *fill.activation_length);
    const HydraRecord record = analyze_chart(out.song, SearchSettings{});
    REQUIRE_FALSE(record.paths.empty());
    out.path = record.best_path();
    CAPTURE(out.path.pathstring());
    const size_t k = activation_on(out.path, out.chord);
    const std::optional<int64_t> ready = hydra::sp_ready_tick(out.path.bank_arrivals(k));
    REQUIRE(ready.has_value());
    out.meter_ready = *ready;
    return out;
}

// The scene's fill riding on the chord at `chord`, named by the Preview's own
// lookup (fill_index_on_chord).
const app::PreviewFill& scene_fill_on(const app::PreviewScene& scene, int64_t chord) {
    const std::optional<size_t> i = app::fill_index_on_chord(scene, chord);
    REQUIRE(i.has_value());
    return scene.fills[*i];
}

}  // namespace

TEST_CASE("Stage Tour Preview: a fill whose meter gets ready partway through draws from that moment") {
    // The second phrase sits inside the fill, so the meter reaches the
    // activation level after the fill has started.
    const Analysed a = analyse(9'360'000);
    REQUIRE(a.meter_ready > a.chart_start);
    REQUIRE(a.meter_ready < a.chord);

    const app::PreviewScene scene = app::build_preview_scene(a.song, &a.path);
    const app::PreviewFill& fill = scene_fill_on(scene, a.chord);
    CHECK(fill.state == app::PreviewFillState::Taken);
    CHECK(fill.span.start_tick == a.meter_ready);
    CHECK(fill.span.end_tick == a.chord);
    CHECK(fill.span.start_ms == a.song.timecode(a.meter_ready).ms());
}

TEST_CASE("Stage Tour Preview: a fill whose meter was ready before it draws from the chart's start") {
    const Analysed a = analyse(4'800'000);
    REQUIRE(a.meter_ready < a.chart_start);

    const app::PreviewScene scene = app::build_preview_scene(a.song, &a.path);
    const app::PreviewFill& fill = scene_fill_on(scene, a.chord);
    CHECK(fill.state == app::PreviewFillState::Taken);
    CHECK(fill.span.start_tick == a.chart_start);
    CHECK(fill.span.end_tick == a.chord);
}

TEST_CASE("Stage Tour Preview: with no path a fill draws from the chart's start, even on a scene built for a path") {
    const Analysed a = analyse(9'360'000);
    REQUIRE(a.meter_ready > a.chart_start);

    // The base alone has no meter to read.
    const app::PreviewScene base = app::build_preview_base(a.song);
    CHECK(scene_fill_on(base, a.chord).span.start_tick == a.chart_start);

    // A scene that carries the path's window, overlaid again with no path,
    // loses it.
    const app::PreviewScene with_path = app::build_preview_scene(a.song, &a.path);
    REQUIRE(scene_fill_on(with_path, a.chord).span.start_tick == a.meter_ready);
    const app::PreviewScene without = app::apply_preview_overlay(with_path, a.song, nullptr);
    CHECK(scene_fill_on(without, a.chord).span.start_tick == a.chart_start);
}

TEST_CASE("Clone Hero Preview: the path never moves a fill's drawn window") {
    // Star Power comes ready well before fill A, then inside it, each time on
    // a note of its own between two beats (early_fill_song adds that note).
    // Clone Hero decides once whether a fill shows, so either way every fill
    // draws the window the chart alone gives.
    const int64_t half_beat = test::kEfResolution / 2;
    for (int64_t ready : {test::kEfFillA / 2 + half_beat, test::kEfFillA - half_beat}) {
        CAPTURE(ready);
        const Song song = test::early_fill_song(ready);
        CHECK(song.game_rules == &kCloneHeroRules);
        const HydraRecord record = analyze_chart(song, SearchSettings{});
        CHECK_FALSE(record.paths.empty());
        if (record.paths.empty()) continue;

        const app::PreviewScene base = app::build_preview_base(song);
        const app::PreviewScene scene = app::build_preview_scene(song, &record.best_path());
        CHECK(scene.fills.size() == base.fills.size());
        if (scene.fills.size() != base.fills.size()) continue;
        CHECK_FALSE(scene.fills.empty());
        for (size_t i = 0; i < scene.fills.size(); ++i) {
            CHECK(scene.fills[i].span.start_tick == base.fills[i].span.start_tick);
            CHECK(scene.fills[i].span.end_tick == base.fills[i].span.end_tick);
        }
    }
}

// A ghost path's fill draws the window that path's own meter gives it. Here no
// path is drawn, so the scene's own fill has no meter and draws from the
// chart's start, while the ghost's fill draws from where the ghost's meter got
// ready, and the highway lights the ghost's strip over that window only.
TEST_CASE("Stage Tour Preview: a ghost path's fill draws from where the ghost's own meter got ready") {
    const Analysed a = analyse(9'360'000);
    REQUIRE(a.meter_ready > a.chart_start);
    REQUIRE(a.meter_ready < a.chord);

    const app::PreviewScene scene = app::build_preview_scene(
        a.song, nullptr, kCloneHeroSpCap, core::default_rules(), std::nullopt, &a.path);
    const std::optional<size_t> i = app::fill_index_on_chord(scene, a.chord);
    REQUIRE(i.has_value());
    CHECK(scene.fills[*i].span.start_tick == a.chart_start);
    REQUIRE(scene.ghost_fills == std::vector<size_t>{*i});
    REQUIRE(scene.ghost_fill_spans.size() == 1);
    const app::PreviewSpan& ghost = scene.ghost_fill_spans[0];
    CHECK(ghost.start_tick == a.meter_ready);
    CHECK(ghost.end_tick == a.chord);
    CHECK(ghost.start_ms == a.song.timecode(a.meter_ready).ms());

    // The same fill drawn with the ghost as the drawn path has that window.
    const app::PreviewScene drawn = app::build_preview_scene(a.song, &a.path);
    CHECK(scene_fill_on(drawn, a.chord).span.start_tick == ghost.start_tick);

    const render::TrackState st = render::build_track_state(scene, render::TrackStateOptions{});
    const double chart_start_s = a.song.timecode(a.chart_start).ms() / 1000.0;
    const double ready_s = a.song.timecode(a.meter_ready).ms() / 1000.0;
    const double chord_s = a.song.timecode(a.chord).ms() / 1000.0;
    CHECK(st.synthesize((chart_start_s + ready_s) / 2.0).fill_ghost == render::Toggle::Empty);
    CHECK(st.synthesize((ready_s + chord_s) / 2.0).fill_ghost == render::Toggle::On);
}

// Star Power comes ready well before fill A (early_fill_song), so the path
// activates on it.
TEST_CASE("Clone Hero Preview: a ghost path's fill draws the window the scene's own fill draws") {
    {
        const Song song = test::early_fill_song(test::kEfFillA / 2 + test::kEfResolution / 2);
        REQUIRE(song.game_rules == &kCloneHeroRules);
        const HydraRecord record = analyze_chart(song, SearchSettings{});
        REQUIRE_FALSE(record.paths.empty());
        const Path& best = record.best_path();

        for (const Path* drawn : {static_cast<const Path*>(nullptr), &best}) {
            const app::PreviewScene scene = app::build_preview_scene(
                song, drawn, kCloneHeroSpCap, core::default_rules(), std::nullopt, &best);
            CHECK_FALSE(scene.ghost_fills.empty());
            CHECK(scene.ghost_fill_spans.size() == scene.ghost_fills.size());
            if (scene.ghost_fill_spans.size() != scene.ghost_fills.size()) continue;
            for (size_t k = 0; k < scene.ghost_fills.size(); ++k) {
                CAPTURE(k);
                const app::PreviewSpan& own = scene.fills.at(scene.ghost_fills[k]).span;
                CHECK(scene.ghost_fill_spans[k].start_tick == own.start_tick);
                CHECK(scene.ghost_fill_spans[k].end_tick == own.end_tick);
                CHECK(scene.ghost_fill_spans[k].start_ms == own.start_ms);
                CHECK(scene.ghost_fill_spans[k].end_ms == own.end_ms);
            }
        }
    }
}

// Stage Power never shows a fill while it runs (docs/stage-tour/README.md,
// section 3, "What the player sees"). The chart has fill A, as fill_chart
// places it, and fill B three beats after A's chord; two notes between them,
// off the beat, are what a window opened on A covers and one opened on B does
// not. For every stored path, a fill whose chord falls while one of its
// windows runs is Hidden, and no fill it draws overlaps a running window.
TEST_CASE("Stage Tour Preview: a fill while Stage Power runs is hidden") {
    constexpr int64_t kFillBStartUs = 10'560'000;
    constexpr int64_t kFillBEndUs = 11'040'000;
    stchart::Chart c;
    std::vector<stchart::Note>& notes = c.notes[kExpert];
    for (int64_t us = 0; us <= kChartEndUs; us += kBeatUs) notes.push_back({us, stchart::kSnare});
    for (int64_t us : {kFillEndUs + kBeatUs / 2, kFillEndUs + kBeatUs + kBeatUs / 2})
        notes.push_back({us, stchart::kSnare});
    std::sort(notes.begin(), notes.end(),
              [](const stchart::Note& x, const stchart::Note& y) { return x.us < y.us; });
    for (int64_t us : {kFirstPhraseUs, int64_t{4'800'000}})
        c.sp.push_back({us - kPhraseHalfUs, us + kPhraseHalfUs});
    c.fills = {{kFillStartUs, kFillEndUs}, {kFillBStartUs, kFillBEndUs}};
    ChartReading reading;
    reading.difficulty = Difficulty::Expert;
    reading.prodrums = true;
    const stagetour::StageTourChart chart = stagetour::read_stagetour_chart(
        stchart::song_file(c), reading, core::default_rules(), kTestFillRule);
    REQUIRE(chart.song.game_rules == &kStageTourRules);
    const HydraRecord record = analyze_chart(chart.song, SearchSettings{});
    REQUIRE_FALSE(record.paths.empty());

    int inside = 0;
    for (const Path* p : record.all_paths()) {
        CAPTURE(p->pathstring());
        const app::PreviewScene scene = app::build_preview_scene(chart.song, p);
        CHECK(scene.fills.size() == 2);
        for (const app::PreviewActivation& act : scene.activations) {
            const std::optional<std::pair<double, double>> w = act.sp_window();
            if (!w) continue;
            for (size_t i = 0; i < scene.fills.size(); ++i) {
                const app::PreviewFill& f = scene.fills[i];
                CAPTURE(f.chord_tick);
                // The fill the window opens on is the one shown before it runs.
                if (act.taken_fill == i) continue;
                if (app::sp_running_in(*w, chart.song.timecode(f.chord_tick).ms())) {
                    ++inside;
                    CHECK(f.state == app::PreviewFillState::Hidden);
                }
                if (f.state != app::PreviewFillState::Hidden)
                    CHECK_FALSE((f.span.start_ms < w->second && w->first < f.span.end_ms));
            }
        }
    }
    // Fill B's chord falls inside a window opened on fill A on some path.
    CHECK(inside > 0);
}

TEST_CASE("Stage Tour Preview: a flam note's gem carries the flam flag, its kick and other notes do not") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}, {500'000, stchart::kKick | stchart::kSnare}};
    c.expert_flags = {{500'000, stchart::kFlam}};
    ChartReading reading;
    reading.difficulty = Difficulty::Expert;
    reading.prodrums = true;
    const stagetour::StageTourChart chart = stagetour::read_stagetour_chart(
        stchart::song_file(c), reading, core::default_rules(), kTestFillRule);
    REQUIRE(chart.song.sequence.size() == 2);
    REQUIRE(chart.flam_chords == std::vector<size_t>{1});
    const int64_t flam_tick = chart.song.sequence[1].timecode.ticks();

    const app::PreviewScene scene = app::build_preview_base(chart.song, std::nullopt, chart.flam_chords);
    int flam_gems = 0;
    for (const app::PreviewNote& n : scene.notes) {
        CAPTURE(n.tick);
        CAPTURE(static_cast<int>(n.lane));
        const bool is_flam_snare = n.tick == flam_tick && n.lane == app::PreviewLane::Red;
        CHECK(n.flam == is_flam_snare);
        if (n.flam) ++flam_gems;
    }
    CHECK(flam_gems == 1);

    // Handed no flam list, as every Clone Hero chart is, no gem carries it.
    for (const app::PreviewNote& n : app::build_preview_base(chart.song).notes) CHECK_FALSE(n.flam);

    // A flam index past the chart's chords is refused, not dropped.
    CHECK_THROWS_AS(app::build_preview_base(chart.song, std::nullopt, {chart.song.sequence.size()}),
                    std::out_of_range);
}

namespace {

// Whether two StarCutoffs hold the same star count and the same numbers for
// every star the game has.
void check_same_cutoffs(const StarCutoffs& got, const StarCutoffs& want) {
    CHECK(got.star_count == want.star_count);
    CHECK(got.chart_base_score == want.chart_base_score);
    CHECK(got.solo_bonus == want.solo_bonus);
    for (int i = 0; i < want.star_count; ++i) {
        CAPTURE(i);
        CHECK(got.cutoffs[i] == want.cutoffs[i]);
        CHECK(got.with_solo[i] == want.with_solo[i]);
    }
}

}  // namespace

TEST_CASE("Stage Tour Preview: the score's star cutoffs are the song's game's, not Clone Hero's") {
    const Analysed a = analyse(9'360'000);
    const app::PreviewScene scene = app::build_preview_scene(a.song, &a.path);

    // The chart is one where the two games' cutoffs differ.
    REQUIRE(star_cutoffs(a.path, kStageTourRules).cutoffs[0] !=
            star_cutoffs(a.path, kCloneHeroRules).cutoffs[0]);

    check_same_cutoffs(scene.score.cutoffs, star_cutoffs(a.path, kStageTourRules));
}

TEST_CASE("Clone Hero Preview: the score's star cutoffs are Clone Hero's") {
    const Song song = test::early_fill_song(test::kEfFillA / 2);
    REQUIRE(song.game_rules == &kCloneHeroRules);
    const HydraRecord record = analyze_chart(song, SearchSettings{});
    REQUIRE_FALSE(record.paths.empty());
    const app::PreviewScene scene = app::build_preview_scene(song, &record.best_path());
    check_same_cutoffs(scene.score.cutoffs, star_cutoffs(record.best_path(), kCloneHeroRules));
}

namespace {

// The score box at `ms`, in a song that plays on past the scene's last note.
app::PreviewScoreBox box_at(const app::PreviewScene& scene, double ms) {
    return app::build_score_box(scene, ms, app::last_note_ms(scene) + 1000.0);
}

// A Stage Tour song whose best path earns gold stars, with that path drawn.
// Its notes run four to a beat for the 16 beats after the fill, which two
// phrases of Stage Power cover, so the path's average multiplier passes the
// highest cutoff's. Each case requires the gold before it checks the box.
struct GoldScene {
    app::PreviewScene scene;
    Path path;
};

GoldScene gold_scene() {
    std::vector<int64_t> sixteenths;
    for (int64_t us = kFillEndUs; us < kFillEndUs + 16 * kBeatUs; us += kBeatUs / 4)
        if (us % kBeatUs != 0) sixteenths.push_back(us);
    const stagetour::StageTourChart chart = fill_chart(4'800'000, sixteenths);
    const HydraRecord record = analyze_chart(chart.song, SearchSettings{});
    REQUIRE_FALSE(record.paths.empty());
    const Path& best = record.best_path();
    GoldScene out{app::build_preview_scene(chart.song, &best), best};
    REQUIRE(out.scene.score.state == app::PreviewScore::State::Ready);
    REQUIRE(path_stars(best, kStageTourRules) == kStageTourRules.star_count);
    return out;
}

}  // namespace

TEST_CASE("Stage Tour Preview: gold stars turn the row's five stars gold, with no star after them") {
    const GoldScene g = gold_scene();
    const app::PreviewScoreBox end = box_at(g.scene, app::last_note_ms(g.scene));
    CHECK(end.stars == path_stars(g.path, kStageTourRules));
    CHECK(end.star_icons == 5);
    CHECK(end.gold_stars);
    CHECK(end.next_star.empty());
}

TEST_CASE("Stage Tour Preview: with five stars earned the row is not gold yet and the line counts down to gold") {
    const GoldScene g = gold_scene();
    const int64_t gold_at = g.scene.score.cutoffs.cutoffs.back();
    int at_five = 0;
    for (const app::PreviewScoreStep& step : g.scene.score.steps) {
        const app::PreviewScoreBox box = box_at(g.scene, step.ms);
        CAPTURE(step.ms);
        CHECK(box.star_icons == 5);
        CHECK(box.gold_stars == (step.score_without_solo >= gold_at));
        if (box.stars != 5) continue;
        ++at_five;
        CHECK_FALSE(box.gold_stars);
        CHECK(box.next_star == "gold stars in " + group_thousands(gold_at - step.score_without_solo));
    }
    CHECK(at_five > 0);
}

TEST_CASE("Clone Hero Preview: all seven stars earned is seven plain stars, never gold") {
    const std::string chart = corpus::burnout_notes();
    const app::AnalysisSettings settings = scratch_settings().to_analysis_settings();
    const Song& song = corpus::song(chart, settings.reading(), settings.rules);
    const HydraRecord& record = corpus::analyzed(chart, settings);
    REQUIRE_FALSE(record.paths.empty());
    const Path& best = record.best_path();
    REQUIRE(path_stars(best) == kCloneHeroRules.star_count);

    const app::PreviewScene scene = app::build_preview_scene(song, &best);
    REQUIRE(scene.score.state == app::PreviewScore::State::Ready);
    const app::PreviewScoreBox end = box_at(scene, app::last_note_ms(scene));
    CHECK(end.stars == 7);
    CHECK(end.star_icons == 7);
    CHECK_FALSE(end.gold_stars);
    CHECK(end.next_star.empty());
}

TEST_CASE("star words: Stage Tour's highest count reads gold, and every other count is a number") {
    const GameRules& st = kStageTourRules;
    CHECK(app::star_count_text(st.star_count, st) == "gold stars");
    CHECK(app::star_row_text(st.star_count, st) == "Gold");
    CHECK(app::next_star_text(st.star_count, 4880, st) == "gold stars in 4,880");
    for (const GameRules* game : {&kCloneHeroRules, &kStageTourRules}) {
        CAPTURE(game->game_name);
        CHECK(app::star_count_text(1, *game) == "1 star");
        for (int stars = 2; stars <= game->star_icons; ++stars) {
            CAPTURE(stars);
            const std::string n = std::to_string(stars);
            CHECK(app::star_count_text(stars, *game) == n + " stars");
            CHECK(app::star_row_text(stars, *game) == n);
            CHECK(app::next_star_text(stars, 595, *game) == "star " + n + " in 595");
        }
    }
}
