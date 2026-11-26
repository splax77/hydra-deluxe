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
#include <vector>

#include "core/model.h"
#include "core/note_window.h"  // ChordTimes

namespace hydra {

// Whether two drum notes are on one pad. The game's lane bit is its pad, so
// lane_bit (core/model.h) answers this; nothing here adds a pad test.
bool same_pad(const ChordNote& a, const ChordNote& b);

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

}  // namespace hydra

#endif  // HYDRA_CORE_PAD_ORDER_H
