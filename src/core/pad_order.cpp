#include "core/pad_order.h"

#include <algorithm>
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

namespace {

// Whether the chord at `place` has a note on the pad of `pad_note`.
bool has_pad(const ChordTimes& chords, size_t place, const ChordNote& pad_note) {
    for (const ChordNote& n : chords.chords[place].note_list(true))
        if (same_pad(n, pad_note)) return true;
    return false;
}

}  // namespace

bool chords_share_pad(const ChordTimes& chords, size_t a, size_t b) {
    for (const ChordNote& x : chords.chords[a].note_list(true))
        if (has_pad(chords, b, x)) return true;
    return false;
}

std::optional<int> same_pad_walk(const ChordTimes& chords, PlacedHit moved, std::optional<PlacedHit> other) {
    const size_t n = chords.chords.size();
    auto in_list = [&](int place) { return place >= 0 && static_cast<size_t>(place) < n; };
    if (!in_list(moved.chord_place) || (other && !in_list(other->chord_place)) || chords.ms.size() != n ||
        chords.sides_ms.size() != n)
        throw std::out_of_range("same_pad_walk: chord place " + std::to_string(moved.chord_place) +
                                " or the other hit's place is not in the chord list");
    const size_t own = static_cast<size_t>(moved.chord_place);
    const double t = moved.judge_ms;
    if (t == chords.ms[own]) return std::nullopt;
    const bool early = t < chords.ms[own];
    const double widest_side = window_side_ms(std::nullopt, std::nullopt);

    auto is_other = [&](size_t p) { return other && static_cast<size_t>(other->chord_place) == p; };
    // Where the chord at `p` may be judged: its own window, or the other
    // hit's placed time when it is that hit's chord.
    auto earliest = [&](size_t p) {
        return is_other(p) ? other->judge_ms : first_judge_ms(chords.ms[p], chords.sides_ms[p]);
    };
    auto latest_at = [&](size_t p) {
        return is_other(p) ? other->judge_ms : last_judge_ms(chords.ms[p], chords.sides_ms[p]);
    };

    for (const ChordNote& pad : chords.chords[own].note_list(true)) {
        if (early) {
            // The earliest chord in reach, then a walk forward in chart order.
            size_t first = own;
            while (first > 0 && t - chords.ms[first - 1] <= widest_side) --first;
            std::optional<double> latest_start;
            for (size_t p = first; p < own; ++p) {
                if (!has_pad(chords, p, pad)) continue;
                if (!is_other(p) && latest_at(p) < t) continue;  // its window closed before the hit
                if (latest_start && !(*latest_start < latest_at(p))) return static_cast<int>(p);
                latest_start = latest_start ? std::max(*latest_start, earliest(p)) : earliest(p);
                if (!(*latest_start < t)) return static_cast<int>(p);
            }
        } else {
            double latest_start = t;
            for (size_t p = own + 1; p < n; ++p) {
                if (chords.ms[p] - t > widest_side) break;
                if (!has_pad(chords, p, pad)) continue;
                if (!is_other(p) && earliest(p) > t) continue;  // its window opens after the hit
                if (!(latest_start < latest_at(p))) return static_cast<int>(p);
                latest_start = std::max(latest_start, earliest(p));
            }
        }
    }
    return std::nullopt;
}

}  // namespace hydra
