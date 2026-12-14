// Step 2, T2 (D20, findings 10, 12 and 255): each difficulty reads its own 2x
// kick, and the Dynamics tab counts kicks by one rule.

#include "doctest.h"

#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/dynamics_breakdown.h"
#include "chart_text.h"
#include "core/model.h"
#include "corpus_util.h"  // chart_paths
#include "difficulty_literals.h"
#include "load_util.h"
#include "midi_util.h"
#include "parse/song.h"
#include "testdata_dirs.h"  // root, testdata_root

using namespace hydra;

TEST_CASE(".mid: each difficulty reads its own 2x kick pitch, as Clone Hero does") {
    // Clone Hero (0x2155050 at 0x21555CD) flags 59, 71, 83 and 95 as
    // DoubleKick, each in its own difficulty: one below that difficulty's kick.
    // One 2x kick per difficulty, 64 ticks apart, in kLiterals' order (tests/
    // difficulty_literals.h): Expert's at tick 0, Hard's at 64, Medium's at
    // 128, Easy's at 192.
    using namespace testmidi;
    constexpr uint32_t kStep = 64;
    std::vector<std::vector<uint8_t>> ev = {track_name("PART DRUMS")};
    for (size_t i = 0; i < std::size(testdiff::kLiterals); ++i) {
        const std::vector<uint8_t> kick =
            note_on(static_cast<uint8_t>(testdiff::kLiterals[i].kick2x), 100);
        ev.push_back(i == 0 ? kick : after(kStep, kick));
    }
    ev.push_back(end_of_track());
    const std::vector<uint8_t> mid = smf_drums(concat(ev));
    for (size_t i = 0; i < std::size(testdiff::kLiterals); ++i) {
        const testdiff::Literals& w = testdiff::kLiterals[i];
        CAPTURE(w.name);
        const Song on = load_songbytes_mid(mid, ChartReading{w.d});
        CHECK(on.sequence.size() == 1);
        if (on.sequence.size() != 1) continue;
        CHECK(on.sequence[0].timecode.ticks() == static_cast<int64_t>(i * kStep));
        CHECK(on.sequence[0].chord.at(NoteColor::Kick)->is2x);
        CHECK(load_songbytes_mid(mid, ChartReading{w.d, true, false}).sequence.empty());
    }
}

TEST_CASE(".mid: Expert's 2x kick never swallows a Hard kick on the same tick") {
    // Finding 255: Hard reads only its own 2x kick (83), so Expert's 95 on
    // the same tick is dropped. With the 95 first, Hard still keeps its real
    // kick.
    using namespace testmidi;
    const std::vector<uint8_t> mid = smf_drums(concat(
        {track_name("PART DRUMS"), note_on(95, 100), note_on(84, 100),
         end_of_track()}));
    const Song hard = load_songbytes_mid(mid, ChartReading{Difficulty::Hard});
    REQUIRE(hard.sequence.size() == 1);
    REQUIRE(hard.sequence[0].chord.at(NoteColor::Kick).has_value());
    CHECK_FALSE(hard.sequence[0].chord.at(NoteColor::Kick)->is2x);
}

TEST_CASE(".chart: N 32 is a 2x kick only in the section being read") {
    const std::vector<uint8_t> data =
        testchart::chart_bytes(testchart::section("ExpertDrums", "  0 = N 32 0\n") +
                               testchart::section("HardDrums", "  192 = N 1 0\n  384 = N 32 0\n"));
    const Song on = load_songbytes_chart(data, ChartReading{Difficulty::Hard});
    REQUIRE(on.sequence.size() == 2);  // Expert's tick-0 N 32 is not Hard's
    CHECK(on.sequence[1].timecode.ticks() == 384);
    CHECK(on.sequence[1].chord.at(NoteColor::Kick)->is2x);
    CHECK(load_songbytes_chart(data, ChartReading{Difficulty::Hard, true, false}).sequence.size() ==
          1);
}

TEST_CASE("Dynamics: one kick total follows the 2x Bass setting") {
    // Every corpus chart's Expert, counted the way the Dynamics tab counts it
    // (load_dynamics_song, then count_dynamics). With 2x Bass off the kick
    // total is the Kick row alone; with it on, the Kick row plus the 2x kick
    // row; the Totals row is the pad rows plus that kick total.
    using app::DynamicsRow;
    // Corpus .chart files hold N 32 in ExpertDrums (Good Tiger - Where Are
    // the Birds, among others), so some chart has 2x kicks to count.
    int charts_with_2x = 0;
    for (const std::string& path : corpus::chart_paths()) {
        CAPTURE(path);
        const app::DynamicsBreakdown bd =
            app::count_dynamics(app::load_dynamics_song(path, ChartReading{Difficulty::Expert}, kTestFillRule));
        const app::DynamicsCounts kick = bd.row(DynamicsRow::Kick);
        const app::DynamicsCounts kick2x = bd.row(DynamicsRow::Kick2x);
        if (kick2x.all() > 0) ++charts_with_2x;
        app::DynamicsCounts both = kick;
        both += kick2x;
        CHECK(bd.kicks_total(false) == kick);
        CHECK(bd.kicks_total(true) == both);
        for (const bool bass2x : {false, true}) {
            CAPTURE(bass2x);
            app::DynamicsCounts played = bd.pads_total();
            played += bass2x ? both : kick;
            CHECK(bd.played_total(bass2x) == played);
        }
    }
    CHECK(charts_with_2x > 0);
}

