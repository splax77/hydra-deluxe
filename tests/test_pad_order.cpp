// Chart order on one pad (core/pad_order.h): which earlier notes a press on a
// chord's pads has to hit first, whether a hit moved off its chord's time
// leaves every nearby same-pad note a moment to be hit, where a press can
// first reach its note, and the range solver. Each case writes a
// .chart, or reads a corpus chart (testdata/input), with the real parser at a
// named song speed where it matters, and asks the pad-order functions about
// the parsed chords.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "chart_text.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"
#include "core/scoring.h"
#include "core/squeeze_split.h"
#include "corpus_util.h"
#include "load_util.h"
#include "parse/chart_reading.h"

using namespace hydra;

namespace {

// The parsed chords of a chart whose [ExpertDrums] section holds `lines`.
ChordTimes drum_chords(const std::string& lines, const ChartReading& reading = ChartReading{}) {
    const std::vector<uint8_t> data = testchart::chart_bytes(testchart::section("ExpertDrums", lines));
    return chord_times(load_songbytes_chart(data, reading));
}

ChordTimes drums_with_pro(const std::string& lines, bool pro) {
    ChartReading reading;
    reading.prodrums = pro;
    return drum_chords(lines, reading);
}

// The parsed chords of the same section read at song speed `speed_percent`.
ChordTimes drums_at_speed(const std::string& lines, int speed_percent) {
    ChartReading reading;
    reading.speed_percent = speed_percent;
    return drum_chords(lines, reading);
}

// The earliest and latest judge time of the chord at `place`, from the list's
// own window sides.
double opens_ms(const ChordTimes& chords, int place) {
    const size_t p = static_cast<size_t>(place);
    return first_judge_ms(chords.ms[p], chords.sides_ms[p]);
}
double closes_ms(const ChordTimes& chords, int place) {
    const size_t p = static_cast<size_t>(place);
    return last_judge_ms(chords.ms[p], chords.sides_ms[p]);
}

// The note a PadOrderNote names.
ChordNote note_at(const ChordTimes& chords, const PadOrderNote& n) {
    return chords.chords[static_cast<size_t>(n.chord_place)].note_list(true)[n.note_place];
}

// The place of the chord on `tick`; the case's chart puts one there.
int chord_place_on(const ChordTimes& chords, int64_t tick) {
    const std::optional<int> place = chords.at(tick);
    REQUIRE(place.has_value());
    return *place;
}

// The parsed note of `color` in the chord on `tick`.
ChordNote note_of(const ChordTimes& chords, int64_t tick, NoteColor color) {
    const std::optional<ChordNote>& note = chords.chords[static_cast<size_t>(chord_place_on(chords, tick))].at(color);
    REQUIRE(note.has_value());
    return *note;
}

// Whether `out` names the note of `color` in the chord on `tick`.
bool returns(const ChordTimes& chords, const std::vector<PadOrderNote>& out, int64_t tick, NoteColor color) {
    const int place = chord_place_on(chords, tick);
    for (const PadOrderNote& n : out)
        if (n.chord_place == place && note_at(chords, n).colortype == color) return true;
    return false;
}

}  // namespace

TEST_CASE("hit_before: a kick run returns every earlier kick after the tick, and not a Blue in one of them") {
    const ChordTimes chords = drum_chords(
        "  192 = N 0 0\n"
        "  384 = N 0 0\n  384 = N 3 0\n"
        "  576 = N 0 0\n"
        "  768 = N 0 0\n"
        "  960 = N 0 0\n");
    // The Blue is on another pad than the kick, by the game's lane bit.
    REQUIRE_FALSE(same_pad(note_of(chords, 384, NoteColor::Blue), note_of(chords, 960, NoteColor::Kick)));
    REQUIRE(lane_bit(note_of(chords, 384, NoteColor::Blue)) != lane_bit(note_of(chords, 960, NoteColor::Kick)));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 960), 0);
    CHECK(out.size() == 4);
    for (int64_t tick : {192, 384, 576, 768}) {
        CAPTURE(tick);
        CHECK(returns(chords, out, tick, NoteColor::Kick));
    }
    CHECK_FALSE(returns(chords, out, 384, NoteColor::Blue));
    // The chord's own kick is the caller's to add.
    CHECK_FALSE(returns(chords, out, 960, NoteColor::Kick));
    // Chart order: each returned note's chord is no earlier than the one before.
    for (size_t i = 1; i < out.size(); ++i) CHECK(out[i - 1].chord_place <= out[i].chord_place);
}

TEST_CASE("hit_before: a yellow cymbal before a yellow tom shares its pad only with Pro Drums off") {
    const std::string lines =
        "  192 = N 2 0\n  192 = N 66 0\n"
        "  384 = N 2 0\n";

    // Pro Drums on: the parser keeps the cymbal, its lane bit differs from the
    // tom's, and the press on the tom need not hit it first.
    const ChordTimes pro = drums_with_pro(lines, true);
    const ChordNote pro_cymbal = note_of(pro, 192, NoteColor::Yellow);
    const ChordNote pro_tom = note_of(pro, 384, NoteColor::Yellow);
    REQUIRE(pro_cymbal.is_cymbal());
    REQUIRE_FALSE(pro_tom.is_cymbal());
    REQUIRE(lane_bit(pro_cymbal) != lane_bit(pro_tom));
    CHECK_FALSE(same_pad(pro_cymbal, pro_tom));
    CHECK(hit_before(pro, chord_place_on(pro, 384), 0).empty());

    // Pro Drums off: the parser drops the cymbal flag (cymbal_counts), the two
    // notes get one lane bit, and the cymbal is returned for the tom.
    const ChordTimes plain = drums_with_pro(lines, false);
    const ChordNote plain_cymbal = note_of(plain, 192, NoteColor::Yellow);
    const ChordNote plain_tom = note_of(plain, 384, NoteColor::Yellow);
    REQUIRE_FALSE(plain_cymbal.is_cymbal());
    REQUIRE(lane_bit(plain_cymbal) == lane_bit(plain_tom));
    CHECK(same_pad(plain_cymbal, plain_tom));
    const std::vector<PadOrderNote> out = hit_before(plain, chord_place_on(plain, 384), 0);
    CHECK(out.size() == 1);
    CHECK(returns(plain, out, 192, NoteColor::Yellow));
}

