// Chords and songs built under Stage Tour's rules (core/game_rules.h), shared
// by the test files that need them. Each builder names the game it builds
// under, and a song's chords are built under the song's own game, so no
// builder here makes a song whose chords carry another game than the song.
// The one exception is red_chords_at, kept as test_stage_tour_window.cpp has
// always built it; chords_carry_song_game says which songs are which.
#ifndef HYDRA_TESTS_STAGE_TOUR_SONGS_H
#define HYDRA_TESTS_STAGE_TOUR_SONGS_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"

#include "core/game_rules.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"
#include "load_util.h"        // kTestFillRule
#include "parse/song.h"       // place_authored_fills, AuthoredFill
#include "record_fixtures.h"  // mark_phrase_end, build_fixture_song

namespace hydra::test::stage_tour {

// ---- one-chord builders -----------------------------------------------------

// The marked notes a chart can write on a pad: a cymbal, an accent and a
// ghost, each on the yellow lane, which can carry all three.
enum class Mark { Cymbal, Accent, Ghost };

// A one-note chord under `game`: the yellow pad, with `mark` on it.
inline Chord marked_yellow(const GameRules& game, Mark mark) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    switch (mark) {
        case Mark::Cymbal: c.apply_cymbal(NoteColor::Yellow); break;
        case Mark::Accent: c.apply_accent(NoteColor::Yellow); break;
        case Mark::Ghost: c.apply_ghost(NoteColor::Yellow); break;
    }
    return c;
}

// A one-note chord under `game`: the plain yellow pad.
inline Chord plain_yellow(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    return c;
}

// A yellow cymbal, then a yellow pad, with the markers' route: add_note, the
// cymbal marker, then add_note again.
inline Chord cymbal_then_pad(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    c.apply_cymbal(NoteColor::Yellow);
    c.add_note(NoteColor::Yellow);
    return c;
}

// A yellow pad, then a yellow cymbal named as one when it is added.
inline Chord pad_then_cymbal(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    c.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal);
    return c;
}

// Two ordinary notes of two colours: a red snare and a yellow pad.
inline Chord red_and_yellow(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Red);
    c.add_note(NoteColor::Yellow);
    return c;
}

// The yellow pad alone.
inline Chord yellow_pad(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    return c;
}

// ---- songs for the fill tests -------------------------------------------------

// The resolution of the songs song_under builds.
inline constexpr int64_t kRes = 480;

// What a test chord holds.
enum class Hands { KickOnly, RedPad, YellowCymbal };

struct TestChord {
    int64_t tick;
    Hands hands;
};

// A song at kRes and 120 BPM under `game`'s rules, holding `chords` in tick
// order, each with a kick under it, and no fills yet.
inline Song song_under(const GameRules& game, const std::vector<TestChord>& chords) {
    Song song(kRes);
    song.game_rules = &game;
    song.bpm_changes[0] = 120.0;
    song.build_timing();
    for (const TestChord& c : chords) {
        SongTimestamp ts;
        ts.timecode = song.timecode(c.tick);
        ts.chord = Chord(game);
        ts.chord.add_note(NoteColor::Kick);
        if (c.hands == Hands::RedPad) ts.chord.add_note(NoteColor::Red);
        if (c.hands == Hands::YellowCymbal) set_lane_flag(ts.chord.add_note(NoteColor::Yellow));
        song.sequence.push_back(ts);
    }
    return song;
}

// ---- songs for the window tests ---------------------------------------------

// A chart at 120 BPM, 192 ticks a beat, with one Red chord on each tick of
// `ticks`, timed at song speed `speed_percent` (test::build_fixture_song) and
// read under `game`. Its chords are build_fixture_song's, which carry Clone
// Hero's rules whatever `game` is; only the song names `game`.
inline Song red_chords_at(const std::vector<int64_t>& ticks, int speed_percent, const GameRules& game) {
    std::vector<test::FixtureNote> notes;
    for (int64_t tick : ticks) notes.push_back({tick});
    Song song = test::build_fixture_song(192, 120.0, notes, speed_percent);
    song.game_rules = &game;
    return song;
}

// ---- whole songs under one game ---------------------------------------------

// Whether every chord of `song` carries the song's own game. The pricing
// reads the chord's game (Chord::game_rules) and the window, the fills and
// the speed read the song's (Song::game_rules), so a song where the two
// differ is priced under one game and timed under the other.
inline bool chords_carry_song_game(const Song& song) {
    for (const SongTimestamp& ts : song.sequence)
        if (&ts.chord.game_rules() != song.game_rules) return false;
    return true;
}

// One note of a planned chord: its colour, whether it is the colour's
// cymbal, and its ghost or accent mark.
struct PlannedNote {
    NoteColor color;
    NoteCymbalType cymbal = NoteCymbalType::Normal;
    NoteDynamicType dynamic = NoteDynamicType::Normal;
};

struct PlannedChord {
    int64_t tick;
    std::vector<PlannedNote> notes;
    bool phrase_end = false;  // ends a Star Power phrase (mark_phrase_end)
};

// A song written out as a chart would give it: one tempo, its chords in tick
// order, the fills as the chart writes them, and at most one solo, named by
// its first and last chord.
struct SongPlan {
    int64_t resolution;
    double bpm;
    std::vector<PlannedChord> chords;
    std::vector<AuthoredFill> fills;
    std::optional<std::pair<size_t, size_t>> solo;
};