TEST_CASE("Dynamics: Car Bomb - The Sentinel at Hard counts Hard's own kicks") {
    // Finding 10's chart. Hard has kicks (pitch 84) and no 2x kicks of its
    // own; Expert's 2x kick (95) shares a tick with some of them. The Dynamics
    // parse at Hard must count none of those as 2x kicks (D20).
    using app::DynamicsRow;
    const std::string path =
        corpus::root() + "/common/IB24/T7/Car Bomb - The Sentinel/notes.mid";
    const auto hard = [&](bool bass2x) {
        return app::count_dynamics(
            load_songpath(path, ChartReading{Difficulty::Hard, /*prodrums=*/true, bass2x, false}));
    };
    const app::DynamicsBreakdown bd = hard(app::kDynamicsParseBass2x);
    CHECK(bd.row(DynamicsRow::Kick).all() > 0);
    CHECK(bd.row(DynamicsRow::Kick2x).all() == 0);
    CHECK(bd.played_total(true) == bd.played_total(false));
    // Read with 2x Bass off, a kick Expert's 95 had turned into a 2x kick
    // would vanish; every Hard kick is still there.
    CHECK(hard(false).row(DynamicsRow::Kick) == bd.row(DynamicsRow::Kick));
}

// ---- D105: a 2x kick and a normal kick on one tick ------------------------

namespace {

// One character per chord: '.' no kick, 'n' a plain kick, 'x' a 2x kick.
std::string kick_row(const Song& song) {
    std::string row;
    for (const SongTimestamp& ts : song.sequence) {
        const auto& kick = ts.chord.at(NoteColor::Kick);
        row += !kick ? '.' : lane_flag(*kick) ? 'x' : 'n';
    }
    return row;
}

int note_total(const Song& song) {
    int n = 0;
    for (const SongTimestamp& ts : song.sequence) n += ts.chord.count();
    return n;
}

}  // namespace

// D105.
TEST_CASE("a 2x kick and a normal kick on one tick read as Clone Hero played songs F1 (.mid) and F2 (.chart)") {
    // The game-test songs from docs/audit/note-shuffle/game-tests (README,
    // "F1 and F2"), copied here. Nine chords, each with a red snare. Chord 3
    // has a normal kick then a 2x kick in the file, chord 5 the same pair the
    // other way round, chord 7 a 2x kick alone, chords 1 and 9 a normal kick.
    // Clone Hero 1.1 showed a kick on chords 1 and 9 only, 11 notes, with 2x
    // kick off, and one kick on chords 1, 3, 5, 7 and 9, 14 notes, with it on
    // (FINDINGS.md, "Game tests").
    const std::string dir = corpus::testdata_root() + "/kick2x_merge/";
    for (const char* file : {"notes.mid", "notes.chart"}) {
        CAPTURE(file);
        for (bool pro : {true, false}) {
            CAPTURE(pro);
            const Song off = load_songpath(
                dir + file, ChartReading{Difficulty::Expert, pro, /*bass2x=*/false, false});
            CHECK(kick_row(off) == "n.......n");
            CHECK(note_total(off) == 11);
            const Song on = load_songpath(
                dir + file, ChartReading{Difficulty::Expert, pro, /*bass2x=*/true, false});
            CHECK(kick_row(on) == "n.x.x.x.n");
            CHECK(note_total(on) == 14);
        }
    }
}

// D105.
TEST_CASE(".mid: a 2x kick merged with a normal kick keeps a ghost mark from either kick") {
    // Clone Hero ORs the two kicks' flags (0x215B8C0), so a mark on either
    // kick lands on the merged 2x kick, in both file orders. Ticks 0 and 64
    // put the ghost on the normal kick, then on the 2x kick.
    using namespace testmidi;
    const std::vector<uint8_t> mid = smf_drums(concat(
        {track_name("PART DRUMS"), text_event("[ENABLE_CHART_DYNAMICS]"),
         note_on(96, 1), note_on(95, 100),             // tick 0: ghost normal, plain 2x
         after(64, note_on(95, 1)), note_on(96, 100),  // tick 64: ghost 2x, plain normal
         end_of_track()}));
    const Song on = load_songbytes_mid(mid, ChartReading{});
    REQUIRE(on.sequence.size() == 2);
    CHECK(on.sequence[0].chord.code() == "G....");
    CHECK(on.sequence[1].chord.code() == "G....");
    // With 2x Bass off the merged kick is a 2x kick, so it goes: no chords.
    CHECK(load_songbytes_mid(mid, ChartReading{Difficulty::Expert, true, /*bass2x=*/false})
              .sequence.empty());
}

