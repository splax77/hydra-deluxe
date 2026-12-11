// Fills the search spawns, passes over or refuses: a later-ready path that an
// upcoming fill still spawns for, and the skipped fills each activation
// stores under the 1.0 and 1.1 deadline rules, the e_offset it keeps for each
// of them, and the fills a path passed over after its last activation. The deadline math itself is pinned in
// test_fill_deadline.cpp. Last, what a path pays for passing a fill over
// whose activation note is accented or ghosted (ScoreGraphEdge::
// fill_note_loss), on the charts in passed_fill_charts.h.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/preview_view.h"
#include "core/error_kind.h"
#include "core/model.h"
#include "core/timing.h"
#include "core/replay.h"
#include "core/scoring.h"
#include "core/stars.h"
#include "corpus_util.h"
#include "parse/song.h"
#include "passed_fill_charts.h"
#include "record_fixtures.h"
#include "search/engine.h"
#include "search/graph.h"
#include "search/pather.h"
#include "search/pathstring_read.h"

using namespace hydra;

// The chords of a song that end a fill (SongTimestamp::activation_length is
// set), in chart order.
static std::vector<const SongTimestamp*> fill_chords(const Song& song) {
    std::vector<const SongTimestamp*> out;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation()) out.push_back(&ts);
    return out;
}

// The fill chord at `tick`, or nullptr when no fill ends there.
static const SongTimestamp* fill_chord_at(const Song& song, int64_t tick) {
    for (const SongTimestamp* ts : fill_chords(song))
        if (ts->timecode.ticks() == tick) return ts;
    return nullptr;
}

// Two paths with the same SP meter are not interchangeable when an upcoming
// fill spawns for one and refuses the other (Clone Hero's early-fill rule:
// SP must be ready by the fill's deadline). The later-ready path leads on
// score here; it may not knock out the earlier-ready one, whose activation at
// that fill is the best path. Path A activates at the chart's first fill;
// path B passes it over and is the one the chart's last fill spawns for.
TEST_CASE("search: a later-ready path never knocks out one an upcoming fill still spawns for") {
    Song song = test::ready_time_fold_song();
    const std::vector<const SongTimestamp*> fills = fill_chords(song);
    REQUIRE(fills.size() >= 2);
    const int64_t first_fill = fills.front()->timecode.ticks();
    const int64_t last_fill = fills.back()->timecode.ticks();
    ScoreGraph graph(song, 2);
    std::vector<Path> best;
    REQUIRE_NOTHROW(best = run_search(graph, EngineOptions{}));
    REQUIRE_FALSE(best.empty());

    EngineOptions target;
    target.target_act_ticks = std::vector<int64_t>{last_fill};
    std::vector<Path> late;
    REQUIRE_NOTHROW(late = run_search(graph, target));
    REQUIRE_FALSE(late.empty());

    // A, which activated at the first fill, cannot spawn the last one.
    EngineOptions a_then_late;
    a_then_late.target_act_ticks = std::vector<int64_t>{first_fill, last_fill};
    CHECK_THROWS(run_search(graph, a_then_late));

    CAPTURE(best.front().pathstring());
    CHECK(test::act_ticks(best.front()) == std::vector<int64_t>{last_fill});
    CHECK(best.front().totalscore() == late.front().totalscore());
}

// Under the 1.0 rule a fill that ends later can have the earlier deadline.
// make_ch10_fill_song banks exactly an activation's worth of SP, so SP comes
// ready at its last phrase before the activation at the chart's last fill.
// The activation stores every earlier fill the rule shows (its deadline, less
// the early-fill window, not before SP came ready) and none it refuses.
TEST_CASE("Skipped fills: the 1.0 rule's offered fill is the one stored") {
    Song song = test::make_ch10_fill_song();
    ScoreGraph graph(song, 4, FillDeadlineRule::Ch10);
    const std::vector<const SongTimestamp*> fills = fill_chords(song);
    REQUIRE(!fills.empty());
    const int64_t act_tick = fills.back()->timecode.ticks();

    double ready_ms = -1.0;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.flag_sp && ts.timecode.ticks() < act_tick) ready_ms = ts.timecode.ms();
    REQUIRE(ready_ms >= 0.0);

    std::vector<int64_t> shown, refused;
    for (const SongTimestamp* f : fills) {
        const int64_t tick = f->timecode.ticks();
        if (tick >= act_tick) continue;
        const double deadline =
            activation_fill_deadline_ms(song.timing(), tick, *f->activation_length, FillDeadlineRule::Ch10);
        const double e_offset = fill_e_offset(deadline, ready_ms);
        (fill_refuses(e_offset, graph.early_fill_window_ms()) ? refused : shown).push_back(tick);
    }
    // Finding 52's case: one fill shown and passed over, and a later-ending
    // fill, nearer the activation, that never spawned.
    REQUIRE(shown.size() == 1);
    REQUIRE(!refused.empty());
    REQUIRE(refused.back() > shown.front());

    EngineOptions opts;
    opts.target_act_ticks = std::vector<int64_t>{act_tick};
    const std::vector<Path> paths = run_search(graph, opts);
    REQUIRE(!paths.empty());
    REQUIRE(paths.front().activations.size() == 1);
    const Activation& act = paths.front().activations.front();
    CHECK(act.skipped_fill_ticks == shown);
}

