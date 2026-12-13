// The search under Stage Tour's rules (kStageTourRules, core/game_rules.h),
// on charts the tests write: the fill deadline Stage Tour does not have, the
// all-0 pass, and Safe paths judged by the game's own hit window. Each chart
// is read as Clone
// Hero's and then handed Stage Tour's table, on the song and every chord
// (under_stage_tour), so the one thing that differs between the two runs is
// the game.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "chart_text.h"
#include "core/game_rules.h"
#include "corpus_util.h"
#include "core/model.h"
#include "core/note_window.h"
#include "load_util.h"
#include "record_fixtures.h"
#include "search/engine.h"
#include "search/graph.h"
#include "search/pather.h"
#include "stage_tour_songs.h"  // chords_carry_song_game, red_chords_at

using namespace hydra;

// The fill-deadline chart and its helpers are test::early_fill_song's
// (record_fixtures.h): a tick is one millisecond, a note sits on every beat,
// fill A ends at kEfFillA and, with `second_fill`, fill C at kEfFillC.
using test::activates_at;
using test::early_fill_song;
using test::ef_tick_at;
using test::fill_a_deadline_ms;
using test::kEfFillA;
using test::path_identities;

namespace {

// `song` read under Stage Tour: the song's game and every chord's
// (Chord::game_rules) are Stage Tour's, as a reader names them, so the search
// takes it (Song::require_chords_carry_game). Each chord keeps its notes, one
// to a lane, as the Clone Hero reading wrote them.
Song under_stage_tour(Song song) {
    song.game_rules = &kStageTourRules;
    for (SongTimestamp& ts : song.sequence) {
        Chord chord(kStageTourRules);
        for (const ChordNote& note : ts.chord.note_list()) chord.insert_note(note);
        ts.chord = chord;
    }
    REQUIRE(test::stage_tour::chords_carry_song_game(song));
    return song;
}

}  // namespace

// Clone Hero refuses a fill whose Star Power came ready more than the
// early-fill window past its deadline (fill_refuses). Stage Tour has no fill
// deadline: Stage Power starts on the activation note whenever the meter is
// ready (docs/stage-tour/README.md, section 3, "No fill deadline"). Here Star
// Power comes ready one millisecond past the reach of the default window, so
// Clone Hero never spawns fill A, and Stage Tour activates on it.
TEST_CASE("Stage Tour: a fill Clone Hero's deadline refuses still activates") {
    const SearchSettings settings{};
    const int64_t ready = ef_tick_at(fill_a_deadline_ms() + settings.early_fill_window_ms + 1.0);

    const Song clone_hero = early_fill_song(ready);
    REQUIRE(clone_hero.game_rules == &kCloneHeroRules);
    const HydraRecord ch = analyze_chart(clone_hero, settings);
    CHECK_FALSE(activates_at(ch, kEfFillA));

    const Song stage_tour = under_stage_tour(early_fill_song(ready));
    const HydraRecord st = analyze_chart(stage_tour, settings);
    REQUIRE_FALSE(st.paths.empty());
    CAPTURE(st.best_path().pathstring());
    // Fill A is the chart's only fill, and activating on it doubles the notes
    // under its Star Power, so the best path is the one that activates there.
    CHECK(test::act_ticks(st.best_path()) == std::vector<int64_t>{kEfFillA});
}

