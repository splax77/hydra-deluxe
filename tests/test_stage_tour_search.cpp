// The search under Stage Tour's rules (kStageTourRules, core/game_rules.h),
// on charts the tests write: the fill deadline Stage Tour does not have, the
// all-0 pass its caller turns off, and Safe paths judged by the game's own
// hit window. Each chart is read as Clone
// Hero's and then handed Stage Tour's table (Song::game_rules), so the one
// thing that differs between the two runs is the game.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "chart_text.h"
#include "core/game_rules.h"
#include "core/model.h"
#include "core/note_window.h"
#include "load_util.h"
#include "record_fixtures.h"
#include "search/engine.h"
#include "search/graph.h"
#include "search/pather.h"

using namespace hydra;

namespace {

// ---- the fill-deadline chart ----------------------------------------------
// 125 BPM at 480 ticks a beat makes a tick one millisecond, so a ready time
// worked out in ms is a tick. A note on every beat up to kChartEnd. The
// first phrase (kFirstPhrase) banks a bar; a second phrase at `ready` banks
// the other, which is when Star Power comes ready. Fill A ends at kFillA and
// is kFillLength (one beat) long, with enough beats after it for its Star
// Power to run inside the chart. With `second_fill`, fill C ends at kFillC
// and three more notes follow it inside that fill's Star Power, so a path
// that passes A over and activates at C scores more than one that activates
// at A.
constexpr int kResolution = 480;
constexpr double kBpm = 125.0;
constexpr int64_t kFirstPhrase = 480;
constexpr int64_t kFillA = 9600;
constexpr int64_t kFillC = 19200;
constexpr int64_t kFillLength = 480;
constexpr int64_t kChartEnd = 28800;

Song deadline_song(int64_t ready, bool second_fill = false) {
    std::vector<test::FixtureNote> notes;
    for (int64_t t = 0; t <= kChartEnd; t += kResolution) {
        test::FixtureNote n{t};
        n.phrase = t == kFirstPhrase;
        if (t == kFillA || (second_fill && t == kFillC)) n.fill_length = kFillLength;
        notes.push_back(n);
    }
    if (second_fill)
        for (const int64_t t : {kFillC + 240, kFillC + 720, kFillC + 1200}) notes.push_back({t});
    notes.push_back({ready, true, 0});
    std::sort(notes.begin(), notes.end(),
              [](const test::FixtureNote& a, const test::FixtureNote& b) { return a.tick < b.tick; });
    Song song = test::build_fixture_song(kResolution, kBpm, notes);
    REQUIRE(song.timecode(ready).ms() == static_cast<double>(ready));
    return song;
}

// Fill A's deadline under the rule SearchSettings{} searches by
// (fill_rule_for its legacy_fills), from the deadline's owner. It reads only
// the tempo map, which every deadline_song shares.
double fill_a_deadline_ms() {
    const Song timing_only = test::build_fixture_song(kResolution, kBpm, {});
    return activation_fill_deadline_ms(timing_only.timing(), kFillA, kFillLength,
                                       fill_rule_for(SearchSettings{}.legacy_fills));
}

// The chart's tick at `ms`: a tick is one millisecond, and the ms must land
// on a tick.
int64_t tick_at(double ms) {
    const int64_t tick = static_cast<int64_t>(ms);
    REQUIRE(static_cast<double>(tick) == ms);
    return tick;
}

// Does any path of the record, tied variants included, activate at `tick`?
bool activates_at(const HydraRecord& record, int64_t tick) {
    for (const Path* p : record.all_paths())
        for (const Activation& a : p->walk_activations())
            if (a.timecode.ticks() == tick) return true;
    return false;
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
    const int64_t ready = tick_at(fill_a_deadline_ms() + settings.early_fill_window_ms + 1.0);

    const Song clone_hero = deadline_song(ready);
    REQUIRE(clone_hero.game_rules == &kCloneHeroRules);
    const HydraRecord ch = analyze_chart(clone_hero, settings);
    CHECK_FALSE(activates_at(ch, kFillA));

    Song stage_tour = deadline_song(ready);
    stage_tour.game_rules = &kStageTourRules;
    const HydraRecord st = analyze_chart(stage_tour, settings);
    REQUIRE_FALSE(st.paths.empty());
    CAPTURE(st.best_path().pathstring());
    // Fill A is the chart's only fill, and activating on it doubles the notes
    // under its Star Power, so the best path is the one that activates there.
    CHECK(test::act_ticks(st.best_path()) == std::vector<int64_t>{kFillA});
}

// The all-0 pass is analyze_chart's to run (SearchSettings::allzero_pass),
// and Stage Tour's caller turns it off. Star Power comes ready twice the
// early-fill window before fill A's deadline, so A is a plain fill, and
// passing it over for the richer fill C is a skip: the best path is not
// all-0, and with the pass on the record holds a separate all-0 answer.
// With the pass off the record holds none, and the main list is unchanged.
TEST_CASE("all-0 pass off: analyze_chart returns no all-0 path and the same main list") {
    SearchSettings on;
    REQUIRE(on.allzero_pass);
    const int64_t ready = tick_at(fill_a_deadline_ms() - 2.0 * on.early_fill_window_ms);
    const Song song = deadline_song(ready, /*second_fill=*/true);

    const HydraRecord with_pass = analyze_chart(song, on);
    REQUIRE_FALSE(with_pass.paths.empty());
    CAPTURE(with_pass.best_path().pathstring());
    // Without an all-0 answer from the pass, the case checks nothing.
    REQUIRE_FALSE(with_pass.allzero_paths.empty());

    SearchSettings off = on;
    off.allzero_pass = false;
    const HydraRecord without = analyze_chart(song, off);
    CHECK(without.allzero_paths.empty());
    CHECK(best_allzero_paths(without).empty());

    std::vector<std::string> main_on, main_off;
    for (const Path* p : with_pass.all_paths()) main_on.push_back(path_identity(*p));
    for (const Path* p : without.all_paths()) main_off.push_back(path_identity(*p));
    CHECK(main_on == main_off);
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

std::set<std::string> identities(const std::vector<Path>& roots) {
    std::set<std::string> out;
    for (const Path* p : flatten_paths(roots)) out.insert(path_identity(*p));
    return out;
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
    Song song = safe_window_song();
    song.game_rules = &kStageTourRules;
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

    const std::vector<Path> safe = run_search(graph, on);
    for (const Path* p : flatten_paths(safe)) {
        CAPTURE(p->pathstring());
        CHECK(count_rows(*p, chords, song, sqout_rule).short_rows == 0);
    }
    CHECK(identities(safe) == want);
}