// ---- the early-fill fixture -----------------------------------------------
// 125 BPM at 480 ticks a beat makes a tick one millisecond. A note on every
// beat up to kEfChartEnd. The first phrase (kEfFirstPhrase) banks a bar; a
// second phrase at `ready` banks the other. Fill A ends at kEfFillA and is
// kEfFillLength long. With `second_fill`, fill C ends at kEfFillC and three
// more notes follow it inside that fill's Star Power, so a path that passes A
// over and activates at C scores more than one that activates at A.
constexpr int kEfResolution = 480;
constexpr double kEfBpm = 125.0;
constexpr int64_t kEfFirstPhrase = 480;
constexpr int64_t kEfFillA = 9600;
constexpr int64_t kEfFillC = 19200;
constexpr int64_t kEfFillLength = 480;
constexpr int64_t kEfChartEnd = 28800;

// How far from fill A's deadline SP comes ready in the window cases: between
// the 60 ms default and the 85 ms widest window, so one input splits them.
constexpr double kBetweenWindowsMs = 70.0;
static_assert(kDefaultEarlyFillWindowMs < kBetweenWindowsMs && kBetweenWindowsMs < kTimingStepMs,
              "the input must sit between the two windows");

static Song early_fill_song(int64_t ready, bool second_fill = false) {
    std::vector<test::FixtureNote> notes;
    for (int64_t t = 0; t <= kEfChartEnd; t += kEfResolution) {
        test::FixtureNote n{t};
        n.phrase = t == kEfFirstPhrase;
        if (t == kEfFillA || (second_fill && t == kEfFillC)) n.fill_length = kEfFillLength;
        notes.push_back(n);
    }
    if (second_fill)
        for (const int64_t t : {kEfFillC + 240, kEfFillC + 720, kEfFillC + 1200}) notes.push_back({t});
    notes.push_back({ready, true, 0});
    std::sort(notes.begin(), notes.end(),
              [](const test::FixtureNote& a, const test::FixtureNote& b) { return a.tick < b.tick; });
    Song song = test::build_fixture_song(kEfResolution, kEfBpm, notes);
    REQUIRE(song.timecode(ready).ms() == static_cast<double>(ready));
    return song;
}

// Fill A's 1.1 deadline, from the rule's owner (test_fill_deadline.cpp pins
// its math). It reads only the tempo map, which every early_fill_song shares.
static double fill_a_deadline_ms() {
    const Song timing_only = test::build_fixture_song(kEfResolution, kEfBpm, {});
    return activation_fill_deadline_ms(timing_only.timing(), kEfFillA, kEfFillLength,
                                       FillDeadlineRule::Ch11);
}

// The fixture's tick at `ms`: a tick is one millisecond, and the ms must land
// on a tick.
static int64_t ef_tick_at(double ms) {
    const int64_t tick = static_cast<int64_t>(ms);
    REQUIRE(static_cast<double>(tick) == ms);
    return tick;
}

// The 1.1 rule at the exact edge. A fill spawns when SP is ready no later
// than the early-fill window past its deadline (fill_refuses). Fill C is the
// one taken. With SP ready exactly the window late, A is shown and passed
// over; one tick later it never spawns. Run at the widest window and at the
// default, so a graph that dropped the window it was given fails one of them.
TEST_CASE("Skipped fills: under the 1.1 rule a fill exactly at the reach edge is stored") {
    auto passed_over = [](int64_t ready, double window_ms) {
        const Song song = early_fill_song(ready, /*second_fill=*/true);
        ScoreGraph graph(song, 4, FillDeadlineRule::Ch11, core::default_rules(), window_ms);
        EngineOptions opts;
        opts.target_act_ticks = std::vector<int64_t>{kEfFillC};
        const std::vector<Path> paths = run_search(graph, opts);
        REQUIRE(!paths.empty());
        REQUIRE(paths.front().activations.size() == 1);
        REQUIRE(paths.front().activations.front().timecode.ticks() == kEfFillC);
        return paths.front().activations.front().skipped_fill_ticks;
    };
    const double deadline = fill_a_deadline_ms();
    for (const double window : {kTimingStepMs, kDefaultEarlyFillWindowMs}) {
        CAPTURE(window);
        const int64_t edge = ef_tick_at(deadline + window);
        CHECK((passed_over(edge, window) == std::vector<int64_t>{kEfFillA}));
        CHECK(passed_over(edge + 1, window).empty());
    }
}

// The search settings these cases run under: the app's search defaults with
// the early-fill window set to `window_ms`.
static SearchSettings window_settings(double window_ms) {
    SearchSettings s;
    s.early_fill_window_ms = window_ms;
    return s;
}

// Every activation of a path and its tied variants carries the window its
// search ran under (Activation::e_window_ms).
static void check_window_carried(const Path& p, double window_ms) {
    for (const Activation& a : p.walk_activations()) CHECK(a.e_window_ms == window_ms);
    for (const Path& v : p.variants) check_window_carried(v, window_ms);
}