// analyze_chart runs the all-0 pass for Stage Tour as it does for Clone Hero.
// Star Power comes ready before fill A, and passing A over for the richer
// fill C is a skip, so the best path is not all-0 and the pass files its own
// answer on the record. Stage Tour has no early fill, so the all-0 rule
// (allzero_activation) lets no passed-over fill through: every activation on
// every all-0 path passed over none, as the engine recorded it
// (Activation::skips), and the best path, which skipped A, is not among them.
TEST_CASE("Stage Tour: analyze_chart files all-0 paths, and none of their activations passed a fill over") {
    const SearchSettings settings{};
    const int64_t ready = ef_tick_at(fill_a_deadline_ms() - 2.0 * settings.early_fill_window_ms);
    const Song song = under_stage_tour(early_fill_song(ready, /*second_fill=*/true));

    const HydraRecord record = analyze_chart(song, settings);
    REQUIRE_FALSE(record.paths.empty());
    const Path& best = record.best_path();
    CAPTURE(best.pathstring());
    // The best path must pass a fill over, or the pass has nothing of its own
    // to file (best_path_is_allzero) and the case checks nothing.
    bool best_passed_a_fill = false;
    for (const Activation& act : best.walk_activations())
        if (act.skips() > 0) best_passed_a_fill = true;
    REQUIRE(best_passed_a_fill);
    CHECK_FALSE(best.is_allzero());

    // The pass ran, and its answer is the one the Paths tab reads.
    CHECK_FALSE(record.allzero_paths.empty());
    const std::vector<const Path*> allzero = best_allzero_paths(record);
    REQUIRE_FALSE(allzero.empty());
    for (const Path* p : allzero) {
        CAPTURE(p->pathstring());
        CHECK(p->is_allzero());
        CHECK(path_identity(*p) != path_identity(best));
        for (const Activation& act : p->walk_activations()) {
            CHECK(&act.chord.game_rules() == &kStageTourRules);
            CHECK(act.skips() == 0);
        }
    }
}

// The search reads the early fill from the song's game and an activation's
// readers from its chord's, so it refuses a song whose chords carry another
// game. red_chords_at builds one, a Stage Tour song whose chords carry Clone
// Hero's rules; the same chords under a Clone Hero song are searched.
TEST_CASE("Stage Tour: the search refuses a song whose chords carry another game") {
    const Song mixed = test::stage_tour::red_chords_at({0, 192, 384}, kNormalSpeedPercent, kStageTourRules);
    REQUIRE(mixed.first_chord_off_game() == std::optional<size_t>{0});
    CHECK_THROWS_AS(search_graph(mixed, SearchSettings{}), std::logic_error);
    const Song matched = test::stage_tour::red_chords_at({0, 192, 384}, kNormalSpeedPercent, kCloneHeroRules);
    CHECK_NOTHROW(search_graph(matched, SearchSettings{}));
}

// Stage Tour has no early fill. Star Power comes ready half the early-fill
// window past fill A's deadline: Clone Hero spawns the fill and asks the
// player an early hit that long (an E0, fill_within_limit). Under Stage Tour
// the same chart's activation carries no early fill at all: no E mark, no
// early-fill timing, no early fill row to judge short, no recorded offset, and
// a Path limit of 0 ms does not drop it for an early fill. The Clone Hero run
// is the control that each of those is there to be lost.
TEST_CASE("Stage Tour: an activation carries no early fill, and no Path limit drops it for one") {
    const SearchSettings settings{};
    const int64_t ready = ef_tick_at(fill_a_deadline_ms() + settings.early_fill_window_ms / 2.0);
    const Song clone_hero = early_fill_song(ready);
    const Song stage_tour = under_stage_tour(early_fill_song(ready));

    const Activation ch_act = analyze_chart(clone_hero, settings).best_path().all_activations().front();
    REQUIRE(ch_act.timecode.ticks() == kEfFillA);
    REQUIRE(ch_act.is_e_critical());
    REQUIRE(early_fill_row(ch_act, chord_times(clone_hero)).has_value());

    const Activation st_act = analyze_chart(stage_tour, settings).best_path().all_activations().front();
    REQUIRE(st_act.timecode.ticks() == kEfFillA);
    REQUIRE(&st_act.chord.game_rules() == &kStageTourRules);
    // Stage Tour has no fill deadline to measure an offset from, so the
    // search records none (Activation::e_offset).
    CHECK_FALSE(st_act.e_offset.has_value());
    CHECK(ch_act.e_offset.has_value());
    CHECK(st_act.skipped_fill_e_offsets.empty());
    CHECK_FALSE(st_act.is_e_critical());
    CHECK_FALSE(st_act.is_E0());
    CHECK_FALSE(st_act.e_difficulty().has_value());
    CHECK(st_act.within_ms_limit(0.0));
    for (const ActivationTiming& t : st_act.badge_timings()) CHECK(t.part != TimingPart::EarlyFill);

    // The row is asked of the activation's game too: Stage Tour's activation
    // shows no early fill row even with an offset held on it, where Clone
    // Hero's own (above) shows one.
    Activation st_late = st_act;
    st_late.e_offset = -10.0;  // SP ready 10 ms after the deadline
    st_late.e_window_ms = settings.early_fill_window_ms;
    REQUIRE_FALSE(st_late.is_e_critical());
    CHECK_FALSE(early_fill_row(st_late, chord_times(stage_tour)).has_value());

    // The all-0 pass's options (allzero_options) hold a 0 ms limit applied
    // outright: it drops Clone Hero's activation for its early fill and leaves
    // Stage Tour's.
    const EngineOptions limited = allzero_options();
    const auto activates = [&](const Song& song) {
        // Held by name: a range-for keeps only its range alive, so the roots
        // roots_and_tied points into must outlive the loop.
        const std::vector<Path> roots = run_search(search_graph(song, settings), limited);
        for (const Path* p : test::roots_and_tied(roots))
            if (test::act_ticks(*p) == std::vector<int64_t>{kEfFillA}) return true;
        return false;
    };
    CHECK_FALSE(activates(clone_hero));
    CHECK(activates(stage_tour));
}

