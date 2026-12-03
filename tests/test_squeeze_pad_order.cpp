// The same-pad pay (forced_sp_points, core/scoring.h): a squeeze-in whose
// chord sits after its window's final end is hit while Star Power is on, and
// so is every earlier note on its pads, so the window pays them. The written
// chart runs at a tempo where one Star Power bar is shorter than the squeeze
// horizon, so a late squeeze-in's moved end lands before its chord. Each case
// reads that chart with the real parser and runs the real search and replay.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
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

// The squeeze-out rule and the same-pad rule never meet on a searched path:
// for each window of each path, no squeeze-in forces the window's
// squeezed-out chord (sqin_forces_sqout), the forced-points owner runs, and
// the replay runs. Returns how many windows had any forced chord, so a caller
// can require the check was not empty.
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
            const std::vector<int64_t> sqins = sqin_phrase_ticks(act);
            for (const int64_t sq : sqins) {
                CAPTURE(sq);
                CHECK_FALSE(sqin_forces_sqout(chords, sq, *end, act.sqout_tick));
            }
            std::vector<ForcedSpRow> forced;
            CHECK_NOTHROW(forced = forced_sp_points(chords, table.rows, sqins, *end,
                                                    act.sqout_tick, rule));
            if (!forced.empty()) ++forcing;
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

