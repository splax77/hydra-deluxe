// Helpers the press schedule's two test files share (test_replay_schedule.cpp
// and test_schedule_from_engine.cpp): the plain chart their written cases
// start from, the rules with one squeeze-out rule set, and the reading of a
// schedule stop on a squeeze Hydra marks not feasible.
#ifndef HYDRA_TESTS_SCHEDULE_CHARTS_H
#define HYDRA_TESTS_SCHEDULE_CHARTS_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/model.h"
#include "core/note_window.h"  // chord_times, squeeze_window_ends
#include "core/rules.h"
#include "parse/song.h"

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

}  // namespace hydra::test

#endif  // HYDRA_TESTS_SCHEDULE_CHARTS_H
