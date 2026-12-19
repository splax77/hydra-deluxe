// The loader under Clone Hero 1.0's rules with Note Shuffle on: it runs 1.0's
// shuffle (apply_note_shuffle_ch10) over each chord's notes in file order,
// keeps every odd note as a note (Chord::place_shuffled_note), takes the
// award off a Star Power phrase that holds a note on no pad
// (Song::cancelled_sp_phrases), and lights no drum lane from a note on no pad.
// apply_shuffle_switch in parse/song.cpp is the owner. The game side is NL-85
// to NL-96 on docs/clone-hero/02-note-list.md and SP-56 and SP-57 on
// docs/clone-hero/05-star-power.md.
//
// The chart is Rush - YYZ from the test charts, read Expert, Pro Drums, 2x
// Bass on (ChartReading's defaults), the reading of the user's 1.0 bot run
// that NL-95 records.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"  // hash_chart_file
#include "core/error_kind.h"
#include "core/game_rules.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"
#include "parse/chart_reading.h"
#include "parse/note_shuffle.h"
#include "parse/song.h"
#include "song_equal.h"
#include "testdata_dirs.h"

using namespace hydra;

// The whole file sits in its own namespace, so its short helper names never
// meet another test file's in a unity batch.
namespace ch10_shuffle_load_test {

std::string yyz_path() {
    return corpus::root() + "/common/Summer Blast _25 Setlist/Tier 4/Rush - YYZ/notes.mid";
}

ChartReading reading_with_shuffle(bool noteshuffle) {
    ChartReading reading;
    reading.noteshuffle = noteshuffle;
    return reading;
}

// YYZ under `fills`, with its id as the app reads it (hash_chart_file).
Song load_yyz(FillDeadlineRule fills, bool noteshuffle) {
    const std::string path = yyz_path();
    const std::string id = app::hash_chart_file(path).text();
    return load_songpath(path, reading_with_shuffle(noteshuffle), core::default_rules(), fills, id);
}

// The chord at `tick`; the case stops when the song has none there.
const SongTimestamp& timestamp_at_tick(const Song& song, int64_t tick) {
    const auto it = std::find_if(song.sequence.begin(), song.sequence.end(),
                                 [&](const SongTimestamp& ts) { return ts.timecode.ticks() == tick; });
    CAPTURE(tick);
    REQUIRE(it != song.sequence.end());
    return *it;
}

bool holds_no_pad_note(const Chord& chord) {
    for (const ChordNote& note : chord.note_list())
        if (!has_pad(note)) return true;
    return false;
}

struct MarkCounts {
    int ghosts = 0;
    int accents = 0;
};

MarkCounts mark_counts(const Song& song) {
    MarkCounts out;
    for (const SongTimestamp& ts : song.sequence)
        for (const ChordNote& note : ts.chord.note_list()) {
            if (note.is_ghost()) ++out.ghosts;
            if (note.is_accent()) ++out.accents;
        }
    return out;
}

TEST_CASE("ch10 shuffle load: YYZ loads under 1.0 with Note Shuffle on and keeps every note") {
    std::optional<Song> shuffled;
    REQUIRE_NOTHROW(shuffled.emplace(load_yyz(FillDeadlineRule::Ch10, true)));
    const Song unshuffled = load_yyz(FillDeadlineRule::Ch10, false);

    // NL-95, from the user's 1.0 bot run: two yellow cymbals at 23760, and a
    // note on no pad in each of the chords at 24960 and 25920.
    int yellow_cymbals = 0;
    for (const ChordNote& note : timestamp_at_tick(*shuffled, 23760).chord.note_list())
        if (note.colortype == NoteColor::Yellow && note.is_cymbal()) ++yellow_cymbals;
    CHECK(yellow_cymbals == 2);
    CHECK(holds_no_pad_note(timestamp_at_tick(*shuffled, 24960).chord));
    CHECK(holds_no_pad_note(timestamp_at_tick(*shuffled, 25920).chord));

    // Every odd note stays a note, and every note keeps its mark.
    CHECK(shuffled->note_count() == unshuffled.note_count());
    const MarkCounts on = mark_counts(*shuffled);
    const MarkCounts off = mark_counts(unshuffled);
    CHECK(on.ghosts == off.ghosts);
    CHECK(on.accents == off.accents);

    // The shuffle moved the notes, so the file order that named their lanes
    // is gone; the unshuffled load still holds it.
    CHECK(shuffled->chord_file_order.empty());
    CHECK(unshuffled.chord_file_order.size() == unshuffled.sequence.size());
}

TEST_CASE("ch10 shuffle load: a phrase holding a note on no pad gives no Star Power, every other phrase is kept") {
    const Song shuffled = load_yyz(FillDeadlineRule::Ch10, true);
    const Song unshuffled = load_yyz(FillDeadlineRule::Ch10, false);
    // The shuffle moves pads, never ticks, so the two sequences line up
    // chord for chord, and no chord ends a phrase that did not before.
    REQUIRE(shuffled.sequence.size() == unshuffled.sequence.size());
    for (size_t i = 0; i < shuffled.sequence.size(); ++i) {
        CAPTURE(i);
        CHECK(shuffled.sequence[i].timecode.ticks() == unshuffled.sequence[i].timecode.ticks());
        if (shuffled.sequence[i].ends_sp_phrase()) CHECK(unshuffled.sequence[i].ends_sp_phrase());
    }

    size_t cancelled = 0;
    for (size_t last = 0; last < unshuffled.sequence.size(); ++last) {
        const SongTimestamp& end = unshuffled.sequence[last];
        if (!end.ends_sp_phrase()) continue;
        const int64_t start = end.sp_phrase_start.value();
        CAPTURE(start);
        // The phrase's chords: from its start tick through the chord that
        // ends it.
        std::optional<size_t> first_no_pad;
        size_t first = last;
        while (first > 0 && unshuffled.sequence[first - 1].timecode.ticks() >= start) --first;
        for (size_t i = first; i <= last; ++i)
            if (!first_no_pad && holds_no_pad_note(shuffled.sequence[i].chord)) first_no_pad = i;
        const auto record = std::find_if(
            shuffled.cancelled_sp_phrases.begin(), shuffled.cancelled_sp_phrases.end(),
            [&](const CancelledSpPhrase& c) { return c.start_tick == start; });
        if (first_no_pad) {
            // No chord of the phrase awards it, and the record names the
            // phrase, its last chord and the chord of its first note on no
            // pad, where 1.0's strip starts (SP-57).
            ++cancelled;
            for (size_t i = first; i <= last; ++i) CHECK_FALSE(shuffled.sequence[i].ends_sp_phrase());
            REQUIRE(record != shuffled.cancelled_sp_phrases.end());
            CHECK(record->last == last);
            CHECK(record->first_stripped == *first_no_pad);
        } else {
            CHECK(shuffled.sequence[last].ends_sp_phrase());
            CHECK(shuffled.sequence[last].sp_phrase_start == end.sp_phrase_start);
            CHECK(record == shuffled.cancelled_sp_phrases.end());
        }
    }
    // The walk must meet a cancelled phrase, or it checked only the kept
    // ones. The record holds no phrase the walk did not cancel.
    CHECK(cancelled >= 1);
    CHECK(shuffled.cancelled_sp_phrases.size() == cancelled);
}

TEST_CASE("ch10 shuffle load: under 1.1's rules the loader runs 1.1's shuffle as before") {
    const Song shuffled = load_yyz(FillDeadlineRule::Ch11, true);
    Song expected = load_yyz(FillDeadlineRule::Ch11, false);
    REQUIRE(apply_note_shuffle(expected.sequence, true) == NoteShuffleResult::Shuffled);
    // The loader lights the lanes after the shuffle, with the switch on.
    expected.drum_lanes =
        light_drum_lanes(std::move(expected.drum_lanes), expected.sequence, true, *expected.game_rules);
    CHECK(testsong::songs_equal(shuffled, expected));
    CHECK(shuffled.cancelled_sp_phrases.empty());
}

// A lane over one chord that holds a red snare and a note on no pad, which
// only 1.0's shuffle makes (Chord::place_shuffled_note).
std::vector<SongTimestamp> red_and_no_pad_at(int64_t tick, const GameRules& game) {
    Chord chord(game);
    chord.place_shuffled_note(ChordNote{NoteColor::Red});
    chord.place_shuffled_note(ChordNote{NoteColor::NoPad});
    return {SongTimestamp(Timecode::raw(tick), chord)};
}

TEST_CASE("ch10 shuffle load: a note on no pad lights no drum lane under any lane rule") {
    const std::vector<NoteColor> red_only{NoteColor::Red};
    for (bool noteshuffle : {true, false}) {
        CAPTURE(noteshuffle);
        // Clone Hero's lanes: with the switch on every pad the span's notes
        // land on (D254), with it off the game's first-chord pick.
        const std::vector<DrumLane> ch = light_drum_lanes({DrumLane{50, 200, false, {}}},
                                                          red_and_no_pad_at(100, kCloneHeroRules), noteshuffle,
                                                          kCloneHeroRules);
        REQUIRE(ch.size() == 1);
        CHECK(ch[0].pads == red_only);
        // Stage Tour's roll pick reads the lane bits too.
        const std::vector<DrumLane> st = light_drum_lanes({DrumLane{50, 200, true, {}}},
                                                          red_and_no_pad_at(100, kStageTourRules), noteshuffle,
                                                          kStageTourRules);
        REQUIRE(st.size() == 1);
        CHECK(st[0].pads == red_only);
    }
}

// A song of one chord at tick 100 that holds a note on no pad, with or
// without a pad's note beside it, which only 1.0's shuffle makes.
Song one_chord_song(bool also_red) {
    Song song(480);
    Chord chord(kCloneHeroRules);
    if (also_red) chord.place_shuffled_note(ChordNote{NoteColor::Red});
    chord.place_shuffled_note(ChordNote{NoteColor::NoPad});
    song.sequence.push_back(SongTimestamp(Timecode::raw(100), chord));
    return song;
}

// The kind a stop throws, or nullopt when the song passes.
std::optional<ErrorKind> stop_kind(const Song& song) {
    try {
        require_no_pad_notes_modelled(song);
    } catch (const KindedError& e) {
        return e.kind();
    }
    return std::nullopt;
}

TEST_CASE("ch10 shuffle load: a fill ending on only notes on no pad stops the load") {
    // The fill's last chord is the one the fill ends on (has_activation).
    Song only_no_pad = one_chord_song(false);
    only_no_pad.sequence[0].activation_length = 50;
    CHECK(stop_kind(only_no_pad) == std::optional<ErrorKind>(ErrorKind::NoPadNoteUnmodelled));
    // A pad's note beside the no-pad one gives the fill a note to end on.
    Song with_pad = one_chord_song(true);
    with_pad.sequence[0].activation_length = 50;
    CHECK_FALSE(stop_kind(with_pad).has_value());
    // A chord with no fill ending on it is not the stop's case.
    CHECK_FALSE(stop_kind(one_chord_song(false)).has_value());
}

TEST_CASE("ch10 shuffle load: a double lane over a note on no pad stops the load, a single lane does not") {
    Song song = one_chord_song(true);
    song.drum_lanes.push_back(DrumLane{50, 200, true, {}});
    CHECK(stop_kind(song) == std::optional<ErrorKind>(ErrorKind::NoPadNoteUnmodelled));
    song.drum_lanes[0].double_lane = false;
    CHECK_FALSE(stop_kind(song).has_value());
    // A double lane that holds no note on no pad passes.
    Song clean = one_chord_song(true);
    clean.sequence[0].chord = Chord(kCloneHeroRules);
    clean.sequence[0].chord.place_shuffled_note(ChordNote{NoteColor::Red});
    clean.drum_lanes.push_back(DrumLane{50, 200, true, {}});
    CHECK_FALSE(stop_kind(clean).has_value());
}

}  // namespace ch10_shuffle_load_test
