// Chart order on one pad: which earlier notes a press on a chord's pads has to
// hit first.
//
// This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra;
// read the rule there. It exists so that a press made early, such as a
// squeeze-in's, is known to hit the earlier same-pad notes before the chord it
// is made for.

#ifndef HYDRA_CORE_PAD_ORDER_H
#define HYDRA_CORE_PAD_ORDER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/model.h"
#include "core/note_window.h"  // ChordTimes, first_judge_ms, last_judge_ms

namespace hydra {

// Whether two drum notes are on one pad. The game's lane bit is its pad, so
// lane_bit (core/model.h) answers this; nothing here adds a pad test.
bool same_pad(const ChordNote& a, const ChordNote& b);

// Whether the chords at places `a` and `b` of `chords` have a note on one pad
// (same_pad). The places must be in the list.
bool chords_share_pad(const ChordTimes& chords, size_t a, size_t b);

// One note of a song: its chord's place in a ChordTimes list, and the note's
// place in that chord's Chord::note_list(true), the order category_scores
// lists a chord's per-note scores in.
struct PadOrderNote {
    int chord_place = 0;
    size_t note_place = 0;
};

// The notes the game must hit before a press on chord `chord_place`'s pads can
// hit that chord: every note of an earlier chord that shares a pad with one of
// its notes (same_pad) and sits after `after_tick`, by the edge
// core::after_sp_end draws (core/backend_value.h). The list runs in chart
// order, then note place. The chord's own notes are not in it; the caller adds
// the chord itself. Throws std::out_of_range when `chord_place` is not a place
// in `chords`.
std::vector<PadOrderNote> hit_before(const ChordTimes& chords, int chord_place, int64_t after_tick);

// A hit judged off its chord's time: the chord's place in a ChordTimes list
// and the song time, in ms, the press is judged at.
struct PlacedHit {
    int chord_place = 0;
    double judge_ms = 0.0;
};

// The same-pad walk: with `moved` judged at its time, whether every nearby
// chord that shares one of its pads (same_pad) can still be hit inside its own
// window (first_judge_ms to last_judge_ms, core/note_window.h), with the
// presses on each pad strictly in chart order (TM-50). A hit moved early
// reads the earlier chords whose windows are still open at its time; a hit
// moved late reads the later chords whose windows have opened by then.
// `other` is the squeeze's other hit: when the walk meets its chord, that
// chord sits at its placed time, not anywhere in its window.
//
// Returns the place of the first chord the walk finds cannot be hit, unset
// when every one can. A hit judged on its chord's own time is not walked.
// One pass over the chords near the hit, per pad of its chord; the walk stops
// at the first chord farther from the hit than the widest window side
// (window_side_ms with no neighbours), which no window can reach across.
// Throws std::out_of_range when a place is not in `chords`.
std::optional<int> same_pad_walk(const ChordTimes& chords, PlacedHit moved, std::optional<PlacedHit> other);

}  // namespace hydra

#endif  // HYDRA_CORE_PAD_ORDER_H
