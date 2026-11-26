// The same-pad pay (forced_sp_points, core/scoring.h): a squeeze-in whose
// chord sits after its window's final end is hit while Star Power is on, and
// so is every earlier note on its pads, so the window pays them. The written
// chart runs at a tempo where one Star Power bar is shorter than the squeeze
// horizon, so a late squeeze-in's moved end lands before its chord. Each case
// reads that chart with the real parser and runs the real search and replay.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "chart_text.h"
#include "core/backend_value.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"
#include "core/replay.h"
#include "core/scoring.h"
#include "corpus_util.h"
#include "load_util.h"
#include "parse/chart_reading.h"
#include "record_fixtures.h"
#include "search/engine.h"
#include "search/graph.h"

using namespace hydra;

namespace {

// 6000 BPM: a beat (192 ticks) is 10 ms, so one Star Power bar is far
// inside the squeeze horizon (kSqueezeWindowMs).
const std::string kFastSync = "  0 = TS 4\n  0 = B 6000000\n";

// Positions in the written chart: the first kick after the fill, and the
// lone-kick phrase a squeeze-in can reach.
constexpr int64_t kAfterFillTick = 19584;
constexpr int64_t kLoneKickTick = 24768;

// A kick on every beat up to 26112, two phrases that bank two bars, a fill
// that activates them, and after the activation's end a lone-kick phrase a
// squeeze-in can reach. Every kick from after the fill to just before that
// phrase also holds a Blue, so wherever the final end lands in that stretch,
// the kicks a late squeeze-in drags are chords with a note on another pad.
std::string fast_drums() {
    std::string lines;
    for (int64_t t = 0; t <= 26112; t += 192) {
        lines += testchart::line(t, "N 0 0");
        if (t >= kAfterFillTick && t < kLoneKickTick) lines += testchart::line(t, "N 3 0");
    }
    lines += testchart::line(0, "S 2 384");
    lines += testchart::line(768, "S 2 384");
    lines += testchart::line(19200, "S 64 192");
    lines += testchart::line(kLoneKickTick, "S 2 1");
    return lines;
}

Song fast_drum_song(const std::string& drums) {
    return load_songbytes_chart(
        testchart::chart_bytes(testchart::section("ExpertDrums", drums), 192, "", kFastSync),
        ChartReading{});
}

Song fast_song() { return fast_drum_song(fast_drums()); }

// The same chart with a kick every 32 ticks (under 2 ms here, so less than
// the leeway, Rules::backend_leeway_ms) from after the fill to just before
// the lone-kick phrase. Wherever the final end lands in that stretch, one of
// these kicks sits after it and inside the leeway, and the late squeeze-in
// on the kick pad drags it.
Song dense_song() {
    std::string extra;
    for (int64_t t = kAfterFillTick; t < kLoneKickTick; t += 32)
        if (t % 192 != 0) extra += testchart::line(t, "N 0 0");
    return fast_drum_song(fast_drums() + extra);
}

// The same chart with a second lone-kick phrase after the first. Squeezing
// both in moves the end past the first one and the kicks it dragged.
Song two_sqin_song() { return fast_drum_song(fast_drums() + testchart::line(25344, "S 2 1")); }

std::vector<Path> every_path(const ScoreGraph& graph) { return run_search(graph, test::wide_search()); }

// One doubling of the chord at `place`: the whole chord's Star Power points
// from the scoring owner, at the combo the chart's table holds before it.
int one_doubling(const Song& song, const ChordScoreTable& table, int place) {
    return category_scores(song.sequence[(size_t)place].chord, table.rows[(size_t)place].combo_before)
        .sp;
}

// The squeeze-out rule and the same-pad rule never meet: for each window of
// each path, the forced-points owner runs without throwing (it throws when a
// forced chord is the squeezed-out one), no forced chord is the window's
// squeezed-out chord, and the replay runs. Returns how many windows had any
// forced chord, so a caller can require the check was not empty.
int check_rules_apart(const Song& song, const std::vector<const Path*>& paths,
                      core::SqOutRule rule) {
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, rule);
    int forcing = 0;
    for (const Path* path : paths) {
        const std::string text = path->pathstring();
        CAPTURE(text);
        for (const Activation& act : path->walk_activations()) {
            const std::optional<int64_t> end = act.deact_tick();
            if (!end) continue;
            std::vector<ForcedSpRow> forced;
            CHECK_NOTHROW(forced = forced_sp_points(chords, table.rows, sqin_phrase_ticks(act), *end,
                                                    act.sqout_tick, rule));
            if (!forced.empty()) ++forcing;
            for (const ForcedSpRow& f : forced) CHECK(act.sqout_tick != std::optional<int64_t>(f.tick));
        }
        CHECK_NOTHROW(replay_stored_path(song, *path));
    }
    return forcing;
}