// The search records no early-fill offset under Stage Tour, on real charts
// too: a variant folded between windows that passed fills first must not be
// read as "not ready at the fold" just because its figure is a NaN (that read
// throws). Handed the corpus's own charts at the tied-variant settings, the
// run finishes and no activation holds an offset, for itself or any passed-over
// fill.
TEST_CASE("Stage Tour: corpus charts search to the end and record no early-fill offset") {
    const app::AnalysisSettings cfg = test::scores_settings(4);
    for (const corpus::ChartWithPaths& c : corpus::charts_with_paths(cfg, 6)) {
        CAPTURE(c.chart);
        const Song stage_tour = under_stage_tour(c.result.song);
        HydraRecord st;
        bool analyzed = false;
        CHECK_NOTHROW(st = analyze_chart(stage_tour, cfg), analyzed = true);
        if (!analyzed) continue;
        for (const Path* p : st.all_paths())
            for (const Activation& act : p->walk_activations()) {
                CHECK_FALSE(act.e_offset.has_value());
                CHECK(act.skipped_fill_e_offsets.empty());
            }
    }
}

// Every early-fill reader takes its answer from the activation's game
// (has_early_fill), never from the offset it holds. Two activations are
// built by hand with the same offset: Star Power came ready 10 ms after the
// fill's deadline, which under Clone Hero is an E0 that needs a 10 ms early
// hit. Only the chord's game differs. The Clone Hero one is the control: each
// reader answers "early fill" for it, so each "no early fill" under Stage
// Tour is the game's answer. A second pair passed one fill over first, the
// E1 the all-0 rule lets through (allzero_activation, D102).
TEST_CASE("Stage Tour: every early-fill reader asks the game, whatever e_offset holds") {
    const double window = kDefaultEarlyFillWindowMs;
    const double late_ms = -10.0;  // SP ready 10 ms after the deadline
    const auto built = [&](const GameRules& game, bool passed_one) {
        Activation act;
        act.chord = Chord(game);
        act.e_offset = late_ms;
        act.e_window_ms = window;
        if (passed_one) {
            act.skipped_fill_ticks = {kEfFillA};
            act.skipped_fill_e_offsets = {late_ms};
        }
        return act;
    };
    const auto is_allzero = [](const Activation& act) {
        Path p;
        p.activations.push_back(act);
        return p.is_allzero();
    };
    const auto lists_early_fill = [](const Activation& act) {
        for (const ActivationTiming& t : act.badge_timings())
            if (t.part == TimingPart::EarlyFill) return true;
        return false;
    };

    // The rules themselves, asked with each game.
    CHECK(is_e0(kCloneHeroRules, late_ms, 0, window));
    CHECK_FALSE(is_e0(kStageTourRules, late_ms, 0, window));
    CHECK(fill_refuses(kCloneHeroRules, -window - 1.0, window));
    CHECK_FALSE(fill_refuses(kStageTourRules, -window - 1.0, window));
    CHECK_FALSE(fill_within_limit(kCloneHeroRules, late_ms, 0, 0.0, window));
    CHECK(fill_within_limit(kStageTourRules, late_ms, 0, 0.0, window));
    CHECK(allzero_activation(kCloneHeroRules, late_ms, 1, window));
    CHECK_FALSE(allzero_activation(kStageTourRules, late_ms, 1, window));

    const Activation ch = built(kCloneHeroRules, false);
    const Activation st = built(kStageTourRules, false);
    CHECK(ch.is_e_critical());
    CHECK_FALSE(st.is_e_critical());
    CHECK(ch.is_E0());
    CHECK_FALSE(st.is_E0());
    CHECK(ch.e_difficulty().has_value());
    CHECK_FALSE(st.e_difficulty().has_value());
    CHECK(ch.e_difficulty(/*verbose=*/true).has_value());
    CHECK_FALSE(st.e_difficulty(/*verbose=*/true).has_value());
    CHECK(lists_early_fill(ch));
    CHECK_FALSE(lists_early_fill(st));
    CHECK(ch.hardest().has_value());
    CHECK_FALSE(st.hardest().has_value());
    CHECK(ch.difficulty().has_value());
    CHECK_FALSE(st.difficulty().has_value());
    CHECK_FALSE(ch.within_ms_limit(0.0));
    CHECK(st.within_ms_limit(0.0));
    CHECK(ch.notationstr().find('E') != std::string::npos);
    CHECK(st.notationstr().find('E') == std::string::npos);
    CHECK(st.notationstr_verbose() == st.notationstr());

    // An activation with no offset at all (what the search records under Stage
    // Tour) is asked the same way: the game answers before any offset is read.
    Activation st_none = built(kStageTourRules, true);
    st_none.e_offset.reset();
    st_none.skipped_fill_e_offsets.clear();
    CHECK_FALSE(st_none.is_e_critical());
    CHECK_FALSE(st_none.is_E0());
    CHECK_FALSE(st_none.e_difficulty(/*verbose=*/true).has_value());
    CHECK_FALSE(lists_early_fill(st_none));
    CHECK_FALSE(st_none.hardest().has_value());
    CHECK(st_none.within_ms_limit(0.0));
    CHECK_FALSE(is_allzero(st_none));
    CHECK_FALSE(is_e0(kStageTourRules, std::nullopt, 0, window));
    CHECK_FALSE(fill_refuses(kStageTourRules, std::nullopt, window));

    const Activation ch_e1 = built(kCloneHeroRules, true);
    const Activation st_e1 = built(kStageTourRules, true);
    CHECK(ch_e1.is_e_critical());
    CHECK_FALSE(st_e1.is_e_critical());
    CHECK(lists_early_fill(ch_e1));
    CHECK_FALSE(lists_early_fill(st_e1));
    CHECK(is_allzero(ch_e1));
    CHECK_FALSE(is_allzero(st_e1));
}

