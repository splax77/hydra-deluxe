// The even split of a squeeze's two presses (core/squeeze_split.h), on the
// best paths of two real charts at the normal speed and at the game's top
// speed, and where a banded press aims (aim_in_band_ms).

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/song.h"
#include "core/squeeze_split.h"
#include "corpus_util.h"
#include "replay_schedule.h"  // schedule::band_aim_ms, the schedule's copy

using namespace hydra;

namespace {

// The two corpus charts the split is read on, by a piece of each one's path.
const std::vector<std::string>& split_charts() {
    static const std::vector<std::string> names = {"test_pitch_dark_ratio", "Green Day - Burnout"};
    return names;
}

// Calls visit(act, k, g, chords) for every squeeze of every activation on the
// best path of each split chart, analyzed under the app's defaults at
// `speed_percent`, with g the squeeze's geometry (squeeze_geometry), unset for
// a squeeze it does not place.
template <typename Visit>
void for_each_best_path_squeeze(int speed_percent, Visit&& visit) {
    app::Settings s;
    s.speed_percent = speed_percent;
    const app::AnalysisSettings cfg = s.to_analysis_settings();
    for (const std::string& name : split_charts()) {
        const std::string chart = corpus::chart_named(name);
        CAPTURE(name);
        REQUIRE_FALSE(chart.empty());
        const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
        const HydraRecord& rec = corpus::analyzed(chart, cfg);
        REQUIRE_FALSE(rec.paths.empty());
        const ChordTimes chords = chord_times(song);
        const SongTiming& timing = song.timing();
        for (const Activation& act : rec.best_path().all_activations()) {
            const int64_t act_tick = act.timecode.ticks();
            CAPTURE(act_tick);
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                CAPTURE(k);
                visit(act, k, squeeze_geometry(act, k, chords, timing), chords);
            }
        }
    }
}

// Whether a judge time `ms` is inside the window of chord `place`, edges
// included (first_judge_ms, last_judge_ms).
bool inside_window(const ChordTimes& chords, int place, double ms) {
    const size_t c = static_cast<size_t>(place);
    return ms >= first_judge_ms(chords.ms[c], chords.sides_ms[c]) &&
           ms <= last_judge_ms(chords.ms[c], chords.sides_ms[c]);
}

}  // namespace

// A1.2. Every timed squeeze is placed at a lead of zero or more, each hit
// names its own chord (the record's anchor and squeezed note), and on a
// squeeze whose safe sum reads safe each judge time lies inside its own
// chord's window. A squeeze whose sum reads short has no placement with both
// hits inside, so only the lead and the chords are checked on it. A squeeze
// that needs no timing is not placed.
TEST_CASE("squeeze_judge_times: the lead is never below zero and each hit lands in its own window") {
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        int timed = 0;
        for_each_best_path_squeeze(speed, [&](const Activation& act, size_t k,
                                              const std::optional<SqueezeGeometry>& g, const ChordTimes& chords) {
            if (act.sqinouts[k].needs_no_timing()) {
                CHECK_FALSE(g.has_value());
                return;
            }
            if (!g) return;
            ++timed;
            const SqueezeJudgeTimes t = squeeze_judge_times(*g);
            CHECK(t.lead_ms >= 0.0);
            REQUIRE(act.squeeze_anchor_tick(k).has_value());
            REQUIRE(act.squeeze_chord_tick(k).has_value());
            CHECK(chords.at(*act.squeeze_anchor_tick(k)) == std::optional<int>(t.anchor_chord));
            CHECK(chords.at(*act.squeeze_chord_tick(k)) == std::optional<int>(t.squeeze_chord));
            const std::optional<WindowEnds> ends = squeeze_window_ends(act, k, chords, g->timing, core::default_rules().sqout_rule);
            REQUIRE(ends.has_value());
            if (safe_is_short(ends->safe_ms)) return;
            CHECK(inside_window(chords, t.anchor_chord, t.anchor_judge_ms));
            CHECK(inside_window(chords, t.squeeze_chord, t.squeeze_judge_ms));
        });
        CHECK(timed > 0);
    }
}

