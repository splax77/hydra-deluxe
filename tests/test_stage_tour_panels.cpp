// Two Stage Tour lines from the approved mockup, read from the engine's own
// values: the Paths tab's Activations line (build_activations with the chart's
// counts, app/path_view.h) and the Stars tab's base score line
// (stage_tour_base_score_line). Also the owner behind the fill count,
// Song::fill_count.
//
// The charts are written here with the Stage Tour chart byte builder that
// stagetour_install.h uses, and read by the real reader
// (read_stagetour_chart); its one ready-made song has no fills.
//
// chartmode_key's keys, byte for byte as real releases stored them, are
// pinned by kModeCases in test_config.cpp, which also guards drums_name.

#include "doctest.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart_text.h"           // testchart, the .chart text writer
#include "load_util.h"            // load_songbytes_chart with the tests' fill rule
#include "app/config.h"          // Settings
#include "app/display_format.h"  // kFactSeparator
#include "app/path_view.h"
#include "core/game_rules.h"     // kStageTourRules
#include "core/model.h"          // kNoteBasePoints, group_thousands
#include "core/note_window.h"    // ChordTimes
#include "parse/stagetour_chart.h"
#include "search/graph.h"        // fill_rule_for
#include "search/pather.h"       // analyze_chart
#include "stagetour_install.h"   // stchart, the chart byte builder

using namespace hydra;
using namespace hydra::app;

namespace {

constexpr int64_t kQ = stchart::kUsPerQuarter;

// The test chart's own layout: a stretch of beats with no note, so a fill
// there has nothing inside it.
constexpr int kGapFirstBeat = 40;
constexpr int kGapBeats = 4;
bool in_gap(int beat) { return beat >= kGapFirstBeat && beat < kGapFirstBeat + kGapBeats; }

// An Expert drum chart of 64 quarter notes, the gap left out, with cymbals, a
// pad and its own colour's cymbal together, an accent and a ghost, three Star
// Power phrases, and `fills`.
stchart::Chart drum_chart(std::vector<stchart::Span> fills) {
    stchart::Chart c;
    for (int beat = 0; beat < 64; ++beat) {
        if (in_gap(beat)) continue;
        stchart::Note n{beat * kQ, 0, 0};
        switch (beat % 4) {
            case 0: n.lanes = stchart::kSnare | stchart::kKick; break;
            case 1: n.lanes = stchart::kYellowCymbal; n.dynamics = stchart::kYellowAccent; break;
            case 2: n.lanes = stchart::kBluePad; n.dynamics = stchart::kBlueGhost; break;
            default: n.lanes = stchart::kGreenCymbal | stchart::kGreenPad; break;
        }
        c.notes[3].push_back(n);
    }
    c.sp = {{8 * kQ, 12 * kQ}, {24 * kQ, 28 * kQ}, {48 * kQ, 52 * kQ}};
    c.fills = std::move(fills);
    return c;
}

// Two fills that hold notes, and one inside the gap that holds none.
const stchart::Span kFillA{14 * kQ, 16 * kQ};
const stchart::Span kFillC{56 * kQ, 58 * kQ};
const stchart::Span kEmptyFill{kGapFirstBeat * kQ + kQ / 4,
                               (kGapFirstBeat + kGapBeats - 1) * kQ - kQ / 4};

Song read_panel_song(const stchart::Chart& c, const Settings& settings) {
    const Song song = stagetour::read_stagetour_chart(stchart::song_file(c), settings.reading(),
                                                      settings.rules,
                                                      fill_rule_for(settings.legacy_fills))
                          .song;
    REQUIRE(song.game_rules == &kStageTourRules);
    return song;
}

}  // namespace

TEST_CASE("Song::fill_count counts only the fills that hold an activation note") {
    const Settings settings{};
    const Song all = read_panel_song(drum_chart({kFillA, kEmptyFill, kFillC}), settings);
    const Song without_empty = read_panel_song(drum_chart({kFillA, kFillC}), settings);
    const Song empty_only = read_panel_song(drum_chart({kEmptyFill}), settings);

    // Each of the two fills with notes inside marks one activation note.
    CHECK(without_empty.fill_count() == 2);
    // The fill with no note inside marks none, so it adds nothing to the count
    // although the chart wrote it.
    CHECK(empty_only.fill_count() == 0);
    CHECK(all.fill_count() == without_empty.fill_count());
}

TEST_CASE("Song::fill_count counts a Clone Hero chart's written fills") {
    // Two written fills, each with a chord inside it, so each marks one
    // activation chord; the chart's other chords end no fill.
    using testchart::line;
    const std::string drums = testchart::section(
        "ExpertDrums", line(48, "S 64 48") + line(72, "N 1 0") + line(384, "N 2 0") +
                           line(1000, "S 64 48") + line(1024, "N 3 0") + line(1500, "N 1 0"));
    const Song song = load_songbytes_chart(testchart::chart_bytes(drums),
                                           ChartReading{Difficulty::Expert});
    CHECK(song.fill_count() == 2);
}