namespace {

// ---- the Safe paths chart -------------------------------------------------
// 120 BPM at 192 ticks a beat (testchart's default header). A kick on every
// beat up to the activation chord, two phrases that bank the two bars an
// activation needs, and a fill whose last note is the activation chord, a
// kick and a Red. Star Power would end two bars (kTwoBarsTicks) after it. A
// lone Red phrase a few ticks past that end (kNearLateTicks) is a squeeze-in
// that needs only a small early hit. Its bar moves the end one bar
// (kOneBarTicks) on, and a lone Red phrase kFarLateTicks past that end is a
// squeeze-in that needs an early hit a little wider than one drum window
// either side at Stage Tour's fixed size, and a little narrower than Clone
// Hero's widest. Neither number is a rule: the test sorts every squeeze by
// the window owner's own row (squeeze_window_ends), and requires only that
// both kinds occur.
constexpr int64_t kBeatTicks = 192;
constexpr int64_t kOneBarTicks = 8 * kBeatTicks;   // two 4/4 measures
constexpr int64_t kTwoBarsTicks = 2 * kOneBarTicks;
constexpr int64_t kActivationTick = 101 * kBeatTicks;
constexpr int64_t kFirstEndTick = kActivationTick + kTwoBarsTicks;
constexpr int64_t kNearLateTicks = 8;   // about 21 ms at 120 BPM
constexpr int64_t kFarLateTicks = 60;   // about 156 ms at 120 BPM
constexpr int64_t kNearSqinTick = kFirstEndTick + kNearLateTicks;
constexpr int64_t kFarSqinTick = kFirstEndTick + kOneBarTicks + kFarLateTicks;

Song safe_window_song() {
    std::string lines;
    for (int64_t t = 0; t <= kActivationTick; t += kBeatTicks) lines += testchart::line(t, "N 0 0");
    lines += testchart::line(kActivationTick, "N 1 0");
    lines += testchart::line(0, "S 2 384");
    lines += testchart::line(768, "S 2 384");
    lines += testchart::line(kActivationTick - kBeatTicks, "S 64 192");
    lines += testchart::line(kNearSqinTick, "N 1 0");
    lines += testchart::line(kNearSqinTick, "S 2 1");
    lines += testchart::line(kFarSqinTick, "N 1 0");
    lines += testchart::line(kFarSqinTick, "S 2 1");
    return load_songtext_chart(testchart::chart_text(testchart::section("ExpertDrums", lines)));
}

// How many of `path`'s squeeze rows read short, by the owner
// (squeeze_window_ends over `chords`), and how many timed squeezes read safe.
struct RowCount {
    int short_rows = 0;
    int safe_timed = 0;
};

RowCount count_rows(const Path& path, const ChordTimes& chords, const Song& song,
                    core::SqOutRule sqout_rule) {
    RowCount n;
    for (const Activation& act : path.walk_activations()) {
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            const std::optional<WindowEnds> row =
                squeeze_window_ends(act, k, chords, &song.timing(), sqout_rule);
            if (!row) continue;
            if (row->is_short())
                ++n.short_rows;
            else if (!act.sqinouts[k].needs_no_timing())
                ++n.safe_timed;
        }
    }
    return n;
}

}  // namespace