// The squeezed-in ticks of `act` that sit after its end (core::after_sp_end).
std::vector<int64_t> late_sqins(const Activation& act) {
    std::vector<int64_t> out;
    const std::optional<int64_t> end = act.deact_tick();
    if (!end) return out;
    for (const int64_t t : sqin_phrase_ticks(act))
        if (core::after_sp_end(t, *end)) out.push_back(t);
    return out;
}

bool paid_by_window(const ReplayChord& c, const Activation& act) {
    for (const ReplayPayment& p : c.paid_by)
        if (p.act_tick == act.timecode.ticks() && p.deact_tick == *act.deact_tick()) return true;
    return false;
}

}  // namespace

TEST_CASE("same-pad pay: the squeezed chord and each earlier kick after the end are paid, by note") {
    const Song song = fast_song();
    const ScoreGraph graph(song, kCloneHeroSpCap);
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, graph.rules().sqout_rule);
    const double lw = graph.rules().backend_leeway_ms;
    const std::vector<Path> paths = every_path(graph);
    REQUIRE_FALSE(paths.empty());

    int squeezes_after_end = 0;
    int kick_blue_forced = 0;
    for (const Path& path : paths) {
        CAPTURE(path.pathstring());
        const PathReplay r = replay_stored_path(song, path);
        // G3: the search's score is the replay's.
        CHECK(r.faithful());
        for (const Activation& act : path.walk_activations()) {
            const std::vector<int64_t> late = late_sqins(act);
            if (late.empty()) continue;
            ++squeezes_after_end;
            const int64_t end = *act.deact_tick();
            for (const int64_t sq : late) {
                const int place = *chords.at(sq);
                CHECK(paid_by_window(r.result.chords[(size_t)place], act));
                for (const PadOrderNote& n : hit_before(chords, place, end)) {
                    const ReplayChord& c = r.result.chords[(size_t)n.chord_place];
                    CHECK(paid_by_window(c, act));
                    // Only the kick of a kick-and-Blue chord is forced: its
                    // pay is that note's own share, not the chord's. A chord
                    // the leeway already counts is paid whole by its offset,
                    // and one past the squeezed-out chord is paid nothing,
                    // so neither is this check's.
                    const Chord& chord = song.sequence[(size_t)n.chord_place].chord;
                    if (chord.count() < 2 || c.paid_by.size() != 1 ||
                        core::counted_without_squeeze(c.paid_by[0].offset_ms, lw) ||
                        core::sqout_position(c.tick, act.sqout_tick) == core::SqOutPosition::After)
                        continue;
                    ++kick_blue_forced;
                    std::vector<CategoryScores> per_note;
                    const CategoryScores whole =
                        category_scores(chord, table.rows[(size_t)n.chord_place].combo_before,
                                        &per_note, graph.rules().sqout_rule);
                    CHECK(c.points.sp == per_note[n.note_place].sp);
                    CHECK(c.points.sp < whole.sp);
                }
            }
        }
    }
    // The squeeze stays offered (G5): some path takes it.
    CHECK(squeezes_after_end > 0);
    // Some forced kick-and-Blue chord past the leeway was checked.
    CHECK(kick_blue_forced > 0);
}