TEST_CASE("hit_before: a double kick before a kick is returned, because the two share a pad") {
    const ChordTimes chords = drum_chords(
        "  192 = N 32 0\n"
        "  384 = N 0 0\n");
    const ChordNote twox = note_of(chords, 192, NoteColor::Kick);
    const ChordNote kick = note_of(chords, 384, NoteColor::Kick);
    REQUIRE(twox.is2x);
    REQUIRE_FALSE(kick.is2x);
    REQUIRE(lane_bit(twox) == lane_bit(kick));
    CHECK(same_pad(twox, kick));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 384), 0);
    CHECK(out.size() == 1);
    CHECK(returns(chords, out, 192, NoteColor::Kick));
}

TEST_CASE("hit_before: a note at or before the tick, or after the chord, is never returned") {
    const ChordTimes chords = drum_chords(
        "  0 = N 0 0\n"
        "  192 = N 0 0\n"
        "  384 = N 0 0\n"
        "  576 = N 0 0\n"
        "  768 = N 0 0\n");
    // The tick is the second kick's own: that kick is at it, not after it.
    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 576), 192);
    CHECK(out.size() == 1);
    CHECK(returns(chords, out, 384, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 0, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 192, NoteColor::Kick));
    CHECK_FALSE(returns(chords, out, 768, NoteColor::Kick));

    // A tick at or past every earlier chord leaves nothing to hit first.
    CHECK(hit_before(chords, chord_place_on(chords, 576), 384).empty());
    // A place that is not in the list is refused.
    CHECK_THROWS_AS(hit_before(chords, static_cast<int>(chords.chords.size()), 0), std::out_of_range);
    CHECK_THROWS_AS(hit_before(chords, -1, 0), std::out_of_range);
}

TEST_CASE("hit_before: a chord on two pads returns earlier notes on either pad") {
    const ChordTimes chords = drum_chords(
        "  192 = N 0 0\n"
        "  384 = N 1 0\n"
        "  576 = N 2 0\n"
        "  768 = N 0 0\n  768 = N 1 0\n");
    REQUIRE(lane_bit(note_of(chords, 576, NoteColor::Yellow)) != lane_bit(note_of(chords, 768, NoteColor::Kick)));
    REQUIRE(lane_bit(note_of(chords, 576, NoteColor::Yellow)) != lane_bit(note_of(chords, 768, NoteColor::Red)));

    const std::vector<PadOrderNote> out = hit_before(chords, chord_place_on(chords, 768), 0);
    CHECK(out.size() == 2);
    CHECK(returns(chords, out, 192, NoteColor::Kick));
    CHECK(returns(chords, out, 384, NoteColor::Red));
    CHECK_FALSE(returns(chords, out, 576, NoteColor::Yellow));
}

// ---- the same-pad walk (same_pad_walk) --------------------------------------
// Three chords one beat apart. At the game's top speed a beat of this chart's
// 120 BPM is a few ms, so each chord's window reaches its neighbours'; the
// first and last chords have one neighbour each, so their windows are wider
// than the middle one's (chord_sides_ms).

namespace {

std::string three_chords(const std::string& middle_note) {
    return "  9600 = N 0 0\n"
           "  9792 = " + middle_note + "\n"
           "  9984 = N 0 0\n";
}

}  // namespace

TEST_CASE("same_pad_walk: a late hit past the next same-pad note's window end fails; on another pad it passes") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // The first chord's window closes after the middle one's, so a late hit of
    // the first chord can be judged inside its own window and past the
    // middle chord's.
    REQUIRE(closes_ms(kicks, 1) < closes_ms(kicks, 0));
    const double t = (closes_ms(kicks, 1) + closes_ms(kicks, 0)) / 2.0;
    REQUIRE(t > kicks.ms[0]);
    CHECK(same_pad_walk(kicks, PlacedHit{0, t}, std::nullopt) == std::optional<int>(1));

    // The middle chord on the red pad shares no pad with the kick (G4), and the
    // last kick's window is still open at the hit.
    const ChordTimes red_middle = drums_at_speed(three_chords("N 1 0"), kMaxSpeedPercent);
    REQUIRE_FALSE(same_pad(note_of(red_middle, 9792, NoteColor::Red), note_of(red_middle, 9600, NoteColor::Kick)));
    REQUIRE(red_middle.ms == kicks.ms);
    REQUIRE(red_middle.sides_ms == kicks.sides_ms);
    CHECK_FALSE(same_pad_walk(red_middle, PlacedHit{0, t}, std::nullopt).has_value());

    // At normal speed the chords' windows do not meet, so a late hit at its
    // own window's end leaves the next kick free.
    const ChordTimes normal = drums_at_speed(three_chords("N 0 0"), kNormalSpeedPercent);
    REQUIRE(closes_ms(normal, 0) < opens_ms(normal, 1));
    CHECK_FALSE(same_pad_walk(normal, PlacedHit{0, closes_ms(normal, 0)}, std::nullopt).has_value());
}

TEST_CASE("same_pad_walk: an early hit before an earlier same-pad note's window opens fails") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // The last chord's window opens before the middle one's, so an early hit
    // of the last chord can be judged before the middle chord can be hit.
    REQUIRE(opens_ms(kicks, 2) < opens_ms(kicks, 1));
    const double t = (opens_ms(kicks, 2) + opens_ms(kicks, 1)) / 2.0;
    REQUIRE(t < kicks.ms[2]);
    // The first kick opens before the hit, so the middle one is the chord that
    // cannot be hit first.
    REQUIRE(opens_ms(kicks, 0) < t);
    CHECK(same_pad_walk(kicks, PlacedHit{2, t}, std::nullopt) == std::optional<int>(1));

    // With the middle chord on another pad, only the first kick is read, and
    // it can be hit before the moved one.
    const ChordTimes red_middle = drums_at_speed(three_chords("N 1 0"), kMaxSpeedPercent);
    REQUIRE(red_middle.ms == kicks.ms);
    REQUIRE(red_middle.sides_ms == kicks.sides_ms);
    CHECK_FALSE(same_pad_walk(red_middle, PlacedHit{2, t}, std::nullopt).has_value());
}