static void check_window_carried(const HydraRecord& record, double window_ms) {
    CHECK(record.early_fill_window_ms == window_ms);
    for (const Path& p : record.paths) check_window_carried(p, window_ms);
    for (const Path& p : record.allzero_paths) check_window_carried(p, window_ms);
}

// Does any path of the record, tied variants included, activate at `tick`?
static bool activates_at(const HydraRecord& record, int64_t tick) {
    for (const Path* p : record.all_paths())
        for (const Activation& a : p->walk_activations())
            if (a.timecode.ticks() == tick) return true;
    return false;
}

// An orange early fill (D250): SP comes ready kBetweenWindowsMs after fill A's
// deadline, so the activation needs an early hit that long. With the window
// at 85 ms the search takes it, and the record stores it as a required early
// fill (E0) whose difficulty is how late SP came ready
// (Activation::e_difficulty, which the stored hardest_efill reads). At the 60
// ms default the fill never spawns, so no path activates there. Every route
// to the engine is read: analyze_chart, search_target and
// paths_from_pathstring, each on the graph search_graph builds.
TEST_CASE("search: a fill that needs a 70 ms early hit is taken at an 85 ms window, not at 60") {
    const double deadline = fill_a_deadline_ms();
    const int64_t ready = ef_tick_at(deadline + kBetweenWindowsMs);
    const Song song = early_fill_song(ready);
    const double ready_ms = song.timecode(ready).ms();

    const HydraRecord wide = analyze_chart(song, window_settings(kTimingStepMs));
    REQUIRE(!wide.paths.empty());
    CAPTURE(wide.best_path().pathstring());
    REQUIRE(test::act_ticks(wide.best_path()) == std::vector<int64_t>{kEfFillA});
    const Activation& act = wide.best_path().activations.front();
    CHECK(act.is_E0());
    CHECK(act.e_difficulty() == std::optional<double>{ready_ms - deadline});
    check_window_carried(wide, kTimingStepMs);

    const HydraRecord narrow = analyze_chart(song, window_settings(kDefaultEarlyFillWindowMs));
    CHECK_FALSE(activates_at(narrow, kEfFillA));
    check_window_carried(narrow, kDefaultEarlyFillWindowMs);

    // search_target on the graph search_graph builds: the pinned activation
    // is realizable at 85 and not at 60, and the 60 search names fill A as
    // the activation it could not place.
    const ScoreGraph wide_graph = search_graph(song, window_settings(kTimingStepMs));
    const TargetResult wide_pin = search_target(wide_graph, activation_pins({kEfFillA}));
    REQUIRE(wide_pin.paths.size() >= 1);
    for (const Path& p : wide_pin.paths) {
        CHECK(test::act_ticks(p) == std::vector<int64_t>{kEfFillA});
        check_window_carried(p, kTimingStepMs);
    }
    const ScoreGraph narrow_graph = search_graph(song, window_settings(kDefaultEarlyFillWindowMs));
    const TargetResult narrow_pin = search_target(narrow_graph, activation_pins({kEfFillA}));
    CHECK(narrow_pin.paths.empty());
    CHECK(narrow_pin.failed_tick == std::optional<int64_t>{kEfFillA});

    // The path text read back: it places at 85, and at 60 the reader refuses
    // it as text that names no path on the chart.
    const std::string text = wide.best_path().pathstring();
    const Path read = paths_from_pathstring_on_graph(song, wide_graph, text);
    CHECK(test::act_ticks(read) == std::vector<int64_t>{kEfFillA});
    check_window_carried(read, kTimingStepMs);
    try {
        paths_from_pathstring_on_graph(song, narrow_graph, text);
        FAIL("the 60 ms graph placed the path text");
    } catch (const KindedError& e) {
        CHECK(e.kind() == ErrorKind::PathTextRefused);
    }
}

// The white side of the same window: SP comes ready kBetweenWindowsMs before
// fill A's deadline. Under an 85 ms window the activation is E-critical and
// its early fill is listed with that much to spare; under the 60 ms default
// it is a plain activation with no early fill.
TEST_CASE("search: SP ready 70 ms before a fill's deadline marks the activation E at 85, not at 60") {
    const double deadline = fill_a_deadline_ms();
    const int64_t ready = ef_tick_at(deadline - kBetweenWindowsMs);
    const Song song = early_fill_song(ready);
    const double ready_ms = song.timecode(ready).ms();
    for (const double w : {kTimingStepMs, kDefaultEarlyFillWindowMs}) {
        CAPTURE(w);
        const HydraRecord record = analyze_chart(song, window_settings(w));
        REQUIRE(!record.paths.empty());
        CAPTURE(record.best_path().pathstring());
        REQUIRE(test::act_ticks(record.best_path()) == std::vector<int64_t>{kEfFillA});
        const Activation& act = record.best_path().activations.front();
        CHECK(act.e_offset == fill_e_offset(deadline, ready_ms));
        const bool wide = w == kTimingStepMs;
        CHECK(act.is_e_critical() == wide);
        CHECK(act.is_E0() == wide);
        CHECK(act.e_difficulty().has_value() == wide);
        // The figure is how late SP came ready, here negative: time to spare.
        if (wide) CHECK(act.e_difficulty() == std::optional<double>{ready_ms - deadline});
        check_window_carried(record, w);
    }
}

