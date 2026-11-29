// Helpers the press schedule's two test files share (test_replay_schedule.cpp
// and test_schedule_from_engine.cpp): the plain chart their written cases
// start from, the rules with one squeeze-out rule set, the reading of a
// schedule stop on a squeeze Hydra marks not feasible, the one call their
// corpus walks build each path's schedule with, and the check that a press
// keeps the schedule's squeeze margin past its real limits.
#ifndef HYDRA_TESTS_SCHEDULE_CHARTS_H
#define HYDRA_TESTS_SCHEDULE_CHARTS_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"
#include "json.hpp"

#include "core/model.h"
#include "core/note_window.h"  // chord_times, squeeze_window_ends, first_judge_ms
#include "core/replay.h"       // ReplayResult
#include "core/rules.h"
#include "parse/song.h"
#include "replay_schedule.h"  // schedule_json, MarginStop

namespace hydra::test {

// A plain chart at 120 BPM, 192 ticks a beat (2.604 ms a tick), with one Red
// chord on each tick of `ticks`.
inline Song plain_song(const std::vector<int64_t>& ticks) {
    Song song(192);
    song.bpm_changes[0] = 120.0;
    song.build_timing();
    for (int64_t tick : ticks) {
        SongTimestamp ts;
        ts.timecode = song.timecode(tick);
        ts.chord.add_note(NoteColor::Red);
        song.sequence.push_back(ts);
    }
    return song;
}

// The default rules with the squeeze-out rule `rule`.
inline core::Rules rules_with(core::SqOutRule rule) {
    core::Rules r = core::default_rules();
    r.sqout_rule = rule;
    return r;
}

// Whether `line`, the stop schedule_json threw on a path of `song` with the
// activations `acts`, is its stop on a squeeze Hydra marks not feasible, and
// the engine's own row for some squeeze of the path (squeeze_window_ends, the
// Dynamic Hit Window row) reads short. A corpus sweep passes over such a path,
// because it has no schedule to check; any other stop fails the sweep.
inline bool stopped_on_short_squeeze(const std::string& line, const Song& song,
                                     const std::vector<const Activation*>& acts, const core::Rules& rules) {
    if (line.find("Hydra marks it not feasible") == std::string::npos) return false;
    const ChordTimes chords = chord_times(song);
    for (const Activation* a : acts)
        for (size_t k = 0; k < a->sqinouts.size(); ++k) {
            const std::optional<WindowEnds> row = squeeze_window_ends(*a, k, chords, &song.timing(), rules.sqout_rule);
            if (row && row->is_short()) return true;
        }
    return false;
}

// The schedule (schedule::schedule_json) of one stored corpus path of `song`,
// with the activations `acts` and the replay `replay` priced under `rules`, at
// the margin `margin_ms`, or unset when the path has none to check. Both
// schedule test files' corpus walks build each path's schedule here and
// nowhere else. Two stops leave a path with no schedule. One is on a squeeze
// Hydra marks not feasible (stopped_on_short_squeeze). The other is a press
// that cannot keep the margin clear of both its limits, told apart by its type
// (schedule::MarginStop), never by the chart; it is added to `margin_stops`,
// so the case "every corpus margin stop is Burnout's chord 299" in
// test_schedule_from_engine.cpp can name every one. Any other stop is
// rethrown, so it fails the walk.
inline std::optional<nlohmann::json> corpus_path_schedule(const Song& song, const std::vector<const Activation*>& acts,
                                                          const ReplayResult& replay, const core::Rules& rules,
                                                          double margin_ms,
                                                          std::vector<schedule::MarginStop>& margin_stops) {
    try {
        return schedule::schedule_json(song, acts, replay, rules, margin_ms);
    } catch (const schedule::MarginStop& e) {
        margin_stops.push_back(e);
        return std::nullopt;
    } catch (const schedule::EarlyFillNoRoom&) {
        // Margin 0 on a path whose fill needs an early hit: the stop the case
        // "at margin 0 an early fill stops the schedule" checks by name.
        return std::nullopt;
    } catch (const std::runtime_error& e) {
        if (stopped_on_short_squeeze(e.what(), song, acts, rules)) return std::nullopt;
        throw;
    }
}

// Whether `t`, a judge time or band front of a press of chord place `i`, is
// `margin` past the latest of its real limits: `extra` (a late gem's end) and
// the opening (first_judge_ms) of its own chord's window and every earlier
// chord's (TM-50). No limit is later than `t` less the margin, and one is on
// it. `margin` is the margin the schedule was made with, read from its file's
// "margin_ms" by the caller. `chord_ms(k)` and `side_ms(k)` are chord place
// k's time and window side, read from whatever the caller holds (the replay
// and chord_times, or the schedule file's chord rows). A chord whose time is
// before that point opens before it too, so the walk back stops there.
inline bool margin_past_limits(const std::function<double(size_t)>& chord_ms,
                               const std::function<double(size_t)>& side_ms, size_t i, double t, double margin,
                               std::optional<double> extra = std::nullopt) {
    const double at = t - margin;
    const auto on = [&](double limit) { return limit == doctest::Approx(at).epsilon(1e-12); };
    bool on_one = extra && on(*extra);
    if (extra && *extra > at && !on(*extra)) return false;
    for (size_t k = i + 1; k-- > 0 && chord_ms(k) >= at;) {
        const double open = first_judge_ms(chord_ms(k), side_ms(k));
        if (open > at && !on(open)) return false;
        on_one = on_one || on(open);
    }
    return on_one;
}

}  // namespace hydra::test

#endif  // HYDRA_TESTS_SCHEDULE_CHARTS_H