TEST_CASE("same_pad_walk: a squeeze's two hits on one pad must keep chart order, strictly") {
    // The anchor (first chord) is pressed late and the squeezed note (second
    // chord) early, so the two hits move toward each other.
    const std::string lines =
        "  9600 = N 0 0\n"
        "  9792 = N 0 0\n";
    const ChordTimes kicks = drums_at_speed(lines, kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 2);
    const double a_ms = kicks.ms[0];
    const double s_ms = kicks.ms[1];
    // Both chords' windows cover the whole gap between them, so every time
    // used below is inside each hit's own window.
    REQUIRE(closes_ms(kicks, 0) >= s_ms);
    REQUIRE(opens_ms(kicks, 1) <= a_ms);

    // The anchor judged at the same time as the squeezed press, or after it:
    // each hit's walk meets the other and fails on it.
    const double mid = (a_ms + s_ms) / 2.0;
    const double step = (s_ms - a_ms) / 8.0;
    for (const double anchor_t : {mid, mid + step}) {
        CAPTURE(anchor_t);
        const PlacedHit anchor{0, anchor_t};
        const PlacedHit squeezed{1, mid};
        CHECK(same_pad_walk(kicks, anchor, squeezed) == std::optional<int>(1));
        CHECK(same_pad_walk(kicks, squeezed, anchor) == std::optional<int>(0));
    }

    // Strictly before, with room between: both walks pass.
    const PlacedHit anchor{0, a_ms + (s_ms - a_ms) / 3.0};
    const PlacedHit squeezed{1, a_ms + 2.0 * (s_ms - a_ms) / 3.0};
    CHECK_FALSE(same_pad_walk(kicks, anchor, squeezed).has_value());
    CHECK_FALSE(same_pad_walk(kicks, squeezed, anchor).has_value());

    // On two pads the order is not asked: the same crossed times pass.
    const ChordTimes two_pads = drums_at_speed(
        "  9600 = N 0 0\n"
        "  9792 = N 1 0\n",
        kMaxSpeedPercent);
    REQUIRE(two_pads.ms == kicks.ms);
    const PlacedHit crossed_anchor{0, mid + step};
    const PlacedHit crossed_squeezed{1, mid};
    CHECK_FALSE(same_pad_walk(two_pads, crossed_anchor, crossed_squeezed).has_value());
    CHECK_FALSE(same_pad_walk(two_pads, crossed_squeezed, crossed_anchor).has_value());
}

TEST_CASE("same_pad_walk: a hit on its own chord's time passes whatever surrounds it") {
    const ChordTimes kicks = drums_at_speed(
        "  9600 = N 0 0\n"
        "  9792 = N 0 0\n"
        "  9984 = N 0 0\n"
        "  10176 = N 0 0\n"
        "  10368 = N 0 0\n",
        kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 5);
    for (int place = 0; place < 5; ++place) {
        CAPTURE(place);
        const size_t p = static_cast<size_t>(place);
        // Each neighbour's window reaches this chord's time, so a moved hit
        // here would have to be walked.
        if (place > 0) REQUIRE(closes_ms(kicks, place - 1) >= kicks.ms[p]);
        if (place < 4) REQUIRE(opens_ms(kicks, place + 1) <= kicks.ms[p]);
        // The other hit sits on a neighbour at this chord's time, the order a
        // walk would refuse; the hit is not moved, so it is not walked.
        const int neighbour = place < 4 ? place + 1 : place - 1;
        const PlacedHit other{neighbour, kicks.ms[p]};
        CHECK_FALSE(same_pad_walk(kicks, PlacedHit{place, kicks.ms[p]}, other).has_value());
        CHECK_FALSE(same_pad_walk(kicks, PlacedHit{place, kicks.ms[p]}, std::nullopt).has_value());
    }
}

// ---- the walk's spans, rule 9, the gem helper and the guard ------------------

namespace {

// The corpus chart the span cases walk, read at `speed_percent` under the
// app's defaults.
struct CorpusChart {
    app::AnalysisSettings cfg;
    const Song* song = nullptr;
    const HydraRecord* rec = nullptr;
    ChordTimes chords;
};
CorpusChart burnout_at(int speed_percent) {
    app::Settings s;
    s.speed_percent = speed_percent;
    CorpusChart c;
    c.cfg = s.to_analysis_settings();
    const std::string chart = corpus::chart_named("Green Day - Burnout");
    REQUIRE_FALSE(chart.empty());
    c.song = &corpus::song(chart, c.cfg.reading(), c.cfg.rules);
    c.rec = &corpus::analyzed(chart, c.cfg);
    c.chords = chord_times(*c.song);
    return c;
}

// Whether an entry before `i` in `spans`, on the same pad note, belongs to a
// chord whose earliest judge time is `ms`: a walked chord's front edge.
bool earlier_front_edge(const ChordTimes& chords, const std::vector<WalkSpan>& spans, size_t i, double ms) {
    for (size_t j = 0; j < i; ++j)
        if (spans[j].pad_note == spans[i].pad_note && !spans[j].is_other &&
            opens_ms(chords, spans[j].chord_place) == ms)
            return true;
    return false;
}

// Places each chord of `c` as hit at hit_ms(place), runs same_pad_walk with
// that hit, and calls visit(e, place, t, spans, i) for each entry e = spans[i]
// the walk carries out, where t is the hit's time. Around visit it checks what
// every entry of a lone hit holds, whichever way the hit moved: it is no other
// hit's, and it names a later or earlier chord that shares the hit's pad, by
// one of the hit's own notes. Returns how many entries it visited.
template <typename HitMs, typename Visit>
size_t for_each_walk_span(const CorpusChart& c, HitMs&& hit_ms, Visit&& visit) {
    size_t entries = 0;
    for (size_t place = 0; place < c.chords.chords.size(); ++place) {
        const int p = static_cast<int>(place);
        const double t = hit_ms(p);
        std::vector<WalkSpan> spans;
        (void)same_pad_walk(c.chords, PlacedHit{p, t, {}}, std::nullopt, &spans);
        const Chord::NoteList own = c.chords.chords[place].note_list(true);
        for (size_t i = 0; i < spans.size(); ++i) {
            const WalkSpan& e = spans[i];
            CAPTURE(place);
            CAPTURE(e.chord_place);
            ++entries;
            CHECK_FALSE(e.is_other);
            visit(e, p, t, spans, i);
            CHECK(chords_share_pad(c.chords, place, static_cast<size_t>(e.chord_place)));
            REQUIRE(e.pad_note < own.size());
            CHECK_FALSE(notes_on_pad(c.chords, static_cast<size_t>(e.chord_place), own[e.pad_note]).empty());
        }
    }
    return entries;
}

// Every squeeze of every stored path with a placement, as its two placed hits
// (squeeze_judge_times) and the squeeze's kind.
template <typename Visit>
void for_each_placed_squeeze(const CorpusChart& c, Visit&& visit) {
    for (const Path* p : c.rec->all_paths())
        for (const Activation& act : p->all_activations())
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, c.chords, c.song->timing());
                if (!g) continue;
                visit(act, k, squeeze_judge_times(*g));
            }
}

}  // namespace

