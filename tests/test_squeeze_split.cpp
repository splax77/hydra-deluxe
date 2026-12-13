// The even split of a squeeze's two presses (core/squeeze_split.h), on the
// best paths of two real charts at the normal speed and at the game's top
// speed.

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
        CHECK_FALSE(chart.empty());
        if (chart.empty()) continue;
        const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
        const HydraRecord& rec = corpus::analyzed(chart, cfg);
        CHECK_FALSE(rec.paths.empty());
        if (rec.paths.empty()) continue;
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
            CHECK(act.squeeze_anchor_tick(k).has_value());
            CHECK(act.squeeze_chord_tick(k).has_value());
            if (!act.squeeze_anchor_tick(k).has_value() || !act.squeeze_chord_tick(k).has_value()) return;
            CHECK(chords.at(*act.squeeze_anchor_tick(k)) == std::optional<int>(t.anchor_chord));
            CHECK(chords.at(*act.squeeze_chord_tick(k)) == std::optional<int>(t.squeeze_chord));
            const std::optional<WindowEnds> ends = squeeze_window_ends(act, k, chords, g->timing, core::default_rules().sqout_rule);
            CHECK(ends.has_value());
            if (!ends.has_value()) return;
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