TEST_CASE("same-pad pay: a forced Backend row reads counted, and its Points cell is the engine's price") {
    const Song song = fast_song();
    const ScoreGraph graph(song, kCloneHeroSpCap);
    const double lw = core::default_rules().backend_leeway_ms;
    int forced_rows = 0;
    for (const Path& path : every_path(graph)) {
        for (const Activation& act : path.walk_activations()) {
            for (const BackendSqueeze& row : act.backends) {
                if (row.forced_sp_points == 0) continue;
                ++forced_rows;
                const double off = row.offset();
                CHECK(core::backend_row_value(off, row.sp_points, row.sqout_sp_points,
                                              core::sqout_position(row.timecode.ticks(), act.sqout_tick),
                                              lw, row.forced_sp_points) > 0);
                CHECK(backend_row_timing(off, false, lw, row.forced_sp_points) == 0.0);
                CHECK(row.summarystr(false, std::nullopt, lw).find("(uncounted)") == std::string::npos);
            }
        }
    }
    CHECK(forced_rows > 0);
}

TEST_CASE("notes_sp_points: one place is that note's share, every place is the chord's") {
    const Song song = fast_song();
    const ChordScoreTable table = chord_score_table(song, core::SqOutRule::FirstNote);
    for (size_t i = 0; i < song.sequence.size(); ++i) {
        const Chord& chord = song.sequence[i].chord;
        if (chord.count() < 2) continue;
        std::vector<CategoryScores> per_note;
        const CategoryScores whole = category_scores(chord, table.rows[i].combo_before, &per_note);
        CHECK(notes_sp_points(per_note, {0}) == per_note[0].sp);
        CHECK(notes_sp_points(per_note, {0, 1}) == whole.sp);
    }
}

// Every path the app's default analysis stores for each corpus chart, the
// record test_replay's corpus walk reads too (corpus::analyzed caches it).
TEST_CASE("same-pad pay: on every corpus path nothing is forced without a late squeeze-in, and totals hold") {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int paths = 0;
    for (const std::string& file : corpus::chart_paths()) {
        const Song& song = corpus::song(file, cfg.reading());
        if (song.sequence.empty()) continue;
        CAPTURE(file);
        for (const Path* path : corpus::analyzed(file, cfg).all_paths()) {
            ++paths;
            CHECK(replay_stored_path(song, *path).faithful());
            for (const Activation& act : path->walk_activations()) {
                if (!late_sqins(act).empty()) continue;
                for (const BackendSqueeze& row : act.backends) CHECK(row.forced_sp_points == 0);
            }
        }
    }
    CHECK(paths > 0);
}

// G4: a kick dragged by a late squeeze-in that also sits inside the leeway
// after the final end is counted by its offset already, so the forced points
// add nothing and the chord's Star Power points are one doubling.
TEST_CASE("same-pad pay: a dragged note inside the leeway of the final end is paid once") {
    const Song song = dense_song();
    const ScoreGraph graph(song, kCloneHeroSpCap);
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, graph.rules().sqout_rule);
    const double lw = graph.rules().backend_leeway_ms;
    const std::vector<Path> roots = every_path(graph);
    int in_leeway = 0;
    for (const Path* path : flatten_paths(roots)) {
        const std::string text = path->pathstring();
        CAPTURE(text);
        const PathReplay r = replay_stored_path(song, *path);
        CHECK(r.faithful());
        for (const Activation& act : path->walk_activations()) {
            if (late_sqins(act).empty()) continue;
            for (const BackendSqueeze& row : act.backends) {
                const double off = row.offset();
                // Forced, after the end, and counted by the offset alone.
                if (row.forced_sp_points == 0 || core::paid_by_sp_walk(off) ||
                    !core::counted_without_squeeze(off, lw))
                    continue;
                ++in_leeway;
                const core::SqOutPosition pos =
                    core::sqout_position(row.timecode.ticks(), act.sqout_tick);
                CHECK(core::backend_row_value(off, row.sp_points, row.sqout_sp_points, pos, lw,
                                              row.forced_sp_points) ==
                      core::backend_row_value(off, row.sp_points, row.sqout_sp_points, pos, lw));
                const int place = *chords.at(row.timecode.ticks());
                const ReplayChord& c = r.result.chords[(size_t)place];
                REQUIRE(c.paid_by.size() == 1);
                CHECK(paid_by_window(c, act));
                CHECK(c.points.sp == one_doubling(song, table, place));
            }
        }
    }
    CHECK(in_leeway > 0);
}