TEST_CASE("same_pad_walk spans: a hit moved late holds each later same-pad chord from the hit to its back edge") {
    const CorpusChart c = burnout_at(kMaxSpeedPercent);
    const size_t entries = for_each_walk_span(
        c, [&](int p) { return closes_ms(c.chords, p); },
        [&](const WalkSpan& e, int p, double t, const std::vector<WalkSpan>& spans, size_t i) {
            CHECK(e.chord_place > p);
            CHECK(e.end_ms == closes_ms(c.chords, e.chord_place));
            CHECK_FALSE(e.end_strict);
            CHECK((e.start_ms == t || earlier_front_edge(c.chords, spans, i, e.start_ms)));
            CHECK(e.start_strict);
        });
    // At the top speed windows reach their neighbours; with no entry the case
    // checked nothing.
    CHECK(entries > 0);
}

TEST_CASE("same_pad_walk spans: a hit moved early holds each earlier same-pad chord up to the hit") {
    const CorpusChart c = burnout_at(kMaxSpeedPercent);
    const size_t entries = for_each_walk_span(
        c, [&](int p) { return opens_ms(c.chords, p); },
        [&](const WalkSpan& e, int p, double t, const std::vector<WalkSpan>& spans, size_t i) {
            CHECK(e.chord_place < p);
            CHECK(e.end_ms == t);
            CHECK(e.end_strict);
            // The start is the chord's own front edge, taken with equal
            // inside, or an earlier walked chord's, taken strictly.
            if (e.start_strict)
                CHECK(earlier_front_edge(c.chords, spans, i, e.start_ms));
            else
                CHECK(e.start_ms == opens_ms(c.chords, e.chord_place));
        });
    CHECK(entries > 0);
}

TEST_CASE("same_pad_walk spans: carrying the list out changes no answer, and the other hit is only marked") {
    int placed = 0;
    int others_met = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        const CorpusChart c = burnout_at(speed);
        for_each_placed_squeeze(c, [&](const Activation& act, size_t k, const SqueezeJudgeTimes& t) {
            ++placed;
            std::vector<size_t> late;
            if (!is_sqin_squeeze(act.sqinouts[k]))
                late = sqout_late_notes(c.chords.chords[static_cast<size_t>(t.squeeze_chord)], c.cfg.rules.sqout_rule);
            const PlacedHit anchor{t.anchor_chord, t.anchor_judge_ms, {}};
            const PlacedHit squeezed{t.squeeze_chord, t.squeeze_judge_ms, late};
            for (const auto& [moved, other] : {std::pair{anchor, squeezed}, std::pair{squeezed, anchor}}) {
                std::vector<WalkSpan> spans;
                CHECK(same_pad_walk(c.chords, moved, other) == same_pad_walk(c.chords, moved, other, &spans));
                for (const WalkSpan& e : spans) {
                    CHECK(e.is_other == (e.chord_place == other.chord_place));
                    if (!e.is_other) continue;
                    ++others_met;
                    CHECK(e.start_ms == other.judge_ms);
                    CHECK(e.end_ms == other.judge_ms);
                }
            }
        });
    }
    CHECK(placed > 0);

    // A written squeeze on one pad, so the other hit is met for certain.
    const ChordTimes kicks = drums_at_speed("  9600 = N 0 0\n  9792 = N 0 0\n", kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 2);
    const double a_ms = kicks.ms[0];
    const double s_ms = kicks.ms[1];
    REQUIRE(closes_ms(kicks, 0) >= s_ms);
    REQUIRE(opens_ms(kicks, 1) <= a_ms);
    const PlacedHit anchor{0, a_ms + (s_ms - a_ms) / 3.0, {}};
    const PlacedHit squeezed{1, a_ms + 2.0 * (s_ms - a_ms) / 3.0, {}};
    std::vector<WalkSpan> late_spans;
    REQUIRE_FALSE(same_pad_walk(kicks, anchor, squeezed, &late_spans).has_value());
    REQUIRE(late_spans.size() == 1);
    CHECK(late_spans[0].chord_place == 1);
    CHECK(late_spans[0].is_other);
    CHECK(late_spans[0].start_ms == squeezed.judge_ms);
    CHECK(late_spans[0].end_ms == squeezed.judge_ms);
    std::vector<WalkSpan> early_spans;
    REQUIRE_FALSE(same_pad_walk(kicks, squeezed, anchor, &early_spans).has_value());
    REQUIRE(early_spans.size() == 1);
    CHECK(early_spans[0].chord_place == 0);
    CHECK(early_spans[0].is_other);
    CHECK(early_spans[0].start_ms == anchor.judge_ms);
    CHECK(early_spans[0].end_ms == anchor.judge_ms);
}