// The all-0 pass reads the window too. SP comes ready kBetweenWindowsMs
// before fill A's deadline, and fill C scores more. Passing A over keeps a
// path all-0 only when A was its early fill (an E1, allzero_activation): so
// at 85 the best all-0 path activates at C, and at 60, where A is a plain
// fill, it activates at A. The all-0 answer is read through its one reader,
// best_allzero_paths (search/pather.h).
TEST_CASE("all-0 pass: passing over a fill with 70 ms to spare is an E1 at 85, a skip at 60") {
    const int64_t ready = ef_tick_at(fill_a_deadline_ms() - kBetweenWindowsMs);
    const Song song = early_fill_song(ready, /*second_fill=*/true);

    // At 85 the best path passes A over as an E1, so it is the all-0 answer.
    const HydraRecord wide = analyze_chart(song, window_settings(kTimingStepMs));
    REQUIRE(!wide.paths.empty());
    CAPTURE(wide.best_path().pathstring());
    CHECK(test::act_ticks(wide.best_path()) == std::vector<int64_t>{kEfFillC});
    const std::vector<const Path*> wide_allzero = best_allzero_paths(wide);
    REQUIRE(!wide_allzero.empty());
    CHECK(wide_allzero.front() == &wide.best_path());
    check_window_carried(wide, kTimingStepMs);

    // At 60 passing A over is a plain skip, so the best path is not all-0 and
    // the all-0 answer is another path, one that activates at A.
    const HydraRecord narrow = analyze_chart(song, window_settings(kDefaultEarlyFillWindowMs));
    REQUIRE(!narrow.paths.empty());
    CAPTURE(narrow.best_path().pathstring());
    const std::vector<const Path*> narrow_allzero = best_allzero_paths(narrow);
    REQUIRE(!narrow_allzero.empty());
    CAPTURE(narrow_allzero.front()->pathstring());
    CHECK(narrow_allzero.front() != &narrow.best_path());
    CHECK(test::act_ticks(*narrow_allzero.front()) == std::vector<int64_t>{kEfFillA});
    check_window_carried(narrow, kDefaultEarlyFillWindowMs);
}

// The song of a corpus chart under `cfg`. Every chart the corpus scan lists
// has Expert drum notes, so a chart that loads empty fails here by name
// instead of being passed over.
static const Song& song_with_notes(const std::string& chart, const app::AnalysisSettings& cfg) {
    const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
    REQUIRE_MESSAGE(!song.is_empty(), chart << " loads with no notes");
    return song;
}

// The lasting order checks, on root paths. A tied variant's list is checked
// by lone pricing (test::lone_pricing in record_fixtures.h).
TEST_CASE("Skipped fills: every corpus root passes over real fills in order") {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int skipped = 0;
    for (const std::string& chart : corpus::chart_paths()) {
        const Song& song = song_with_notes(chart, cfg);
        for (const Path& root : corpus::analyzed(chart, cfg).paths) {
            const Activation* prev = nullptr;
            for (const Activation& act : root.walk_activations()) {
                CAPTURE(chart);
                CAPTURE(act.timecode.ticks());
                // A fill is stored as passed over only when it spawned: its
                // e_offset, which the activation keeps for the first fill it
                // passed over, is not refused under the window the search ran.
                if (!act.skipped_fill_ticks.empty()) {
                    CHECK(act.e_window_ms == cfg.early_fill_window_ms);
                    CHECK_FALSE(fill_refuses(act.e_offset, act.e_window_ms));
                }
                for (size_t k = 0; k < act.skipped_fill_ticks.size(); ++k) {
                    const int64_t t = act.skipped_fill_ticks[k];
                    ++skipped;
                    CHECK(t < act.timecode.ticks());
                    if (prev) CHECK(t > prev->timecode.ticks());
                    if (k > 0) CHECK(t > act.skipped_fill_ticks[k - 1]);
                    CHECK(fill_chord_at(song, t) != nullptr);
                }
                prev = &act;
            }
        }
    }
    // With no skipped fill the checks above ran on nothing, so the test fails.
    CHECK_MESSAGE(skipped > 0, "no corpus root path passed over a fill");
}

// ---- each passed-over fill's own e_offset --------------------------------
// Activation::skipped_fill_e_offsets: the search keeps, beside each fill it
// passed over, the e_offset it worked out at that fill.

// A path and every tied variant under it, each before its variants, with the
// path it rides on (nullptr for a root).
static void each_path_with_leader(const Path& p, const Path* leader,
                                  const std::function<void(const Path&, const Path*)>& f) {
    f(p, leader);
    for (const Path& v : p.variants) each_path_with_leader(v, &p, f);
}

