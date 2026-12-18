// The Stage Tour chart reader (parse/stagetour_chart.h), on song files the
// tests write (stagetour_chart_bytes.h). Each case states what the game's
// loader does to the notes (docs/stage-tour/README.md, sections 2 and 3) and
// checks the Song the reader builds.

#include "doctest.h"

#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "app/preview_view.h"
#include "core/game_rules.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/scoring.h"  // solo_figures
#include "doors/song_door.h"
#include "load_util.h"
#include "parse/chart_reading.h"
#include "parse/song.h"  // difficulty_name
#include "parse/stagetour_chart.h"
#include "search/pather.h"
#include "stage_tour_songs.h"  // chords_carry_song_game
#include "stagetour_chart_bytes.h"

using namespace hydra;

namespace {

constexpr size_t kEasy = 0, kMedium = 1, kExpert = 3;

stagetour::StageTourChart read(const stchart::Chart& c, Difficulty d, bool pro = true) {
    ChartReading reading;
    reading.difficulty = d;
    reading.prodrums = pro;
    return stagetour::read_stagetour_chart(stchart::song_file(c), reading, core::default_rules(), kTestFillRule);
}

std::string read_refusal(const stchart::Chart& c) {
    try {
        read(c, Difficulty::Expert);
    } catch (const ChartFileError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("Stage Tour chart: Expert drops a kick flagged for Expert+ and a note left with no lanes; Expert+ keeps both") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kKick | stchart::kSnare}, {500'000, stchart::kKick}, {1'000'000, stchart::kSnare}};
    c.expert_flags = {{0, stchart::kPlusKickOnly}, {500'000, stchart::kPlusKickOnly}};

    const Song expert = read(c, Difficulty::Expert).song;
    REQUIRE(expert.sequence.size() == 2);
    CHECK_FALSE(expert.sequence[0].chord.at(NoteColor::Kick).has_value());
    CHECK(expert.sequence[0].chord.at(NoteColor::Red).has_value());

    const Song plus = read(c, Difficulty::ExpertPlus).song;
    REQUIRE(plus.sequence.size() == 3);
    CHECK(plus.sequence[0].chord.at(NoteColor::Kick).has_value());
    CHECK(plus.sequence[1].chord.at(NoteColor::Kick).has_value());
}

TEST_CASE("Stage Tour chart: Expert+ drops a kick flagged not for Expert+, and Expert keeps it") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kKick | stchart::kSnare}};
    c.expert_flags = {{0, stchart::kNonPlusKickOnly}};

    CHECK(read(c, Difficulty::Expert).song.sequence[0].chord.at(NoteColor::Kick).has_value());
    CHECK_FALSE(read(c, Difficulty::ExpertPlus).song.sequence[0].chord.at(NoteColor::Kick).has_value());
}

TEST_CASE("Stage Tour chart: four-lane reads a cymbal as its pad; Pro Drums keeps the cymbal") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kYellowCymbal}};

    const Chord four = read(c, Difficulty::Expert, /*pro=*/false).song.sequence[0].chord;
    REQUIRE(four.count() == 1);
    CHECK_FALSE(four.at(NoteColor::Yellow)->is_cymbal());

    const Chord pro = read(c, Difficulty::Expert, /*pro=*/true).song.sequence[0].chord;
    REQUIRE(pro.count() == 1);
    CHECK(pro.at(NoteColor::Yellow)->is_cymbal());
}

TEST_CASE("Stage Tour chart: Pro Drums keeps a pad and its cymbal as two notes of one chord; four-lane folds them") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kBluePad | stchart::kBlueCymbal}};

    const Song pro = read(c, Difficulty::Expert, /*pro=*/true).song;
    REQUIRE(pro.sequence.size() == 1);
    const Chord& chord = pro.sequence[0].chord;
    CHECK(chord.count() == 2);
    int blue_pads = 0, blue_cymbals = 0;
    for (const ChordNote& n : chord.note_list()) {
        if (n.colortype != NoteColor::Blue) continue;
        (n.is_cymbal() ? blue_cymbals : blue_pads) += 1;
    }
    CHECK(blue_pads == 1);
    CHECK(blue_cymbals == 1);

    CHECK(read(c, Difficulty::Expert, /*pro=*/false).song.sequence[0].chord.count() == 1);
}