// A late squeeze-in whose moved end lands before its chord drags the kicks
// before it; a second squeeze-in then moves the final end past them all.
// The final end's walk pays them, so the forced-points owner returns nothing
// for them, each is paid one doubling, and the search's total is the
// replay's (G3).
TEST_CASE("same-pad pay: a second squeeze-in that moves the end past the dragged notes adds nothing") {
    const Song song = two_sqin_song();
    const ScoreGraph graph(song, kCloneHeroSpCap);
    const core::SqOutRule rule = graph.rules().sqout_rule;
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, rule);
    const std::vector<Path> roots = every_path(graph);
    int covered = 0;
    for (const Path* path : flatten_paths(roots)) {
        const std::string text = path->pathstring();
        CAPTURE(text);
        const PathReplay r = replay_stored_path(song, *path);
        CHECK(r.faithful());
        for (const Activation& act : path->walk_activations()) {
            const std::optional<int64_t> end = act.deact_tick();
            if (!end) continue;
            const std::vector<ForcedSpRow> forced = forced_sp_points(
                chords, table.rows, sqin_phrase_ticks(act), *end, act.sqout_tick, rule);
            for (const SpEndStep& step : act.sp_end_steps) {
                // A squeeze-in that was late where it was taken (its own
                // moved end is before its chord) but that the final end
                // reaches.
                if (!is_sqin_kind(step.kind) || !core::after_sp_end(step.tick, step.end_tick) ||
                    core::after_sp_end(step.tick, *end))
                    continue;
                ++covered;
                const int place = *chords.at(step.tick);
                std::vector<int> dragged{place};
                for (const PadOrderNote& n : hit_before(chords, place, step.end_tick))
                    dragged.push_back(n.chord_place);
                for (const int d : dragged) {
                    const ReplayChord& c = r.result.chords[(size_t)d];
                    CAPTURE(c.tick);
                    CHECK(forced_on(forced, c.tick) == 0);
                    REQUIRE(c.paid_by.size() == 1);
                    CHECK(paid_by_window(c, act));
                    CHECK(c.points.sp == one_doubling(song, table, d));
                }
            }
        }
    }
    CHECK(covered > 0);
}

// The squeeze-out rule and the same-pad rule never meet (check_rules_apart),
// on every path of the written charts, where some window forces a chord, and
// on every stored path of every corpus chart at the app's default settings.
TEST_CASE("same-pad pay: no chord is both a window's squeezed-out chord and one it forces") {
    using MakeSong = Song (*)();
    const MakeSong written[] = {fast_song, dense_song, two_sqin_song};
    for (const MakeSong make : written) {
        const Song song = make();
        const ScoreGraph graph(song, kCloneHeroSpCap);
        const std::vector<Path> roots = every_path(graph);
        CHECK(check_rules_apart(song, flatten_paths(roots), graph.rules().sqout_rule) > 0);
    }
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const std::string& file : corpus::chart_paths()) {
        const Song& song = corpus::song(file, cfg.reading());
        if (song.sequence.empty()) continue;
        CAPTURE(file);
        check_rules_apart(song, corpus::analyzed(file, cfg).all_paths(), cfg.rules.sqout_rule);
    }
}

// The two loud failures of the forced-points owner: a forced chord that is
// the window's squeezed-out chord, and a squeezed-in tick that names no chord.
// The squeeze-in at the lone-kick phrase is after an end at the first kick
// after the fill, and forces its own chord.
TEST_CASE("forced_sp_points: a forced squeezed-out chord, or a tick that is no chord, throws") {
    const Song song = fast_song();
    const core::SqOutRule rule = core::SqOutRule::FirstNote;
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, rule);
    const int64_t end = kAfterFillTick;
    CHECK_FALSE(forced_sp_points(chords, table.rows, {kLoneKickTick}, end, std::nullopt, rule).empty());
    CHECK_THROWS_AS(
        forced_sp_points(chords, table.rows, {kLoneKickTick}, end, std::optional<int64_t>(kLoneKickTick), rule),
        std::logic_error);
    CHECK_THROWS_AS(forced_sp_points(chords, table.rows, {kLoneKickTick + 1}, end, std::nullopt, rule),
                    std::logic_error);
}