// The 1.1 or 1.0 deadline of the fill chord at `tick`, from the rule's owner,
// under the fill rule `cfg` searched under: the deadline the graph gives that
// fill's activation edge.
static double corpus_fill_deadline_ms(const Song& song, int64_t tick, const app::AnalysisSettings& cfg) {
    const SongTimestamp* chord = fill_chord_at(song, tick);
    REQUIRE(chord != nullptr);
    return activation_fill_deadline_ms(song.timing(), tick, *chord->activation_length,
                                       fill_rule_for(cfg.legacy_fills));
}

// Every activation of every corpus path, the all-0 paths and every tied
// variant included, under the default settings and at cap 4's top 40
// (test::scores_settings), which holds more variants. The list has one figure
// per passed-over fill, and the first is the e_offset the activation records.
// Each figure is the early-fill rule (fill_e_offset) at that fill's deadline
// on the path's own SP-ready time (Activation::sp_ready_tick, over the bars
// the activation itself stores), never its leader's (D38). The ready tick's
// ms is the engine's own: the search reads the same note's Timecode the bar's
// arrival tick comes from. A tied variant that shares a passed fill with its
// leader's activation at the same tick, with a different ready time, is the
// case where the leader's figure would be wrong; the corpus must hold one,
// or the per-fill check could not catch a fold that hands it over. The count
// cannot tell a fill passed after the fold (spliced from the leader) from one
// both paths passed on their own before it, since an Activation does not
// store its fold tick; it is a floor on the corpus, not proof of the splice.
TEST_CASE("Skipped fills: every corpus activation keeps one e_offset per passed-over fill") {
    int passed = 0, several = 0, shared_apart = 0;
    for (const app::AnalysisSettings& cfg :
         {app::Settings().to_analysis_settings(), test::scores_settings(4)}) {
        for (const std::string& chart : corpus::chart_paths()) {
            const Song& song = song_with_notes(chart, cfg);
            const HydraRecord& record = corpus::analyzed(chart, cfg);
            const auto check = [&](const Path& p, const Path* leader) {
                for (const Activation& act : p.walk_activations()) {
                    CAPTURE(chart);
                    CAPTURE(p.pathstring());
                    CAPTURE(act.timecode.ticks());
                    REQUIRE(act.skipped_fill_e_offsets.size() == act.skipped_fill_ticks.size());
                    if (act.skipped_fill_ticks.empty()) continue;
                    ++passed;
                    if (act.skipped_fill_ticks.size() > 1) ++several;
                    CHECK(act.skipped_fill_e_offsets.front() == act.e_offset);

                    const std::optional<int64_t> ready = act.sp_ready_tick();
                    REQUIRE(ready.has_value());
                    const double ready_ms = song.timecode(*ready).ms();
                    for (size_t k = 0; k < act.skipped_fill_ticks.size(); ++k) {
                        const int64_t t = act.skipped_fill_ticks[k];
                        CAPTURE(t);
                        CHECK(act.skipped_fill_e_offsets[k] ==
                              fill_e_offset(corpus_fill_deadline_ms(song, t, cfg), ready_ms));
                    }

                    if (!leader) continue;
                    for (const Activation& lead : leader->walk_activations()) {
                        if (lead.timecode.ticks() != act.timecode.ticks()) continue;
                        if (lead.sp_ready_tick() == ready) continue;
                        for (const int64_t t : act.skipped_fill_ticks)
                            if (std::find(lead.skipped_fill_ticks.begin(), lead.skipped_fill_ticks.end(),
                                          t) != lead.skipped_fill_ticks.end())
                                ++shared_apart;
                    }
                }
            };
            for (const Path& root : record.paths) each_path_with_leader(root, nullptr, check);
            for (const Path& root : record.allzero_paths) each_path_with_leader(root, nullptr, check);
        }
    }
    // With no passed-over fill the checks above ran on nothing.
    CHECK_MESSAGE(passed > 0, "no corpus activation passed over a fill");
    CHECK_MESSAGE(several > 0, "no corpus activation passed over two fills");
    CHECK_MESSAGE(shared_apart > 0,
                  "no corpus variant shares a passed fill with a leader that came ready at another time");
}

