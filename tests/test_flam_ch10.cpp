// The flam step under each game version (Chord::apply_flam_conversion and
// the rule the .mid reader hands it). The pads each version gives are NL-37
// and NL-97 on docs/clone-hero/02-note-list.md; these checks load the flam
// test chart, which puts a flam marker over every chord it has, under both
// versions with Note Shuffle off.

#include "doctest.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/model.h"
#include "core/rules.h"
#include "core/winstr.h"  // read_file_bytes
#include "load_util.h"     // the loaders with no chart id
#include "parse/chart_reading.h"
#include "parse/midi.h"
#include "parse/song.h"
#include "testdata_dirs.h"  // corpus::root

using namespace hydra;

namespace {

std::string flam_chart() { return corpus::root() + "/test_flammarker/flammarker_authored.mid"; }

// The chart's drum track as the file holds it, before any step of the reader
// runs.
struct AuthoredDrums {
    // The Expert pads the chart writes at each tick, the kick included. The
    // pads follow the kick's pitch in NoteColor order (DifficultyChartCodes).
    std::map<int64_t, std::set<NoteColor>> pads;
    // The tick of the drum track's first text event. On this chart it is the
    // one disco marker, and its section runs to the chart's end.
    std::optional<int64_t> first_text_tick;
};

AuthoredDrums read_authored_drums() {
    const MidiFile file(read_file_bytes(flam_chart()));
    const MidiTrack* track = file.drums_track();
    REQUIRE(track != nullptr);
    const int kick = difficulty_chart_codes(Difficulty::Expert).kick_pitch;
    const int lanes = static_cast<int>(NoteColor::Green) - static_cast<int>(NoteColor::Kick);
    AuthoredDrums out;
    int64_t tick = 0;
    for (const Message& m : track->messages) {
        tick += m.time;
        if (m.type == Message::Type::Text && !out.first_text_tick) out.first_text_tick = tick;
        if (!m.is_note_on()) continue;
        const int lane = static_cast<int>(m.note) - kick;
        if (lane < 0 || lane > lanes) continue;
        out.pads[tick].insert(static_cast<NoteColor>(static_cast<int>(NoteColor::Kick) + lane));
    }
    return out;
}

// The chart's one pad at `tick` besides the kick, or nothing when it writes
// none or more than one there. A flam converts only such a chord.
std::optional<NoteColor> lone_pad(const std::set<NoteColor>& pads) {
    std::optional<NoteColor> pad;
    for (NoteColor c : pads) {
        if (c == NoteColor::Kick) continue;
        if (pad) return std::nullopt;
        pad = c;
    }
    return pad;
}

Song load_flam_chart(FillDeadlineRule rule, bool prodrums) {
    ChartReading reading;
    reading.prodrums = prodrums;
    reading.noteshuffle = false;
    return load_songpath_mid(flam_chart(), reading, core::default_rules(), rule);
}

std::map<int64_t, Chord> chords_by_tick(const Song& song) {
    std::map<int64_t, Chord> out;
    for (const SongTimestamp& ts : song.sequence) out.emplace(ts.timecode.ticks(), ts.chord);
    return out;
}

bool holds_tom(const Chord& chord, NoteColor c) { return chord.at(c) && !chord.at(c)->is_cymbal(); }
bool holds_cymbal(const Chord& chord, NoteColor c) { return chord.at(c) && chord.at(c)->is_cymbal(); }

// The two loads of the chart under one Pro Drums setting, beside the chart's
// own pads.
struct FlamLoads {
    AuthoredDrums authored;
    std::map<int64_t, Chord> ch10;
    std::map<int64_t, Chord> ch11;
};

FlamLoads load_both(bool prodrums) {
    FlamLoads out{read_authored_drums(), chords_by_tick(load_flam_chart(FillDeadlineRule::Ch10, prodrums)),
                  chords_by_tick(load_flam_chart(FillDeadlineRule::Ch11, prodrums))};
    REQUIRE_FALSE(out.authored.pads.empty());
    REQUIRE(out.ch10.size() == out.ch11.size());
    for (const auto& [tick, pads] : out.authored.pads) {
        CAPTURE(tick);
        REQUIRE(out.ch10.count(tick) == 1);
        REQUIRE(out.ch11.count(tick) == 1);
    }
    return out;
}

// Whether the chart's chord at `tick` is a flammed blue tom: one pad, blue,
// and a tom as the default load reads it (the marker covers every chord, and
// under 1.1 a flammed blue tom keeps its blue tom).
bool is_flammed_blue_tom(const FlamLoads& loads, int64_t tick) {
    return lone_pad(loads.authored.pads.at(tick)) == NoteColor::Blue &&
           holds_tom(loads.ch11.at(tick), NoteColor::Blue);
}

}  // namespace

