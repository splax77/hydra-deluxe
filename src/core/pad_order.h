// Chart order on one pad: which earlier notes a press on a chord's pads has to
// hit first.
//
// This file is the one home of TM-50 (docs/clone-hero/03-timing.md) in Hydra;
// read the rule there. It exists so that a press made early, such as a
// squeeze-in's, is known to hit the earlier same-pad notes before the chord it
// is made for, and so that a press schedule's planned times are checked by the
// same rule (pad_press_order_failure).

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
// lane_bit (core/model.h) answers this; nothing here adds a pad test. A note
// on no pad (has_pad, core/model.h) is on one pad with no note, so it never
// joins a same-pad walk or a hit_before list, and the walks below skip it.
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

// The places in the Chord::note_list(true) of the chord at `place` whose note
// is on the pad of `pad_note` (same_pad), in that order. Throws
// std::out_of_range when `place` is not in `chords`.
std::vector<size_t> notes_on_pad(const ChordTimes& chords, size_t place, const ChordNote& pad_note);

// A hit judged off its chord's time: the chord's place in a ChordTimes list
// and the song time, in ms, the press is judged at. `notes` names the chord's
// notes really hit at that time, as places in its Chord::note_list(true); empty
// means every note. A squeeze-out's late hit names its late gems
// (overlap_failure, core/note_window.cpp, says which).
struct PlacedHit {
    int chord_place = 0;
    double judge_ms = 0.0;
    std::vector<size_t> notes;
};

// One chord the same-pad walk met, and the span the walk held it to: the
// moved press is on the pad of the moved chord's note at `pad_note` (a place
// in its Chord::note_list(true)), and the chord at `chord_place` shares that
// pad. Its hit on that pad falls after `start_ms` and by `end_ms`. Each
// `*_strict` flag says whether the walk compared that edge strictly (the hit
// may not sit on it) or with equal inside. The values are the walk's own,
// read where the walk compares them (same_pad_walk in core/pad_order.cpp).
//
// `is_other` marks the squeeze's other hit's chord: it sits at its placed
// time, which `start_ms` and `end_ms` both hold, and it is not a span to aim
// a press in.
struct WalkSpan {
    int chord_place = 0;
    size_t pad_note = 0;
    double start_ms = 0.0;
    double end_ms = 0.0;
    bool start_strict = false;
    bool end_strict = false;
    bool is_other = false;
};

// The same-pad walk: with `moved` judged at its time, whether every nearby
// chord that shares a pad (same_pad) with one of the notes `moved` names can
// still be hit inside its own window (first_judge_ms to last_judge_ms,
// core/note_window.h), with the presses on each pad strictly in chart order
// (TM-50). A hit moved early reads the earlier chords whose windows are still
// open at its time; a hit moved late reads the later chords whose windows have
// opened by then. `other` is the squeeze's other hit: when the walk meets its
// chord, that chord sits at its placed time, not anywhere in its window.
//
// Returns the place of the first chord the walk finds cannot be hit, unset
// when every one can. A hit judged on its chord's own time is not walked.
// One pass over the chords near the hit, per pad walked; the walk stops at the
// first chord farther from the hit than the widest window side
// (window_side_ms with no neighbours), which no window can reach across.
//
// When `spans` is set, the walk appends one WalkSpan for each chord it meets
// and finds can be hit, in the order it meets them; a chord it fails on gets
// none. Passing it changes no answer.
// Throws std::out_of_range when a place, or a note `moved` names, is not in
// `chords`.
std::optional<int> same_pad_walk(const ChordTimes& chords, const PlacedHit& moved,
                                 const std::optional<PlacedHit>& other, std::vector<WalkSpan>* spans = nullptr);

// The TM-50 guard on planned presses: `presses` holds the planned judge time
// of every press on one pad. Taken in chart order (by chord place), it returns
// the place of the first chord whose press is outside its own window
// (first_judge_ms to last_judge_ms, equal is inside) or is not strictly after
// the press before it; unset when every press passes. Two presses of one
// chord, for two of its notes on this pad (a chord 1.0's Note Shuffle left
// with one pad twice, NL-95), are each held to their window and to the chords
// before, not to each other, since every hit is judged at its chord's time;
// the next chord's press must fall strictly after the later of them. Each
// press's `notes` is not read. Throws std::out_of_range when a place is not
// in `chords`.
std::optional<int> pad_press_order_failure(const ChordTimes& chords, std::vector<PlacedHit> presses);

}  // namespace hydra

#endif  // HYDRA_CORE_PAD_ORDER_H