// Two fills passed over before one activation, under the 1.0 rule, where a
// fill that ends later can have the earlier deadline. 120 BPM at 480 ticks a
// beat, a note every 960 ticks. Phrases end at 960 and at kReadyTick, so SP
// comes ready there. Fill A ends at 19200 (480 ticks long), fill B at 24960
// (3456 ticks long, so its deadline comes before A's) and fill C at 28800,
// where the path activates. SP comes ready after B's deadline, by less than
// the window, and not after A's: A is passed over with time to spare and B
// with SP late. The first figure is not below zero and the second is.
TEST_CASE("Skipped fills: each passed-over fill keeps its own e_offset, not the first one's") {
    constexpr int64_t kReadyTick = 18048;
    const Song song = test::make_ch10_fill_song(kReadyTick);
    ScoreGraph graph(song, 4, FillDeadlineRule::Ch10);

    const std::vector<const SongTimestamp*> fills = fill_chords(song);
    REQUIRE(fills.size() == 3);
    // The input sits where the case needs it, read from the rule's owners:
    // SP ready after B's deadline, within the window, and not after A's.
    const double ready_ms = song.timecode(kReadyTick).ms();
    const auto deadline = [&](const SongTimestamp* f) {
        return activation_fill_deadline_ms(song.timing(), f->timecode.ticks(), *f->activation_length,
                                           FillDeadlineRule::Ch10);
    };
    REQUIRE(ready_ms <= deadline(fills[0]));
    REQUIRE(ready_ms > deadline(fills[1]));
    REQUIRE_FALSE(fill_refuses(fill_e_offset(deadline(fills[1]), ready_ms),
                               graph.early_fill_window_ms()));

    const TargetResult pinned = search_target(graph, activation_pins({fills[2]->timecode.ticks()}));
    REQUIRE(!pinned.paths.empty());
    REQUIRE(pinned.paths.front().activations.size() == 1);
    const Activation& act = pinned.paths.front().activations.front();
    REQUIRE(act.skipped_fill_ticks ==
            std::vector<int64_t>{fills[0]->timecode.ticks(), fills[1]->timecode.ticks()});
    REQUIRE(act.skipped_fill_e_offsets.size() == 2);
    CHECK(act.skipped_fill_e_offsets[0] >= 0.0);
    CHECK(act.skipped_fill_e_offsets[1] < 0.0);
    CHECK(act.skipped_fill_e_offsets[0] == act.e_offset);
}

// ---- the fills a path passed over after its last activation -------------
// Path::trailing_skipped_fill_ticks. A best path tends to spend what it
// banks, so the corpus cases read the top 40 scores at cap 4
// (test::scores_settings), whose lower-scoring paths can leave fills behind.
// Each case fails when the corpus gives it nothing to check.

namespace {

// Whether the fill chord at `t` spawns for a path whose Star Power came ready
// at chart tick `ready`, under the window `cfg` searched under (fill_refuses).
// The ready tick's ms is the engine's own: the search reads the same note's
// Timecode the bar's arrival tick comes from.
bool fill_spawns(const Song& song, const SongTimestamp& chord, int64_t ready,
                 const app::AnalysisSettings& cfg) {
    const double deadline = activation_fill_deadline_ms(song.timing(), chord.timecode.ticks(),
                                                        *chord.activation_length, fill_rule_for(cfg.legacy_fills));
    return !fill_refuses(fill_e_offset(deadline, song.timecode(ready).ms()), cfg.early_fill_window_ms);
}

// Each listed tick comes after the path's last activation, in chart order, and
// is a fill chord of the chart. The path had enough Star Power saved by then
// (Path::trailing_sp_ready_tick, the engine's stored arrival), and the fill
// spawned under the window `cfg` searched under (fill_spawns).
void check_trailing(const Song& song, const Path& p, const app::AnalysisSettings& cfg) {
    const ActivationWalk walk = p.walk_activations();
    const int64_t last_act = walk.size() > 0 ? walk[walk.size() - 1].timecode.ticks() : -1;
    const std::vector<int64_t>& listed = p.trailing_skipped_fill_ticks;
    const std::optional<int64_t> ready = p.trailing_sp_ready_tick();
    if (!listed.empty()) REQUIRE(ready.has_value());
    for (size_t k = 0; k < listed.size(); ++k) {
        const int64_t t = listed[k];
        CAPTURE(t);
        CHECK(t > last_act);
        if (k > 0) CHECK(t > listed[k - 1]);
        const SongTimestamp* chord = fill_chord_at(song, t);
        REQUIRE(chord != nullptr);
        CHECK(*ready <= t);
        CHECK(fill_spawns(song, *chord, *ready, cfg));
    }
}

}  // namespace

TEST_CASE("trailing fills: a corpus path lists the fills after its last activation that the meter allows") {
    const app::AnalysisSettings cfg = test::scores_settings(4);
    // Every corpus path, tied variants included.
    int listed = 0;
    for (const std::string& c : corpus::chart_paths()) {
        const Song& s = song_with_notes(c, cfg);
        for (const Path* p : corpus::analyzed(c, cfg).all_paths()) {
            CAPTURE(c);
            CAPTURE(p->pathstring());
            listed += static_cast<int>(p->trailing_skipped_fill_ticks.size());
            check_trailing(s, *p, cfg);
        }
    }
    // With no listed fill the checks above ran on nothing.
    CHECK_MESSAGE(listed > 0, "no corpus path at cap 4 lists a fill after its last activation");
}

TEST_CASE("trailing fills: a path whose last window outlasts the chart lists none") {
    // Its Star Power is still running at the chart's last note, so no fill
    // after its last activation was passed over. Every such corpus path.
    const app::AnalysisSettings cfg = test::scores_settings(4);
    int outlasting = 0, with_fills_after = 0;
    for (const std::string& chart : corpus::chart_paths()) {
        const Song& song = song_with_notes(chart, cfg);
        const int64_t last_note = song.sequence.back().timecode.ticks();
        for (const Path* p : corpus::analyzed(chart, cfg).all_paths()) {
            const ActivationWalk walk = p->walk_activations();
            if (walk.size() == 0) continue;
            const Activation& last = walk[walk.size() - 1];
            if (last.deact_tick().value_or(0) <= last_note) continue;
            ++outlasting;
            CAPTURE(chart);
            CAPTURE(p->pathstring());
            CHECK(p->trailing_skipped_fill_ticks.empty());
            for (const SongTimestamp* f : fill_chords(song))
                if (f->timecode.ticks() > last.timecode.ticks()) {
                    ++with_fills_after;
                    break;
                }
        }
    }
    // The empty-list check above ran only on outlasting paths; one whose
    // window runs over fills of the chart's own is the case it is for.
    CHECK_MESSAGE(outlasting > 0, "no corpus path at cap 4 has a window that outlasts its chart");
    CHECK_MESSAGE(with_fills_after > 0,
                  "no outlasting corpus path runs over a fill after its last activation");
}