TEST_CASE("Stage Tour Activations line: the count, then the chart's fills and Stage Power phrases") {
    const Settings settings{};
    const Song song = read_panel_song(drum_chart({kFillA, kEmptyFill, kFillC}), settings);
    const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(rec.paths.empty());
    const Path& best = rec.best_path();

    // The counts the view job carries out are the song's own: the chart wrote
    // three phrases and three fills, one of them with no note inside.
    const ChartCounts counts = chart_counts(song);
    CHECK(counts.fills == 2);
    CHECK(counts.sp_phrases == 3);

    const ChordTimes no_chords;
    const ActivationsView st =
        build_activations(best, rec, nullptr, no_chords, std::nullopt, settings.rules,
                          std::nullopt, true, GameMode::StageTour, counts);
    const ActivationsView count_only =
        build_activations(best, rec, nullptr, no_chords, std::nullopt, settings.rules,
                          std::nullopt, true, GameMode::StageTour);
    REQUIRE_FALSE(st.acts.empty());
    // The activation count leads, as it did alone, and the chart's counts
    // follow it in the mockup's words.
    CHECK(st.summary ==
          count_only.summary + kFactSeparator + "2 fills, 3 Stage Power phrases in the chart");
}

TEST_CASE("Stage Tour Activations line: a count of 1 reads singular") {
    CHECK(chart_counts_text(ChartCounts{1, 1}, GameMode::StageTour) ==
          "1 fill, 1 Stage Power phrase in the chart");
    CHECK(chart_counts_text(ChartCounts{1, 2}, GameMode::StageTour) ==
          "1 fill, 2 Stage Power phrases in the chart");
    CHECK(chart_counts_text(ChartCounts{0, 1}, GameMode::StageTour) ==
          "0 fills, 1 Stage Power phrase in the chart");
}

TEST_CASE("Stage Tour base score line: the engine's base score, lanes and price, in the reading's words") {
    for (const bool prodrums : {true, false}) {
        CAPTURE(prodrums);
        Settings settings{};
        settings.view_prodrums = prodrums;
        const Song song = read_panel_song(drum_chart({kFillA, kFillC}), settings);
        const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
        REQUIRE_FALSE(rec.paths.empty());
        const Path& best = rec.best_path();

        // The line's sum holds: Stage Tour pays every lane the same, a cymbal,
        // an accent and a ghost included, so the engine's base score is the
        // lanes times that price.
        CHECK(best.notecount == song.note_count());
        CHECK(best.chart_base_score() == static_cast<int64_t>(best.notecount) * kNoteBasePoints);

        const std::string words = prodrums ? "Pro Drums Expert" : "Drums Expert";
        CHECK(stage_tour_base_score_line(best, settings.reading()) ==
              "Base score: " + group_thousands(best.chart_base_score()) + " (" +
                  group_thousands(best.notecount) + " lanes \xC3\x97 " +
                  std::to_string(kNoteBasePoints) + ", " + words + ")");
    }
}

TEST_CASE("Stage Tour base score line: one lane reads singular") {
    const Settings settings{};
    stchart::Chart c;
    c.notes[3].push_back({0, stchart::kSnare, 0});
    const Song song = read_panel_song(c, settings);
    const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(rec.paths.empty());
    const Path& best = rec.best_path();
    REQUIRE(best.notecount == 1);
    CHECK(stage_tour_base_score_line(best, settings.reading()) ==
          "Base score: " + group_thousands(best.chart_base_score()) + " (1 lane \xC3\x97 " +
              std::to_string(kNoteBasePoints) + ", Pro Drums Expert)");
}

TEST_CASE("Clone Hero's Activations line does not read the chart's counts") {
    const Settings settings{};
    const Song song = read_panel_song(drum_chart({kFillA, kFillC}), settings);
    const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(rec.paths.empty());
    const Path& best = rec.best_path();

    const ChordTimes no_chords;
    const ActivationsView with_counts =
        build_activations(best, rec, nullptr, no_chords, std::nullopt, settings.rules,
                          std::nullopt, true, GameMode::CloneHero, chart_counts(song));
    const ActivationsView without =
        build_activations(best, rec, nullptr, no_chords, std::nullopt, settings.rules);
    REQUIRE_FALSE(without.acts.empty());
    CHECK(with_counts.summary == without.summary);
    CHECK(with_counts.summary.find("fill") == std::string::npos);
}
