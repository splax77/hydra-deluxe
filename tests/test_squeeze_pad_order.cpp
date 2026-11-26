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
#include <string>
#include <vector>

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

// A kick on every beat up to 26112, two phrases that bank two bars, a fill
// that activates them, and after the activation's end a lone-kick phrase a
// squeeze-in can reach. One kick chord after the end also holds a Blue.
std::string fast_drums() {
    std::string lines;
    for (int64_t t = 0; t <= 26112; t += 192) {
        lines += testchart::line(t, "N 0 0");
        if (t == 23808) lines += testchart::line(t, "N 3 0");
    }
    lines += testchart::line(0, "S 2 384");
    lines += testchart::line(768, "S 2 384");
    lines += testchart::line(19200, "S 64 192");
    lines += testchart::line(24768, "S 2 1");
    return lines;
}

Song fast_song() {
    return load_songbytes_chart(
        testchart::chart_bytes(testchart::section("ExpertDrums", fast_drums()), 192, "", kFastSync),
        ChartReading{});
}

std::vector<Path> every_path(const ScoreGraph& graph) {
    EngineOptions o;
    o.depth_mode = DepthMode::Points;
    o.depth_value = kKeepEveryPathBand;
    return run_search(graph, o);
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
    const std::vector<Path> paths = every_path(graph);
    REQUIRE_FALSE(paths.empty());

    int squeezes_after_end = 0;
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
                    // Only the kick of the kick-and-Blue chord is forced: its
                    // pay is that note's own share, not the chord's.
                    if (c.tick == 23808 && c.paid_by.size() == 1) {
                        CHECK(c.points.sp == c.notes[n.note_place].sp_points);
                        CHECK(c.points.sp < song.sequence[(size_t)n.chord_place].chord.count() *
                                                c.notes[n.note_place].sp_points);
                    }
                }
            }
        }
    }
    // The squeeze stays offered (G5): some path takes it.
    CHECK(squeezes_after_end > 0);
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

TEST_CASE("same-pad pay: on every corpus path nothing is forced without a late squeeze-in, and totals hold") {
    for (const std::string& file : corpus::chart_paths()) {
        const Song& song = corpus::song(file, ChartReading{});
        if (song.sequence.empty()) continue;
        CAPTURE(file);
        const ScoreGraph graph(song, kCloneHeroSpCap);
        for (const Path& path : run_search(graph, EngineOptions{})) {
            CHECK(replay_stored_path(song, path).faithful());
            for (const Activation& act : path.walk_activations()) {
                if (!late_sqins(act).empty()) continue;
                for (const BackendSqueeze& row : act.backends) CHECK(row.forced_sp_points == 0);
            }
        }
    }
}