// A pinned search of a path's own windows lists the same trailing fills as
// the free search did, and the pinned list meets the same rule.
TEST_CASE("trailing fills: a full pin of a corpus path agrees with the free search") {
    const app::AnalysisSettings cfg = test::scores_settings(4);
    int compared = 0;
    for (const std::string& chart : corpus::chart_paths()) {
        const Song& song = song_with_notes(chart, cfg);
        for (const Path* p : corpus::analyzed(chart, cfg).all_paths()) {
            if (p->trailing_skipped_fill_ticks.empty()) continue;
            CAPTURE(chart);
            CAPTURE(p->pathstring());
            const TargetResult t = search_target(song, cfg, pinned_windows(*p));
            REQUIRE(t.paths.size() == 1);
            ++compared;
            check_trailing(song, t.paths[0], cfg);
            CHECK(t.paths[0].trailing_skipped_fill_ticks == p->trailing_skipped_fill_ticks);
        }
    }
    CHECK_MESSAGE(compared > 0, "no corpus path at cap 4 lists a fill to compare");
}

// The empty path of the Path Builder's start: search_target over no windows
// declines every fill, so it lists exactly the fills the game shows. A fill
// chord of the chart is shown when the path's stored ready tick lets it spawn
// (fill_spawns); before the path has an activation's worth saved, none is.
TEST_CASE("trailing fills: the path with no activation lists every fill its saved Star Power allows") {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int listed = 0, unlisted = 0;
    for (const std::string& chart : corpus::chart_paths()) {
        CAPTURE(chart);
        const Song& song = song_with_notes(chart, cfg);
        const TargetResult t = search_target(song, cfg, std::vector<PinnedWindow>{});
        REQUIRE(t.paths.size() == 1);
        const Path& empty = t.paths[0];
        CHECK(empty.walk_activations().size() == 0);
        check_trailing(song, empty, cfg);
        const std::optional<int64_t> ready = empty.trailing_sp_ready_tick();
        const std::vector<int64_t>& list = empty.trailing_skipped_fill_ticks;
        for (const SongTimestamp* f : fill_chords(song)) {
            const int64_t tick = f->timecode.ticks();
            CAPTURE(tick);
            const bool shown = ready.has_value() && fill_spawns(song, *f, *ready, cfg);
            const bool is_listed = std::find(list.begin(), list.end(), tick) != list.end();
            CHECK(is_listed == shown);
            ++(is_listed ? listed : unlisted);
        }
    }
    // Both sides of the rule ran, or the test fails.
    CHECK_MESSAGE(listed > 0, "no empty corpus path lists a fill");
    CHECK_MESSAGE(unlisted > 0, "every fill of every empty corpus path is listed");
}

// ---- a passed-over fill's accent or ghost ----------------------------------
// Charts X, Y and W (passed_fill_charts.h) differ only in the mark on fill
// A's activation note. Each path is forced by its activations
// (search_target), so no case depends on which path the search prefers.

namespace {

namespace pf = hydra::test::passed_fill;

// The best path search_target finds on `song` that activates at exactly
// `ticks`, under the 1.0 fills rule when `legacy_fills` and the 1.1 rule
// otherwise. The search finishing at all means emit_path's check that the
// running score equals the six lines held.
Path pinned_path(const Song& song, std::vector<int64_t> ticks, bool legacy_fills) {
    SearchSettings settings;
    settings.legacy_fills = legacy_fills;
    const TargetResult t = search_target(song, settings, activation_pins(std::move(ticks)));
    REQUIRE(!t.paths.empty());
    return t.paths.front();
}

// Every fill the path lists as passed over: each activation's, then the
// trailing ones.
std::vector<int64_t> passed_over(const Path& p) {
    std::vector<int64_t> out;
    for (const Activation& a : p.walk_activations())
        out.insert(out.end(), a.skipped_fill_ticks.begin(), a.skipped_fill_ticks.end());
    out.insert(out.end(), p.trailing_skipped_fill_ticks.begin(), p.trailing_skipped_fill_ticks.end());
    return out;
}

bool passed_fill_a(const Path& p) {
    const std::vector<int64_t> list = passed_over(p);
    return std::find(list.begin(), list.end(), pf::kFillA) != list.end();
}

// What fill A's activation note's ghost or accent earns on `song`, as the
// chord table the search reads prices it (CategoryScores::dynamics_bonus).
int fill_a_note_bonus(const Song& song) {
    const ChordScoreTable table =
        chord_score_table(song, SearchSettings{}.rules.sqout_rule, ChordScoreDetail::WithNotes);
    for (size_t i = 0; i < song.sequence.size(); ++i) {
        const SongTimestamp& ts = song.sequence[i];
        if (ts.timecode.ticks() != pf::kFillA) continue;
        const NoteColor flagged = ts.chord.activation_note().colortype;
        const Chord::NoteList ordering = ts.chord.note_list(true);
        for (size_t k = 0; k < ordering.size(); ++k)
            if (ordering[k].colortype == flagged)
                return table.notes.at(table.rows[i].note_begin + k).dynamics_bonus;
    }
    FAIL("fill A's activation note is not in the chart");
    return 0;
}

}  // namespace