// A1.3. Where the floored equal-room lead is above zero, the split at that
// lead leaves the anchor and the squeezed press the same room.
TEST_CASE("squeeze_judge_times: above lead zero the two presses keep equal room") {
    int led = 0;
    for (const int speed : {kNormalSpeedPercent, kMaxSpeedPercent}) {
        CAPTURE(speed);
        for_each_best_path_squeeze(speed, [&](const Activation&, size_t, const std::optional<SqueezeGeometry>& g,
                                              const ChordTimes&) {
            if (!g) return;
            const SqueezeJudgeTimes t = squeeze_judge_times(*g);
            if (!(t.lead_ms > 0.0)) return;
            ++led;
            const SqueezeSplit s = split_at_lead(*g, t.lead_ms);
            CHECK(s.anchor_room_ms == doctest::Approx(s.squeeze_room_ms));
        });
    }
    CHECK(led > 0);
}

// Where a banded press aims, by aim_in_band_ms's own words: a chord time
// before the band's front aims at the front, one on the band's last point or
// after it has no aim, and any other is the aim. Each band is one of the
// three band owners' (window_band, end_band, late_gem_band), so both a strict
// and a non-strict front are read.
TEST_CASE("aim_in_band_ms: before the front aims at the front, on or past the back has no aim, else on time") {
    const double chord_ms = 1000.0;
    const double side_ms = 40.0;
    const Band window = window_band(chord_ms, side_ms);
    CHECK(aim_in_band_ms(window, chord_ms) == std::optional<double>(0.0));
    // An end band whose end is the chord's own time, or before it: no aim.
    CHECK_FALSE(aim_in_band_ms(end_band(chord_ms, side_ms, chord_ms), chord_ms).has_value());
    CHECK_FALSE(aim_in_band_ms(end_band(chord_ms, side_ms, chord_ms - 10.0), chord_ms).has_value());
    // An end band whose end is after the chord: on time.
    CHECK(aim_in_band_ms(end_band(chord_ms, side_ms, chord_ms + 10.0), chord_ms) == std::optional<double>(0.0));
    // A late gem's band starts after its end. A chord before that end aims at
    // the band's front; a chord on the end is before a strict front too.
    const Band late = late_gem_band(chord_ms, side_ms, chord_ms + 10.0);
    REQUIRE(aim_in_band_ms(late, chord_ms).has_value());
    CHECK(chord_ms + *aim_in_band_ms(late, chord_ms) == late.from_ms);
    const Band late_on = late_gem_band(chord_ms, side_ms, chord_ms);
    REQUIRE(before_band_front(late_on, chord_ms));
    REQUIRE(aim_in_band_ms(late_on, chord_ms).has_value());
    CHECK(chord_ms + *aim_in_band_ms(late_on, chord_ms) == late_on.from_ms);
    // A late gem's band whose end is before the chord: on time.
    CHECK(aim_in_band_ms(late_gem_band(chord_ms, side_ms, chord_ms - 10.0), chord_ms) == std::optional<double>(0.0));
}

// The engine's aim_in_band_ms and the schedule's copy (schedule::band_aim_ms,
// which T3 of the range-and-order plan deletes) give the same answer for
// every band shape: a chord time before the front, on the front, inside, on
// the back edge and past it, each against a strict and a non-strict front,
// and against a band of one point.
TEST_CASE("aim_in_band_ms: matches the schedule's copy on every band shape") {
    const double from_ms = 990.0;
    const double to_ms = 1010.0;
    for (const bool strict : {false, true}) {
        CAPTURE(strict);
        for (const Band& band : {Band{from_ms, to_ms, strict}, Band{from_ms, from_ms, strict}}) {
            CAPTURE(band.to_ms);
            for (const double chord_ms : {from_ms - 10.0, from_ms, 1000.0, to_ms, to_ms + 10.0}) {
                CAPTURE(chord_ms);
                CHECK(aim_in_band_ms(band, chord_ms) == schedule::band_aim_ms(band, chord_ms));
            }
        }
    }
}