// D105.
TEST_CASE(".mid: a ghost and an accent kick on one tick merge into an accent") {
    // Clone Hero's merged kick carries both marks (0x215B8C0), and its
    // note-list builder (0x20D4BE0) plays a note with both as an accent. So
    // the merged 2x kick is an accent in both file orders.
    using namespace testmidi;
    const std::vector<uint8_t> mid = smf_drums(concat(
        {track_name("PART DRUMS"), text_event("[ENABLE_CHART_DYNAMICS]"),
         note_on(96, 127), note_on(95, 1),             // tick 0: accent normal, ghost 2x
         after(64, note_on(95, 1)), note_on(96, 127),  // tick 64: ghost 2x, accent normal
         end_of_track()}));
    const Song on = load_songbytes_mid(mid, ChartReading{});
    REQUIRE(on.sequence.size() == 2);
    CHECK(on.sequence[0].chord.code() == "A....");
    CHECK(on.sequence[1].chord.code() == "A....");
    // With 2x Bass off the merged kick is a 2x kick, so it goes: no chords.
    CHECK(load_songbytes_mid(mid, ChartReading{Difficulty::Expert, true, /*bass2x=*/false})
              .sequence.empty());
}

TEST_CASE(".chart: a pad with both an accent and a ghost marker is an accent") {
    // The game ORs both markers onto the chart note and plays it as an
    // accent (0x20D4BE0), whichever marker comes first. Tick 0 has the
    // accent marker first, tick 192 the ghost marker first; both on red.
    const std::vector<uint8_t> data = testchart::chart_bytes(testchart::section(
        "ExpertDrums",
        "  0 = N 1 0\n  0 = N 34 0\n  0 = N 40 0\n"
        "  192 = N 1 0\n  192 = N 40 0\n  192 = N 34 0\n"));
    for (bool pro : {true, false}) {
        CAPTURE(pro);
        const Song song = load_songbytes_chart(data, ChartReading{Difficulty::Expert, pro, true});
        CHECK(song.sequence.size() == 2);
        if (song.sequence.size() != 2) continue;
        CHECK(song.sequence[0].chord.code() == ".a...");
        CHECK(song.sequence[1].chord.code() == ".a...");
    }
}

// D105.
TEST_CASE(".mid: a kick the 2x Bass setting removes leaves no mark before the dynamics tag") {
    // The Dynamics tab counts ghost and accent velocities read before a late
    // [ENABLE_CHART_DYNAMICS] tag. A kick that 2x Bass off removes is never
    // priced, so its mark doesn't count, wherever the tag sits.
    using namespace testmidi;
    SUBCASE("the tag on a later tick") {
        const std::vector<uint8_t> mid = smf_drums(concat(
            {track_name("PART DRUMS"),
             note_on(96, 1), note_on(95, 100), note_on(97, 100),  // tick 0
             after(64, note_on(97, 1)),                           // tick 64: ghost red
             after(64, text_event("[ENABLE_CHART_DYNAMICS]")), note_on(97, 100),
             end_of_track()}));
        const Song off =
            load_songbytes_mid(mid, ChartReading{Difficulty::Expert, true, /*bass2x=*/false});
        CHECK(off.dynamics_marks_before_tag == 1);
        REQUIRE(off.dynamics_late_tag_tick.has_value());
        CHECK(*off.dynamics_late_tag_tick == 128);
        CHECK(load_songbytes_mid(mid, ChartReading{}).dynamics_marks_before_tag == 2);
    }
    SUBCASE("the tag between the two kicks on their own tick") {
        const std::vector<uint8_t> mid = smf_drums(concat(
            {track_name("PART DRUMS"), note_on(96, 1),
             text_event("[ENABLE_CHART_DYNAMICS]"), note_on(95, 100), note_on(97, 100),
             end_of_track()}));
        const Song off =
            load_songbytes_mid(mid, ChartReading{Difficulty::Expert, true, /*bass2x=*/false});
        CHECK(off.dynamics_marks_before_tag == 0);
        CHECK_FALSE(off.dynamics_late_tag_tick.has_value());
        const Song on = load_songbytes_mid(mid, ChartReading{});
        CHECK(on.dynamics_marks_before_tag == 1);
        CHECK(on.dynamics_late_tag_tick == std::optional<int64_t>(0));
    }
}