TEST_CASE("Stage Tour chart: a disco flip swaps snare and yellow in four-lane drums only") {
    stchart::Chart c;
    c.flips = {{0, 1'000'000}};
    c.notes[kExpert] = {{0, stchart::kSnare}, {500'000, stchart::kYellowCymbal}, {1'000'000, stchart::kSnare}};

    const Song four = read(c, Difficulty::Expert, /*pro=*/false).song;
    CHECK(four.sequence[0].chord.at(NoteColor::Yellow).has_value());
    CHECK_FALSE(four.sequence[0].chord.at(NoteColor::Red).has_value());
    CHECK(four.sequence[1].chord.at(NoteColor::Red).has_value());
    CHECK_FALSE(four.sequence[1].chord.at(NoteColor::Yellow).has_value());
    // The flip's end is outside it.
    CHECK(four.sequence[2].chord.at(NoteColor::Red).has_value());

    const Song pro = read(c, Difficulty::Expert, /*pro=*/true).song;
    CHECK(pro.sequence[0].chord.at(NoteColor::Red).has_value());
    CHECK(pro.sequence[1].chord.at(NoteColor::Yellow)->is_cymbal());
}

TEST_CASE("Stage Tour chart: Beginner reads the Easy notes") {
    stchart::Chart c;
    c.notes[kEasy] = {{0, stchart::kSnare}, {960'000, stchart::kSnare}};
    c.notes[kMedium] = {{0, stchart::kSnare}, {480'000, stchart::kSnare}, {960'000, stchart::kSnare}};
    c.notes[kExpert] = {{0, stchart::kSnare}, {240'000, stchart::kSnare}};

    const Song easy = read(c, Difficulty::Easy).song;
    REQUIRE(easy.sequence.size() == 2);
    CHECK(chord_ticks(read(c, Difficulty::Beginner).song) == chord_ticks(easy));
}

TEST_CASE("Stage Tour chart: a flam is one note that keeps a flam mark") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}, {500'000, stchart::kSnare}};
    c.expert_flags = {{500'000, stchart::kFlam}};

    const stagetour::StageTourChart read_chart = read(c, Difficulty::Expert);
    REQUIRE(read_chart.song.sequence.size() == 2);
    CHECK(read_chart.song.sequence[1].chord.count() == 1);
    CHECK(read_chart.flam_chords == std::vector<size_t>{1});
}

TEST_CASE("Stage Tour chart: the tempo map is built from the sync track's ticks, and a half tick rounds to even") {
    stchart::Chart c;
    // 512 ticks per quarter and 512,000 microseconds per quarter: one tick is
    // 1,000 microseconds, and every time below divides into whole binary
    // fractions, so a half tick is exactly a half. The second tempo, twice as
    // fast, starts at tick 1,024 (two quarters, 1,024,000 microseconds).
    c.resolution = 512;
    c.tempos = {{0, 512'000}, {1024, 256'000}};
    c.sigs = {{0, 4, 2}, {2048, 3, 3}};
    c.notes[kExpert] = {{2'500, stchart::kSnare},  // 2.5 ticks: the even one is 2
                        {3'500, stchart::kSnare},  // 3.5 ticks: the even one is 4
                        {5'750, stchart::kSnare},  // 5.75 ticks: the nearest is 6
                        {1'024'000 + 128'000, stchart::kSnare}};  // half a quarter into the second tempo

    const Song song = read(c, Difficulty::Expert).song;
    CHECK(song.bpm_changes.at(0) == doctest::Approx(60'000'000.0 / 512'000));
    CHECK(song.bpm_changes.at(1024) == doctest::Approx(60'000'000.0 / 256'000));
    CHECK(SongTestDoor::timesig_changes(song).at(2048) == std::pair<int, int>{3, 8});
    CHECK(chord_ticks(song) == std::vector<int64_t>{2, 4, 6, 1024 + 256});
}

TEST_CASE("Stage Tour chart: the rounding sends an exact half to the even whole number, both signs") {
    CHECK(stagetour::round_half_to_even(2.5) == 2.0);
    CHECK(stagetour::round_half_to_even(3.5) == 4.0);
    CHECK(stagetour::round_half_to_even(-2.5) == -2.0);
    CHECK(stagetour::round_half_to_even(-3.5) == -4.0);
    CHECK(stagetour::round_half_to_even(2.4999) == 2.0);
    CHECK(stagetour::round_half_to_even(2.5001) == 3.0);
}

TEST_CASE("Stage Tour chart: a note after the header's song end is kept") {
    stchart::Chart c;
    c.end_us = 1'000'000;
    c.notes[kExpert] = {{500'000, stchart::kSnare}, {2'000'000, stchart::kSnare}};

    CHECK(read(c, Difficulty::Expert).song.sequence.size() == 2);
}

TEST_CASE("Stage Tour chart: another STSG or STct version is refused, naming both versions") {
    stchart::Chart song_version;
    song_version.song_version = stagetour::kSongFileVersion + 1;
    const std::string a = read_refusal(song_version);
    CHECK(a.find("STSG") != std::string::npos);
    CHECK(a.find(std::to_string(stagetour::kSongFileVersion)) != std::string::npos);
    CHECK(a.find(std::to_string(stagetour::kSongFileVersion + 1)) != std::string::npos);

    stchart::Chart chart_version;
    chart_version.chart_version = stagetour::kChartVersion + 1;
    const std::string b = read_refusal(chart_version);
    CHECK(b.find("STct") != std::string::npos);
    CHECK(b.find(std::to_string(stagetour::kChartVersion)) != std::string::npos);
    CHECK(b.find(std::to_string(stagetour::kChartVersion + 1)) != std::string::npos);
}

TEST_CASE("Stage Tour chart: a drum track with bytes left over is refused") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}};
    CHECK(read_refusal(c).empty());
    c.drum_trailer = {0};
    CHECK(read_refusal(c).find("left over") != std::string::npos);
}

TEST_CASE("Stage Tour chart: the sections track names the practice sections, and the Preview shows them") {
    stchart::Chart c;
    constexpr int64_t kQuarter = stchart::kUsPerQuarter;
    // Four quarter notes at the first tempo, then a tempo twice as fast, so
    // the section after the change lands on a tick only the tempo map gives.
    // Its name is longer than 127 bytes, so its length takes two bytes.
    constexpr int64_t kChangeTick = 4 * int64_t{stchart::kResolution};
    c.tempos = {{0, stchart::kUsPerQuarter}, {kChangeTick, stchart::kUsPerQuarter / 2}};
    const std::string long_name(200, 'x');
    c.sections = {{kQuarter, "Intro"}, {4 * kQuarter, "Verse 1A"}, {5 * kQuarter, long_name}};
    for (int beat = 0; beat < 16; ++beat) c.notes[kExpert].push_back({beat * kQuarter, stchart::kSnare});

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.practice_sections.size() == 3);
    CHECK(song.practice_sections[0].tick == stchart::kResolution);
    CHECK(song.practice_sections[0].name == "Intro");
    CHECK(song.practice_sections[1].tick == kChangeTick);
    CHECK(song.practice_sections[1].name == "Verse 1A");
    CHECK(song.practice_sections[2].tick == kChangeTick + 2 * stchart::kResolution);
    CHECK(song.practice_sections[2].name == long_name);

    // The Preview's time box reads them as it reads Clone Hero's: no line
    // before the first section, then the one the playhead is in.
    const app::PreviewScene scene = app::build_preview_scene(song, nullptr);
    const auto line_at = [&](int64_t tick) {
        return app::build_time_box(scene, song.timing().ms_index().at(tick), 1e6).section_line;
    };
    CHECK(line_at(0).empty());
    CHECK(line_at(stchart::kResolution) == "Section Intro");
    CHECK(line_at(kChangeTick - 1) == "Section Intro");
    CHECK(line_at(kChangeTick) == "Section Verse 1A");
}

TEST_CASE("Stage Tour chart: a chart with an empty sections track has no practice sections") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}};
    CHECK(read(c, Difficulty::Expert).song.practice_sections.empty());
}

TEST_CASE("Stage Tour chart: a sections track with bytes left over is refused") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}};
    c.sections = {{0, "Intro"}};
    CHECK(read_refusal(c).empty());
    c.sections_trailer = {0};
    CHECK(read_refusal(c).find("left over") != std::string::npos);
}

TEST_CASE("Stage Tour chart: the fill lands on its last padded note, and the read song is searched as Stage Tour's") {
    stchart::Chart c;
    // A snare every quarter note (480 ticks) for 16 measures, a Stage Power
    // phrase over the first two notes, and a fill from beat 8 to beat 10 whose
    // last note is a lone kick.
    for (int beat = 0; beat < 64; ++beat)
        c.notes[kExpert].push_back({beat * int64_t{stchart::kUsPerQuarter}, stchart::kSnare});
    c.notes[kExpert][10].lanes = stchart::kKick;
    c.sp = {{0, 2 * int64_t{stchart::kUsPerQuarter}}};
    c.fills = {{8 * int64_t{stchart::kUsPerQuarter}, 10 * int64_t{stchart::kUsPerQuarter}}};

    const Song song = read(c, Difficulty::Expert).song;
    CHECK(song.game_rules == &kStageTourRules);
    CHECK(test::stage_tour::chords_carry_song_game(song));
    CHECK(song.sequence[1].ends_sp_phrase());
    CHECK_FALSE(song.sequence[0].ends_sp_phrase());
    std::vector<int64_t> activations;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation()) activations.push_back(ts.timecode.ticks());
    CHECK(activations == std::vector<int64_t>{9 * stchart::kResolution});

    CHECK_NOTHROW((void)analyze_chart(song, SearchSettings{}));
}

namespace {

// A snare every quarter note for 16 measures, at Expert.
stchart::Chart quarter_snares() {
    stchart::Chart c;
    for (int beat = 0; beat < 64; ++beat)
        c.notes[kExpert].push_back({beat * int64_t{stchart::kUsPerQuarter}, stchart::kSnare});
    return c;
}

}  // namespace

TEST_CASE("Stage Tour chart: a solo span becomes a solo section, and the search pays its bonus") {
    stchart::Chart c = quarter_snares();
    // The solo holds beats 4 and 5 (start <= t < end): beat 6 sits on its end.
    c.solos = {{4 * int64_t{stchart::kUsPerQuarter}, 6 * int64_t{stchart::kUsPerQuarter}}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.solo_sections.size() == 1);
    CHECK(song.solo_sections[0].first == 4);
    CHECK(song.solo_sections[0].last == 5);

    const std::vector<SoloFigures> figures = solo_figures(song);
    REQUIRE(figures.size() == 1);
    CHECK(figures[0].bonus > 0);
    const HydraRecord record = analyze_chart(song, SearchSettings{});
    REQUIRE_FALSE(record.paths.empty());
    CHECK(record.paths[0].score_solo == figures[0].bonus);
}

TEST_CASE("Stage Tour chart: each note takes its colour's accent or ghost mark from the dynamics byte") {
    stchart::Chart c;
    c.notes[kExpert] = {
        {0, stchart::kKick | stchart::kSnare | stchart::kBluePad,
         stchart::kSnareAccent | stchart::kGreenGhost},
        {500'000, stchart::kYellowPad | stchart::kYellowCymbal | stchart::kGreenPad,
         stchart::kYellowGhost | stchart::kGreenGhost | stchart::kGreenAccent},
    };

    const Song song = read(c, Difficulty::Expert, /*pro=*/true).song;
    REQUIRE(song.sequence.size() == 2);
    const Chord& first = song.sequence[0].chord;
    CHECK(first.at(NoteColor::Red)->is_accent());
    CHECK_FALSE(first.at(NoteColor::Blue)->is_accent());
    CHECK_FALSE(first.at(NoteColor::Blue)->is_ghost());
    CHECK_FALSE(first.at(NoteColor::Kick)->is_accent());
    CHECK_FALSE(first.at(NoteColor::Kick)->is_ghost());
    // A pad and its cymbal share their colour's mark; an accent bit wins over
    // a ghost bit on one colour.
    int yellow_ghosts = 0;
    for (const ChordNote& n : song.sequence[1].chord.note_list())
        if (n.colortype == NoteColor::Yellow && n.is_ghost()) ++yellow_ghosts;
    CHECK(yellow_ghosts == 2);
    CHECK(song.sequence[1].chord.at(NoteColor::Green)->is_accent());
}

TEST_CASE("Stage Tour chart: a note the disco flip moves keeps its own mark") {
    stchart::Chart c;
    c.flips = {{0, 1'000'000}};
    c.notes[kExpert] = {{0, stchart::kSnare, stchart::kSnareAccent},
                        {500'000, stchart::kYellowCymbal, stchart::kYellowGhost}};

    const Song four = read(c, Difficulty::Expert, /*pro=*/false).song;
    CHECK(four.sequence[0].chord.at(NoteColor::Yellow)->is_accent());
    CHECK(four.sequence[1].chord.at(NoteColor::Red)->is_ghost());
}

TEST_CASE("Stage Tour chart: a note less than half a tick past a fill's end is outside it") {
    stchart::Chart c = quarter_snares();
    // One tick is 1,000 microseconds. Beat 10's note is moved 400 microseconds
    // late, so it rounds to the fill end's own tick but its time is past it.
    c.notes[kExpert][10].us += 400;
    c.fills = {{8 * int64_t{stchart::kUsPerQuarter}, 10 * int64_t{stchart::kUsPerQuarter}}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.sequence[10].timecode.ticks() == 10 * stchart::kResolution);
    CHECK(song.sequence[9].has_activation());
    CHECK_FALSE(song.sequence[10].has_activation());
}

TEST_CASE("Stage Tour chart: a note less than half a tick before a phrase's end is inside it") {
    stchart::Chart c = quarter_snares();
    // Beat 2's note is moved 400 microseconds early: it rounds to the
    // phrase end's own tick, but its time is inside the phrase.
    c.notes[kExpert][2].us -= 400;
    c.sp = {{0, 2 * int64_t{stchart::kUsPerQuarter}}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.sequence[2].timecode.ticks() == 2 * stchart::kResolution);
    CHECK(song.sequence[2].ends_sp_phrase());
    CHECK_FALSE(song.sequence[1].ends_sp_phrase());
    CHECK(song.sequence[2].sp_phrase_start == 0);
}

// Drum rolls (docs/stage-tour/README.md, section 5, "Drum rolls"; the game's
// methods are named at GameRules::drum_lane_pick in core/game_rules.cpp).
// One tick is 1,000 microseconds at the default tempo.

TEST_CASE("Stage Tour chart: a double roll takes both its lanes from one chord when that chord has two") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare | stchart::kBluePad},
                        {100'000, stchart::kYellowPad},
                        {200'000, stchart::kGreenPad}};
    c.double_rolls = {{0, 300'000}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.drum_lanes.size() == 1);
    CHECK(song.drum_lanes[0].double_lane);
    // The first chord's snare and blue fill the roll; the later chords add
    // nothing.
    CHECK(song.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Red, NoteColor::Blue});

    // The same lane and chords under Clone Hero's rule take the first
    // chord's lowest pad and the next chord's highest, so the field is what
    // picks the rule.
    const std::vector<DrumLane> ch =
        light_drum_lanes({DrumLane{0, 300, true, {}}}, song.sequence, false, kCloneHeroRules);
    REQUIRE(ch.size() == 1);
    CHECK(ch[0].pads == std::vector<NoteColor>{NoteColor::Red, NoteColor::Yellow});
}

TEST_CASE("Stage Tour chart: in Pro Drums a pad and its cymbal are a double roll's two lanes; four-lane folds them into one") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kYellowPad | stchart::kYellowCymbal}, {100'000, stchart::kBluePad}};
    c.double_rolls = {{0, 200'000}};

    // Pro Drums: the yellow pad and yellow cymbal fill the roll, and both
    // light the one yellow column.
    const Song pro = read(c, Difficulty::Expert, /*pro=*/true).song;
    REQUIRE(pro.drum_lanes.size() == 1);
    CHECK(pro.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Yellow});

    // Four-lane: the fold leaves one yellow lane, so the blue chord gives the
    // second.
    const Song four = read(c, Difficulty::Expert, /*pro=*/false).song;
    REQUIRE(four.drum_lanes.size() == 1);
    CHECK(four.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Yellow, NoteColor::Blue});
}

TEST_CASE("Stage Tour chart: a roll reads only the chords from its start to just before its end") {
    stchart::Chart c;
    // A green one tick before the roll, a blue on its start, a snare on its
    // end.
    c.notes[kExpert] = {{99'000, stchart::kGreenPad}, {100'000, stchart::kBluePad}, {200'000, stchart::kSnare}};
    c.double_rolls = {{100'000, 200'000}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.sequence.size() == 3);
    REQUIRE(song.drum_lanes.size() == 1);
    CHECK(song.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Blue});
    // The lane's ticks hold the blue chord and neither of the others.
    CHECK(song.drum_lanes[0].start_tick > song.sequence[0].timecode.ticks());
    CHECK(song.drum_lanes[0].start_tick <= song.sequence[1].timecode.ticks());
    CHECK(song.drum_lanes[0].end_tick >= song.sequence[1].timecode.ticks());
    CHECK(song.drum_lanes[0].end_tick < song.sequence[2].timecode.ticks());
}

TEST_CASE("Stage Tour chart: a roll that starts before the last kept roll ends is dropped; on a tie the double roll is kept") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare},
                        {100'000, stchart::kYellowPad},
                        {200'000, stchart::kBluePad},
                        {250'000, stchart::kGreenPad}};
    // The double roll starts inside the first single roll, so it is dropped;
    // the second single roll starts as the first one ends, so it is kept.
    c.single_rolls = {{0, 200'000}, {200'000, 300'000}};
    c.double_rolls = {{100'000, 300'000}};

    const Song song = read(c, Difficulty::Expert).song;
    REQUIRE(song.drum_lanes.size() == 2);
    CHECK_FALSE(song.drum_lanes[0].double_lane);
    CHECK(song.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Red});
    CHECK_FALSE(song.drum_lanes[1].double_lane);
    CHECK(song.drum_lanes[1].pads == std::vector<NoteColor>{NoteColor::Blue});

    stchart::Chart tie;
    tie.notes[kExpert] = {{0, stchart::kSnare | stchart::kYellowPad}};
    tie.single_rolls = {{0, 100'000}};
    tie.double_rolls = {{0, 100'000}};
    const Song tied = read(tie, Difficulty::Expert).song;
    REQUIRE(tied.drum_lanes.size() == 1);
    CHECK(tied.drum_lanes[0].double_lane);
    CHECK(tied.drum_lanes[0].pads == std::vector<NoteColor>{NoteColor::Red, NoteColor::Yellow});
}

TEST_CASE("Stage Tour difficulties have no Clone Hero chart codes, so asking for them refuses by name") {
    for (const Difficulty d : {Difficulty::Beginner, Difficulty::ExpertPlus}) {
        CAPTURE(difficulty_name(d));
        std::string message;
        try {
            (void)difficulty_chart_codes(d);
        } catch (const std::logic_error& e) {
            message = e.what();
        }
        CHECK(message.find(difficulty_name(d)) != std::string::npos);
    }
}

TEST_CASE("Stage Tour chart: every difficulty a Stage Tour chart is read at has a name of its own") {
    const Difficulty all[] = {Difficulty::Beginner, Difficulty::Easy,   Difficulty::Medium,
                              Difficulty::Hard,     Difficulty::Expert, Difficulty::ExpertPlus};
    for (size_t i = 0; i < std::size(all); ++i)
        for (size_t j = i + 1; j < std::size(all); ++j) {
            CAPTURE(difficulty_name(all[i]));
            CHECK(std::string(difficulty_name(all[i])) != difficulty_name(all[j]));
        }
}

TEST_CASE("Stage Tour chart: a flam is marked only on a note with one lane besides the kick") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kBluePad | stchart::kBlueCymbal},
                        {500'000, stchart::kKick | stchart::kSnare},
                        {1'000'000, stchart::kKick}};
    c.expert_flags = {{0, stchart::kFlam}, {500'000, stchart::kFlam}, {1'000'000, stchart::kFlam}};

    // Pro Drums: the first note's pad and cymbal are two lanes, so the game
    // sets no flam lane on it; a kick with one other lane is a flam, and a
    // lone kick has no lane to flam.
    CHECK(read(c, Difficulty::Expert, /*pro=*/true).flam_chords == std::vector<size_t>{1});
    // Four-lane: the fold leaves the first note one lane.
    CHECK(read(c, Difficulty::Expert, /*pro=*/false).flam_chords == std::vector<size_t>{0, 1});
}

TEST_CASE("Stage Tour chart: a reading that asks for Note Shuffle is refused") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}};
    ChartReading reading;
    reading.noteshuffle = true;
    CHECK_THROWS_AS((void)stagetour::read_stagetour_chart(stchart::song_file(c), reading, core::default_rules(),
                                                          kTestFillRule),
                    ChartFileError);
}

TEST_CASE("Stage Tour chart: a count the bytes left cannot hold is refused before anything is sized by it") {
    stchart::Chart c;
    c.notes[kExpert] = {{0, stchart::kSnare}};
    std::vector<uint8_t> file = stchart::song_file(c);
    // The sync track's tempo count: after the song file header (magic,
    // version, three section pairs), the chart header (magic, version,
    // resolution, song end) and the first track's magic and length.
    const size_t tempo_count_at = 8 + 6 * 8 + 20 + 8;
    for (size_t i = 0; i < 3; ++i) file[tempo_count_at + i] = 0xFF;
    file[tempo_count_at + 3] = 0x7F;

    ChartReading reading;
    std::string message;
    try {
        (void)stagetour::read_stagetour_chart(file, reading, core::default_rules(), kTestFillRule);
    } catch (const ChartFileError& e) {
        message = e.what();
    }
    CHECK(message.find("count") != std::string::npos);
}
