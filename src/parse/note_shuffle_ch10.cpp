// Clone Hero 1.0's Note Shuffle: see note_shuffle_ch10.h.
//
// Each step follows `ChartModifiers.Shuffle` in
// docs/clone-hero/code/4045/note_shuffle.cs (lines 116 to 239 and 260 to 304),
// and the generator follows docs/clone-hero/code/4045/unity_random.asm. The
// comments name the listing's lines and its variables (num2, num3, ...).
//
// Lanes are lane_bit's values throughout (core/model.h). 1.0's own bits sit
// one lower (NL-86), so a 1.0 pad bit `1 << d` is `red_pad_lane() << d` here,
// and the lane helpers both shuffles use are parse/note_shuffle.h's.

#include "parse/note_shuffle_ch10.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "core/model.h"

namespace hydra {

namespace {

// The red lane is parse/note_shuffle.h's red_pad_lane, which 1.1's shuffle
// reads too, so a pad's 1.0 bit `1 << d` is `red_pad_lane() << d`.

// The pads of a chord's pattern: its lane mask without the kick bits
// (note_shuffle.cs line 165, `& 0x7F`).
const uint32_t kPadMask = 0x7Fu * red_pad_lane();

// How many bits `m` has set (lines 275 to 284).
int set_bit_count(uint32_t m) {
    int count = 0;
    for (; m != 0; m &= m - 1u) ++count;
    return count;
}

// The draw: `count` distinct pads, each `1 << Random.Range(0, range)`
// (lines 217 to 233).
uint32_t draw_pads(int count, int range, UnityRandom& rng) {
    uint32_t out = 0;
    int drawn = 0;
    while (drawn < count) {
        const uint32_t pad = red_pad_lane() << rng.range(0, range);
        if ((out & pad) == 0) {
            out |= pad;
            ++drawn;
        }
    }
    return out;
}

}  // namespace

UnityRandom::UnityRandom(int32_t seed) {
    // unity_random.asm lines 7 to 16 (NL-90): each number is the one before
    // times 0x6C078965 (line 7's imul), which is 1812433253, plus one.
    constexpr uint32_t kSeeding = 1812433253;
    state_[0] = static_cast<uint32_t>(seed);
    for (size_t i = 1; i < state_.size(); ++i) state_[i] = state_[i - 1] * kSeeding + 1u;
}

int UnityRandom::range(int min, int max) {
    if (min >= max) throw std::invalid_argument("UnityRandom::range: min is not below max");
    // unity_random.asm lines 33 to 50.
    const uint32_t x = state_[0];
    const uint32_t w = state_[3];
    const uint32_t t = x ^ (x << 11);
    state_[0] = state_[1];
    state_[1] = state_[2];
    state_[2] = w;
    state_[3] = w ^ (w >> 19) ^ t ^ (t >> 8);
    const uint32_t span = static_cast<uint32_t>(max) - static_cast<uint32_t>(min);
    return static_cast<int>(static_cast<uint32_t>(min) + state_[3] % span);
}

int32_t ch10_shuffle_seed(std::string_view checksum) {
    // An MD5 is 16 bytes, two hex digits each (code/4045/song_hash.cs, NL-85).
    constexpr size_t kChecksumDigits = 32;
    if (checksum.size() != kChecksumDigits)
        throw std::invalid_argument("Note Shuffle 1.0: a checksum is 32 hex digits, got " +
                                    std::to_string(checksum.size()) + " characters");
    int32_t sum = 0;
    for (const char c : checksum) {
        const auto u = static_cast<unsigned char>(c);
        if (!std::isxdigit(u)) throw std::invalid_argument("Note Shuffle 1.0: the checksum is not hex");
        sum += std::toupper(u);
    }
    return sum;
}

Ch10ShuffleResult apply_note_shuffle_ch10(std::string_view checksum, const std::vector<Ch10ShuffleNote>& notes,
                                          bool pro) {
    UnityRandom rng(ch10_shuffle_seed(checksum));  // line 129
    // Seven pads on Pro Drums, four on Drums (lines 148 to 153, NL-86).
    const int range = pro ? 7 : 4;
    const uint32_t drawable = ((1u << range) - 1u) * red_pad_lane();

    // Each note's lane as it stands: its own until the walk reaches it, its
    // new one after. A kick counts for no pad (line 165).
    std::vector<uint32_t> now(notes.size(), 0);
    // The first note of each note's chord: the notes of one tick sit together.
    std::vector<size_t> chord_begin(notes.size(), 0);
    for (size_t i = 0; i < notes.size(); ++i) {
        const Ch10ShuffleNote& n = notes[i];
        if (i > 0 && n.tick < notes[i - 1].tick)
            throw std::invalid_argument("Note Shuffle 1.0: tick " + std::to_string(n.tick) + " comes after tick " +
                                        std::to_string(notes[i - 1].tick));
        chord_begin[i] = (i > 0 && n.tick == notes[i - 1].tick) ? chord_begin[i - 1] : i;
        if (n.kick) continue;
        const bool one_bit = n.lane != 0 && (n.lane & (n.lane - 1u)) == 0;
        if (!one_bit || (n.lane & ~kPadMask) != 0)
            throw std::invalid_argument("Note Shuffle 1.0: lane " + std::to_string(n.lane) + " at tick " +
                                        std::to_string(n.tick) + " is not one pad");
        now[i] = n.lane;
    }

    // The listing's num2, num3, num4, num6 and num5 (lines 124 to 128). At a
    // chord's first note, prev_pattern is the pattern two chords back and
    // prev_pads that chord's new pads; from its second note on, they are the
    // chord one back's (lines 196 to 199).
    uint32_t prev_pads = 0;     // num2
    uint32_t pattern_kept = 0;  // num3
    uint32_t prev_pattern = 0;  // num4
    uint32_t chord_pads = 0;    // num6
    int64_t last_tick = 0;      // num5: starts at 0, so a chord on tick 0 is never a copy source (NL-88)
    for (size_t k = 0; k < notes.size(); ++k) {
        const Ch10ShuffleNote& n = notes[k];
        if (n.kick) continue;  // lines 159 to 162
        const uint32_t lane = now[k];
        // The chord's pattern, read again at every note from its notes as
        // they stand (line 165, NL-94).
        uint32_t pattern = 0;
        for (size_t j = chord_begin[k]; j < notes.size() && notes[j].tick == n.tick; ++j) pattern |= now[j];
        pattern &= kPadMask;

        uint32_t out = 0;
        if (prev_pattern != 0 && prev_pattern == pattern) {
            // The copy: the rank of this note's pad in the pattern picks the
            // pad of that rank among the pads two chords back or one back
            // (lines 166 to 179), 0 when there is none. It has no colour test
            // (NL-95).
            const size_t rank = index_low_to_high(pattern, lane);
            if (rank != kNoIndex) out = nth_bit_low_to_high(prev_pads, rank);
        } else {
            // Only a draw is redrawn against the colours in use (lines 182 to
            // 186, NL-87). With too few free pads the loop never ends (NL-88);
            // otherwise Unity's generator reaches a free pad (NL-92).
            const int count = set_bit_count(lane);
            const uint32_t blocked = colour_pads(chord_pads);
            if (set_bit_count(drawable & ~blocked) < count) return {NoteShuffleResult::GameFreezes, {}};
            do {
                out = draw_pads(count, range, rng);
            } while ((out & blocked) != 0);
        }
        // Lines 188 to 201.
        if (last_tick == n.tick) {
            chord_pads |= out;
        } else {
            prev_pads = chord_pads;
            chord_pads = out;
            prev_pattern = pattern_kept;
            pattern_kept = pattern;
        }
        now[k] = out;          // line 206
        last_tick = n.tick;    // line 207
    }

    Ch10ShuffleResult result;
    result.lanes.reserve(notes.size());
    for (size_t i = 0; i < notes.size(); ++i) result.lanes.push_back(notes[i].kick ? notes[i].lane : now[i]);
    return result;
}

}  // namespace hydra
