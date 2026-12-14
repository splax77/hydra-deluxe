// Each difficulty reads only its own disco-flip markers, in both formats, and
// the Pro Drums gate lives in one place (D19, findings 11 and 250).

#include "doctest.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "app/dynamics_breakdown.h"
#include "chart_text.h"
#include "difficulty_literals.h"
#include "load_util.h"
#include "midi_util.h"
#include "parse/song.h"
#include "testdata_dirs.h"  // root

using namespace hydra;

namespace {

// Each difficulty's red-pad pitch, mix digit and .chart section, from the one
// pinned literal table.
using Diff = testdiff::Literals;
constexpr const auto& kDiffs = testdiff::kLiterals;

// A .mid whose PART DRUMS holds `markers` at tick 0, then a red note for
// every difficulty on that same tick.
std::vector<uint8_t> mid_with(const std::vector<std::string>& markers) {
    using namespace testmidi;
    std::vector<std::vector<uint8_t>> ev = {track_name("PART DRUMS")};
    for (const std::string& m : markers) ev.push_back(text_event(m));
    for (const Diff& x : kDiffs) ev.push_back(note_on(x.red, 100));
    ev.push_back(end_of_track());
    return smf_drums(concat(ev));
}

// A .chart with one difficulty section: `markers` at tick 0, then a red note.
std::vector<uint8_t> chart_with(const char* section, const std::vector<std::string>& markers) {
    std::string lines;
    for (const std::string& m : markers) lines += "  0 = E " + m + "\n";
    lines += "  0 = N 1 0\n";
    return testchart::chart_bytes(testchart::section(section, lines));
}

// The one chord's red note was flipped: a flipped red reads as a yellow
// cymbal (Chord::apply_disco_flip).
bool flipped(const Song& song) {
    REQUIRE(song.sequence.size() == 1);
    return song.sequence[0].chord.at(NoteColor::Yellow).has_value();
}

std::string mid_on(char digit) { return std::string("[mix ") + digit + " drums0d]"; }
std::string chart_on(char digit) { return std::string("mix_") + digit + "_drums0d"; }

}  // namespace

TEST_CASE(".mid: a disco marker flips only the difficulty it names") {
    for (const Diff& marked : kDiffs) {
        const std::vector<uint8_t> mid = mid_with({mid_on(marked.mix)});
        for (const Diff& parsed : kDiffs) {
            const std::string at = std::string(difficulty_name(parsed.d)) + ", marker " +
                                   mid_on(marked.mix);
            CAPTURE(at);
            CHECK(flipped(load_songbytes_mid(mid, ChartReading{parsed.d})) ==
                  (parsed.d == marked.d));
        }
    }
}

TEST_CASE(".chart: a section obeys only the disco marker naming its own difficulty") {
    for (const Diff& parsed : kDiffs) {
        for (const Diff& marked : kDiffs) {
            const std::string at = std::string(parsed.section) + ", marker " +
                                   chart_on(marked.mix);
            CAPTURE(at);
            const Song song = load_songbytes_chart(
                chart_with(parsed.section, {chart_on(marked.mix)}), ChartReading{parsed.d});
            CHECK(flipped(song) == (parsed.d == marked.d));
        }
    }
}

TEST_CASE("disco flip needs Pro Drums, in both formats and at every difficulty") {
    for (const Diff& x : kDiffs) {
        const std::string name = difficulty_name(x.d);
        CAPTURE(name);
        const std::vector<uint8_t> mid = mid_with({mid_on(x.mix)});
        const std::vector<uint8_t> chart = chart_with(x.section, {chart_on(x.mix)});
        CHECK(flipped(load_songbytes_mid(mid, ChartReading{x.d})));
        CHECK(flipped(load_songbytes_chart(chart, ChartReading{x.d})));
        CHECK_FALSE(flipped(load_songbytes_mid(mid, ChartReading{x.d, false, true})));
        CHECK_FALSE(flipped(load_songbytes_chart(chart, ChartReading{x.d, false, true})));
    }
}

// ---- Clone Hero 1.1's section rule (NL-17 to NL-21), in both formats ------
//
// Each case below builds one Expert chart in both formats from the same
// markers and notes, loads it with Pro Drums on under the 1.1 rule, and states
// which notes come out swapped.