TEST_CASE("same_pad_walk rule 9: a squeeze-out's late hit does not walk its inside gem's pad") {
    // A kick and red chord, then a red, then a yellow on another pad, which
    // gives the red two neighbours so its window closes before the first
    // chord's.
    const ChordTimes chords = drums_at_speed(
        "  9600 = N 0 0\n  9600 = N 1 0\n"
        "  9792 = N 1 0\n"
        "  9984 = N 2 0\n",
        kMaxSpeedPercent);
    REQUIRE(chords.chords.size() == 3);
    const std::vector<size_t> late = sqout_late_notes(chords.chords[0], core::SqOutRule::FirstNote);
    REQUIRE(late.size() == 1);
    const Chord::NoteList own = chords.chords[0].note_list(true);
    REQUIRE(own.size() == 2);
    const size_t inside = late[0] == 0 ? 1 : 0;
    // The later red is on the inside gem's pad and not on the late gem's.
    REQUIRE_FALSE(notes_on_pad(chords, 1, own[inside]).empty());
    REQUIRE(notes_on_pad(chords, 1, own[late[0]]).empty());
    // Judged past the red's window and inside the first chord's.
    REQUIRE(closes_ms(chords, 1) < closes_ms(chords, 0));
    const double t = (closes_ms(chords, 1) + closes_ms(chords, 0)) / 2.0;
    REQUIRE(opens_ms(chords, 1) <= t);

    // Every note walked, as for any other hit: the red cannot be hit.
    CHECK(same_pad_walk(chords, PlacedHit{0, t, {}}, std::nullopt) == std::optional<int>(1));

    // Only the late gem walked: the red is not met, gets no span, and the walk
    // passes.
    std::vector<WalkSpan> spans;
    CHECK_FALSE(same_pad_walk(chords, PlacedHit{0, t, late}, std::nullopt, &spans).has_value());
    for (const WalkSpan& e : spans) CHECK(e.chord_place != 1);

    // A named note that is not in the chord is refused.
    CHECK_THROWS_AS(same_pad_walk(chords, PlacedHit{0, t, {own.size()}}, std::nullopt), std::out_of_range);
}

TEST_CASE("overlap check: a squeeze-out's squeezed hit walks its late gems, every other hit walks all") {
    int asked = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        const CorpusChart c = burnout_at(speed);
        const SongTiming& timing = c.song->timing();
        for (const core::SqOutRule rule : {core::SqOutRule::FirstNote, core::SqOutRule::WholeChord}) {
            CAPTURE(static_cast<int>(rule));
            for_each_placed_squeeze(c, [&](const Activation& act, size_t k, const SqueezeJudgeTimes& t) {
                const std::optional<WindowEnds> row = squeeze_window_ends(act, k, c.chords, &timing, rule);
                // No row, or a short sum, asks no check.
                if (!row || safe_is_short(row->safe_ms)) return;
                ++asked;
                std::vector<size_t> late;
                if (!is_sqin_squeeze(act.sqinouts[k]))
                    late = sqout_late_notes(c.chords.chords[static_cast<size_t>(t.squeeze_chord)], rule);
                const PlacedHit anchor{t.anchor_chord, t.anchor_judge_ms, {}};
                const PlacedHit squeezed{t.squeeze_chord, t.squeeze_judge_ms, late};
                std::optional<int> walked = same_pad_walk(c.chords, anchor, squeezed);
                if (!walked) walked = same_pad_walk(c.chords, squeezed, anchor);
                CHECK(row->overlap_chord == walked);
            });
        }
    }
    CHECK(asked > 0);
}

TEST_CASE("notes_on_pad: a chord on two pads names only its gems on the asked pad") {
    const ChordTimes chords = drum_chords(
        "  192 = N 0 0\n  192 = N 1 0\n"
        "  384 = N 1 0\n"
        "  576 = N 2 0\n");
    const Chord::NoteList two = chords.chords[0].note_list(true);
    REQUIRE(two.size() == 2);
    const ChordNote red = note_of(chords, 384, NoteColor::Red);
    const std::vector<size_t> on_red = notes_on_pad(chords, 0, red);
    REQUIRE(on_red.size() == 1);
    CHECK(same_pad(two[on_red[0]], red));
    CHECK_FALSE(same_pad(two[on_red[0] == 0 ? 1 : 0], red));
    CHECK(notes_on_pad(chords, 0, note_of(chords, 576, NoteColor::Yellow)).empty());
    CHECK_THROWS_AS(notes_on_pad(chords, chords.chords.size(), red), std::out_of_range);
}

TEST_CASE("pad_press_order_failure: presses on one pad keep chart order strictly, each inside its window") {
    const ChordTimes kicks = drums_at_speed("  9600 = N 0 0\n  9792 = N 0 0\n", kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 2);
    const double a_ms = kicks.ms[0];
    const double s_ms = kicks.ms[1];
    // Both windows cover the gap, so every time below but the last case's is
    // inside each press's own window.
    REQUIRE(closes_ms(kicks, 0) >= s_ms);
    REQUIRE(opens_ms(kicks, 1) <= a_ms);
    const double first = a_ms + (s_ms - a_ms) / 3.0;
    const double second = a_ms + 2.0 * (s_ms - a_ms) / 3.0;

    // In chart order with room between: no failure, in either list order.
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, first, {}}, PlacedHit{1, second, {}}}).has_value());
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{1, second, {}}, PlacedHit{0, first, {}}}).has_value());
    // Equal times: the later chord is not strictly after.
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, first, {}}, PlacedHit{1, first, {}}}) ==
          std::optional<int>(1));
    // Swapped times: the later chord is pressed first.
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, second, {}}, PlacedHit{1, first, {}}}) ==
          std::optional<int>(1));
    // A press on its window's edge is inside; one past it is not.
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, opens_ms(kicks, 0), {}}}).has_value());
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, opens_ms(kicks, 0) - 1.0, {}}, PlacedHit{1, s_ms, {}}}) ==
          std::optional<int>(0));
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, first, {}}, PlacedHit{1, closes_ms(kicks, 1) + 1.0, {}}}) ==
          std::optional<int>(1));
    CHECK_THROWS_AS(pad_press_order_failure(kicks, {PlacedHit{2, s_ms, {}}}), std::out_of_range);
}

TEST_CASE("same_pad_walk: a place that is not in the list is refused") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{3, 0.0}, std::nullopt), std::out_of_range);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{-1, 0.0}, std::nullopt), std::out_of_range);
    CHECK_THROWS_AS(same_pad_walk(kicks, PlacedHit{0, kicks.ms[0] + 1.0}, PlacedHit{3, 0.0}), std::out_of_range);
}