// `plan` built under `game`: the song and every chord carry `game`, from
// this one argument. Each note goes in through Chord::add_note, the readers'
// own builder, so a note `game` refuses (a second note of one colour under
// Clone Hero) throws ChartFileError here as it does in a reader. The fills
// land through place_authored_fills, the readers' one owner of landing,
// under `game`'s landing rule.
inline Song song_from_plan(const GameRules& game, const SongPlan& plan) {
    Song song(plan.resolution);
    song.game_rules = &game;
    song.bpm_changes[0] = plan.bpm;
    song.build_timing();
    for (const PlannedChord& c : plan.chords) {
        SongTimestamp ts;
        ts.timecode = song.timecode(c.tick);
        ts.chord = Chord(game);
        for (const PlannedNote& n : c.notes) ts.chord.add_note(n.color, n.cymbal).dynamictype = n.dynamic;
        if (c.phrase_end) mark_phrase_end(ts, c.tick, plan.resolution);
        song.sequence.push_back(std::move(ts));
    }
    if (plan.solo) {
        for (size_t i = plan.solo->first; i <= plan.solo->second; ++i) song.sequence.at(i).flag_solo = true;
        song.solo_sections = {{plan.solo->first, plan.solo->second}};
    }
    place_authored_fills(song, plan.fills, core::default_rules().fill_land_slop_beats, std::nullopt,
                         kTestFillRule);
    REQUIRE(chords_carry_song_game(song));
    return song;
}

// `plan` built under Stage Tour's rules, the song and its chords alike.
inline Song stage_tour_song(const SongPlan& plan) { return song_from_plan(kStageTourRules, plan); }

namespace detail {

// beat_song's shape (record_fixtures.h), which the engine activates on: 480
// ticks a beat at 240 BPM, a chord every beat from 0 to 11520, two phrases
// that bank enough Star Power by the first fill, a third before the second
// fill, and a four-chord solo. Every chord holds a kick and a red pad; `add`
// puts the rest of chord i in.
template <class Add>
SongPlan beat_plan(Add add) {
    SongPlan plan;
    plan.resolution = 480;
    plan.bpm = 240.0;
    for (int64_t tick = 0, i = 0; tick <= 11520; tick += 480, ++i) {
        PlannedChord c{tick, {{NoteColor::Kick}, {NoteColor::Red}}};
        c.phrase_end = tick == 480 || tick == 1920 || tick == 7680;
        add(static_cast<size_t>(i), c.notes);
        plan.chords.push_back(std::move(c));
    }
    plan.fills = {{4800, 5760}, {8640, 9600}};
    plan.solo = std::pair<size_t, size_t>{6, 9};
    return plan;
}

}  // namespace detail

// A Stage Tour song whose marked notes each pay a plain pad's price there and
// more under Clone Hero: yellow cymbals, accented blue pads and ghosted green
// pads, in turn, on top of each chord's kick and red pad.
inline SongPlan marked_notes_plan() {
    return detail::beat_plan([](size_t i, std::vector<PlannedNote>& notes) {
        switch (i % 4) {
            case 1: notes.push_back({NoteColor::Yellow, NoteCymbalType::Cymbal}); break;
            case 2: notes.push_back({NoteColor::Blue, NoteCymbalType::Normal, NoteDynamicType::Accent}); break;
            case 3: notes.push_back({NoteColor::Green, NoteCymbalType::Normal, NoteDynamicType::Ghost}); break;
            default: break;
        }
    });
}

// A Stage Tour song with a pad and the same colour's cymbal in one chord,
// which Stage Tour keeps as two notes and Clone Hero refuses: a yellow pair,
// a blue pair with an accented pad, and a ghosted green cymbal, in turn. The
// chords the two fills land on hold a green pair too.
inline SongPlan pad_and_cymbal_plan() {
    return detail::beat_plan([](size_t i, std::vector<PlannedNote>& notes) {
        switch (i % 4) {
            case 1:
                notes.push_back({NoteColor::Yellow});
                notes.push_back({NoteColor::Yellow, NoteCymbalType::Cymbal});
                break;
            case 2:
                notes.push_back({NoteColor::Blue, NoteCymbalType::Normal, NoteDynamicType::Accent});
                notes.push_back({NoteColor::Blue, NoteCymbalType::Cymbal});
                break;
            case 3: notes.push_back({NoteColor::Green, NoteCymbalType::Cymbal, NoteDynamicType::Ghost}); break;
            default:
                if (i == 12 || i == 20) {
                    notes.push_back({NoteColor::Green});
                    notes.push_back({NoteColor::Green, NoteCymbalType::Cymbal});
                }
                break;
        }
    });
}

// The Stage Tour test songs, each with its name.
struct NamedPlan {
    std::string name;
    SongPlan plan;
};

inline std::vector<NamedPlan> stage_tour_test_plans() {
    return {{"marked notes", marked_notes_plan()}, {"pad and cymbal", pad_and_cymbal_plan()}};
}

}  // namespace hydra::test::stage_tour

#endif  // HYDRA_TESTS_STAGE_TOUR_SONGS_H
