// Clone Hero 1.0's Note Shuffle and flam step over every .mid chart of the
// test charts, read the way the app reads them under "1.0 rules": Expert, Pro
// Drums, 2x Bass, the 1.0 fill rule, each chart loaded with the id
// hash_chart_file gives (the seed 1.0's shuffle needs). Each case states a
// property every chart must meet, so a chart that breaks it is named, whatever
// chart it is. The game side is NL-85 to NL-97 on
// docs/clone-hero/02-note-list.md; the owners are apply_shuffle_switch in
// parse/song.cpp, chord_score_table in core/scoring.h, replay_stored_path in
// core/replay.h and Chord::apply_flam_conversion in core/model.h.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"  // analyze_chart_file, hash_chart_file
#include "app/config.h"    // Settings, the app's own settings
#include "core/error_kind.h"
#include "core/model.h"
#include "core/replay.h"
#include "core/scoring.h"
#include "core/song.h"
#include "core/winstr.h"  // read_file_bytes
#include "corpus_util.h" // chart_paths, the test charts as a library scan finds them
#include "parse/chart_files.h"
#include "parse/chart_reading.h"
#include "parse/midi.h"
#include "parse/song.h"
#include "testdata_dirs.h"

using namespace hydra;

// The whole file sits in its own namespace, so its short helper names never
// meet another test file's in a unity batch.
namespace ch10_shuffle_charts_test {

// The settings the app analyzes under with "1.0 rules" and Note Shuffle
// ticked, every other setting at its default.
app::AnalysisSettings ch10_shuffle_settings() {
    app::Settings s;
    s.fill_rule = FillDeadlineRule::Ch10;
    s.view_noteshuffle = true;
    return s.to_analysis_settings();
}

// The .mid charts of the test charts, as a library scan finds them.
std::vector<std::string> mid_charts() {
    std::vector<std::string> out;
    for (const std::string& path : corpus::chart_paths())
        if (chart_format_of(path) == ChartFormat::Mid) out.push_back(path);
    return out;
}

// One chart loaded as production loads it, with its id.
Song load_with_id(const std::string& path, const ChartReading& reading, const core::Rules& rules,
                  FillDeadlineRule fills) {
    return load_songpath(path, reading, rules, fills, app::hash_chart_file(path).text());
}

// One chart under 1.0's rules, with Note Shuffle on and off.
struct ChartLoads {
    std::string path;
    // The load with Note Shuffle on, when it did not stop.
    std::optional<Song> shuffled;
    // The kind of a KindedError the shuffled load stopped with.
    std::optional<ErrorKind> stop;
    // Anything else the shuffled load threw: what() of it.
    std::optional<std::string> other_error;
    // The load with Note Shuffle off; always set.
    std::optional<Song> unshuffled;
};

// Every .mid chart loaded once per run, under ch10_shuffle_settings. An
// unshuffled load that throws stops the case: every test chart loads with
// Note Shuffle off (test_replay.cpp's walk relies on the same).
const std::vector<ChartLoads>& all_loads() {
    static const std::vector<ChartLoads> loads = [] {
        const app::AnalysisSettings cfg = ch10_shuffle_settings();
        ChartReading off = cfg.reading();
        off.noteshuffle = false;
        std::vector<ChartLoads> out;
        for (const std::string& path : mid_charts()) {
            ChartLoads c;
            c.path = path;
            c.unshuffled.emplace(load_with_id(path, off, cfg.rules, cfg.fill_rule));
            try {
                c.shuffled.emplace(load_with_id(path, cfg.reading(), cfg.rules, cfg.fill_rule));
            } catch (const KindedError& e) {
                c.stop = e.kind();
                c.other_error = std::string(e.what());
            } catch (const std::exception& e) {
                c.other_error = std::string(e.what());
            }
            out.push_back(std::move(c));
        }
        return out;
    }();
    return loads;
}

// How many of the chord's notes a player can hit: every note on a pad
// (has_pad). Fewer than the chord's count() when it holds a note on no pad.
int hittable_notes(const Chord& chord) {
    int n = 0;
    for (const ChordNote& note : chord.note_list())
        if (has_pad(note)) ++n;
    return n;
}

TEST_CASE("ch10 shuffle charts: the reading is Expert, Pro Drums, 1.0 rules, Note Shuffle on") {
    const app::AnalysisSettings cfg = ch10_shuffle_settings();
    CHECK(cfg.difficulty == Difficulty::Expert);
    CHECK(cfg.prodrums);
    CHECK(cfg.noteshuffle);
    CHECK(cfg.fill_rule == FillDeadlineRule::Ch10);
    // A walk over no chart would check nothing.
    CHECK_FALSE(mid_charts().empty());
}

TEST_CASE("ch10 shuffle charts: every chart loads or stops with the freeze or the no-pad stop") {
    for (const ChartLoads& c : all_loads()) {
        CAPTURE(c.path);
        if (c.shuffled) continue;
        CAPTURE(*c.other_error);
        // The only stops are the game's freeze and the two places a note on
        // no pad is one Hydra does not model (require_no_pad_notes_modelled).
        // Any other throw is a reader that cannot take an odd chord.
        REQUIRE(c.stop.has_value());
        const bool allowed = *c.stop == ErrorKind::NoteShuffleFreezes ||
                             *c.stop == ErrorKind::NoPadNoteUnmodelled;
        CHECK(allowed);
    }
}

TEST_CASE("ch10 shuffle charts: every note stays, kicks stay put, and the streak ends only after a note on no pad") {
    const app::AnalysisSettings cfg = ch10_shuffle_settings();
    size_t loaded = 0;
    size_t no_pad_chords = 0;
    for (const ChartLoads& c : all_loads()) {
        if (!c.shuffled) continue;
        ++loaded;
        CAPTURE(c.path);
        const Song& on = *c.shuffled;
        const Song& off = *c.unshuffled;
        // The shuffle moves notes between pads and never drops or adds one.
        CHECK(on.note_count() == off.note_count());
        // It moves notes between pads within a chord, so the two sequences
        // line up chord for chord, and it never moves the kick (NL-86).
        REQUIRE(on.sequence.size() == off.sequence.size());
        for (size_t i = 0; i < on.sequence.size(); ++i) {
            CAPTURE(i);
            CHECK(on.sequence[i].chord.at(NoteColor::Kick) == off.sequence[i].chord.at(NoteColor::Kick));
        }
        // The streak a player has after each chord, worked out here from the
        // chart's notes alone (NL-96): the notes the player can hit since the
        // last chord that held a note on no pad. The table must give the same
        // streak, so a table that keeps a streak across a no-pad note, resets
        // it too early or counts a note on no pad fails.
        const ChordScoreTable table = chord_score_table(on, cfg.rules.sqout_rule);
        REQUIRE(table.rows.size() == on.sequence.size());
        int expected_before = 0;
        for (size_t i = 0; i < table.rows.size(); ++i) {
            CAPTURE(i);
            CAPTURE(on.sequence[i].chord.code());
            const ChordScoreRow& row = table.rows[i];
            const Chord& chord = on.sequence[i].chord;
            CHECK(row.combo_before == expected_before);
            if (hittable_notes(chord) < chord.count()) {
                ++no_pad_chords;
                expected_before = 0;
            } else {
                expected_before += chord.count();
            }
            CHECK(row.combo_after == expected_before);
        }
    }
    MESSAGE(loaded << " charts loaded, " << no_pad_chords << " chords with a note on no pad");
    CHECK(loaded > 0);
    // Rush - YYZ loads and holds such chords (test_ch10_shuffle_load.cpp), so
    // a walk that met none did not check the reset.
    CHECK(no_pad_chords > 0);
}

TEST_CASE("ch10 shuffle charts: a replay of each chart's best path runs to the end and pays the path's score") {
    const app::AnalysisSettings cfg = ch10_shuffle_settings();
    size_t replayed = 0;
    size_t no_path = 0;
    for (const ChartLoads& c : all_loads()) {
        if (!c.shuffled || c.shuffled->is_empty()) continue;
        CAPTURE(c.path);
        // The app's own analysis of the chart, which loads it again the same
        // way (analyze_chart_file).
        const app::AnalysisResult a = app::analyze_chart_file(c.path, cfg);
        if (a.record.paths.empty()) {
            ++no_path;
            continue;
        }
        ++replayed;
        const Path& best = a.record.best_path();
        CAPTURE(best.pathstring());
        const PathReplay pr = replay_stored_path(a.song, best, cfg.rules, {}, cfg.fill_rule);
        // One row per chord: the replay reached the chart's end.
        CHECK(pr.result.chords.size() == a.song.sequence.size());
        CHECK(pr.all_windows());
        CHECK(pr.totals_match());
        CHECK(pr.result.final.total() == best.totalscore());
    }
    MESSAGE(replayed << " best paths replayed, " << no_path << " charts with no path");
    CHECK(replayed > 0);
}

TEST_CASE("ch10 shuffle charts: YYZ's replay runs to the end and spells the two yellow cymbals with an = group") {
    // Plan T7's third check: the replay prints Chord::code's new groups as
    // they come. NL-95 records the two yellow cymbals at tick 23760.
    const app::AnalysisSettings cfg = ch10_shuffle_settings();
    const std::string yyz = corpus::chart_named("Rush - YYZ");
    REQUIRE_FALSE(yyz.empty());
    const app::AnalysisResult a = app::analyze_chart_file(yyz, cfg);
    REQUIRE_FALSE(a.record.paths.empty());
    const PathReplay pr = replay_stored_path(a.song, a.record.best_path(), cfg.rules, {}, cfg.fill_rule);
    CHECK(pr.result.chords.size() == a.song.sequence.size());
    CHECK(pr.faithful());
    const ReplayChord* row = nullptr;
    for (const ReplayChord& r : pr.result.chords)
        if (r.tick == 23760) row = &r;
    REQUIRE(row != nullptr);
    CAPTURE(row->chord_code);
    CHECK(row->chord_code.find('=') != std::string::npos);
}

// The chord the flam step was given, rebuilt from a 1.1 load's chord that the
// step made from a lone blue tom: 1.1 keeps the blue tom and adds a green copy
// of it (NL-37), so the blue tom and the kick beside it, if any, are that
// chord. Nothing when the 1.1 chord is not that step's output: 1.1's own step
// run on the rebuilt chord must give it back.
std::optional<Chord> flam_source_of(const Chord& ch11) {
    if (!ch11.at(NoteColor::Blue) || ch11.at(NoteColor::Blue)->is_cymbal()) return std::nullopt;
    Chord source(ch11.game_rules());
    source.at(NoteColor::Kick) = ch11.at(NoteColor::Kick);
    source.at(NoteColor::Blue) = ch11.at(NoteColor::Blue);
    Chord again = source;
    again.apply_flam_conversion(FillDeadlineRule::Ch11);
    if (again != ch11) return std::nullopt;
    return source;
}

// The tick of the drum track's first text event, which is where a disco
// marker can first be; nothing when the track has none. A disco flip applies
// only after a marker, so a chord before this tick is never flipped.
std::optional<int64_t> first_drum_text_tick(const std::string& path) {
    const MidiFile file(read_file_bytes(path));
    const MidiTrack* track = file.drums_track();
    if (track == nullptr) return std::nullopt;
    int64_t tick = 0;
    for (const Message& m : track->messages) {
        tick += m.time;
        if (m.type == Message::Type::Text) return tick;
    }
    return std::nullopt;
}

TEST_CASE("ch10 shuffle charts: with Note Shuffle off, 1.0 and 1.1 differ only at a flammed blue tom") {
    const app::AnalysisSettings cfg = ch10_shuffle_settings();
    ChartReading off = cfg.reading();
    off.noteshuffle = false;
    // The test charts as a scan finds them, and the flam test chart, which
    // puts a flam marker over every chord and is not a notes.mid, so a scan
    // does not find it.
    std::vector<std::string> charts = mid_charts();
    charts.push_back(corpus::root() + "/test_flammarker/flammarker_authored.mid");
    size_t flammed = 0;
    for (const std::string& path : charts) {
        CAPTURE(path);
        const std::optional<int64_t> text_tick = first_drum_text_tick(path);
        const Song ch10 = load_with_id(path, off, cfg.rules, FillDeadlineRule::Ch10);
        const Song ch11 = load_with_id(path, off, cfg.rules, FillDeadlineRule::Ch11);
        REQUIRE(ch10.sequence.size() == ch11.sequence.size());
        for (size_t i = 0; i < ch10.sequence.size(); ++i) {
            CAPTURE(i);
            const Chord& a = ch10.sequence[i].chord;
            const Chord& b = ch11.sequence[i].chord;
            if (a == b) continue;
            CAPTURE(a.code());
            CAPTURE(b.code());
            // A chord that differs is one the flam step made from a lone blue
            // tom, and 1.0's step on that same chord gives the 1.0 load's.
            const std::optional<Chord> source = flam_source_of(b);
            REQUIRE(source.has_value());
            ++flammed;
            Chord want = *source;
            want.apply_flam_conversion(FillDeadlineRule::Ch10);
            // Under Pro Drums a disco section's flip runs after the flam step
            // (emit_chord_timestamp), and the song keeps no disco sections.
            // A chord before the drum track's first text event cannot be in
            // one, so it must be 1.0's step alone. After that event the
            // flipped chord is the other answer. The flip leaves 1.1's blue
            // and green alone, which is why the 1.1 chord cannot say.
            const int64_t tick = ch10.sequence[i].timecode.ticks();
            Chord flipped = want;
            flipped.apply_disco_flip();
            const bool may_be_flipped = off.prodrums && text_tick && tick >= *text_tick;
            CHECK((a == want || (may_be_flipped && a == flipped)));
        }
    }
    MESSAGE(flammed << " chords differ, each a flammed blue tom");
    // The flam test chart writes a lone blue tom under a flam marker
    // (test_flam_ch10.cpp), so a walk that met none compared nothing that
    // differs.
    CHECK(flammed > 0);
}

}  // namespace ch10_shuffle_charts_test
