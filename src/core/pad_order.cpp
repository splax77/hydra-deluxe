#include "core/pad_order.h"

#include <stdexcept>
#include <string>

#include "core/backend_value.h"  // after_sp_end

namespace hydra {

bool same_pad(const ChordNote& a, const ChordNote& b) { return lane_bit(a) == lane_bit(b); }

std::vector<PadOrderNote> hit_before(const ChordTimes& chords, int chord_place, int64_t after_tick) {
    if (chord_place < 0 || static_cast<size_t>(chord_place) >= chords.chords.size() ||
        chords.ticks.size() != chords.chords.size())
        throw std::out_of_range("hit_before: chord place " + std::to_string(chord_place) +
                                " is not in the chord list");
    const Chord::NoteList pressed = chords.chords[static_cast<size_t>(chord_place)].note_list(true);
    std::vector<PadOrderNote> out;
    for (int place = 0; place < chord_place; ++place) {
        const size_t p = static_cast<size_t>(place);
        if (!core::after_sp_end(chords.ticks[p], after_tick)) continue;
        const Chord::NoteList earlier = chords.chords[p].note_list(true);
        for (size_t i = 0; i < earlier.size(); ++i) {
            for (const ChordNote& own : pressed) {
                if (same_pad(earlier[i], own)) {
                    out.push_back(PadOrderNote{place, i});
                    break;
                }
            }
        }
    }
    return out;
}

}  // namespace hydra
