// Each difficulty reads only its own disco-flip markers, in both formats, and
// the Pro Drums gate lives in one place (D19, findings 11 and 250).

#include "doctest.h"

#include <cstdint>
#include <optional>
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

// An Expert reading with Pro Drums on or off.
ChartReading expert_reading(bool pro) {
    ChartReading reading{Difficulty::Expert};
    reading.prodrums = pro;
    return reading;
}

// The swaps of one Expert chart in one format, loaded under `rule`.
std::vector<bool> mid_swaps(FillDeadlineRule rule, const std::vector<Mark>& marks,
                            const std::vector<Hit>& hits, bool pro = true) {
    return swapped(load_songbytes_mid(expert_mid(marks, hits), expert_reading(pro),
                                      core::default_rules(), rule),
                   hits);
}
std::vector<bool> chart_swaps(FillDeadlineRule rule, const std::vector<Mark>& marks,
                              const std::vector<Hit>& hits, bool pro = true) {
    return swapped(load_songbytes_chart(expert_chart(marks, hits), expert_reading(pro),
                                        core::default_rules(), rule),
                   hits);
}

// The swaps in both formats, Pro Drums on, under `rule` (Clone Hero 1.1's
// unless named). `mid_marks` and `chart_marks` hold the same markers in each
// format's usual spelling.
void check_both(const std::vector<Mark>& mid_marks, const std::vector<Mark>& chart_marks,
                const std::vector<Hit>& hits, const std::vector<bool>& want,
                FillDeadlineRule rule = FillDeadlineRule::Ch11) {
    {
        INFO(".mid");
        CHECK(mid_swaps(rule, mid_marks, hits) == want);
    }
    {
        INFO(".chart");
        CHECK(chart_swaps(rule, chart_marks, hits) == want);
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
                  const std::vector<Hit>& hits, const std::vector<bool>& want,
                  FillDeadlineRule rule = FillDeadlineRule::Ch11) {
    check_both(mid_marks(bodies), chart_marks(bodies), hits, want, rule);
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

// ---- Clone Hero 1.0's rule (NL-83, NL-84), under FillDeadlineRule::Ch10 ---
//
// The same Expert charts, loaded with Pro Drums on under the 1.0 rule. Each
// case names the block its answer comes from.

namespace {

constexpr FillDeadlineRule kCh10 = FillDeadlineRule::Ch10;

const Diff& diff_row(Difficulty d) {
    for (const Diff& x : kDiffs)
        if (x.d == d) return x;
    FAIL("no row for the difficulty in the literal table");
    return kDiffs[0];
}

}  // namespace

TEST_CASE("disco 1.0: a .chart marker splits at underscores") {
    // NL-84: the text must split at underscores into exactly three parts, and
    // one trailing ] comes off the third.
    const std::vector<std::pair<std::string, bool>> spellings = {
        {"mix_3_drums0d", true}, {"[mix_3_drums0d]", true}, {"mix 3 drums0d", false}};
    for (const auto& [text, reads] : spellings) {
        CAPTURE(text);
        CHECK(chart_swaps(kCh10, {{0, text}}, {{0, 'R'}}) == std::vector<bool>{reads});
    }
}

TEST_CASE("disco 1.0: a .mid marker starts with [mix and splits at single spaces") {
    // NL-84: the text must start with "[mix ", lose its first and last
    // character, and split at single spaces into exactly three parts.
    const std::vector<std::pair<std::string, bool>> spellings = {
        {"[mix 3 drums0d]", true}, {"mix_3_drums0d", false}, {"[mix  3 drums0d]", false}};
    for (const auto& [text, reads] : spellings) {
        CAPTURE(text);
        CHECK(mid_swaps(kCh10, {{0, text}}, {{0, 'R'}}) == std::vector<bool>{reads});
    }
}

TEST_CASE("disco: a .mid marker is read from a Text meta only, in both versions") {
    // NL-84: 1.0 keeps a .mid event only when it is a TextEvent, which its
    // MIDI library gives to meta type 0x01 alone. NL-17: 1.1 keeps it only
    // when its class is the game's Text event class, whose type is 1. The
    // same text in a Marker meta (0x06) is no marker in either version.
    using namespace testmidi;
    std::vector<uint8_t> marker = {0x00, 0xFF, 0x06, 0x0F};
    const std::string text = "[mix 3 drums0d]";
    marker.insert(marker.end(), text.begin(), text.end());
    const Diff& x = expert();
    const std::vector<uint8_t> mid = smf_drums(
        concat({track_name("PART DRUMS"), marker, note_on(x.red, 100), end_of_track()}));
    const std::vector<Hit> hits = {{0, 'R'}};
    CHECK(swapped(load_songbytes_mid(mid, expert_reading(true), core::default_rules(), kCh10),
                  hits) == std::vector<bool>{false});
    CHECK(swapped(load_songbytes_mid(mid, expert_reading(true), core::default_rules(),
                                     FillDeadlineRule::Ch11),
                  hits) == std::vector<bool>{false});
    // The same text in a Text meta (0x01) is a marker in both versions.
    std::vector<uint8_t> text_meta = marker;
    text_meta[2] = 0x01;
    const std::vector<uint8_t> mid_text = smf_drums(
        concat({track_name("PART DRUMS"), text_meta, note_on(x.red, 100), end_of_track()}));
    CHECK(swapped(load_songbytes_mid(mid_text, expert_reading(true), core::default_rules(), kCh10),
                  hits) == std::vector<bool>{true});
    CHECK(swapped(load_songbytes_mid(mid_text, expert_reading(true), core::default_rules(),
                                     FillDeadlineRule::Ch11),
                  hits) == std::vector<bool>{true});
}

TEST_CASE("disco 1.0: dnoflip ends the section") {
    // NL-83: a section ends at the next text that does not end in d, and
    // drums0dnoflip ends in p.
    check_bodies({{0, "drums0d"}, {100, "drums0dnoflip"}},
                 {{50, 'R'}, {200, 'R'}, {250, 'Y'}}, {true, false, false}, kCh10);
}

TEST_CASE("disco 1.0: a text ending in d starts a section and any other text ends it") {
    // NL-83: only the last character counts, so drumsd starts a section here.
    for (const std::string start : {"drums0d", "drumsd"}) {
        CAPTURE(start);
        check_bodies({{0, start}}, {{50, 'R'}}, {true}, kCh10);
    }
    for (const std::string end : {"drums0", "drums0easy"}) {
        CAPTURE(end);
        check_bodies({{0, "drums0d"}, {100, end}}, {{50, 'R'}, {150, 'R'}}, {true, false}, kCh10);
    }
}

TEST_CASE("disco 1.0: a section with no end runs through the last note") {
    // NL-83: with no end the section ends two ticks after the last note.
    check_bodies({{100, "drums0d"}}, {{50, 'R'}, {150, 'R'}, {300, 'Y'}, {900, 'R'}},
                 {false, true, true, true}, kCh10);
}

TEST_CASE("disco: the 1.0 setting reaches the section rule") {
    // One chart under both rules. drums0dnoflip ends the first section in 1.0
    // (NL-83) and not in 1.1 (NL-21), so the note at 200 swaps only in 1.1.
    // drumsd starts a section in 1.0 and is too short to start one in 1.1
    // (NL-20), so the note at 500 swaps only in 1.0.
    const std::vector<std::pair<uint32_t, std::string>> bodies = {
        {0, "drums0d"}, {100, "drums0dnoflip"}, {300, "drums0"}, {400, "drumsd"}, {600, "drums0"}};
    const std::vector<Hit> hits = {{50, 'R'}, {200, 'R'}, {500, 'R'}, {700, 'R'}};
    {
        INFO("1.1");
        check_bodies(bodies, hits, {true, true, false, false}, FillDeadlineRule::Ch11);
    }
    {
        INFO("1.0");
        check_bodies(bodies, hits, {true, false, true, false}, kCh10);
    }
}

TEST_CASE("disco 1.0: the flag swaps red and yellow only on Pro Drums") {
    // NL-83: a red tom becomes a yellow cymbal, and a yellow tom or yellow
    // cymbal becomes a red tom, only on Pro Drums. The .chart's yellow is a tom
    // and the .mid's a cymbal, so both yellows are covered.
    const std::vector<std::pair<uint32_t, std::string>> bodies = {{0, "drums0d"}};
    const std::vector<Hit> hits = {{50, 'R'}, {60, 'Y'}};
    const auto check_swap = [](const Song& song) {
        REQUIRE(song.sequence.size() == 2);
        const std::optional<ChordNote> red = song.sequence[0].chord.at(NoteColor::Yellow);
        const std::optional<ChordNote> yellow = song.sequence[1].chord.at(NoteColor::Red);
        REQUIRE(red.has_value());
        REQUIRE(yellow.has_value());
        CHECK(red->cymbaltype == NoteCymbalType::Cymbal);
        CHECK(yellow->cymbaltype == NoteCymbalType::Normal);
    };
    {
        INFO(".mid");
        check_swap(load_songbytes_mid(expert_mid(mid_marks(bodies), hits), expert_reading(true),
                                      core::default_rules(), kCh10));
        CHECK(mid_swaps(kCh10, mid_marks(bodies), hits, false) == std::vector<bool>{false, false});
    }
    {
        INFO(".chart");
        check_swap(load_songbytes_chart(expert_chart(chart_marks(bodies), hits),
                                        expert_reading(true), core::default_rules(), kCh10));
        CHECK(chart_swaps(kCh10, chart_marks(bodies), hits, false) ==
              std::vector<bool>{false, false});
    }
}

TEST_CASE("disco 1.0: the start tick is inside a section and the end tick is not") {
    // NL-83: a note on the start tick is inside, and one on the end tick is not.
    check_bodies({{100, "drums0d"}, {200, "drums0"}},
                 {{99, 'R'}, {100, 'R'}, {199, 'R'}, {200, 'R'}}, {false, true, true, false},
                 kCh10);
}

TEST_CASE("disco 1.0: a number that does not read, or a short .mid third part, is no marker") {
    // NL-84: 1.0 refuses the whole chart on these texts. Hydra loads the chart
    // and reads no marker in their place, so the open section runs on.
    const std::vector<Hit> hits = {{50, 'R'}, {150, 'R'}};
    for (const std::string bad : {"[mix x drums0]", "[mix 3 drum]"}) {
        CAPTURE(bad);
        CHECK(mid_swaps(kCh10, {{0, "[mix 3 drums0d]"}, {100, bad}}, hits) ==
              std::vector<bool>{true, true});
    }
    CHECK(chart_swaps(kCh10, {{0, "mix_3_drums0d"}, {100, "mix_x_drums0"}}, hits) ==
          std::vector<bool>{true, true});
}

TEST_CASE("disco 1.0: a .chart text is cut five characters past the tick, untrimmed") {
    // NL-84: the text runs from just after " = E " to the line's end, with
    // nothing trimmed. A second space after E makes it start with a space, so
    // it is no marker; a trailing space makes its last character a space, so
    // it ends a section instead of starting one. 1.1 trims both (NL-19).
    const std::vector<Hit> one = {{50, 'R'}};
    CHECK(chart_swaps(kCh10, {{0, " mix_3_drums0d"}}, one) == std::vector<bool>{false});
    CHECK(chart_swaps(FillDeadlineRule::Ch11, {{0, " mix_3_drums0d"}}, one) ==
          std::vector<bool>{true});
    const std::vector<Mark> trailing = {{0, "mix_3_drums0d"}, {100, "mix_3_drums0d "}};
    const std::vector<Hit> two = {{50, 'R'}, {150, 'R'}};
    CHECK(chart_swaps(kCh10, trailing, two) == std::vector<bool>{true, false});
    CHECK(chart_swaps(FillDeadlineRule::Ch11, trailing, two) == std::vector<bool>{true, true});
    // NL-84: the number is read as a whole number with spaces and a sign
    // allowed, so each of these names Expert.
    for (const std::string text : {"mix_03_drums0d", "mix_+3_drums0d", "mix_ 3 _drums0d"}) {
        CAPTURE(text);
        CHECK(chart_swaps(kCh10, {{0, text}}, one) == std::vector<bool>{true});
    }
}

TEST_CASE("disco 1.0: a .chart marker counts only in its own section, naming its own difficulty") {
    // NL-84: a marker naming Hard in the Expert section does nothing there,
    // neither ending Expert's section nor starting one.
    CHECK(chart_swaps(kCh10, {{0, "mix_3_drums0d"}, {100, "mix_2_drums0"}, {300, "mix_3_drums0"},
                              {400, "mix_2_drums0d"}},
                      {{50, 'R'}, {200, 'R'}, {500, 'R'}}) == std::vector<bool>{true, true, false});
    // A marker naming Expert in the Hard section does nothing to Expert.
    const std::string sections =
        testchart::section(diff_row(Difficulty::Hard).section, testchart::line(0, "E mix_3_drums0d")) +
        testchart::section(expert().section, testchart::line(50, "N 1 0"));
    const Song song = load_songbytes_chart(testchart::chart_bytes(sections), expert_reading(true),
                                           core::default_rules(), kCh10);
    REQUIRE(song.sequence.size() == 1);
    CHECK_FALSE(song.sequence[0].chord.at(NoteColor::Yellow).has_value());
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
