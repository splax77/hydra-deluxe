// Clone Hero 1.0's Note Shuffle modifier, drums only, as one function on
// plain values. The game's rules are NL-85 to NL-88 and NL-90 to NL-95 on
// docs/clone-hero/02-note-list.md, read from the listings in
// docs/clone-hero/code/4045/ (note_shuffle.cs and unity_random.asm).
// Clone Hero 1.1's shuffle is parse/note_shuffle.h.
//
// The function knows nothing of Chord. Its caller hands it the chart's
// checksum and the notes in the order 1.0 walks them, and writes the lanes it
// returns back into the chart.

#ifndef HYDRA_PARSE_NOTE_SHUFFLE_CH10_H
#define HYDRA_PARSE_NOTE_SHUFFLE_CH10_H

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "parse/note_shuffle.h"

namespace hydra {

// Unity's random generator, which 1.0's shuffle draws from (NL-90).
class UnityRandom {
public:
    // Random.InitState: the seed and the three numbers made from it.
    explicit UnityRandom(int32_t seed);
    // Random.Range(min, max) for whole numbers, with min below max: one step,
    // then min plus the new number modulo (max - min). Throws
    // std::invalid_argument when min is not below max, a call the shuffle
    // never makes.
    int range(int min, int max);
    // The four 32-bit numbers, in the order InitState writes them.
    std::array<uint32_t, 4> state() const { return state_; }

private:
    std::array<uint32_t, 4> state_;
};

// The number 1.0's shuffle seeds the generator with (NL-85): the sum of the
// character codes of the checksum written as 32 upper-case hex digits. Takes
// the checksum in either case, as Hydra's chart ids are lower case. Throws
// std::invalid_argument unless `checksum` is exactly 32 hex digits.
int32_t ch10_shuffle_seed(std::string_view checksum);

// One note as 1.0's shuffle walks it. `lane` is lane_bit's value for the
// note (core/model.h), and so is every lane the function returns. 1.0's own
// bits sit one lower (NL-86); the .cpp's header says how it works with that.
struct Ch10ShuffleNote {
    int64_t tick = 0;
    uint32_t lane = 0;
    bool kick = false;  // a kick or 2x kick, which the shuffle never moves
};

// Shuffled: `lanes` holds each note's new lane, in lane_bit's values, one
// entry per input note in the input's order. A kick keeps its lane. A moved
// note's lane may be 0, a note with no pad, or a lane its chord already
// holds (NL-95). GameFreezes: the game never finishes shuffling this chart
// (NL-88), and `lanes` is empty.
struct Ch10ShuffleResult {
    NoteShuffleResult outcome = NoteShuffleResult::Shuffled;
    std::vector<uint32_t> lanes;
};

// Shuffles `notes` as Clone Hero 1.0 does. `checksum` is the chart file's
// checksum (ch10_shuffle_seed). `notes` is the whole chart in the order 1.0
// walks it: chords in tick order, so the notes of one tick sit together, and
// each chord's notes in file order (NL-91). `pro` is the Pro Drums setting.
// Throws std::invalid_argument for a tick that goes back, or for a note that
// is not a kick and whose lane is not one pad's lane_bit.
Ch10ShuffleResult apply_note_shuffle_ch10(std::string_view checksum, const std::vector<Ch10ShuffleNote>& notes,
                                          bool pro);

}  // namespace hydra

#endif  // HYDRA_PARSE_NOTE_SHUFFLE_CH10_H