TEST_CASE("pad_press_order_failure: a press marked just after shares the time of the press before it") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // A time inside all three windows.
    const double x = kicks.ms[1];
    for (int place = 0; place < 3; ++place) {
        REQUIRE(opens_ms(kicks, place) <= x);
        REQUIRE(x < closes_ms(kicks, place));
    }
    // Two at one time: in order only when the later is marked.
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, x, {}}, PlacedHit{1, x, {}}}) == std::optional<int>(1));
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, x, {}}, PlacedHit{1, x, {}, true}}).has_value());
    // A chain of three at one time, each after the one before.
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, x, {}}, PlacedHit{1, x, {}, true},
                                                PlacedHit{2, x, {}, true}})
                    .has_value());
    // The mark does not put a press after one judged later than its time.
    const double before_x = opens_ms(kicks, 1);
    REQUIRE(before_x < x);
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, x, {}}, PlacedHit{1, before_x, {}, true}}) ==
          std::optional<int>(1));
    // Just after the window's back edge is outside it; on the edge is inside.
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, closes_ms(kicks, 0), {}}}).has_value());
    CHECK(pad_press_order_failure(kicks, {PlacedHit{0, closes_ms(kicks, 0), {}, true}}) == std::optional<int>(0));
    // Just after the front edge is inside.
    CHECK_FALSE(pad_press_order_failure(kicks, {PlacedHit{0, opens_ms(kicks, 0), {}, true}}).has_value());
}

// ---- where a press first reaches its note (reach_from_ms) --------------------

TEST_CASE("reach_from_ms: a chord is reached only once every earlier chord's window has opened, on any pad") {
    for (const std::string& middle : {std::string("N 0 0"), std::string("N 1 0")}) {
        CAPTURE(middle);
        const ChordTimes chords = drums_at_speed(three_chords(middle), kMaxSpeedPercent);
        REQUIRE(chords.chords.size() == 3);
        // The last chord's window opens before the middle one's, which opens
        // after the first one's.
        REQUIRE(opens_ms(chords, 2) < opens_ms(chords, 1));
        REQUIRE(opens_ms(chords, 0) <= opens_ms(chords, 1));
        const std::vector<double> reach = reach_from_ms(chords);
        REQUIRE(reach.size() == 3);
        CHECK(reach[0] == opens_ms(chords, 0));
        CHECK(reach[1] == opens_ms(chords, 1));
        CHECK(reach[2] == opens_ms(chords, 1));
    }
}

TEST_CASE("reach_from_ms: on every corpus chart each chord's reach is one of the fronts at or before it, never before its own or the last") {
    size_t held_back = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        app::Settings s;
        s.speed_percent = speed;
        const app::AnalysisSettings cfg = s.to_analysis_settings();
        for (const std::string& file : corpus::chart_paths()) {
            const Song& song = corpus::song(file, cfg.reading(), cfg.rules);
            if (song.sequence.empty()) continue;
            CAPTURE(file);
            const ChordTimes chords = chord_times(song);
            const std::vector<double> reach = reach_from_ms(chords);
            REQUIRE(reach.size() == chords.chords.size());
            for (size_t i = 0; i < reach.size(); ++i) {
                CAPTURE(i);
                const int p = static_cast<int>(i);
                CHECK(reach[i] >= opens_ms(chords, p));
                if (i > 0) CHECK(reach[i] >= reach[i - 1]);
                // Its own front, or the reach before it, which is a front at
                // or before that chord.
                CHECK((reach[i] == opens_ms(chords, p) || (i > 0 && reach[i] == reach[i - 1])));
                if (reach[i] > opens_ms(chords, p)) ++held_back;
            }
        }
    }
    // Some chord's reach is an earlier chord's front, or the case read only
    // its own fronts. The top speed puts chords close enough for it.
    CHECK(held_back > 0);
}

// ---- the range solver (solve_press_ranges) -----------------------------------

namespace {

// One press per chord of `chords`, hitting every note, banded by its whole
// window (window_band).
std::vector<RangedPress> window_presses(const ChordTimes& chords) {
    std::vector<RangedPress> out;
    for (size_t p = 0; p < chords.chords.size(); ++p)
        out.push_back(RangedPress{static_cast<int>(p), {}, window_band(chords.ms[p], chords.sides_ms[p]), {}});
    return out;
}

// A band holding the one point `ms`.
Band one_point(double ms) { return Band{ms, ms, false}; }

// Each press judged at its solved earliest, as pad_press_order_failure reads
// it, by the lane bit of each note it hits.
std::map<uint32_t, std::vector<PlacedHit>> earliest_by_pad(const ChordTimes& chords,
                                                           const std::vector<RangedPress>& presses,
                                                           const PressSolution& solved) {
    std::map<uint32_t, std::vector<PlacedHit>> out;
    for (size_t i = 0; i < presses.size(); ++i) {
        const Chord::NoteList notes = chords.chords[static_cast<size_t>(presses[i].chord_place)].note_list(true);
        std::set<uint32_t> pads;
        if (presses[i].notes.empty())
            for (const ChordNote& n : notes) pads.insert(lane_bit(n));
        for (size_t k : presses[i].notes) pads.insert(lane_bit(notes[k]));
        const RangePoint at = solved.presses[i].earliest;
        for (uint32_t pad : pads)
            out[pad].push_back(PlacedHit{presses[i].chord_place, at.ms, {}, at.steps > 0});
    }
    return out;
}

// Each pad of `chords` once, as one note on it.
std::vector<ChordNote> one_note_per_pad(const ChordTimes& chords) {
    std::map<uint32_t, ChordNote> out;
    for (const Chord& c : chords.chords)
        for (const ChordNote& n : c.note_list(true)) out.emplace(lane_bit(n), n);
    std::vector<ChordNote> notes;
    for (const auto& entry : out) notes.push_back(entry.second);
    return notes;
}

}  // namespace

TEST_CASE("solve_press_ranges: three linked presses behind an early deadline each end a step before the next") {
    const ChordTimes kicks = drums_at_speed(three_chords("N 0 0"), kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 3);
    // A deadline every window has opened by, and before the first two
    // windows' back edges.
    const double fronts = std::max({opens_ms(kicks, 0), opens_ms(kicks, 1), opens_ms(kicks, 2)});
    const double backs = std::min(closes_ms(kicks, 0), closes_ms(kicks, 1));
    REQUIRE(fronts < backs);
    const double deadline = (fronts + backs) / 2.0;
    REQUIRE(deadline < closes_ms(kicks, 2));

    std::vector<RangedPress> presses = window_presses(kicks);
    presses[2].band = end_band(kicks.ms[2], kicks.sides_ms[2], deadline);
    REQUIRE(presses[2].band.to_ms == deadline);
    const PressSolution solved = solve_press_ranges(kicks, presses);
    CHECK(solved.no_fit.empty());
    CHECK(solved.presses[2].latest == RangePoint{deadline, 0});
    CHECK(solved.presses[1].latest == RangePoint{deadline, -1});
    CHECK(solved.presses[0].latest == RangePoint{deadline, -2});
    CHECK_FALSE(solved.presses[2].latest_from.has_value());
    CHECK(solved.presses[1].latest_from == std::optional<size_t>(2));
    CHECK(solved.presses[0].latest_from == std::optional<size_t>(1));
}