// Pr1: under 1.1 the accent on A's activation note pays plain when the path
// passes A over, so chart X's lines match chart Y's. Chart Y's activation
// note is plain, so nothing is charged there and its lower ghost keeps its
// doubling: its 1.1 total equals its 1.0 total.
TEST_CASE("passed-over fill: under 1.1, passing over an accented fill note scores as if it were plain") {
    const Song x = pf::chart_x();
    const Song y = pf::chart_y();
    REQUIRE(fill_a_note_bonus(x) > 0);
    const Path on_x = pinned_path(x, {pf::kFillB}, false);
    const Path on_y = pinned_path(y, {pf::kFillB}, false);
    REQUIRE(passed_fill_a(on_x));
    REQUIRE(passed_fill_a(on_y));
    CHECK(on_x.notes_points == on_y.notes_points);
    CHECK(on_x.score_combo == on_y.score_combo);
    CHECK(on_x.score_sp == on_y.score_sp);
    CHECK(on_x.score_solo == on_y.score_solo);
    CHECK(on_x.score_accents == on_y.score_accents);
    CHECK(on_x.score_ghosts == on_y.score_ghosts);
    CHECK(on_y.totalscore() == pinned_path(y, {pf::kFillB}, true).totalscore());
}

// Pr2a: under 1.0 the same note keeps its doubling.
TEST_CASE("passed-over fill: under 1.0, passing over an accented fill note still pays its accent") {
    const Song x = pf::chart_x();
    const Song y = pf::chart_y();
    const Path on_x = pinned_path(x, {pf::kFillB}, true);
    const Path on_y = pinned_path(y, {pf::kFillB}, true);
    REQUIRE(passed_fill_a(on_x));
    CHECK(on_x.totalscore() - on_y.totalscore() == fill_a_note_bonus(x));
}

// Pr5a: a path that activates on A did not pass it over, so its accent pays.
TEST_CASE("passed-over fill: under 1.1, a path that activates on the fill keeps the accent") {
    const Path on_x = pinned_path(pf::chart_x(), {pf::kFillA}, false);
    const Path on_y = pinned_path(pf::chart_y(), {pf::kFillA}, false);
    REQUIRE_FALSE(passed_fill_a(on_x));
    CHECK(on_x.score_accents - on_y.score_accents == kNoteBasePoints);
}

// Pr5b: a path that activated at fill 0 reaches A with too little Star Power
// for A to be offered, so A was never passed over and its accent pays.
TEST_CASE("passed-over fill: under 1.1, a fill never offered keeps the accent") {
    const Song x = pf::chart_x();
    const Song y = pf::chart_y();
    const Path on_x = pinned_path(x, {pf::kFill0, pf::kFillB}, false);
    const Path on_y = pinned_path(y, {pf::kFill0, pf::kFillB}, false);
    REQUIRE_FALSE(passed_fill_a(on_x));
    CHECK(on_x.totalscore() - on_y.totalscore() == fill_a_note_bonus(x));
}

// Pr6a: the base score is the chart's, whichever fills the path passed over,
// so the star cutoffs that multiply it are too.
TEST_CASE("passed-over fill: passing over an accented fill note leaves the base score and star cutoffs alone") {
    const Song x = pf::chart_x();
    for (const bool legacy_fills : {false, true}) {
        CAPTURE(legacy_fills);
        const Path passes = pinned_path(x, {pf::kFillB}, legacy_fills);
        const Path takes = pinned_path(x, {pf::kFillA}, legacy_fills);
        REQUIRE(passed_fill_a(passes));
        REQUIRE_FALSE(passed_fill_a(takes));
        CHECK(passes.chart_base_score() == takes.chart_base_score());
        CHECK(star_cutoffs(passes).cutoffs == star_cutoffs(takes).cutoffs);
    }
}

// Pr1d: a ghost on A's activation note is booked off Ghost Notes, not off
// Accent Notes.
TEST_CASE("passed-over fill: under 1.1, passing over a ghosted fill note takes the ghost's share") {
    const Song w = pf::chart_w();
    const Path passes = pinned_path(w, {pf::kFillB}, false);
    const Path takes = pinned_path(w, {pf::kFillA}, false);
    REQUIRE(passed_fill_a(passes));
    CHECK(takes.score_ghosts - passes.score_ghosts == kNoteBasePoints);
    CHECK(takes.score_accents == passes.score_accents);
}
