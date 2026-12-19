#include "core/pad_order.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "core/backend_value.h"  // after_sp_end

namespace hydra {

// A note on no pad (has_pad) shares a pad with nothing, not even another
// such note, so it never reaches lane_bit.
bool same_pad(const ChordNote& a, const ChordNote& b) {
    return has_pad(a) && has_pad(b) && lane_bit(a) == lane_bit(b);
}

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

// Whether the chord at `place` has a note on the pad of `pad_note` (same_pad).
bool chord_holds_pad(const ChordTimes& chords, size_t place, const ChordNote& pad_note) {
    for (const ChordNote& n : chords.chords[place].note_list(true))
        if (same_pad(n, pad_note)) return true;
    return false;
}

}  // namespace

bool chords_share_pad(const ChordTimes& chords, size_t a, size_t b) {
    for (const ChordNote& x : chords.chords[a].note_list(true))
        if (chord_holds_pad(chords, b, x)) return true;
    return false;
}

std::vector<size_t> notes_on_pad(const ChordTimes& chords, size_t place, const ChordNote& pad_note) {
    if (place >= chords.chords.size())
        throw std::out_of_range("notes_on_pad: chord place " + std::to_string(place) + " is not in the chord list");
    const Chord::NoteList notes = chords.chords[place].note_list(true);
    std::vector<size_t> out;
    for (size_t i = 0; i < notes.size(); ++i)
        if (same_pad(notes[i], pad_note)) out.push_back(i);
    return out;
}

std::optional<int> same_pad_walk(const ChordTimes& chords, const PlacedHit& moved,
                                 const std::optional<PlacedHit>& other, std::vector<WalkSpan>* spans) {
    const size_t n = chords.chords.size();
    auto in_list = [&](int place) { return place >= 0 && static_cast<size_t>(place) < n; };
    if (!in_list(moved.chord_place) || (other && !in_list(other->chord_place)) || chords.ms.size() != n ||
        chords.sides_ms.size() != n)
        throw std::out_of_range("same_pad_walk: chord place " + std::to_string(moved.chord_place) +
                                " or the other hit's place is not in the chord list");
    const size_t own = static_cast<size_t>(moved.chord_place);
    const Chord::NoteList own_notes = chords.chords[own].note_list(true);
    for (size_t place : moved.notes)
        if (place >= own_notes.size())
            throw std::out_of_range("same_pad_walk: note place " + std::to_string(place) +
                                    " is not in the moved chord");
    const double t = moved.judge_ms;
    if (t == chords.ms[own]) return std::nullopt;
    const bool early = t < chords.ms[own];
    const double widest_side = chords.widest_side_ms();

    auto is_other = [&](size_t p) { return other && static_cast<size_t>(other->chord_place) == p; };
    // Where the chord at `p` may be judged: its own window, or the other
    // hit's placed time when it is that hit's chord.
    auto earliest = [&](size_t p) {
        return is_other(p) ? other->judge_ms : first_judge_ms(chords.ms[p], chords.sides_ms[p]);
    };
    auto latest_at = [&](size_t p) {
        return is_other(p) ? other->judge_ms : last_judge_ms(chords.ms[p], chords.sides_ms[p]);
    };

    // The entry for a chord the walk passed: the other hit's chord holds its
    // placed time; any other chord holds the edges the walk compared.
    auto record = [&](size_t p, size_t pad_note, double start, bool start_strict, double end, bool end_strict) {
        if (!spans) return;
        if (is_other(p))
            spans->push_back(WalkSpan{static_cast<int>(p), pad_note, other->judge_ms, other->judge_ms, false,
                                      false, true});
        else
            spans->push_back(WalkSpan{static_cast<int>(p), pad_note, start, end, start_strict, end_strict, false});
    };

    // The notes really hit at `t`: the ones `moved` names, or every note.
    const size_t walked = moved.notes.empty() ? own_notes.size() : moved.notes.size();
    for (size_t w = 0; w < walked; ++w) {
        const size_t pad_note = moved.notes.empty() ? w : moved.notes[w];
        const ChordNote& pad = own_notes[pad_note];
        // A note on no pad is never pressed, so it holds no other chord to
        // its window.
        if (!has_pad(pad)) continue;
        if (early) {
            // The earliest chord in reach, then a walk forward in chart order.
            size_t first = own;
            while (first > 0 && t - chords.ms[first - 1] <= widest_side) --first;
            std::optional<double> latest_start;
            for (size_t p = first; p < own; ++p) {
                if (!chord_holds_pad(chords, p, pad)) continue;
                if (!is_other(p) && latest_at(p) < t) continue;  // its window closed before the hit
                if (latest_start && !(*latest_start < latest_at(p))) return static_cast<int>(p);
                // The start is an earlier walked chord's when it is at least
                // this chord's own earliest time, which then is not the edge.
                const bool from_earlier = latest_start && *latest_start >= earliest(p);
                latest_start = latest_start ? std::max(*latest_start, earliest(p)) : earliest(p);
                if (!(*latest_start < t)) return static_cast<int>(p);
                record(p, pad_note, *latest_start, from_earlier, t, true);
            }
        } else {
            double latest_start = t;
            for (size_t p = own + 1; p < n; ++p) {
                if (chords.ms[p] - t > widest_side) break;
                if (!chord_holds_pad(chords, p, pad)) continue;
                if (!is_other(p) && earliest(p) > t) continue;  // its window opens after the hit
                if (!(latest_start < latest_at(p))) return static_cast<int>(p);
                // The start is the moved hit's time or an earlier walked
                // chord's, each compared strictly above.
                record(p, pad_note, latest_start, true, latest_at(p), false);
                latest_start = std::max(latest_start, earliest(p));
            }
        }
    }
    return std::nullopt;
}

std::optional<int> pad_press_order_failure(const ChordTimes& chords, std::vector<PlacedHit> presses) {
    const size_t n = chords.chords.size();
    for (const PlacedHit& h : presses)
        if (h.chord_place < 0 || static_cast<size_t>(h.chord_place) >= n || chords.ms.size() != n ||
            chords.sides_ms.size() != n)
            throw std::out_of_range("pad_press_order_failure: chord place " + std::to_string(h.chord_place) +
                                    " is not in the chord list");
    std::stable_sort(presses.begin(), presses.end(),
                     [](const PlacedHit& a, const PlacedHit& b) { return a.chord_place < b.chord_place; });
    // `before` is the latest press of the chords already read; `own_latest`
    // is the latest press so far of the chord being read. Presses of one
    // chord (two of its notes on this pad) are held to the chords before it,
    // not to each other.
    std::optional<double> before;
    std::optional<double> own_latest;
    int own_place = -1;
    for (const PlacedHit& h : presses) {
        if (h.chord_place != own_place) {
            if (own_latest) before = own_latest;
            own_place = h.chord_place;
            own_latest.reset();
        }
        const size_t p = static_cast<size_t>(h.chord_place);
        const bool inside = h.judge_ms >= first_judge_ms(chords.ms[p], chords.sides_ms[p]) &&
                            h.judge_ms <= last_judge_ms(chords.ms[p], chords.sides_ms[p]);
        if (!inside || (before && !(*before < h.judge_ms))) return h.chord_place;
        own_latest = own_latest ? std::max(*own_latest, h.judge_ms) : h.judge_ms;
    }
    return std::nullopt;
}

}  // namespace hydra