TEST_CASE("solve_press_ranges: a press behind a one-point press starts a step after that point, not at chart times") {
    const ChordTimes kicks = drums_at_speed("  9600 = N 0 0\n  9792 = N 0 0\n", kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 2);
    const double a_ms = kicks.ms[0];
    const double s_ms = kicks.ms[1];
    REQUIRE(closes_ms(kicks, 0) >= s_ms);
    REQUIRE(opens_ms(kicks, 1) <= a_ms);
    // A point inside the first window, past the second window's front and
    // past the first chord's time, and before the second chord's.
    const double point = (a_ms + s_ms) / 2.0;

    std::vector<RangedPress> presses = window_presses(kicks);
    presses[0].band = one_point(point);
    const PressSolution solved = solve_press_ranges(kicks, presses);
    CHECK(solved.no_fit.empty());
    CHECK(solved.presses[0].earliest == RangePoint{point, 0});
    CHECK(solved.presses[0].latest == RangePoint{point, 0});
    CHECK(solved.presses[1].earliest == RangePoint{point, 1});
    CHECK(solved.presses[1].earliest_from == std::optional<size_t>(0));
    CHECK(solved.presses[1].latest == RangePoint{closes_ms(kicks, 1), 0});
}

TEST_CASE("solve_press_ranges: a link the caller adds holds a press on another pad a step after") {
    // One chord on two pads, pressed as two presses, the red after the kick.
    const ChordTimes chords = drums_at_speed("  9600 = N 0 0\n  9600 = N 1 0\n", kMaxSpeedPercent);
    REQUIRE(chords.chords.size() == 1);
    const Chord::NoteList notes = chords.chords[0].note_list(true);
    REQUIRE(notes.size() == 2);
    REQUIRE_FALSE(same_pad(notes[0], notes[1]));
    const double t = chords.ms[0];
    const Band window = window_band(chords.ms[0], chords.sides_ms[0]);

    std::vector<RangedPress> presses{RangedPress{0, {0}, one_point(t), {}}, RangedPress{0, {1}, window, {0}}};
    const PressSolution solved = solve_press_ranges(chords, presses);
    CHECK(solved.no_fit.empty());
    CHECK(solved.presses[1].earliest == RangePoint{t, 1});
    CHECK(solved.presses[1].earliest_from == std::optional<size_t>(0));
    // With no link the two are on different pads and nothing holds the red.
    presses[1].follows.clear();
    CHECK(solve_press_ranges(chords, presses).presses[1].earliest == RangePoint{window.from_ms, 0});

    // A loop, a press that follows itself, and a place not in a list are refused.
    std::vector<RangedPress> looped = presses;
    looped[0].follows = {1};
    looped[1].follows = {0};
    CHECK_THROWS_AS(solve_press_ranges(chords, looped), std::invalid_argument);
    std::vector<RangedPress> itself = presses;
    itself[0].follows = {0};
    CHECK_THROWS_AS(solve_press_ranges(chords, itself), std::invalid_argument);
    std::vector<RangedPress> outside = presses;
    outside[0].follows = {2};
    CHECK_THROWS_AS(solve_press_ranges(chords, outside), std::out_of_range);
    outside = presses;
    outside[0].notes = {2};
    CHECK_THROWS_AS(solve_press_ranges(chords, outside), std::out_of_range);
    outside = presses;
    outside[0].chord_place = 1;
    CHECK_THROWS_AS(solve_press_ranges(chords, outside), std::out_of_range);
}

TEST_CASE("solve_press_ranges: a strict band front puts the earliest a step past it") {
    const ChordTimes kicks = drums_at_speed("  9600 = N 0 0\n", kMaxSpeedPercent);
    REQUIRE(kicks.chords.size() == 1);
    const double t = kicks.ms[0];
    const Band late = late_gem_band(kicks.ms[0], kicks.sides_ms[0], t);
    REQUIRE(late.from_strict);
    const PressSolution solved = solve_press_ranges(kicks, {RangedPress{0, {}, late, {}}});
    CHECK(solved.no_fit.empty());
    CHECK(solved.presses[0].earliest == RangePoint{late.from_ms, 1});
    // A strict front on the band's back edge leaves no point.
    const PressSolution none = solve_press_ranges(kicks, {RangedPress{0, {}, Band{t, t, true}, {}}});
    CHECK(none.no_fit == std::vector<size_t>{0});
}

TEST_CASE("solve_press_ranges: every press with no fit is named, on two pads at once") {
    // Two kicks, then two reds, one beat apart at the top speed, so each
    // pair's windows overlap.
    const ChordTimes chords = drums_at_speed(
        "  9600 = N 0 0\n"
        "  9792 = N 0 0\n"
        "  9984 = N 1 0\n"
        "  10176 = N 1 0\n",
        kMaxSpeedPercent);
    REQUIRE(chords.chords.size() == 4);
    REQUIRE_FALSE(chords_share_pad(chords, 1, 2));
    // Each pair's first press held to its back edge and its second to its
    // front edge, which comes first.
    REQUIRE(opens_ms(chords, 1) < closes_ms(chords, 0));
    REQUIRE(opens_ms(chords, 3) < closes_ms(chords, 2));
    std::vector<RangedPress> presses = window_presses(chords);
    presses[0].band = one_point(closes_ms(chords, 0));
    presses[1].band = one_point(opens_ms(chords, 1));
    presses[2].band = one_point(closes_ms(chords, 2));
    presses[3].band = one_point(opens_ms(chords, 3));
    const PressSolution solved = solve_press_ranges(chords, presses);
    CHECK(solved.no_fit == std::vector<size_t>{0, 1, 2, 3});
    // Each names the press that binds it.
    CHECK(solved.presses[1].earliest_from == std::optional<size_t>(0));
    CHECK(solved.presses[0].latest_from == std::optional<size_t>(1));
    CHECK(solved.presses[3].earliest_from == std::optional<size_t>(2));
    CHECK(solved.presses[2].latest_from == std::optional<size_t>(3));
    // The one placement the bands leave breaks chart order on both pads.
    CHECK(pad_press_order_failure(chords, {PlacedHit{0, presses[0].band.from_ms, {}},
                                           PlacedHit{1, presses[1].band.from_ms, {}}}) == std::optional<int>(1));
    CHECK(pad_press_order_failure(chords, {PlacedHit{2, presses[2].band.from_ms, {}},
                                           PlacedHit{3, presses[3].band.from_ms, {}}}) == std::optional<int>(3));
}

