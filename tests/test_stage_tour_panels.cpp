// The Paths tab's Activations line in Stage Tour, read from the engine's own
// values (build_activations, app/path_view.h).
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

#include "app/config.h"          // Settings
#include "app/display_format.h"  // kFactSeparator
#include "app/path_view.h"
#include "core/game_rules.h"     // kStageTourRules
#include "core/model.h"          // HydraRecord, Path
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
const stchart::Span kNoteFillA{14 * kQ, 16 * kQ};
const stchart::Span kNoteFillC{56 * kQ, 58 * kQ};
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

// The user asked for Clone Hero's form of the line in Stage Tour too: the
// activation count, then what is left over, and nothing after it.
TEST_CASE("Stage Tour's Activations line is Clone Hero's: the count and what is left over, nothing after") {
    const Settings settings{};
    const Song song = read_panel_song(drum_chart({kNoteFillA, kEmptyFill, kNoteFillC}), settings);
    const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(rec.paths.empty());
    const Path& best = rec.best_path();

    const ChordTimes no_chords;
    const ActivationsView st =
        build_activations(best, rec, nullptr, no_chords, GameMode::StageTour, std::nullopt, settings.rules);
    const ActivationsView ch =
        build_activations(best, rec, nullptr, no_chords, GameMode::CloneHero, std::nullopt, settings.rules);
    REQUIRE_FALSE(st.acts.empty());
    CHECK(st.summary == ch.summary);

    // The count of the rows leads, then one separator and the leftover words,
    // which hold no second separator.
    const std::string lead = std::to_string(st.acts.size()) + kFactSeparator;
    REQUIRE(st.summary.size() > lead.size());
    CHECK(st.summary.substr(0, lead.size()) == lead);
    CHECK(st.summary.find(kFactSeparator, lead.size()) == std::string::npos);
}