TEST_CASE("flam, Drums: under 1.0 rules a flammed blue tom is a yellow tom and a green tom") {
    // With Pro Drums off every pad is a tom and no disco section swaps red
    // and yellow, so every blue note the chart writes alone is a blue tom.
    const FlamLoads loads = load_both(/*prodrums=*/false);
    int blue_flams = 0;
    for (const auto& [tick, pads] : loads.authored.pads) {
        if (lone_pad(pads) != NoteColor::Blue) continue;
        ++blue_flams;
        CAPTURE(tick);
        const bool kick = pads.count(NoteColor::Kick) == 1;
        const Chord& ch10 = loads.ch10.at(tick);
        const Chord& ch11 = loads.ch11.at(tick);
        CAPTURE(ch10.code());
        CAPTURE(ch11.code());
        // 1.0: the blue tom moves to yellow and a green tom is added.
        CHECK(ch10.hands_count() == 2);
        CHECK(holds_tom(ch10, NoteColor::Yellow));
        CHECK(holds_tom(ch10, NoteColor::Green));
        CHECK_FALSE(ch10.at(NoteColor::Blue).has_value());
        CHECK(ch10.at(NoteColor::Kick).has_value() == kick);
        // 1.1, the default: the blue tom stays and a green tom is added.
        CHECK(ch11.hands_count() == 2);
        CHECK(holds_tom(ch11, NoteColor::Blue));
        CHECK(holds_tom(ch11, NoteColor::Green));
        CHECK(ch11.at(NoteColor::Kick).has_value() == kick);
    }
    // The chart writes a lone blue note, alone and with a kick, in every one
    // of its sections.
    CHECK(blue_flams > 0);
}

TEST_CASE("flam, Pro Drums: under 1.0 rules a flammed blue tom is a yellow tom and a green tom") {
    const FlamLoads loads = load_both(/*prodrums=*/true);
    REQUIRE(loads.authored.first_text_tick.has_value());
    const int64_t disco_start = *loads.authored.first_text_tick;
    int blue_tom_flams = 0;
    int before_disco = 0;
    for (const auto& [tick, pads] : loads.authored.pads) {
        if (!is_flammed_blue_tom(loads, tick)) continue;
        ++blue_tom_flams;
        CAPTURE(tick);
        const bool kick = pads.count(NoteColor::Kick) == 1;
        const Chord& ch10 = loads.ch10.at(tick);
        const Chord& ch11 = loads.ch11.at(tick);
        CAPTURE(ch10.code());
        CAPTURE(ch11.code());
        // 1.0: no blue note is left and a green tom is added.
        CHECK(ch10.hands_count() == 2);
        CHECK(holds_tom(ch10, NoteColor::Green));
        CHECK_FALSE(ch10.at(NoteColor::Blue).has_value());
        CHECK(ch10.at(NoteColor::Kick).has_value() == kick);
        // Before the disco section the moved note is a yellow tom. Inside it
        // the disco step, which runs after the flam step under both rules,
        // swaps red and yellow, so the yellow tom is not looked for there.
        if (tick < disco_start) {
            ++before_disco;
            CHECK(holds_tom(ch10, NoteColor::Yellow));
        }
        // 1.1, the default: the blue tom stays and a green tom is added.
        CHECK(ch11.hands_count() == 2);
        CHECK(holds_tom(ch11, NoteColor::Green));
        CHECK(ch11.at(NoteColor::Kick).has_value() == kick);
    }
    CHECK(blue_tom_flams > 0);
    CHECK(before_disco > 0);
}

TEST_CASE("flam: every chord but a flammed blue tom is the same under both rules") {
    // The six other flammed pads (red, the yellow and green toms, and the
    // three cymbals) and every chord with no flam to convert read the same
    // under 1.0 rules as under the default.
    for (const bool prodrums : {false, true}) {
        CAPTURE(prodrums);
        const FlamLoads loads = load_both(prodrums);
        // Each flammed pad the check covers, as (colour, cymbal), read before
        // the disco section, where the default load keeps the source pad on
        // its own colour.
        std::set<std::pair<NoteColor, bool>> flammed;
        for (const auto& [tick, pads] : loads.authored.pads) {
            CAPTURE(tick);
            const Chord& ch10 = loads.ch10.at(tick);
            const Chord& ch11 = loads.ch11.at(tick);
            CAPTURE(ch10.code());
            CAPTURE(ch11.code());
            const std::optional<NoteColor> pad = lone_pad(pads);
            if (pad == NoteColor::Blue && holds_tom(ch11, NoteColor::Blue)) continue;
            CHECK(ch10 == ch11);
            const bool before_disco =
                !loads.authored.first_text_tick || tick < *loads.authored.first_text_tick;
            if (pad && before_disco) flammed.insert({*pad, holds_cymbal(ch11, *pad)});
        }
        // Drums has red and the three toms, the blue tom being the one that
        // differs; Pro Drums adds the three cymbals.
        const std::set<std::pair<NoteColor, bool>> others_drums = {
            {NoteColor::Red, false}, {NoteColor::Yellow, false}, {NoteColor::Green, false}};
        const std::set<std::pair<NoteColor, bool>> others_pro = {
            {NoteColor::Red, false},   {NoteColor::Yellow, false}, {NoteColor::Green, false},
            {NoteColor::Yellow, true}, {NoteColor::Blue, true},    {NoteColor::Green, true}};
        CHECK(flammed == (prodrums ? others_pro : others_drums));
    }
}