TEST_CASE("solve_press_ranges: on every corpus chart a fit passes the pad-order guard, and a refusal fails it") {
    size_t fitted_pads = 0;
    size_t refused_pads = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        app::Settings s;
        s.speed_percent = speed;
        const app::AnalysisSettings cfg = s.to_analysis_settings();
        for (const std::string& file : corpus::chart_paths()) {
            const Song& song = corpus::song(file, cfg.reading(), cfg.rules);
            if (song.sequence.empty()) continue;
            CAPTURE(file);
            const ChordTimes chords = chord_times(song);

            // Each chord banded by its own window, linked by pad order alone.
            const std::vector<RangedPress> windows = window_presses(chords);
            const PressSolution solved = solve_press_ranges(chords, windows);
            for (size_t i = 0; i < windows.size(); ++i) {
                const SolvedPress& sp = solved.presses[i];
                CHECK_FALSE(sp.earliest < RangePoint{windows[i].band.from_ms, 0});
                CHECK_FALSE(RangePoint{windows[i].band.to_ms, 0} < sp.latest);
            }
            if (solved.no_fit.empty())
                for (const auto& [pad, hits] : earliest_by_pad(chords, windows, solved)) {
                    CAPTURE(pad);
                    CHECK_FALSE(pad_press_order_failure(chords, hits).has_value());
                }

            // Pad by pad, each press held to one point of its window, the
            // back edge and the front edge in turn, so the guard is asked of
            // the only placement the bands leave.
            for (const ChordNote& pad : one_note_per_pad(chords)) {
                std::vector<RangedPress> pinned;
                for (size_t p = 0; p < chords.chords.size(); ++p) {
                    const std::vector<size_t> on = notes_on_pad(chords, p, pad);
                    if (on.empty()) continue;
                    const int place = static_cast<int>(p);
                    const double at = pinned.size() % 2 == 0 ? closes_ms(chords, place) : opens_ms(chords, place);
                    pinned.push_back(RangedPress{place, on, one_point(at), {}});
                }
                const PressSolution pin = solve_press_ranges(chords, pinned);
                std::vector<PlacedHit> hits;
                for (const RangedPress& r : pinned) hits.push_back(PlacedHit{r.chord_place, r.band.from_ms, {}});
                const bool guard_fails = pad_press_order_failure(chords, hits).has_value();
                CHECK(pin.no_fit.empty() == !guard_fails);
                ++(guard_fails ? refused_pads : fitted_pads);
            }
        }
    }
    // Both answers were met, or the case checked one direction only.
    CHECK(fitted_pads > 0);
    CHECK(refused_pads > 0);
}

TEST_CASE("solve_press_ranges: every corpus squeeze the engine calls feasible fits with its same-pad neighbours") {
    int asked = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        app::Settings s;
        s.speed_percent = speed;
        const app::AnalysisSettings cfg = s.to_analysis_settings();
        // The top speed reads one chart, as the overlap check's own case
        // does; the normal speed reads the whole corpus.
        const std::vector<std::string> files = speed == kNormalSpeedPercent
                                                   ? corpus::chart_paths()
                                                   : std::vector<std::string>{corpus::chart_named("Green Day - Burnout")};
        for (const std::string& file : files) {
            REQUIRE_FALSE(file.empty());
            const Song& song = corpus::song(file, cfg.reading(), cfg.rules);
            if (song.sequence.empty()) continue;
            CAPTURE(file);
            const ChordTimes chords = chord_times(song);
            const SongTiming& timing = song.timing();
            for (const Path* path : corpus::analyzed(file, cfg).all_paths())
                for (const Activation& act : path->all_activations())
                    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                        const std::optional<WindowEnds> row =
                            squeeze_window_ends(act, k, chords, &timing, cfg.rules.sqout_rule);
                        if (!row || row->is_short()) continue;
                        const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, chords, timing);
                        if (!g) continue;
                        CAPTURE(k);
                        ++asked;
                        const SqueezeJudgeTimes t = squeeze_judge_times(*g);
                        const size_t sq = static_cast<size_t>(t.squeeze_chord);
                        // Every chord on its own window; the anchor at its
                        // placed time; the squeezed chord's moved gems at
                        // theirs, and a squeeze-out's inside gems on their
                        // window.
                        std::vector<RangedPress> presses = window_presses(chords);
                        presses[static_cast<size_t>(t.anchor_chord)].band = one_point(t.anchor_judge_ms);
                        if (is_sqin_squeeze(act.sqinouts[k])) {
                            presses[sq].band = one_point(t.squeeze_judge_ms);
                        } else {
                            const std::vector<size_t> late = sqout_late_notes(chords.chords[sq], cfg.rules.sqout_rule);
                            std::vector<size_t> inside;
                            for (size_t n = 0; n < chords.chords[sq].note_list(true).size(); ++n)
                                if (std::find(late.begin(), late.end(), n) == late.end()) inside.push_back(n);
                            presses[sq].notes = late;
                            presses[sq].band = one_point(t.squeeze_judge_ms);
                            if (!inside.empty())
                                presses.push_back(RangedPress{t.squeeze_chord, inside,
                                                              window_band(chords.ms[sq], chords.sides_ms[sq]), {}});
                        }
                        CHECK(solve_press_ranges(chords, presses).no_fit.empty());
                    }
        }
    }
    CHECK(asked > 0);
}