// Stage Tour keeps Safe paths, judged by the game's own window. The rows come
// from the window's owner (chord_times reads each chord's side through
// window_side_ms; squeeze_window_ends sums them), so the test types no window
// size. At the keep-everything band, the safe search returns exactly the
// paths with no short row: the path whose far squeeze-in the window cannot
// cover is dropped, and the path that stops after the near squeeze-in, whose
// row reads safe, is kept.
TEST_CASE("Stage Tour safe paths: a squeeze the game's window cannot cover is dropped, one it covers is kept") {
    const Song song = under_stage_tour(safe_window_song());
    const ChordTimes chords = chord_times(song);
    const ScoreGraph graph = search_graph(song, SearchSettings{});
    const core::SqOutRule sqout_rule = graph.rules().sqout_rule;
    EngineOptions off = test::wide_search();
    EngineOptions on = off;
    on.safe_paths = true;

    const std::vector<Path> plain = run_search(graph, off);
    std::set<std::string> want;
    int dropped = 0, kept_with_safe_squeeze = 0;
    for (const Path* p : flatten_paths(plain)) {
        const RowCount n = count_rows(*p, chords, song, sqout_rule);
        if (n.short_rows > 0) {
            ++dropped;
            continue;
        }
        want.insert(path_identity(*p));
        if (n.safe_timed > 0) ++kept_with_safe_squeeze;
    }
    // The chart is written to hold both kinds; without them the case checks
    // nothing.
    REQUIRE(dropped > 0);
    REQUIRE(kept_with_safe_squeeze > 0);

    // The margin the chart is written for, read from the same owner: under
    // Clone Hero's per-note window, which is wider here than the fixed
    // Stage Tour side, every one of these paths' squeeze sums reads safe
    // (not short). So the drop above comes from the game's window, not from
    // the chart.
    const Song clone_hero = safe_window_song();
    const ChordTimes clone_hero_chords = chord_times(clone_hero);
    for (const Path* p : flatten_paths(plain))
        for (const Activation& act : p->walk_activations())
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                const std::optional<WindowEnds> row = squeeze_window_ends(
                    act, k, clone_hero_chords, &clone_hero.timing(), sqout_rule);
                if (row) CHECK(row->safe_ms >= 0.0);
            }

    const std::vector<Path> safe = run_search(graph, on);
    for (const Path* p : flatten_paths(safe)) {
        CAPTURE(p->pathstring());
        CHECK(count_rows(*p, chords, song, sqout_rule).short_rows == 0);
    }
    CHECK(path_identities(safe) == want);
}
