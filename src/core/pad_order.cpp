#include "core/pad_order.h"

#include <algorithm>
#include <map>
#include <queue>
#include <set>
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
        if (early) {
            // The earliest chord in reach, then a walk forward in chart order.
            size_t first = own;
            while (first > 0 && t - chords.ms[first - 1] <= widest_side) --first;
            std::optional<double> latest_start;
            for (size_t p = first; p < own; ++p) {
                if (!has_pad(chords, p, pad)) continue;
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
                if (!has_pad(chords, p, pad)) continue;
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
    std::optional<double> before;
    for (const PlacedHit& h : presses) {
        const size_t p = static_cast<size_t>(h.chord_place);
        const double back = last_judge_ms(chords.ms[p], chords.sides_ms[p]);
        const bool inside = h.judge_ms >= first_judge_ms(chords.ms[p], chords.sides_ms[p]) &&
                            (h.just_after ? h.judge_ms < back : h.judge_ms <= back);
        const bool after = !before || *before < h.judge_ms || (h.just_after && *before == h.judge_ms);
        if (!inside || !after) return h.chord_place;
        before = h.judge_ms;
    }
    return std::nullopt;
}

std::vector<double> reach_from_ms(const ChordTimes& chords) {
    const size_t n = chords.chords.size();
    if (chords.ms.size() != n || chords.sides_ms.size() != n)
        throw std::out_of_range("reach_from_ms: the chord list's times and sides do not match its chords");
    std::vector<double> out(n);
    for (size_t i = 0; i < n; ++i) {
        const double own = first_judge_ms(chords.ms[i], chords.sides_ms[i]);
        out[i] = i == 0 ? own : std::max(out[i - 1], own);
    }
    return out;
}

bool operator==(const RangePoint& a, const RangePoint& b) { return a.ms == b.ms && a.steps == b.steps; }

bool operator<(const RangePoint& a, const RangePoint& b) {
    return a.ms < b.ms || (a.ms == b.ms && a.steps < b.steps);
}

PressSolution solve_press_ranges(const ChordTimes& chords, const std::vector<RangedPress>& presses) {
    const size_t n = chords.chords.size();
    const size_t m = presses.size();
    if (chords.ms.size() != n || chords.sides_ms.size() != n)
        throw std::out_of_range("solve_press_ranges: the chord list's times and sides do not match its chords");

    // The links: follows[i] holds the presses i comes after, led[i] the
    // presses that come after i.
    std::vector<std::vector<size_t>> follows(m);
    std::vector<std::vector<size_t>> led(m);
    auto link = [&](size_t first, size_t then) {
        follows[then].push_back(first);
        led[first].push_back(then);
    };
    std::map<uint32_t, std::vector<size_t>> on_pad;  // each pad's presses, in list order
    for (size_t i = 0; i < m; ++i) {
        const RangedPress& p = presses[i];
        if (p.chord_place < 0 || static_cast<size_t>(p.chord_place) >= n)
            throw std::out_of_range("solve_press_ranges: press " + std::to_string(i) + "'s chord place " +
                                    std::to_string(p.chord_place) + " is not in the chord list");
        const Chord::NoteList notes = chords.chords[static_cast<size_t>(p.chord_place)].note_list(true);
        std::set<uint32_t> pads;
        if (p.notes.empty())
            for (const ChordNote& note : notes) pads.insert(lane_bit(note));
        for (size_t k : p.notes) {
            if (k >= notes.size())
                throw std::out_of_range("solve_press_ranges: press " + std::to_string(i) + "'s note place " +
                                        std::to_string(k) + " is not in its chord");
            pads.insert(lane_bit(notes[k]));
        }
        for (uint32_t pad : pads) on_pad[pad].push_back(i);
        for (size_t j : p.follows) {
            if (j >= m)
                throw std::out_of_range("solve_press_ranges: press " + std::to_string(i) + " follows press " +
                                        std::to_string(j) + ", which is not in the list");
            if (j == i)
                throw std::invalid_argument("solve_press_ranges: press " + std::to_string(i) + " follows itself");
            link(j, i);
        }
    }
    for (auto& [pad, xs] : on_pad) {
        std::stable_sort(xs.begin(), xs.end(),
                         [&](size_t a, size_t b) { return presses[a].chord_place < presses[b].chord_place; });
        for (size_t k = 1; k < xs.size(); ++k) link(xs[k - 1], xs[k]);
    }

    // An order in which every press comes after every press it follows,
    // earliest chord first among the presses whose links are all met.
    std::vector<size_t> waiting(m);
    for (size_t i = 0; i < m; ++i) waiting[i] = follows[i].size();
    auto later = [&](size_t a, size_t b) {
        return presses[a].chord_place != presses[b].chord_place ? presses[a].chord_place > presses[b].chord_place
                                                                : a > b;
    };
    std::priority_queue<size_t, std::vector<size_t>, decltype(later)> ready(later);
    for (size_t i = 0; i < m; ++i)
        if (waiting[i] == 0) ready.push(i);
    std::vector<size_t> order;
    order.reserve(m);
    while (!ready.empty()) {
        const size_t i = ready.top();
        ready.pop();
        order.push_back(i);
        for (size_t k : led[i])
            if (--waiting[k] == 0) ready.push(k);
    }
    if (order.size() != m)
        throw std::invalid_argument("solve_press_ranges: the presses' links hold a loop");

    PressSolution out;
    out.presses.resize(m);
    for (size_t i : order) {
        SolvedPress& s = out.presses[i];
        s.earliest = RangePoint{presses[i].band.from_ms, presses[i].band.from_strict ? 1 : 0};
        for (size_t j : follows[i]) {
            const RangePoint step{out.presses[j].earliest.ms, out.presses[j].earliest.steps + 1};
            if (s.earliest < step) {
                s.earliest = step;
                s.earliest_from = j;
            }
        }
    }
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        const size_t i = *it;
        SolvedPress& s = out.presses[i];
        s.latest = RangePoint{presses[i].band.to_ms, 0};
        for (size_t k : led[i]) {
            const RangePoint step{out.presses[k].latest.ms, out.presses[k].latest.steps - 1};
            if (step < s.latest) {
                s.latest = step;
                s.latest_from = k;
            }
        }
    }
    for (size_t i = 0; i < m; ++i)
        if (!out.presses[i].fits()) out.no_fit.push_back(i);
    return out;
}

}  // namespace hydra