namespace {

// A text event at a tick, and a red ('R') or yellow ('Y') note at a tick.
struct Mark {
    uint32_t tick;
    std::string text;
};
struct Hit {
    uint32_t tick;
    char lane;
};

const Diff& expert() {
    for (const Diff& x : kDiffs)
        if (x.d == Difficulty::Expert) return x;
    FAIL("no Expert row in the literal table");
    return kDiffs[0];
}

// The marks and hits in tick order, a mark before a note on the same tick.
template <typename Out>
void in_tick_order(const std::vector<Mark>& marks, const std::vector<Hit>& hits, Out out) {
    size_t m = 0, h = 0;
    while (m < marks.size() || h < hits.size()) {
        if (h == hits.size() || (m < marks.size() && marks[m].tick <= hits[h].tick)) {
            const Mark& mark = marks[m++];
            out(mark.tick, &mark, nullptr);
        } else {
            const Hit& hit = hits[h++];
            out(hit.tick, nullptr, &hit);
        }
    }
}

std::vector<uint8_t> expert_mid(const std::vector<Mark>& marks, const std::vector<Hit>& hits) {
    using namespace testmidi;
    const Diff& x = expert();
    std::vector<std::vector<uint8_t>> ev = {track_name("PART DRUMS")};
    uint32_t at = 0;
    in_tick_order(marks, hits, [&](uint32_t tick, const Mark* mark, const Hit* hit) {
        const uint8_t pitch = static_cast<uint8_t>(hit && hit->lane == 'Y' ? x.red + 1 : x.red);
        ev.push_back(after(tick - at, mark ? text_event(mark->text) : note_on(pitch, 100)));
        at = tick;
    });
    ev.push_back(end_of_track());
    return smf_drums(concat(ev));
}

std::vector<uint8_t> expert_chart(const std::vector<Mark>& marks, const std::vector<Hit>& hits) {
    std::string lines;
    in_tick_order(marks, hits, [&](uint32_t tick, const Mark* mark, const Hit* hit) {
        lines += "  " + std::to_string(tick) + " = ";
        lines += mark ? "E " + mark->text : std::string(hit->lane == 'Y' ? "N 2 0" : "N 1 0");
        lines += "\n";
    });
    return testchart::chart_bytes(testchart::section(expert().section, lines));
}

// For each hit, in tick order, whether it came out swapped: a swapped red
// reads as a yellow cymbal and a swapped yellow as a red (Chord::apply_disco_flip).
std::vector<bool> swapped(const Song& song, const std::vector<Hit>& hits) {
    REQUIRE(song.sequence.size() == hits.size());
    std::vector<bool> out;
    for (size_t i = 0; i < hits.size(); ++i) {
        const NoteColor moved_to = hits[i].lane == 'Y' ? NoteColor::Red : NoteColor::Yellow;
        out.push_back(song.sequence[i].chord.at(moved_to).has_value());
    }
    return out;
}

// The swaps in both formats, Pro Drums on, under Clone Hero 1.1's rule.
// `mid_marks` and `chart_marks` hold the same markers in each format's
// usual spelling.
void check_both(const std::vector<Mark>& mid_marks, const std::vector<Mark>& chart_marks,
                const std::vector<Hit>& hits, const std::vector<bool>& want) {
    const ChartReading reading{Difficulty::Expert};
    REQUIRE(reading.prodrums);
    {
        INFO(".mid");
        CHECK(swapped(load_songbytes_mid(expert_mid(mid_marks, hits), reading,
                                         core::default_rules(), FillDeadlineRule::Ch11),
                      hits) == want);
    }
    {
        INFO(".chart");
        CHECK(swapped(load_songbytes_chart(expert_chart(chart_marks, hits), reading,
                                           core::default_rules(), FillDeadlineRule::Ch11),
                      hits) == want);
    }
}

// One marker body (the text from "drums" on) at a tick, in each format's
// usual spelling: `[mix 3 body]` in a .mid, `mix_3_body` in a .chart.
std::vector<Mark> mid_marks(const std::vector<std::pair<uint32_t, std::string>>& bodies) {
    std::vector<Mark> out;
    for (const auto& [tick, body] : bodies) out.push_back({tick, "[mix 3 " + body + "]"});
    return out;
}
std::vector<Mark> chart_marks(const std::vector<std::pair<uint32_t, std::string>>& bodies) {
    std::vector<Mark> out;
    for (const auto& [tick, body] : bodies) out.push_back({tick, "mix_3_" + body});
    return out;
}

void check_bodies(const std::vector<std::pair<uint32_t, std::string>>& bodies,
                  const std::vector<Hit>& hits, const std::vector<bool>& want) {
    check_both(mid_marks(bodies), chart_marks(bodies), hits, want);
}

}  // namespace

TEST_CASE("disco 1.1: a marker is read by the game's mix parser, in both formats") {
    // Q-10 and Q-12 (docs/clone-hero/questions.md) give the bracketed and
    // dotted forms; NL-18 gives the rest: one [ and one ] come off, an
    // underscore is a space, runs of spaces are skipped, and the number is
    // read as a whole number.
    const std::vector<std::pair<std::string, bool>> spellings = {
        {"[mix 3 drums0d]", true},   {"mix_3_drums0d", true},     {"[mix_3_drums0d]", true},
        {"mix 3 drums0d", true},     {"[mix  3  drums0d]", true}, {"[mix 03 drums0d]", true},
        {"[mix.3.drums0d]", false},  {"[mix-3-drums0d]", false},
    };
    const std::vector<Hit> hits = {{0, 'R'}};
    for (const auto& [text, reads] : spellings) {
        CAPTURE(text);
        check_both({{0, text}}, {{0, text}}, hits, {reads});
    }
}

