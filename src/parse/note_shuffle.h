// Clone Hero 1.1's Note Shuffle modifier, drums only (D104). Clone Hero 1.0's
// is parse/note_shuffle_ch10.h; the loader picks between the two by the rule
// the chart is read under (apply_shuffle_switch in parse/song.cpp).
//
// 1.1 rearranges a chart's pads with a fixed generator seeded from the chart's
// own first notes, so the same chart and drum setting always shuffle the same
// way. apply_note_shuffle repeats that on a finished chord list. It is built
// from the code of the decoded reference,
// docs/audit/note-shuffle/probes/capped/shuffle_ref_capped.py (removed;
// `git show 24e2e2541:docs/audit/note-shuffle/probes/capped/shuffle_ref_capped.py`),
// which the game tests in docs/audit/note-shuffle/game-tests matched.

#ifndef HYDRA_PARSE_NOTE_SHUFFLE_H
#define HYDRA_PARSE_NOTE_SHUFFLE_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "parse/song.h"

namespace hydra {

// Shuffled: the sequence now holds the game's shuffled chords. GameFreezes:
// the game never finishes shuffling this chart (it hangs while loading), and
// the sequence is left exactly as it was.
enum class NoteShuffleResult { Shuffled, GameFreezes };

// Shuffles `sequence` in place as Clone Hero 1.1 does. `pro` is the Pro Drums
// setting the song was read with. Kicks never move. Each moved note keeps its
// ghost or accent mark and takes its colour and cymbal flag from its new pad.
// Throws std::logic_error if the shuffle ever gives a note no pad, or two
// notes of one chord the same colour; 1.1's shuffle never does, so either
// means a bug here. 1.0's shuffle can do both (apply_note_shuffle_ch10).
NoteShuffleResult apply_note_shuffle(std::vector<SongTimestamp>& sequence, bool pro);

// The lane arithmetic both Clone Hero shuffles share (parse/note_shuffle_ch10.h
// is 1.0's). Lanes are lane_bit's values (core/model.h), pads only.

// The red pad's lane, read off lane_bit. Red is the lowest pad lane.
uint32_t red_pad_lane();

// The lanes a shuffle may not draw next to the lanes in `m`: every pad of each
// colour `m` uses, in both its tom and its cymbal form.
uint32_t colour_pads(uint32_t m);

// The idx-th set bit of `x`, counting from the lowest, or 0 when `x` has fewer.
uint32_t nth_bit_low_to_high(uint32_t x, size_t idx);

// Where `bit` sits among the set bits of `x`, counting from the lowest;
// kNoIndex when `x` lacks it.
constexpr size_t kNoIndex = static_cast<size_t>(-1);
size_t index_low_to_high(uint32_t x, uint32_t bit);

}  // namespace hydra

#endif  // HYDRA_PARSE_NOTE_SHUFFLE_H