TEST_CASE("forced_sp_points: each row names the notes it pays, and a forced-only payment carries them") {
    // Each row's notes are the squeezed chord's every note or the notes the
    // same-pad order drags (hit_before); a kick-and-Blue chord past the
    // leeway is dragged by its kick alone, so its row and its replay payment
    // name only the kick.
    const Song song = fast_song();
    const ScoreGraph graph(song, kCloneHeroSpCap);
    const ChordTimes chords = chord_times(song);
    const core::SqOutRule rule = graph.rules().sqout_rule;
    const ChordScoreTable table = chord_score_table(song, rule);
    const double lw = graph.rules().backend_leeway_ms;
    int partial = 0;
    for (const Path& path : every_path(graph)) {
        CAPTURE(path.pathstring());
        const PathReplay r = replay_stored_path(song, path);
        for (const Activation& act : path.walk_activations()) {
            const std::vector<int64_t> late = late_sqins(act);
            if (late.empty()) continue;
            const int64_t end = *act.deact_tick();
            const std::vector<ForcedSpRow> forced =
                forced_sp_points(chords, table.rows, sqin_phrase_ticks(act), end, act.sqout_tick, rule);
            // The notes each row should name: every note of a squeezed chord,
            // and each dragged note.
            std::map<int64_t, std::set<size_t>> expect;
            for (const int64_t sq : late) {
                const int place = *chords.at(sq);
                for (size_t k = 0; k < song.sequence[(size_t)place].chord.note_list(true).size(); ++k)
                    expect[sq].insert(k);
                for (const PadOrderNote& n : hit_before(chords, place, end))
                    expect[chords.ticks[(size_t)n.chord_place]].insert(n.note_place);
            }
            for (const ForcedSpRow& f : forced) {
                CAPTURE(f.tick);
                const auto e = expect.find(f.tick);
                REQUIRE(e != expect.end());
                CHECK(f.notes == std::vector<size_t>(e->second.begin(), e->second.end()));
                const ReplayChord& c = r.result.chords[(size_t)*chords.at(f.tick)];
                for (const ReplayPayment& p : c.paid_by) {
                    if (p.act_tick != act.timecode.ticks() || p.deact_tick != end) continue;
                    if (core::counted_without_squeeze(p.offset_ms, lw)) {
                        // Counted by its offset: the window pays the whole chord.
                        CHECK(p.forced_notes.empty());
                    } else {
                        CHECK(p.forced_notes == f.notes);
                        if (f.notes.size() < c.notes.size()) ++partial;
                    }
                }
            }
        }
    }
    // Some chord was paid for only part of its notes.
    CHECK(partial > 0);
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

namespace {

// The kick-and-Blue chord one beat after the first kick after the fill: a
// lone-kick squeeze-in after an end at kAfterFillTick drags its kick.
constexpr int64_t kDraggedTick = kAfterFillTick + 192;
// A lone Blue between the end and the lone-kick phrase, off the beat grid.
constexpr int64_t kLoneBlueTick = 20000;

// fast_song with the lone Blue added: a chord after the end that shares no
// pad with the lone-kick squeeze-in.
Song lone_blue_song() { return fast_drum_song(fast_drums() + testchart::line(kLoneBlueTick, "N 3 0")); }

bool has_row(const std::vector<ForcedSpRow>& forced, int64_t tick) {
    for (const ForcedSpRow& f : forced)
        if (f.tick == tick) return true;
    return false;
}

}  // namespace

// The squeeze-in at the lone-kick phrase is after an end at the first kick
// after the fill, and forces its own chord and the kicks dragged before it.
// When the window's squeezed-out chord is one of those, the owner returns
// instead of failing: that chord gets no row, and every other row is the one
// it gets with no squeezed-out chord. A squeezed-in tick that names no chord
// still throws.
TEST_CASE("forced_sp_points: a forced squeezed-out chord gets no row; a tick that is no chord throws") {
    const Song song = fast_song();
    const core::SqOutRule rule = core::SqOutRule::FirstNote;
    const ChordTimes chords = chord_times(song);
    const ChordScoreTable table = chord_score_table(song, rule);
    const int64_t end = kAfterFillTick;
    const std::vector<ForcedSpRow> plain =
        forced_sp_points(chords, table.rows, {kLoneKickTick}, end, std::nullopt, rule);
    REQUIRE(has_row(plain, kLoneKickTick));
    REQUIRE(has_row(plain, kDraggedTick));
    for (const int64_t sqout : {kLoneKickTick, kDraggedTick}) {
        CAPTURE(sqout);
        std::vector<ForcedSpRow> with_sqout;
        REQUIRE_NOTHROW(with_sqout = forced_sp_points(chords, table.rows, {kLoneKickTick}, end,
                                                      std::optional<int64_t>(sqout), rule));
        CHECK_FALSE(has_row(with_sqout, sqout));
        CHECK(with_sqout.size() + 1 == plain.size());
        for (const ForcedSpRow& f : plain) {
            if (f.tick == sqout) continue;
            CAPTURE(f.tick);
            CHECK(has_row(with_sqout, f.tick));
            CHECK(forced_on(with_sqout, f.tick) == f.sp_points);
        }
    }
    CHECK_THROWS_AS(forced_sp_points(chords, table.rows, {kLoneKickTick + 1}, end, std::nullopt, rule),
                    std::logic_error);
}

// The lone-kick squeeze-in after an end at the first kick after the fill
// forces its own chord and the dragged kicks, so a squeezed-out chord there
// is forced. A chord on another pad is not, and neither is a kick at or
// before the end, which the same pad walk would reach from an earlier end.
TEST_CASE("sqin_forces_sqout: true for a chord the squeeze-in forces, false off its pads or at the end") {
    const Song song = lone_blue_song();
    const ChordTimes chords = chord_times(song);
    const int64_t end = kAfterFillTick;
    const int64_t before_end = kAfterFillTick - 192;
    REQUIRE(chords.at(kLoneBlueTick));
    CHECK(sqin_forces_sqout(chords, kLoneKickTick, end, kLoneKickTick));
    CHECK(sqin_forces_sqout(chords, kLoneKickTick, end, kDraggedTick));
    CHECK_FALSE(sqin_forces_sqout(chords, kLoneKickTick, end, kLoneBlueTick));
    CHECK_FALSE(sqin_forces_sqout(chords, kLoneKickTick, end, std::nullopt));

    // The kicks at and before the end share the kick pad: from an end one
    // beat further back, the same squeeze-in drags both. So only the end
    // keeps them out.
    const int place = *chords.at(kLoneKickTick);
    bool drags_at = false;
    bool drags_before = false;
    for (const PadOrderNote& n : hit_before(chords, place, before_end - 192)) {
        drags_at = drags_at || chords.ticks[(size_t)n.chord_place] == end;
        drags_before = drags_before || chords.ticks[(size_t)n.chord_place] == before_end;
    }
    REQUIRE(drags_at);
    REQUIRE(drags_before);
    CHECK_FALSE(sqin_forces_sqout(chords, kLoneKickTick, end, end));
    CHECK_FALSE(sqin_forces_sqout(chords, kLoneKickTick, end, before_end));
}