TEST_CASE("disco 1.1: dnoflip inside an open section keeps it open (Marigold's case)") {
    // NL-21: drums0dnoflip is too long to end a section, so the drums0d
    // before it keeps swapping until drums0.
    check_bodies({{0, "drums0d"}, {100, "drums0dnoflip"}, {300, "drums0"}},
                 {{50, 'R'}, {200, 'R'}, {250, 'Y'}, {400, 'R'}},
                 {true, true, true, false});
}

TEST_CASE("disco 1.1: dnoflip with no section open swaps nothing") {
    // NL-21: it gives its notes only the no-flip flag, which the swap never
    // reads (NL-22).
    check_bodies({{0, "drums0dnoflip"}}, {{100, 'R'}, {200, 'Y'}}, {false, false});
}

TEST_CASE("disco 1.1: a six-character marker ends a section and a d 7th starts one") {
    // NL-20: drumsd is six characters, so it ends a section like drums0.
    for (const std::string end : {"drums0", "drumsd"}) {
        CAPTURE(end);
        check_bodies({{0, "drums0d"}, {100, end}}, {{50, 'R'}, {150, 'R'}}, {true, false});
    }
    // Any seventh-character d starts one, whatever the sixth character is.
    check_bodies({{0, "drumsxd"}}, {{50, 'R'}}, {true});
}

TEST_CASE("disco 1.1: a section with no end runs through the last note") {
    // NL-20: with no end marker the section ends two ticks after the last note.
    check_bodies({{100, "drums0d"}}, {{50, 'R'}, {150, 'R'}, {300, 'Y'}, {900, 'R'}},
                 {false, true, true, true});
}

TEST_CASE("disco 1.1: the start tick is inside a section and the end tick is not") {
    // NL-20: a section covers its start tick to its end tick minus 1.
    check_bodies({{100, "drums0d"}, {200, "drums0"}},
                 {{99, 'R'}, {100, 'R'}, {199, 'R'}, {200, 'R'}}, {false, true, true, false});
}

TEST_CASE("disco 1.1: a marker naming another difficulty changes nothing here") {
    // NL-17: Hard's drums0 does not end Expert's section, and Hard's drums0d
    // starts none in Expert.
    const std::vector<Mark> mid = {{0, "[mix 3 drums0d]"}, {100, "[mix 2 drums0]"},
                                   {300, "[mix 3 drums0]"}, {400, "[mix 2 drums0d]"}};
    const std::vector<Mark> chart = {{0, "mix_3_drums0d"}, {100, "mix_2_drums0"},
                                     {300, "mix_3_drums0"}, {400, "mix_2_drums0d"}};
    check_both(mid, chart, {{50, 'R'}, {200, 'R'}, {500, 'R'}}, {true, true, false});
}

TEST_CASE("disco: Band Like That keeps its lower difficulties' hi-hat on yellow") {
    // This chart marks disco only for Expert ([mix 3 drums0d], 12 sections);
    // Hard, Medium and Easy carry only `[mix N drums0]` at tick 960. So below
    // Expert, Pro Drums must not move a single red or yellow note: the counts
    // equal a parse with Pro Drums off, where no flip ever applies (D19,
    // finding 11).
    using app::DynamicsRow;
    const std::string path =
        corpus::root() + "/common/IB24/T2/fanclubwallet - Band Like That/notes.mid";
    for (Difficulty d : {Difficulty::Hard, Difficulty::Medium, Difficulty::Easy}) {
        const std::string name = difficulty_name(d);
        CAPTURE(name);
        const app::DynamicsBreakdown pro =
            app::count_dynamics(load_songpath(path, ChartReading{d}));
        const app::DynamicsBreakdown plain =
            app::count_dynamics(load_songpath(path, ChartReading{d, false, true, false}));
        CHECK(pro.row(DynamicsRow::RedSnare).all() == plain.row(DynamicsRow::RedSnare).all());
        CHECK(pro.row(DynamicsRow::YellowCymbal).all() + pro.row(DynamicsRow::YellowTom).all() ==
              plain.row(DynamicsRow::YellowTom).all());
    }
    // Expert still flips inside its own sections.
    const app::DynamicsBreakdown pro = app::count_dynamics(
        load_songpath(path, ChartReading{Difficulty::Expert}));
    const app::DynamicsBreakdown plain = app::count_dynamics(
        load_songpath(path, ChartReading{Difficulty::Expert, false, true, false}));
    CHECK(pro.row(DynamicsRow::RedSnare).all() != plain.row(DynamicsRow::RedSnare).all());
}
