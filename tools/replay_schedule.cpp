#include "replay_schedule.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

#include "app/song_length.h"     // song_length_ms, the one song end (D255)
#include "core/backend_value.h"   // paid_by_sp_walk and backend_row_value, the SP edge and price at an end
#include "core/pad_order.h"       // same_pad, the one test of whether two notes share a pad (TM-50)
#include "core/scoring.h"         // sqout_late_notes, forced_on
#include "core/squeeze_rating.h"  // steady_spans

namespace hydra::schedule {

namespace {

// ---- the constants ---------------------------------------------------------
// The file's "constants" object holds the game's window clamps and formula
// constants, which are core/note_window.h's. The schedule keeps no
// millisecond value of its own: every press time is a judge time worked out
// from a chord's time, its window or a Star Power end. When a press is sent
// to be judged then is the player's question, from the frame step it
// measures, because the frame length is a game setting.

nlohmann::json constants_json() {
    return nlohmann::json{
        {"window_front_ms", kWindowFrontMs},
        {"window_back_ms", kWindowBackMs},
        {"formula_linear", kFormulaLinear},
        {"formula_square", kFormulaSquare},
        {"formula_scale", kFormulaScale},
        {"formula_offset_ms", kFormulaOffsetMs},
    };
}

nlohmann::json or_null(const std::optional<double>& v) {
    return v ? nlohmann::json(*v) : nlohmann::json(nullptr);
}

nlohmann::json or_null(const std::optional<int>& v) {
    return v ? nlohmann::json(*v) : nlohmann::json(nullptr);
}

const char* step_kind_name(SpEndKind kind) {
    switch (kind) {
        case SpEndKind::Activation: return "activation";
        case SpEndKind::Collected: return "collected";
        case SpEndKind::Clamped: return "clamped";
        case SpEndKind::SqIn: return "squeeze_in";
    }
    return "unknown";
}

nlohmann::json scale_json(const std::optional<TransferScale>& s) {
    if (!s) return nlohmann::json{{"early", nullptr}, {"late", nullptr}};
    return nlohmann::json{{"early", s->early}, {"late", s->late}};
}

nlohmann::json spans_json(const SteadySpans& s) {
    return nlohmann::json{{"before_anchor_ms", or_null(s.before_anchor_ms)},
                          {"after_anchor_ms", or_null(s.after_anchor_ms)},
                          {"before_end_ms", or_null(s.before_end_ms)},
                          {"after_end_ms", or_null(s.after_end_ms)}};
}

std::string tick_text(int64_t tick) { return "tick " + std::to_string(tick); }

}  // namespace

nlohmann::json band_json(const Band& band) {
    return nlohmann::json{{"from_ms", band.from_ms}, {"to_ms", band.to_ms}, {"from_strict", band.from_strict}};
}

// ---- a declined chord ------------------------------------------------------

// Chord::activation_note owns the pad order (the one FL-09 on
// docs/clone-hero/04-fills.md reads). A Chord holds one note per colour, so
// the gem it names is never ambiguous.
KeptGems kept_gems(const Chord& chord, const std::vector<ReplayNote>& notes) {
    KeptGems out;
    if (notes.empty()) return out;
    const NoteColor top = chord.activation_note().colortype;
    for (size_t k = 0; k < notes.size(); ++k)
        if (notes[k].color != top) out.places.push_back(k);
    return out;
}

namespace {
// Whether the schedule leaves out the gem of the k-th fill `act` passed over.
// The answer is early_fill_needs_timing's, asked on that fill's own figure
// (Activation::skipped_fill_e_offsets, at the same place as its tick). The
// schedule times no early hit, so a fill that needs one never appears when
// it is played, and under D102 (docs/clone-hero/04-fills.md) the player
// skips nothing there: its chord is pressed in full. The caller has checked
// that the two lists are the same length (check_skipped_fill_figures).
bool fill_gem_left_out(const Activation& act, size_t k) {
    return !early_fill_needs_timing(act.skipped_fill_e_offsets.at(k));
}

// An activation whose passed-over fills and their figures differ in count is
// not one record, so whether each fill appears cannot be read from it.
void check_skipped_fill_figures(const Activation& act) {
    if (act.skipped_fill_e_offsets.size() == act.skipped_fill_ticks.size()) return;
    throw std::runtime_error("the activation at " + tick_text(act.timecode.ticks()) + " passed over " +
                             std::to_string(act.skipped_fill_ticks.size()) + " fills but holds " +
                             std::to_string(act.skipped_fill_e_offsets.size()) +
                             " early-fill figures, so whether each fill appears is not known");
}
}  // namespace

// ---- the aims ----------------------------------------------------------------

double moving_side(Press anchor_press, const TransferScale& scale) { return transfer_side(scale, anchor_press); }

double moving_ratio(const SqueezeGeometry& g) { return moving_side(g.anchor_press, g.ratio); }

namespace {
// Whether an anchor pressed `anchor_press` goes early. The one place the
// tool's branches read the anchor's press.
bool anchor_goes_early(Press anchor_press) { return anchor_press == Press::Early; }

// How far an anchor judged `lead_ms` off its chord's time moves the end at
// `end_tick` that the note at `anchor_tick` moves (design point 4). With the
// song's timing it is the engine's end_at_lead_ms (core/squeeze_rating.h)
// at that lead less its end at lead zero, across every tempo and time
// signature change. A geometry built on plain numbers has no timing: it
// stands for one steady tempo, where that rule moves the end exactly `ratio`
// times the lead, earlier for an anchor pressed early and later for one
// pressed late. The one place the end's shift is worked out; the splits, the
// equal-room lead, the reads and the final-end chord's band all
// call it.
double end_shift_ms(Press anchor_press, double ratio, const SongTiming* timing, int64_t anchor_tick,
                    int64_t end_tick, double lead_ms) {
    if (!timing) return anchor_goes_early(anchor_press) ? -ratio * lead_ms : ratio * lead_ms;
    return hydra::end_at_lead_ms(anchor_tick, end_tick, anchor_press, lead_ms, *timing) -
           hydra::end_at_lead_ms(anchor_tick, end_tick, anchor_press, 0.0, *timing);
}

// The largest lead in [lo, hi] at which `fits` still holds, for a `fits`
// that holds at `lo` and, once it fails, fails for every larger lead.
// Halving until the two bounds meet in a double.
template <class Fits>
double last_lead_that_fits(double lo, double hi, Fits fits) {
    for (int i = 0; i < 200; ++i) {
        const double mid = lo + (hi - lo) / 2.0;
        if (mid <= lo || mid >= hi) break;
        (fits(mid) ? lo : hi) = mid;
    }
    return lo;
}

// Whether two pads are one pad: the engine's same_pad (core/pad_order.h) asked
// of a note on each, so the schedule adds no pad test of its own.
bool same_pad_as(const Pad& a, const Pad& b) {
    auto note_on = [](const Pad& p) {
        return ChordNote{p.first, NoteDynamicType::Normal,
                         p.second ? NoteCymbalType::Cymbal : NoteCymbalType::Normal};
    };
    return same_pad(note_on(a), note_on(b));
}

bool has_pad(const std::vector<Pad>& list, const Pad& p) {
    return std::any_of(list.begin(), list.end(), [&](const Pad& q) { return same_pad_as(q, p); });
}
}  // namespace

double squeeze_end_at_lead_ms(const SqueezeGeometry& g, double lead_ms) {
    return g.end_ms + end_shift_ms(g.anchor_press, moving_ratio(g), g.timing, g.anchor_tick, g.end_tick, lead_ms);
}

// Equal room: both presses of a squeeze keep the same room, the user's
// "it can be split equally". The anchor is judged L off its chord, so its
// room is side_a - L, and the end moves m(L) the anchor's way, m(L) being
// how far squeeze_end_at_lead_ms moves it. The squeeze press's room is how
// far inside its own side that moved end sits: for a squeeze-out the late
// gem must be judged after the end, which sits gap past the chord before the
// move; for a squeeze-in the press must be judged by the end, which sits gap
// before the chord. Either way the room is side_s - (gap - m(L)), so equal
// room is side_a - side_s + gap - L - m(L) = 0. m grows with L, so that
// difference only falls, and its one root lies between zero and its value
// at zero; the lead is found by halving between them. Inside one steady
// tempo m(L) is r L and the root is (side_a - side_s + gap) / (1 + r). A
// difference already at or below zero at L = 0 has its root at or below
// zero, the other way, where the anchor is never pressed; that lead is
// written as the steady-tempo root, (side_a - side_s + gap) / (1 + r), and
// read only to say so.
double equal_room_lead_ms(const SqueezeGeometry& g) {
    const double gap = anchor_goes_early(g.anchor_press) ? g.end_ms - g.squeeze_ms : g.squeeze_ms - g.end_ms;
    const double at_zero = g.anchor_side_ms - g.squeeze_side_ms + gap;
    if (at_zero <= 0.0) return at_zero / (1.0 + moving_ratio(g));
    return last_lead_that_fits(0.0, at_zero, [&](double lead) {
        return at_zero - lead - std::abs(squeeze_end_at_lead_ms(g, lead) - g.end_ms) > 0.0;
    });
}

double press_room_ms(double aim_ms, double side_ms) { return side_ms - std::abs(aim_ms); }

double band_middle_ms(const Band& band) { return (band.from_ms + band.to_ms) / 2.0; }

Band window_band(double chord_ms, double side_ms) {
    return Band{first_judge_ms(chord_ms, side_ms), last_judge_ms(chord_ms, side_ms), false};
}

Band end_band(double chord_ms, double side_ms, double end_ms) {
    // An end past the window's back edge leaves the whole window inside it.
    return Band{first_judge_ms(chord_ms, side_ms), std::min(end_ms, last_judge_ms(chord_ms, side_ms)), false};
}

Band late_gem_band(double chord_ms, double side_ms, double end_ms) {
    return Band{end_ms, last_judge_ms(chord_ms, side_ms), true};
}

SqueezeSplit split_at_lead(const SqueezeGeometry& g, double lead_ms) {
    SqueezeSplit s;
    const bool early = anchor_goes_early(g.anchor_press);
    s.anchor_aim_ms = early ? -lead_ms : lead_ms;
    // The end once the anchor is judged at its aim; the squeeze press's band
    // assumes that same end.
    s.planned_end_ms = squeeze_end_at_lead_ms(g, lead_ms);
    s.aim_end_ms = s.planned_end_ms;
    s.squeeze_band = early ? late_gem_band(g.squeeze_ms, g.squeeze_side_ms, s.aim_end_ms)
                           : end_band(g.squeeze_ms, g.squeeze_side_ms, s.aim_end_ms);
    s.squeeze_aim_ms = band_middle_ms(s.squeeze_band) - g.squeeze_ms;
    s.anchor_room_ms = press_room_ms(s.anchor_aim_ms, g.anchor_side_ms);
    // The squeeze press's room is measured at the end it must clear, the
    // edge of its band the anchor's press moves.
    s.squeeze_room_ms = press_room_ms(s.aim_end_ms - g.squeeze_ms, g.squeeze_side_ms);
    return s;
}

SqueezeSplit split_squeeze(const SqueezeGeometry& g) { return split_at_lead(g, equal_room_lead_ms(g)); }

std::optional<double> anchor_lead_ms(const std::vector<SqueezeGeometry>& on_one_anchor,
                                     std::vector<std::string>& refusals) {
    if (on_one_anchor.empty()) return std::nullopt;
    const SqueezeGeometry* early = nullptr;
    const SqueezeGeometry* late = nullptr;
    for (const SqueezeGeometry& g : on_one_anchor) (anchor_goes_early(g.anchor_press) ? early : late) = &g;
    const int anchor = on_one_anchor.front().anchor_chord;
    if (early && late) {
        refusals.push_back("anchor chord " + std::to_string(anchor) + " would have to be pressed early for chord " +
                           std::to_string(early->squeeze_chord) + " and late for chord " +
                           std::to_string(late->squeeze_chord) + "; no press does both");
        return std::nullopt;
    }
    const SqueezeGeometry* need = nullptr;
    double lead = 0.0;
    for (const SqueezeGeometry& g : on_one_anchor) {
        const double l = equal_room_lead_ms(g);
        if (!need || l > lead) {
            need = &g;
            lead = l;
        }
    }
    const char* way = anchor_goes_early(need->anchor_press) ? "early" : "late";
    // Equal room is a choice, not a requirement: any lead from zero up that
    // leaves both presses room is a split the player can time. So the lead is
    // the one closest to equal room.
    //
    // A lead below zero would judge the anchor past its own time the other
    // way, so zero is the floor. A lead of zero judges it on its own time,
    // which moves no end on either side, so it is the plain press.
    //
    // No tempo or time signature change caps the lead. Every end moves by
    // the engine's rule at the lead (end_shift_ms), across any change the
    // moved press or a moved end crosses. The player turns a read into an own
    // end by the slope of one against the other at the plan (end_link's
    // plan_conversion), so only a read's error around the plan must stay
    // inside a steady span, and the file's read_range_ms bounds that.
    const double chosen = std::max(0.0, lead);
    if (chosen == lead) return lead;
    // Away from equal room one press gains room and the other loses it, so a
    // moved lead is kept only when every squeeze on the anchor still has
    // room on both presses (press_room_ms, as split_at_lead measures it).
    const std::string why = "the equal-room lead " + std::to_string(lead) +
                            " ms would press it the other way, so the lead is 0 ms";
    for (const SqueezeGeometry& g : on_one_anchor) {
        const SqueezeSplit s = split_at_lead(g, chosen);
        if (s.anchor_room_ms < 0.0 || s.squeeze_room_ms < 0.0) {
            refusals.push_back("anchor chord " + std::to_string(anchor) + " cannot be timed " + way + " for chord " +
                               std::to_string(g.squeeze_chord) + ": " + why + ", and at that lead the anchor's room is " +
                               std::to_string(s.anchor_room_ms) + " ms and the squeeze press's room is " +
                               std::to_string(s.squeeze_room_ms) + " ms, so one press has none");
            return std::nullopt;
        }
    }
    return chosen;
}

double end_at_offset_ms(int64_t anchor_tick, int64_t end_tick, double offset_ms, const SongTiming& timing) {
    return offset_ms < 0.0 ? hydra::end_at_lead_ms(anchor_tick, end_tick, Press::Early, -offset_ms, timing)
                           : hydra::end_at_lead_ms(anchor_tick, end_tick, Press::Late, offset_ms, timing);
}

std::optional<TransferScale> plan_conversion(int64_t read_anchor_tick, int64_t read_tick, int64_t own_anchor_tick,
                                             int64_t own_tick, double offset_ms, const SongTiming& timing) {
    auto read = [&](double u) { return end_at_offset_ms(read_anchor_tick, read_tick, u, timing); };
    auto own = [&](double u) { return end_at_offset_ms(own_anchor_tick, own_tick, u, timing); };
    // The engine's rule moves each end in straight pieces, so the slope just
    // to one side of the plan is the slope over the whole piece there.
    const double h = kPlanSlopeStepMs;
    const double read_late = read(offset_ms + h) - read(offset_ms);
    const double read_early = read(offset_ms) - read(offset_ms - h);
    if (!(read_late > 0.0) || !(read_early > 0.0)) return std::nullopt;
    return TransferScale{(own(offset_ms) - own(offset_ms - h)) / read_early,
                         (own(offset_ms + h) - own(offset_ms)) / read_late};
}

void read_range_around_plan(EndLink& link, const SongTiming& timing) {
    const auto [read_before, read_after] = steady_spans_at_ms(link.aim_end_ms, timing);
    const auto [own_before, own_after] = steady_spans_at_ms(link.own_end_ms, timing);
    // The read error that takes the own end to its span's edge, in read terms.
    // A side whose conversion is not above zero never moves the own end that
    // way, so its own span bounds nothing.
    auto in_read = [](const std::optional<double>& own_span, double c) -> std::optional<double> {
        if (!own_span || !(c > 0.0)) return std::nullopt;
        return *own_span / c;
    };
    auto nearer = [](std::optional<double> x, std::optional<double> y) -> std::optional<double> {
        if (!x) return y;
        if (!y) return x;
        return std::min(*x, *y);
    };
    const std::optional<double> low = nearer(read_before, in_read(own_before, link.conversion.early));
    const std::optional<double> high = nearer(read_after, in_read(own_after, link.conversion.late));
    link.read_low_ms = low ? std::optional<double>(link.aim_end_ms - *low) : std::nullopt;
    link.read_high_ms = high ? std::optional<double>(link.aim_end_ms + *high) : std::nullopt;
}

double own_at_read_ms(const EndLink& link, double read_ms) {
    const double c = read_ms >= link.aim_end_ms ? link.conversion.late : link.conversion.early;
    return link.own_end_ms + c * (read_ms - link.aim_end_ms);
}

// own_at_read_ms solved for the read. The own end moves the read's way, so
// an own end at or after the planned one is on the late side.
double read_at_own_ms(const EndLink& link, double own_ms) {
    const double c = own_ms >= link.own_end_ms ? link.conversion.late : link.conversion.early;
    return link.aim_end_ms + (own_ms - link.own_end_ms) / c;
}

// TM-27: a judge time equal to either edge is inside.
double first_judge_ms(double chord_ms, double side_ms) { return chord_ms - side_ms; }
double last_judge_ms(double chord_ms, double side_ms) { return chord_ms + side_ms; }

// The late gem's band runs from its own end to its window's back edge, so it
// is empty once the end reaches that edge.
double sqout_fallback_after_ms(double chord_ms, double side_ms) { return last_judge_ms(chord_ms, side_ms); }

// A squeeze-in's band runs from its window's front edge to its own end, so
// it is empty once the end is before that edge.
double sqin_fallback_before_ms(double chord_ms, double side_ms) { return first_judge_ms(chord_ms, side_ms); }

// _order_groups in tools/ch_probe/experiments/play_chart.py, moved: "An
// activation's chord presses its activating_gem first; the rest go in groups
// by multipliers, the lower multiplier first." The user's "Only where it
// matters" is why a chord whose gems share one multiplier stays one group.
std::vector<std::vector<size_t>> press_groups(const std::vector<int>& multipliers,
                                              const std::vector<size_t>& places,
                                              std::optional<size_t> first) {
    std::vector<std::vector<size_t>> groups;
    if (places.empty()) return std::vector<std::vector<size_t>>(1);
    std::vector<size_t> rest;
    for (size_t p : places)
        if (!first || p != *first) rest.push_back(p);
    if (first && std::find(places.begin(), places.end(), *first) != places.end()) groups.push_back({*first});
    std::set<int> levels;
    for (size_t p : rest) levels.insert(multipliers[p]);
    for (int m : levels) {
        std::vector<size_t> g;
        for (size_t p : rest)
            if (multipliers[p] == m) g.push_back(p);
        groups.push_back(std::move(g));
    }
    return groups;
}

// _squeeze_out_inside_groups in play_chart.py, moved: "every gem but the late
// one (place 0 ...), the lower multiplier first. The late gem goes after them
// all, so a late gem the score file pays at a lower multiplier than an inside
// gem is an order no press gives." Design point 5 of
// docs/superpowers/plans/2026-11-07-player-limits.md and the user's answer to
// its question 5 say why that is Hydra's question, not the player's. The
// late gems are the ones the loaded rules pay outside (sqout_late_notes), not
// a fixed place.
std::optional<std::vector<std::vector<size_t>>> squeeze_out_inside_groups(
    int chord, const std::vector<int>& multipliers, const std::vector<size_t>& places,
    const std::vector<size_t>& late, std::vector<std::string>& refusals) {
    std::vector<size_t> inside;
    for (size_t p : places)
        if (std::find(late.begin(), late.end(), p) == late.end()) inside.push_back(p);
    if (inside.empty()) return std::vector<std::vector<size_t>>{};
    if (late.empty()) return press_groups(multipliers, inside, std::nullopt);
    int lowest_late = multipliers[late.front()];
    for (size_t p : late) lowest_late = std::min(lowest_late, multipliers[p]);
    int highest = lowest_late;
    for (size_t p : inside) highest = std::max(highest, multipliers[p]);
    if (highest > lowest_late) {
        refusals.push_back("chord " + std::to_string(chord) + " is a squeeze-out whose late gem pays x" +
                           std::to_string(lowest_late) + " and an inside gem x" + std::to_string(highest) +
                           ": Hydra assumes an order no press gives, since the late gem goes last; this is a "
                           "question about Hydra's path for the user, not a player bug");
        return std::nullopt;
    }
    return press_groups(multipliers, inside, std::nullopt);
}

// TM-50: the game gives a press inside two unhit same-pad windows to the
// earlier note. So a press is safe from an earlier chord only when that
// chord's own press on the pad is judged before it can be; one that may be
// judged in the same frame lands with it, while the earlier note is still
// unhit. The press may be judged anywhere from `from_ms` to `to_ms`, so the
// whole of that range is checked.
std::optional<std::string> far_press_refusal(const std::vector<PadChord>& chords, size_t place, double from_ms,
                                             double to_ms, const std::vector<Pad>& pads,
                                             std::optional<double> judge_after_ms, bool pressed_only) {
    const PadChord& own = chords[place];
    // Compared with the window's own edges, worked out by the same functions
    // that build every band, so a band edge on the window's edge is inside it.
    // Measuring |t - chord| against the side instead rounds an edge one bit
    // past it.
    auto in_own = [&](double t) {
        return t >= first_judge_ms(own.ms, own.side_ms) && t <= last_judge_ms(own.ms, own.side_ms);
    };
    auto meets = [&](const PadChord& c) {
        return from_ms <= last_judge_ms(c.ms, c.side_ms) && to_ms >= first_judge_ms(c.ms, c.side_ms);
    };
    // No chord's side is wider than one with no neighbours (TM-19), so the
    // walk back stops at the first chord that far from the earliest judge time.
    const double widest_side = window_side_ms(std::nullopt, std::nullopt);
    const std::string who = "a press of chord " + std::to_string(own.index) + " judged from " +
                            std::to_string(from_ms) + " to " + std::to_string(to_ms) + " ms";
    if (!in_own(from_ms) || !in_own(to_ms))
        return who + " leaves its own window (" + std::to_string(own.side_ms) + " ms a side)";
    for (const Pad& pad : pads) {
        for (size_t i = place; i-- > 0;) {
            const PadChord& before = chords[i];
            if (from_ms - before.ms > widest_side) break;
            if (!has_pad(before.chart_pads, pad) || !meets(before)) continue;
            std::optional<double> pressed_ms;
            for (const PadSend& s : before.sends)
                if (same_pad_as(s.pad, pad) && (!pressed_ms || s.to_ms < *pressed_ms)) pressed_ms = s.to_ms;
            if (!pressed_ms && pressed_only) continue;
            if (pressed_ms && *pressed_ms < from_ms) continue;
            if (pressed_ms && judge_after_ms && *pressed_ms <= *judge_after_ms) continue;
            const std::string pad_name = color_str(pad.first) + std::string(pad.second ? " cymbal" : "");
            return who + " lands inside the window of chord " + std::to_string(before.index) +
                   ", an earlier note on its " + pad_name + " pad that is still unhit then: " +
                   (pressed_ms ? "the player's press of it may be judged as late as " +
                                     std::to_string(*pressed_ms) + " ms"
                               : std::string("the player sends it no press on that pad"));
        }
    }
    return std::nullopt;
}

std::optional<SamePadFloor> same_pad_floor(const std::vector<PadChord>& chords, size_t place, const Band& band,
                                           const std::vector<Pad>& pads) {
    std::optional<SamePadFloor> out;
    // The same walk back as far_press_refusal's.
    const double widest_side = window_side_ms(std::nullopt, std::nullopt);
    for (const Pad& pad : pads) {
        for (size_t i = place; i-- > 0;) {
            const PadChord& before = chords[i];
            if (band.from_ms - before.ms > widest_side) break;
            if (!has_pad(before.chart_pads, pad)) continue;
            if (band.from_ms > last_judge_ms(before.ms, before.side_ms) ||
                band.to_ms < first_judge_ms(before.ms, before.side_ms))
                continue;
            // The first press on the pad is the one that hits the note.
            std::optional<double> pressed_ms;
            for (const PadSend& s : before.sends)
                if (same_pad_as(s.pad, pad) && (!pressed_ms || s.to_ms < *pressed_ms)) pressed_ms = s.to_ms;
            if (!pressed_ms || *pressed_ms < band.from_ms) continue;
            if (!out || *pressed_ms > out->after_ms) out = SamePadFloor{*pressed_ms, i};
        }
    }
    return out;
}

Band floored_band(const Band& band, double after_ms) {
    if (after_ms < band.from_ms) return band;
    return Band{after_ms, band.to_ms, true};
}

bool band_empty(const Band& band) { return band.from_strict ? band.from_ms >= band.to_ms : band.from_ms > band.to_ms; }

// A press's room in a run is its distance to the nearest thing it must stay
// clear of: its slot's two edges, the press before it (or `after_ms`) and the
// press after it (or `target_to_ms`). The user chose that each moved press
// gets the most room its job allows, aimed at the middle of its stretch, and
// that a stretch with no room is refused, never pressed at its edge (Stop
// ST1 of docs/superpowers/plans/2026-11-26-probe-miss-fixes.md, PF3).
//
// At a given room `place` puts each press as early as that room lets it, so
// when it does not fit, no placement with that room does. A larger room only
// puts every press later and every latest time earlier, so whether it fits
// fails once and stays failed, and the largest room that fits is found by
// halving (last_lead_that_fits). At that room each press may go anywhere
// from its earliest placement to its latest one (the same walk run back from
// the target), and it takes the point nearest the middle of its stretch.
// A room too small to show in a double at these times adds nothing to them,
// so at any room above zero each press is checked, as placed, to land
// strictly after what its room is measured from, strictly before its slot's
// end and strictly before the target, not only to have been given that room.
// Otherwise a slot whose two edges are equal would fit a room that rounds
// away. Room zero is only the halving's lower bound, which is never returned.
std::optional<std::vector<double>> chain_judge_times(const std::vector<ChainSlot>& slots, double target_to_ms,
                                                     std::optional<double> after_ms) {
    if (slots.empty()) return std::vector<double>{};
    // Where the first slot's room is measured from.
    const double start = after_ms ? std::max(slots.front().from_ms, *after_ms) : slots.front().from_ms;
    auto place = [&](double room, std::vector<double>* out) {
        double t = 0.0;
        for (size_t m = 0; m < slots.size(); ++m) {
            // What this press's room is measured from: its slot's start or
            // the press before it, whichever is later.
            const double base = m == 0 ? start : std::max(slots[m].from_ms, t);
            t = base + room;
            if (t > slots[m].to_ms - room) return false;
            if (room > 0.0 && !(t > base && t < slots[m].to_ms)) return false;
            if (out) out->push_back(t);
        }
        return target_to_ms - t >= room && (room == 0.0 || target_to_ms > t);
    };
    if (!place(0.0, nullptr)) return std::nullopt;
    const double most = std::max(0.0, target_to_ms - start);
    const double room = last_lead_that_fits(0.0, most, [&](double r) { return place(r, nullptr); });
    if (!(room > 0.0)) return std::nullopt;
    std::vector<double> earliest;
    place(room, &earliest);
    // The latest each press may go at that room, walked back from the target.
    std::vector<double> latest(slots.size(), 0.0);
    for (size_t m = slots.size(); m-- > 0;) {
        const double next = m + 1 == slots.size() ? target_to_ms : latest[m + 1];
        latest[m] = std::min(slots[m].to_ms, next) - room;
    }
    // Each press's stretch: its slot, after `after_ms`, before the target.
    std::vector<double> times;
    for (size_t m = 0; m < slots.size(); ++m) {
        const double lo_edge = after_ms ? std::max(slots[m].from_ms, *after_ms) : slots[m].from_ms;
        const double middle = (lo_edge + std::min(slots[m].to_ms, target_to_ms)) / 2.0;
        const double lo = m == 0 ? earliest[0] : std::max(earliest[m], times.back() + room);
        times.push_back(std::max(lo, std::min(middle, latest[m])));
    }
    // A rounding that breaks the order or a slot keeps the earliest placement,
    // which place checked.
    for (size_t m = 0; m < slots.size(); ++m) {
        const double before = m == 0 ? start : std::max(slots[m].from_ms, times[m - 1]);
        if (!(times[m] > before && times[m] < slots[m].to_ms)) return earliest;
    }
    if (!(target_to_ms > times.back())) return earliest;
    return times;
}

std::optional<std::vector<double>> span_judge_times(const std::vector<SpanSlot>& span, double target_to_ms) {
    std::vector<double> times(span.size(), 0.0);
    std::optional<double> after;  // the latest the kept chord before a run may be judged
    size_t run_start = 0;
    // Places the moved chords from `run_start` up to `end`, before `before_ms`.
    auto place_run = [&](size_t end, double before_ms) {
        std::vector<ChainSlot> slots;
        for (size_t k = run_start; k < end; ++k) slots.push_back(ChainSlot{span[k].from_ms, span[k].to_ms});
        if (slots.empty()) return true;
        const std::optional<std::vector<double>> t = chain_judge_times(slots, before_ms, after);
        if (!t) return false;
        std::copy(t->begin(), t->end(), times.begin() + static_cast<std::ptrdiff_t>(run_start));
        return true;
    };
    for (size_t k = 0; k < span.size(); ++k) {
        if (!span[k].kept) continue;
        if (!place_run(k, span[k].from_ms)) return std::nullopt;
        times[k] = span[k].to_ms;
        after = span[k].to_ms;
        run_start = k + 1;
    }
    if (run_start == span.size()) {
        if (after && !(target_to_ms > *after)) return std::nullopt;
        return times;
    }
    if (!place_run(span.size(), target_to_ms)) return std::nullopt;
    return times;
}

std::optional<std::string> early_move_refusal(const EarlyMoveFacts& f) {
    const std::string who =
        "chord " + std::to_string(f.chord) + "'s press cannot move " + (f.late ? "late" : "early") + ": ";
    if (!f.pressed) return who + "the schedule sends it no press";
    if (f.rule == "anchor") return who + "it is an anchor, so its time moves a Star Power end";
    if (f.rule == "needs_no_timing" || f.rule.rfind("squeeze", 0) == 0) return who + "it is a squeeze press";
    if (f.rule == "sp_end" || f.rule == "inside_moved_end")
        return who + "it is an SP-end press, judged by a Star Power end";
    if (f.rule != "plain") return who + "it is a " + f.rule + " press, so another rule times it";
    if (f.activates) return who + "an activation is on its chord";
    if (f.end_read) return who + "the player reads a Star Power end after it, so its time moves that read";
    if (f.on_end) return who + "a Star Power end is on its chord";
    if (f.moves_end) return who + "a Star Power end moves with its time";
    if (f.phrase_changes_side)
        return who + "it ends a Star Power phrase, and the move takes it across an activation's start or end, "
                     "so it changes whether Star Power collects that phrase";
    return std::nullopt;
}

bool judged_inside(const SpSpan& span, double judge_ms) {
    return judge_ms > span.start_ms && core::paid_by_sp_walk(offset_from_sp_end(judge_ms, span.end_ms));
}

std::vector<PayChange> pay_changes(double planned_ms, double judge_ms, const std::vector<SpSpan>& spans,
                                   const ReplayChord& chord, double leeway_ms) {
    std::vector<PayChange> out;
    for (const SpSpan& s : spans) {
        const core::SqOutPosition pos = core::sqout_position(chord.tick, s.squeezed_out_chord_tick);
        const int forced = forced_on(s.forced, chord.tick);
        auto price = [&](double offset_ms) -> int64_t {
            return core::backend_row_value(offset_ms, chord.sp_value, chord.sqout_sp_value, pos, leeway_ms, forced);
        };
        // The start edge is the span's own; the end is the engine's price.
        auto priced_at = [&](double ms) -> int64_t {
            return ms > s.start_ms ? price(offset_from_sp_end(ms, s.end_ms)) : 0;
        };
        const int64_t now = priced_at(judge_ms);
        if (now == priced_at(planned_ms)) continue;
        int64_t paid = 0;
        for (const ReplayPayment& p : chord.paid_by)
            if (p.act_tick == s.act_tick) {
                paid = price(p.offset_ms);
                break;
            }
        if (now == paid) continue;
        out.push_back(PayChange{s.activation, now > paid, now - paid});
    }
    return out;
}

// ---- the file --------------------------------------------------------------

nlohmann::json replay_note_json(const ReplayNote& n) {
    return nlohmann::json{{"color", color_str(n.color)},
                          {"cymbal", n.cymbal},
                          {"sp_points", n.sp_points},
                          {"multiplier", n.multiplier},
                          {"dynamics_bonus", n.dynamics_bonus},
                          {"dynamic", dynamic_str(n.dynamic)}};
}

nlohmann::json activation_json(const Activation& act, const ChordTimes& chords,
                               const SongTiming& timing, std::vector<std::string>& refusals) {
    const int64_t act_tick = act.timecode.ticks();
    const std::string who = "the activation at " + tick_text(act_tick);
    auto ms_of = [&](int64_t tick) { return timing.timecode(tick).ms(); };

    nlohmann::json steps = nlohmann::json::array();
    for (size_t s = 0; s < act.sp_end_steps.size(); ++s) {
        const SpEndStep& st = act.sp_end_steps[s];
        const int64_t anchor = act.end_anchor_tick(s);
        steps.push_back(nlohmann::json{{"tick", st.tick},
                                       {"chord", or_null(chords.at(st.tick))},
                                       {"kind", step_kind_name(st.kind)},
                                       {"end_tick", st.end_tick},
                                       {"end_ms", ms_of(st.end_tick)},
                                       {"anchor_tick", anchor},
                                       {"anchor_chord", or_null(chords.at(anchor))}});
    }

    const std::optional<int64_t> nominal = act.nominal_end();
    const std::optional<int64_t> deact = act.deact_tick();
    const std::optional<int64_t> read_after = act.deact_anchor_tick();
    if (!deact) refusals.push_back(who + " has no SP-end steps, so its end is not known");
    const std::optional<int64_t> ready = act.sp_ready_tick();
    if (!ready)
        refusals.push_back(who + " has " + std::to_string(act.sp_meter()) +
                           " stored bar arrivals, fewer than the activation level of " +
                           std::to_string(kSpActivationBars) + ", so when its meter was ready is not known");

    nlohmann::json squeezes = nlohmann::json::array();
    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
        const SPSqueeze& q = act.sqinouts[k];
        const std::optional<int64_t> end = act.squeeze_end_tick(k);
        const std::optional<int64_t> anchor = act.squeeze_anchor_tick(k);
        const std::optional<int64_t> chord_tick = act.squeeze_chord_tick(k);
        const std::string what = who + "'s " + q.type_name() + " " + std::to_string(k);
        if (!chord_tick) refusals.push_back(what + " names no chord in the record");
        if (!end || !anchor) refusals.push_back(what + " has no end in the record");

        // The ratios as stored; stored_scale owns which one is this squeeze's.
        const std::optional<TransferScale>& ratio = stored_scale(act, k);
        if (!ratio) {
            // stored_scale returns the field itself, so the field it names is
            // read from its answer, not picked again by kind.
            const char* field = &ratio == &act.transfer_post ? "Activation::transfer_post" : "SPSqueeze::transfer";
            refusals.push_back(what + " has no stored ratio (" + field + " is unset), so its lead cannot be planned");
        }

        nlohmann::json one{{"index", k},
                           {"kind", q.type_name()},
                           {"offset_ms", q.offset()},
                           {"chord_tick", chord_tick ? nlohmann::json(*chord_tick) : nlohmann::json(nullptr)},
                           {"chord", chord_tick ? or_null(chords.at(*chord_tick)) : nlohmann::json(nullptr)},
                           {"end_tick", end ? nlohmann::json(*end) : nlohmann::json(nullptr)},
                           {"end_ms", end ? nlohmann::json(ms_of(*end)) : nlohmann::json(nullptr)},
                           {"anchor_tick", anchor ? nlohmann::json(*anchor) : nlohmann::json(nullptr)},
                           {"anchor_chord", anchor ? or_null(chords.at(*anchor)) : nlohmann::json(nullptr)},
                           {"ratio", scale_json(ratio)},
                           {"needs_no_timing", q.needs_no_timing()}};
        one["steady"] = end && anchor ? spans_json(steady_spans(*anchor, *end, timing))
                                      : nlohmann::json(nullptr);
        squeezes.push_back(std::move(one));
    }

    // Each fill the path passed over, in the order of skipped_fill_ticks: its
    // tick, its chord, its own figure and whether its gem is left out
    // (fill_gem_left_out).
    nlohmann::json skipped_fills = nlohmann::json::array();
    for (size_t k = 0; k < act.skipped_fill_ticks.size(); ++k) {
        const int64_t t = act.skipped_fill_ticks[k];
        skipped_fills.push_back(nlohmann::json{{"tick", t},
                                               {"chord", or_null(chords.at(t))},
                                               {"e_offset_ms", act.skipped_fill_e_offsets.at(k)},
                                               {"left_out", fill_gem_left_out(act, k)}});
    }

    return nlohmann::json{
        {"act_tick", act_tick},
        {"chord", or_null(chords.at(act_tick))},
        {"sp_ready_tick", ready ? nlohmann::json(*ready) : nlohmann::json(nullptr)},
        {"sp_ready_ms", ready ? nlohmann::json(ms_of(*ready)) : nlohmann::json(nullptr)},
        {"nominal_end_tick", nominal ? nlohmann::json(*nominal) : nlohmann::json(nullptr)},
        {"nominal_end_ms", nominal ? nlohmann::json(ms_of(*nominal)) : nlohmann::json(nullptr)},
        {"deact_tick", deact ? nlohmann::json(*deact) : nlohmann::json(nullptr)},
        {"deact_ms", deact ? nlohmann::json(ms_of(*deact)) : nlohmann::json(nullptr)},
        {"read_end_after_tick", read_after ? nlohmann::json(*read_after) : nlohmann::json(nullptr)},
        {"read_end_after", read_after ? or_null(chords.at(*read_after)) : nlohmann::json(nullptr)},
        {"end_ratio", scale_json(act.transfer_post)},
        {"skipped_fill_ticks", act.skipped_fill_ticks},
        {"skipped_fills", skipped_fills},
        {"sp_end_steps", steps},
        {"squeezes", squeezes},
    };
}

const char* replay_build() { return __DATE__ " " __TIME__; }

nlohmann::json song_length_json(const store::ChartTimingMeta& meta, const Song& song) {
    const std::optional<double> ms = app::song_length_ms(meta, song);
    return ms ? nlohmann::json(*ms) : nlohmann::json(nullptr);
}

nlohmann::json schedule_json(const Song& song, const std::vector<const Activation*>& acts,
                             const ReplayResult& replay, const core::Rules& rules,
                             std::vector<SpSpan>* spans_out) {
    const ChordTimes chords = chord_times(song);
    std::vector<std::string> refusals;
    // The chords the schedule drops and says why. Every branch that drops one
    // goes through refuse_chord, so its row says refused and a line says why.
    // A declined chord with nothing to send gets no press and is not one of
    // these, unless it is a timed squeeze-out (see the press loop).
    std::set<size_t> refused;
    auto refuse_chord = [&](size_t chord, std::string line) {
        refusals.push_back(std::move(line));
        refused.insert(chord);
    };

    nlohmann::json act_list = nlohmann::json::array();
    std::map<int64_t, size_t> act_number;  // act tick -> place in path order
    // The fills whose gem the schedule leaves out (fill_gem_left_out), and
    // every fill the path passed over, left out or not.
    std::set<int64_t> declined;
    std::set<int64_t> passed_over;
    // Two sets, each read from its own owner and neither from the other.
    // final_ends holds each window's deactivation node, the node the press
    // timing below measures from (on_end). sp_ends holds where each window's
    // Star Power is over as played, which the chord row's "ends_sp" prints.
    std::set<int64_t> final_ends;
    std::set<int64_t> sp_ends;
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        check_skipped_fill_figures(act);
        nlohmann::json one = activation_json(act, chords, song.timing(), refusals);
        one["index"] = a;
        act_list.push_back(std::move(one));
        act_number[act.timecode.ticks()] = a;
        passed_over.insert(act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());
        for (size_t k = 0; k < act.skipped_fill_ticks.size(); ++k)
            if (fill_gem_left_out(act, k)) declined.insert(act.skipped_fill_ticks[k]);
        if (const std::optional<int64_t> d = act.deact_tick()) final_ends.insert(*d);
        if (const std::optional<int64_t> e = act.window_end_tick()) sp_ends.insert(*e);
    }

    // Each chord's window side is the song's one list (chord_times). A replay
    // with more chords than the song has no side to read for the extra ones.
    const std::vector<double>& sides = chords.sides_ms;
    const size_t n = replay.chords.size();
    if (n > sides.size())
        throw std::runtime_error("the replay has " + std::to_string(n) + " chords and the song " +
                                 std::to_string(sides.size()) + ", so the two inputs are not of one chart");

    // Each chord's gem multipliers, its pads, and the gems the player sends:
    // every gem, or a declined chord's kept gems.
    std::vector<std::vector<int>> mults(n);
    std::vector<std::vector<size_t>> sent(n);
    std::vector<PadChord> pad_chords(n);
    for (size_t i = 0; i < n; ++i) {
        const ReplayChord& c = replay.chords[i];
        PadChord& pc = pad_chords[i];
        pc.index = c.index;
        pc.ms = c.ms;
        pc.side_ms = sides[i];
        for (const ReplayNote& note : c.notes) {
            mults[i].push_back(note.multiplier);
            pc.chart_pads.push_back({note.color, note.cymbal});
        }
        if (declined.count(c.tick) > 0) {
            sent[i] = kept_gems(song.sequence[i].chord, c.notes).places;
        } else {
            for (size_t k = 0; k < c.notes.size(); ++k) sent[i].push_back(k);
        }
    }

    nlohmann::json chord_list = nlohmann::json::array();
    for (size_t i = 0; i < replay.chords.size(); ++i) {
        const ReplayChord& c = replay.chords[i];
        nlohmann::json gems = nlohmann::json::array();
        for (size_t k = 0; k < c.notes.size(); ++k) {
            nlohmann::json g = replay_note_json(c.notes[k]);
            g["place"] = k;
            gems.push_back(std::move(g));
        }
        nlohmann::json paid = nlohmann::json::array();
        for (const ReplayPayment& p : c.paid_by) {
            const auto act_place = act_number.find(p.act_tick);
            paid.push_back(nlohmann::json{
                {"activation", act_place != act_number.end() ? nlohmann::json(act_place->second) : nlohmann::json(nullptr)},
                {"act_tick", p.act_tick},
                {"offset_ms", p.offset_ms}});
        }
        const bool is_declined = declined.count(c.tick) > 0;
        nlohmann::json row{{"index", c.index},
                           {"tick", c.tick},
                           {"ms", c.ms},
                           {"side_ms", sides[i]},
                           {"gems", gems},
                           {"ends_sp", sp_ends.count(c.tick) > 0},
                           {"declined", is_declined},
                           {"paid_by", paid}};
        if (is_declined) {
            row["kept_gems"] = sent[i];
        }
        row["reads"] = nlohmann::json::array();
        chord_list.push_back(std::move(row));
    }

    // Every skipped fill must sit on a chord, or the two inputs are not of
    // one chart.
    for (int64_t t : passed_over)
        if (!chords.at(t))
            refusals.push_back("no chord at skipped fill " + tick_text(t));

    const SongTiming& timing = song.timing();
    auto ms_of = [&](int64_t tick) { return timing.timecode(tick).ms(); };
    auto valid = [&](int chord) { return chord >= 0 && static_cast<size_t>(chord) < n; };
    // The step whose end the player reads after the chord at `tick`: the last
    // step on that chord, the end in force after it. Unset when none is.
    auto step_on = [](const Activation& act, int64_t tick) -> std::optional<size_t> {
        std::optional<size_t> step;
        for (size_t s = 0; s < act.sp_end_steps.size(); ++s)
            if (act.sp_end_steps[s].tick == tick) step = s;
        return step;
    };

    // ---- each timed squeeze's geometry, grouped by the chord that leads it
    struct Timed {
        size_t act;
        size_t k;
        size_t own_step;  // Activation::squeeze_end_step: the step of its own end
        SqueezeGeometry g;
        std::optional<SqueezeSplit> split;
    };
    std::vector<Timed> timed;
    std::map<int, std::vector<size_t>> by_anchor;               // anchor chord -> timed
    std::map<int, std::pair<size_t, size_t>> squeeze_at;        // squeeze chord -> (activation, squeeze)
    std::map<std::pair<size_t, size_t>, size_t> timed_of;       // (activation, squeeze) -> timed
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            // activation_json read these off the engine and wrote a line for
            // each null. A squeeze chord with no end or anchor is not pressed
            // at all, rather than pressed as if it were no squeeze.
            const nlohmann::json& q = act_list[a]["squeezes"][k];
            const std::string what = "the activation at " + tick_text(act.timecode.ticks()) + "'s squeeze " +
                                     std::to_string(k);
            if (q["chord"].is_null() || q["anchor_chord"].is_null() || q["end_tick"].is_null()) {
                if (!q["chord"].is_null() && valid(q["chord"].get<int>()))
                    refuse_chord(q["chord"].get<size_t>(),
                                 "chord " + std::to_string(q["chord"].get<int>()) + " is " + what +
                                     ", which has no end or anchor in the record, so it is not pressed");
                continue;
            }
            const int cs = q["chord"].get<int>();
            const int ca = q["anchor_chord"].get<int>();
            if (!valid(cs) || !valid(ca)) {
                const std::string line = "chord " + std::to_string(cs) + " is " + what + ", led by chord " +
                                         std::to_string(ca) + ", and one of them is not among the replay's " +
                                         std::to_string(n) + " chords, so the two inputs are not of one chart";
                if (valid(cs)) refuse_chord(static_cast<size_t>(cs), line);
                else refusals.push_back(line);
                continue;
            }
            if (squeeze_at.count(cs) > 0) {
                refusals.push_back("chord " + std::to_string(cs) + " is two squeezes; no rule times both");
                continue;
            }
            squeeze_at[cs] = {a, k};
            const SPSqueeze& sq = act.sqinouts[k];
            if (sq.needs_no_timing()) continue;
            // Unset exactly when the stored scale is; activation_json's refusal names it.
            const std::optional<PricedScale> priced = squeeze_multiplier(act, k);
            if (!priced) continue;
            // Set whenever the end is (squeeze_end_tick reads it).
            const std::optional<size_t> own_step = act.squeeze_end_step(k);
            if (!own_step) continue;
            SqueezeGeometry g;
            g.anchor_press = priced->press;
            g.anchor_chord = ca;
            g.anchor_ms = replay.chords[static_cast<size_t>(ca)].ms;
            g.anchor_side_ms = sides[static_cast<size_t>(ca)];
            g.squeeze_chord = cs;
            g.squeeze_ms = replay.chords[static_cast<size_t>(cs)].ms;
            g.squeeze_side_ms = sides[static_cast<size_t>(cs)];
            g.end_ms = q["end_ms"].get<double>();
            g.ratio = priced->stored;
            // The end the stored ratio was measured on: its own step's, from
            // the note that moves it (step_transfer_scale's pair).
            g.timing = &timing;
            g.anchor_tick = act.end_anchor_tick(*own_step);
            g.end_tick = act.sp_end_steps[*own_step].end_tick;
            timed_of[{a, k}] = timed.size();
            by_anchor[ca].push_back(timed.size());
            timed.push_back({a, k, *own_step, g, std::nullopt});
        }
    }

    // ---- one lead per anchor, then each squeeze's split at it
    std::map<int, double> lead_of;
    std::map<int, Press> way_of;  // anchor chord -> the anchor's press
    for (const auto& [anchor, list] : by_anchor) {
        std::vector<SqueezeGeometry> geos;
        for (size_t t : list) geos.push_back(timed[t].g);
        const std::optional<double> lead = anchor_lead_ms(geos, refusals);
        if (!lead) continue;
        lead_of[anchor] = *lead;
        way_of[anchor] = geos.front().anchor_press;
        for (size_t t : list) timed[t].split = split_at_lead(timed[t].g, *lead);
    }
    for (size_t a = 0; a < acts.size(); ++a) {
        for (size_t k = 0; k < acts[a]->sqinouts.size(); ++k) {
            nlohmann::json& q = act_list[a]["squeezes"][k];
            // Whether the squeeze fits is Hydra's safe sum, the one the
            // Dynamic Hit Window row prints (squeeze_window_ends).
            const std::optional<WindowEnds> ends = squeeze_window_ends(*acts[a], k, chords);
            q["safe_ms"] = ends ? nlohmann::json(ends->safe_ms) : nlohmann::json(nullptr);
            if (acts[a]->sqinouts[k].needs_no_timing()) {
                q["feasible"] = true;
                continue;
            }
            const auto it = timed_of.find({a, k});
            if (it == timed_of.end() || !timed[it->second].split) {
                q["feasible"] = false;  // a refusal says why
                continue;
            }
            if (!ends)
                refusals.push_back("the activation at " + tick_text(acts[a]->timecode.ticks()) + "'s squeeze " +
                                   std::to_string(k) +
                                   " has no safe sum (squeeze_window_ends gives none), so it is not feasible");
            const SqueezeSplit& s = *timed[it->second].split;
            q["anchor_aim_ms"] = s.anchor_aim_ms;
            q["squeeze_aim_ms"] = s.squeeze_aim_ms;
            q["anchor_room_ms"] = s.anchor_room_ms;
            q["squeeze_room_ms"] = s.squeeze_room_ms;
            q["planned_end_ms"] = s.planned_end_ms;
            q["aim_end_ms"] = s.aim_end_ms;
            q["feasible"] = ends.has_value() && !ends->is_short();
        }
    }

    // ---- the reads: after the activation's own press, after the chord its
    // final end moves with, and after every chord that leads a squeeze. Each
    // read sees the end in force after that chord's step; its planned value
    // is that end moved by the chord's press judged at its aim, at that same
    // step's own scale (step_transfer_scale; design point 2 of
    // `docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md` (removed; `git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`)).
    struct ReadPlan {
        double stored_ms = 0.0;
        double planned_ms = 0.0;
        int64_t anchor_tick = 0;   // Activation::end_anchor_tick of the read's step
        int64_t end_tick = 0;      // the read step's end
        double offset_ms = 0.0;    // the planned judge offset of chord x, later positive
    };
    std::map<std::pair<size_t, int>, ReadPlan> read_plan;  // (activation, chord) -> its read
    // How far the final end moves with its anchor's lead, at the last step's
    // own scale, and whether a lead moves it at all.
    std::vector<double> final_shift(acts.size(), 0.0);
    std::vector<bool> final_led(acts.size(), false);
    std::vector<std::optional<int>> final_anchor(acts.size());
    std::map<int64_t, size_t> end_act;  // final end tick -> activation
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        if (const std::optional<int64_t> d = act.deact_tick()) end_act[*d] = a;
        if (const std::optional<int64_t> t = act.deact_anchor_tick()) final_anchor[a] = chords.at(*t);
        std::set<int> read_chords;
        if (const std::optional<int> c = chords.at(act.timecode.ticks())) read_chords.insert(*c);
        if (final_anchor[a]) read_chords.insert(*final_anchor[a]);
        for (const Timed& t : timed)
            if (t.act == a) read_chords.insert(t.g.anchor_chord);
        for (int x : read_chords) {
            if (!valid(x)) {
                refusals.push_back("the end of the activation at " + tick_text(act.timecode.ticks()) +
                                   " is read after chord " + std::to_string(x) + ", which is not among the replay's " +
                                   std::to_string(n) + " chords, so that read is not planned");
                continue;
            }
            const int64_t tick = replay.chords[static_cast<size_t>(x)].tick;
            const std::optional<size_t> step = step_on(act, tick);
            if (!step) {
                refusals.push_back("the activation at " + tick_text(act.timecode.ticks()) +
                                   " has no SP-end step on chord " + std::to_string(x) +
                                   ", so the end read after it cannot be planned");
                continue;
            }
            const std::optional<TransferScale> scale = step_transfer_scale(act, *step, timing);
            if (!scale) {
                refusals.push_back("the activation at " + tick_text(act.timecode.ticks()) +
                                   " has no scale for its SP-end step " + std::to_string(*step) +
                                   " (step_transfer_scale gives none), so the end read after chord " +
                                   std::to_string(x) + " cannot be planned");
                continue;
            }
            const double stored = ms_of(act.sp_end_steps[*step].end_tick);
            // A led chord moves the end as its lead does; a plain press is
            // judged at its chord's own time, so it leaves the end as stored.
            const double shift =
                lead_of.count(x) > 0
                    ? end_shift_ms(way_of[x], moving_side(way_of[x], *scale), &timing, act.end_anchor_tick(*step),
                                   act.sp_end_steps[*step].end_tick, lead_of[x])
                    : 0.0;
            const double offset =
                lead_of.count(x) > 0 ? (anchor_goes_early(way_of[x]) ? -lead_of[x] : lead_of[x]) : 0.0;
            read_plan[{a, x}] = ReadPlan{stored, stored + shift, act.end_anchor_tick(*step),
                                         act.sp_end_steps[*step].end_tick, offset};
            chord_list[static_cast<size_t>(x)]["reads"].push_back(nlohmann::json{{"activation", a},
                                                                                {"step", *step},
                                                                                {"ratio", scale_json(*scale)},
                                                                                {"stored_end_ms", stored},
                                                                                {"planned_end_ms", stored + shift}});
        }
        // The final end moves with its anchor's lead, early or late, at the
        // last step's own scale. A plain-pressed anchor leaves it as stored:
        // the read carries how far that press really landed off its time.
        if (final_anchor[a] && lead_of.count(*final_anchor[a]) > 0 && !act.sp_end_steps.empty()) {
            const int x = *final_anchor[a];
            if (const std::optional<TransferScale> own =
                    step_transfer_scale(act, act.sp_end_steps.size() - 1, timing)) {
                const size_t last = act.sp_end_steps.size() - 1;
                final_shift[a] = end_shift_ms(way_of[x], moving_side(way_of[x], *own), &timing,
                                              act.end_anchor_tick(last), act.sp_end_steps[last].end_tick, lead_of[x]);
                final_led[a] = true;
            }
        }
    }

    // A press timed from activation `a`'s read after chord `x`, aimed at its
    // own end, the end of step `own_step` (stored at `own_stored_ms`, planned
    // at `own_ms`). With `moved` the press assumed the read as planned; without,
    // the read as stored, as the own end is. Unset when that read is not
    // planned, the own step has no scale, or the read does not move with
    // chord x's press (plan_conversion).
    auto end_link = [&](size_t a, int x, size_t own_step, double own_stored_ms, double own_ms,
                        bool moved) -> std::optional<EndLink> {
        const auto it = read_plan.find({a, x});
        if (it == read_plan.end()) return std::nullopt;
        if (!step_transfer_scale(*acts[a], own_step, timing)) return std::nullopt;
        const ReadPlan& r = it->second;
        const std::optional<TransferScale> c =
            plan_conversion(r.anchor_tick, r.end_tick, acts[a]->end_anchor_tick(own_step),
                            acts[a]->sp_end_steps[own_step].end_tick, moved ? r.offset_ms : 0.0, timing);
        if (!c) return std::nullopt;
        EndLink l;
        l.read_stored_end_ms = r.stored_ms;
        l.aim_end_ms = moved ? r.planned_ms : r.stored_ms;
        l.own_stored_end_ms = own_stored_ms;
        l.own_end_ms = own_ms;
        l.conversion = *c;
        read_range_around_plan(l, timing);
        return l;
    };
    // The final end's link, for a chord aimed at activation `a`'s final end.
    auto final_link = [&](size_t a) -> std::optional<EndLink> {
        const std::optional<int64_t> d = acts[a]->deact_tick();
        if (!final_anchor[a] || !d) return std::nullopt;
        const double stored = ms_of(*d);
        return end_link(a, *final_anchor[a], acts[a]->sp_end_steps.size() - 1, stored, stored + final_shift[a],
                        final_led[a]);
    };

    // ---- the presses, chord by chord
    // A press's aim is its judge target off its chord's time. Its band is
    // where it may be judged: its window for a press aimed at a point (the
    // kit agent takes the first pad read at or past the aim), or the band it
    // is aimed at the middle of (the same first read, which must be inside
    // it).
    struct Press {
        size_t chord = 0;
        std::vector<size_t> gems;
        double aim_ms = 0.0;
        Band band;
        bool banded = false;             // aimed at the middle of `band`
        size_t group = 0;                // its place among its chord's groups
        std::optional<size_t> follows;   // the group it goes down the frame after
        const char* rule = "plain";
        std::optional<size_t> act;       // timed_from_end
        std::optional<int> read_after;   // the chord whose read it is retimed from
        std::optional<EndLink> link;     // the two ends, for a press timed from an end
        nlohmann::json fallback;         // null: none
        bool checked = false;            // the far-press check reads it
        // Judged strictly after this time: the latest an earlier chord's
        // press on one of its pads may be judged (same_pad_floor).
        std::optional<double> judge_after_ms;
        // The range the far-press check asks about: the whole band when the
        // press may land anywhere in it, else its aim.
        double judged_from_ms(double chord_ms) const { return banded ? band.from_ms : chord_ms + aim_ms; }
        double judged_to_ms(double chord_ms) const { return banded ? band.to_ms : chord_ms + aim_ms; }
    };
    std::vector<Press> presses;
    // Every group of one chord shares its aim and band. A later group goes
    // down the frame after the group before it, so the game scores the gems
    // in the groups' order (SC-38 on docs/clone-hero/06-scoring.md): its row
    // names that group and carries no gap of its own.
    auto add_groups = [&](size_t i, const std::vector<std::vector<size_t>>& groups, double aim_ms,
                          std::optional<Band> band, bool checked, const char* rule,
                          std::optional<size_t> act = std::nullopt, std::optional<int> read_after = std::nullopt,
                          std::optional<EndLink> link = std::nullopt) {
        const ReplayChord& c = replay.chords[i];
        for (size_t g = 0; g < groups.size(); ++g) {
            Press p;
            p.chord = i;
            p.gems = groups[g];
            p.aim_ms = aim_ms;
            p.band = band ? *band : window_band(c.ms, sides[i]);
            p.banded = band.has_value();
            p.group = g;
            if (g > 0) p.follows = g - 1;
            p.rule = rule;
            p.act = act;
            p.read_after = read_after;
            p.link = link;
            p.checked = checked || g > 0;
            presses.push_back(std::move(p));
        }
    };
    // A press aimed at the middle of `band`, off the chord at `chord_ms`.
    auto middle_aim = [](const Band& band, double chord_ms) { return band_middle_ms(band) - chord_ms; };
    // The activating note goes first on an activation's chord (row P27:
    // Chord::activation_note names it).
    auto flagged = [&](size_t i) -> std::optional<size_t> {
        const ReplayChord& c = replay.chords[i];
        if (act_number.count(c.tick) == 0 || c.notes.empty()) return std::nullopt;
        const NoteColor top = song.sequence[i].chord.activation_note().colortype;
        for (size_t k = 0; k < c.notes.size(); ++k)
            if (c.notes[k].color == top) return k;
        return std::nullopt;
    };
    for (size_t i = 0; i < n; ++i) {
        if (refused.count(i) > 0) continue;  // its line is written already
        const ReplayChord& c = replay.chords[i];
        const int ci = static_cast<int>(i);
        // A skipped fill with no gem left to send gets no press (D354 item
        // 1); its chord row already says it is declined. A timed squeeze-out
        // is the one exception: it goes on to the squeeze branch, whose
        // refusals name why it is not pressed (the fill leaves out its late
        // gem), and a refused chord gets no press either.
        const bool nothing_to_send = declined.count(c.tick) > 0 && sent[i].empty();
        const bool timed_squeeze_out = [&] {
            const auto sq = squeeze_at.find(ci);
            if (sq == squeeze_at.end()) return false;
            const SPSqueeze& q = acts[sq->second.first]->sqinouts[sq->second.second];
            return q.kind == SqueezeKind::SqOut && !q.needs_no_timing();
        }();
        if (nothing_to_send && !timed_squeeze_out) continue;
        const double side = sides[i];
        const std::vector<std::vector<size_t>> groups = press_groups(mults[i], sent[i], flagged(i));
        const bool on_end = final_ends.count(c.tick) > 0;

        if (lead_of.count(ci) > 0) {
            if (squeeze_at.count(ci) > 0 || on_end) {
                refuse_chord(i, "chord " + std::to_string(ci) +
                                    " leads a squeeze and is also a squeeze or an end; no rule times both");
                continue;
            }
            const double l = lead_of[ci];
            add_groups(i, groups, anchor_goes_early(way_of[ci]) ? -l : l, std::nullopt, true, "anchor");
            continue;
        }

        if (squeeze_at.count(ci) > 0) {
            const auto [a, k] = squeeze_at[ci];
            const auto it = timed_of.find({a, k});
            if (acts[a]->sqinouts[k].needs_no_timing()) {
                add_groups(i, groups, 0.0, std::nullopt, false, "needs_no_timing");
                continue;
            }
            if (it == timed_of.end() || !timed[it->second].split) {
                // A line above says why: no stored ratio, or no lead for its
                // anchor.
                refuse_chord(i, "chord " + std::to_string(ci) +
                                    " is a squeeze the schedule could not split, so it is not pressed");
                continue;
            }
            const Timed& t = timed[it->second];
            const SqueezeSplit& s = *t.split;
            const int anchor = t.g.anchor_chord;
            const std::optional<EndLink> link = end_link(a, anchor, t.own_step, t.g.end_ms, s.aim_end_ms, true);
            if (!link) {
                refuse_chord(i, "chord " + std::to_string(ci) + " is a squeeze timed from the end read after chord " +
                                    std::to_string(anchor) + ", and that read is not planned, so it is not pressed");
                continue;
            }
            // Each threshold is worked out on the own end; the file writes
            // it in read terms, where the player compares it (design point 4).
            // The squeeze's kind picks the scoring rule here: a squeeze-out's
            // late gems are the ones the rules pay outside (sqout_late_notes).
            if (acts[a]->sqinouts[k].kind == SqueezeKind::SqOut) {
                // The late gems are the ones the rules pay outside, by their
                // place in Chord::note_list(true), the order of
                // ReplayChord::notes.
                const std::vector<size_t> late_gems =
                    sqout_late_notes(song.sequence[i].chord, rules.sqout_rule);
                // A squeeze-out that is also a skipped fill sends only its
                // kept gems (kept_gems). When the gem the fill leaves out is
                // a late one, no press both skips the fill and pays the gem
                // outside.
                const bool late_left_out = std::any_of(late_gems.begin(), late_gems.end(), [&](size_t g) {
                    return std::find(sent[i].begin(), sent[i].end(), g) == sent[i].end();
                });
                if (late_left_out) {
                    refuse_chord(i, "chord " + std::to_string(ci) +
                                        " is a squeeze-out and a skipped fill, and its late gem is the "
                                        "activation note the fill leaves out, so no press both skips the fill "
                                        "and pays that gem outside Star Power");
                    continue;
                }
                const std::optional<std::vector<std::vector<size_t>>> inside =
                    squeeze_out_inside_groups(ci, mults[i], sent[i], late_gems, refusals);
                if (!inside) {
                    refused.insert(i);  // squeeze_out_inside_groups wrote the line
                    continue;
                }
                // The inside groups are judged by the end, aimed at the
                // middle of their band from the window's front edge to it.
                const Band inside_band = end_band(c.ms, side, s.aim_end_ms);
                if (!inside->empty())
                    add_groups(i, *inside, middle_aim(inside_band, c.ms), inside_band, true, "squeeze_out_inside",
                               a, anchor, link);
                Press late;
                late.chord = i;
                late.gems = late_gems;
                late.aim_ms = s.squeeze_aim_ms;
                late.band = s.squeeze_band;
                late.banded = true;
                late.group = inside->size();
                late.rule = "squeeze_out_late";
                late.act = a;
                late.read_after = anchor;
                late.link = link;
                late.checked = true;
                // Once the own end reaches the window's back edge the late
                // gem's band is empty, so it is paid inside and the row says
                // retimed=inside. It joins the last inside group; with none,
                // it takes an end-band of its own, from the window's front
                // edge to its own end.
                late.fallback = nlohmann::json{
                    {"if_end_after_ms", read_at_own_ms(*link, sqout_fallback_after_ms(c.ms, side))},
                    {"retimed", "inside"}};
                if (inside->empty()) {
                    late.fallback["action"] = "end_band";
                    late.fallback["band"] = band_json(inside_band);
                    late.fallback["aim_ms"] = middle_aim(inside_band, c.ms);
                } else {
                    late.fallback["action"] = "join_group";
                    late.fallback["join_gems"] = inside->back();
                }
                presses.push_back(std::move(late));
            } else {
                const size_t first = presses.size();
                add_groups(i, press_groups(mults[i], sent[i], std::nullopt), s.squeeze_aim_ms, s.squeeze_band,
                           true, "squeeze_in", a, anchor, link);
                // Once the own end is before the window's front edge the
                // band is empty, so the chord is pressed plain at its own
                // time, where it scores and the combo holds.
                for (size_t p = first; p < presses.size(); ++p)
                    presses[p].fallback = nlohmann::json{
                        {"if_end_before_ms", read_at_own_ms(*link, sqin_fallback_before_ms(c.ms, side))},
                        {"action", "plain"},
                        {"aim_ms", 0.0},
                        {"retimed", "plain"}};
            }
            continue;
        }

        // A chord on a final end (when its activation does not squeeze out)
        // is judged by that end, as its anchor's lead moved it.
        if (on_end && acts[end_act[c.tick]]->sqout_tick == std::nullopt) {
            const size_t a = end_act[c.tick];
            if (const std::optional<EndLink> link = final_link(a)) {
                const Band band = end_band(c.ms, side, ms_of(c.tick) + final_shift[a]);
                add_groups(i, groups, middle_aim(band, c.ms), band, true, "sp_end", a, *final_anchor[a], link);
                continue;
            }
        }

        // A chord paid inside, before an end a lead moved earlier, is judged
        // by that end when its own time is after it: SP-29 would pay a hit at
        // its own time without Star Power.
        bool placed = false;
        for (const ReplayPayment& pay : c.paid_by) {
            const auto an = act_number.find(pay.act_tick);
            if (an == act_number.end()) continue;
            const size_t a = an->second;
            if (final_shift[a] >= 0.0 || !final_anchor[a]) continue;
            if (chords.at(pay.act_tick) == std::optional<int>(ci)) continue;
            const std::optional<int64_t> d = acts[a]->deact_tick();
            if (!d) continue;
            const double moved_end = ms_of(*d) + final_shift[a];
            if (core::paid_by_sp_walk(offset_from_sp_end(c.ms, moved_end))) continue;
            const std::optional<EndLink> link = final_link(a);
            if (!link) continue;
            const Band band = end_band(c.ms, side, moved_end);
            add_groups(i, groups, middle_aim(band, c.ms), band, true, "inside_moved_end", a, *final_anchor[a], link);
            placed = true;
            break;
        }
        if (!placed) add_groups(i, groups, 0.0, std::nullopt, false, "plain");
    }

    // ---- rooms, windows, bands and the far-press check
    std::stable_sort(presses.begin(), presses.end(), [&](const Press& x, const Press& y) {
        return replay.chords[x.chord].ms + x.aim_ms < replay.chords[y.chord].ms + y.aim_ms;
    });
    // ---- same-pad order (TM-50). The game gives a press inside the windows
    // of two unhit notes on one pad to the earlier note, so on one pad the
    // notes are hit in chart order. A press timed from an end read may have a
    // band that starts before an earlier chord's press on one of its pads is
    // judged: when the band has room after that press, the press is judged
    // strictly after it (judge_after_ms) and aims at the floored band's
    // middle. When it has none, and when an anchor led early lands in an
    // earlier same-pad chord's window before that chord is judged, every
    // earlier chord on its pads that would still be unhit moves early, in
    // chart order (move_in_order). A chord whose time changes Star Power
    // itself does not move (early_move_refusal): it stays put inside the run,
    // which is placed around it, and a run that does not fit refuses the
    // later chord, saying why. Once a chord's own time is settled, a press of
    // it judged after that time, such as an anchor led late, moves the later
    // same-pad chords it would take late, in chart order (move_later_in_order).
    auto fill_sends = [&] {
        for (PadChord& pc : pad_chords) pc.sends.clear();
        for (const Press& p : presses) {
            if (refused.count(p.chord) > 0) continue;
            const double ms = replay.chords[p.chord].ms;
            for (size_t g : p.gems)
                pad_chords[p.chord].sends.push_back(
                    {pad_chords[p.chord].chart_pads[g], p.judged_from_ms(ms), p.judged_to_ms(ms)});
        }
    };
    std::set<int> read_after_chords;
    for (const auto& [key, plan] : read_plan) read_after_chords.insert(key.second);
    // The chords an SP-end step's end moves with (Activation::end_anchor_tick).
    std::set<size_t> end_movers;
    for (const Activation* act : acts)
        for (size_t s = 0; s < act->sp_end_steps.size(); ++s)
            if (const std::optional<int> x = chords.at(act->end_anchor_tick(s)); x && valid(*x))
                end_movers.insert(static_cast<size_t>(*x));
    std::map<size_t, std::vector<size_t>> presses_of;  // chord -> its presses
    for (size_t k = 0; k < presses.size(); ++k) presses_of[presses[k].chord].push_back(k);
    // The time chord `j`'s presses are judged at now (every group of a chord
    // shares its aim).
    auto judged_ms = [&](size_t j) { return replay.chords[j].ms + presses[presses_of.at(j).front()].aim_ms; };
    auto pads_of = [&](size_t j) {
        std::vector<Pad> pads;
        for (size_t k : presses_of.at(j))
            for (size_t g : presses[k].gems) pads.push_back(pad_chords[j].chart_pads[g]);
        return pads;
    };
    // Each activation as the presses play it: from its chord's press to the
    // one time its Star Power ends (Activation::deact_tick, SP-27 and SP-28 on
    // docs/clone-hero/05-star-power.md), moved as its anchor's lead moves that
    // time (SP-39), priced with the squeezed-out chord and forced points the
    // replay used for its window. A squeezed-out chord is pressed late so it
    // lands after that time; it never moves the end. An activation with no end
    // has a refusal line already.
    std::vector<SpSpan> spans;
    for (size_t a = 0; a < acts.size(); ++a) {
        const std::optional<int64_t> end = acts[a]->deact_tick();
        if (!end) continue;
        const int64_t act_tick = acts[a]->timecode.ticks();
        double start = ms_of(act_tick);
        if (const std::optional<int> x = chords.at(act_tick); x && presses_of.count(static_cast<size_t>(*x)) > 0)
            start = judged_ms(static_cast<size_t>(*x));
        SpSpan span{a, act_tick, start, ms_of(*end) + final_shift[a], final_shift[a]};
        const auto w = std::find_if(replay.windows.begin(), replay.windows.end(),
                                    [&](const ReplayWindowPrice& x) { return x.act_tick == act_tick; });
        if (w != replay.windows.end()) {
            span.squeezed_out_chord_tick = w->sqout_tick;
            span.forced = w->forced;
        }
        spans.push_back(std::move(span));
    }
    if (spans_out) *spans_out = spans;
    auto changes_side = [&](double planned, double judge) {
        return std::any_of(spans.begin(), spans.end(), [&](const SpSpan& s) {
            return judged_inside(s, planned) != judged_inside(s, judge);
        });
    };
    auto facts_of = [&](size_t j) {
        EarlyMoveFacts f;
        const ReplayChord& e = replay.chords[j];
        f.chord = e.index;
        const auto it = presses_of.find(j);
        f.pressed = it != presses_of.end() && refused.count(j) == 0;
        if (f.pressed)
            for (size_t q : it->second)
                if (std::string(presses[q].rule) != "plain") {
                    f.rule = presses[q].rule;
                    break;
                }
        f.activates = act_number.count(e.tick) > 0;
        f.end_read = read_after_chords.count(static_cast<int>(j)) > 0;
        f.on_end = final_ends.count(e.tick) > 0;
        f.moves_end = end_movers.count(j) > 0;
        return f;
    };
    // Chord `j` judged at `t`: every press of it aims there, and the check
    // sees its pads sent at that time.
    auto place_chord = [&](size_t j, double t) {
        pad_chords[j].sends.clear();
        for (size_t q : presses_of.at(j)) {
            presses[q].aim_ms = t - replay.chords[j].ms;
            presses[q].checked = true;  // it now may meet its own earlier chords
            for (size_t g : presses[q].gems) pad_chords[j].sends.push_back({pad_chords[j].chart_pads[g], t, t});
        }
    };
    // Every chord a run has moved, and the time it is judged at once moved.
    std::map<size_t, double> moved_to;
    // The earliest and latest chord `j`'s presses may be judged.
    auto judge_range = [&](size_t j) {
        const double ms = replay.chords[j].ms;
        double from = std::numeric_limits<double>::infinity();
        double to = -std::numeric_limits<double>::infinity();
        for (size_t q : presses_of.at(j)) {
            from = std::min(from, presses[q].judged_from_ms(ms));
            to = std::max(to, presses[q].judged_to_ms(ms));
        }
        return std::pair<double, double>{from, to};
    };
    // A press timed from an end read, whose band its own pass below floors
    // after the earlier same-pad presses.
    auto floors_own_band = [&](size_t j) {
        const std::vector<size_t>& qs = presses_of.at(j);
        return std::any_of(qs.begin(), qs.end(), [&](size_t q) { return presses[q].banded && presses[q].link; });
    };
    // What a run saves of each chord it moves, so a refused run puts every
    // chord back where it was.
    struct Saved {
        size_t chord;
        double judged_ms;  // before this run
        std::vector<std::pair<double, bool>> presses;  // each press's aim and checked
        std::vector<PadSend> sends;
    };
    auto save = [&](size_t j) {
        Saved s{j, judged_ms(j), {}, pad_chords[j].sends};
        for (size_t q : presses_of.at(j)) s.presses.push_back({presses[q].aim_ms, presses[q].checked});
        return s;
    };
    auto undo = [&](const std::vector<Saved>& saved) {
        for (auto s = saved.rbegin(); s != saved.rend(); ++s) {
            const std::vector<size_t>& qs = presses_of.at(s->chord);
            for (size_t k = 0; k < qs.size(); ++k) {
                presses[qs[k]].aim_ms = s->presses[k].first;
                presses[qs[k]].checked = s->presses[k].second;
            }
            pad_chords[s->chord].sends = s->sends;
        }
    };
    auto names_of = [&](const std::vector<size_t>& list) {
        std::string out;
        for (size_t m : list) out += (out.empty() ? "" : ", ") + std::to_string(replay.chords[m].index);
        return out;
    };
    // A moved run's chords whose move takes a Star Power phrase's last note
    // across an activation's start or end: the reason the first one may not
    // move, or unset.
    auto phrase_refusal = [&](size_t m, double t, bool late) {
        EarlyMoveFacts f = facts_of(m);
        f.late = late;
        f.phrase_changes_side = replay.chords[m].is_sp_phrase_end && changes_side(replay.chords[m].ms, t);
        return early_move_refusal(f);
    };
    // Moves the earlier chords a press of chord `i` needs hit before it,
    // starting with `first`, so each is judged strictly after the one before
    // it in chart order and the last by `to_ms`, the latest that press may be
    // judged. A moved chord's own earlier same-pad chords that would still be
    // unhit join the run, and so do the ones `target_blocker` still names for
    // the press itself, as far back as needed. A chord whose time changes
    // Star Power itself (early_move_refusal) stays put inside the run, and the
    // chords around it are placed before and after it (span_judge_times).
    // Unset when the run is placed; else the line that refuses chord `i`,
    // starting with `need`, and every chord is back where it was.
    auto move_in_order = [&](size_t i, double to_ms, size_t first,
                             const std::function<std::optional<size_t>()>& target_blocker,
                             const std::string& need) -> std::optional<std::string> {
        std::vector<Saved> saved;
        std::vector<size_t> members;  // chart places, in chart order
        std::map<size_t, std::string> kept;  // members that stay put, and why
        auto refuse = [&](const std::string& why) -> std::optional<std::string> {
            undo(saved);
            return need + "; " + why;
        };
        std::optional<size_t> next = first;
        for (size_t tries = 0; next; ++tries) {
            const size_t j = *next;
            next.reset();
            if (tries > i || std::find(members.begin(), members.end(), j) != members.end())
                return refuse("chord " + std::to_string(replay.chords[j].index) +
                              " still lies in its way after the earlier chords " + names_of(members) + " moved");
            const EarlyMoveFacts fj = facts_of(j);
            if (!fj.pressed) return refuse(*early_move_refusal(fj));
            if (std::optional<std::string> why = early_move_refusal(fj))
                kept[j] = *why;
            else
                saved.push_back(save(j));
            members.insert(std::upper_bound(members.begin(), members.end(), j), j);
            std::vector<SpanSlot> span;
            for (size_t m : members) {
                if (kept.count(m) > 0) {
                    const auto [from, to] = judge_range(m);
                    span.push_back(SpanSlot{from, to, true});
                    continue;
                }
                const auto was = std::find_if(saved.begin(), saved.end(), [&](const Saved& x) { return x.chord == m; });
                span.push_back(SpanSlot{first_judge_ms(replay.chords[m].ms, sides[m]),
                                        std::min(last_judge_ms(replay.chords[m].ms, sides[m]), was->judged_ms),
                                        false});
            }
            const std::optional<std::vector<double>> times = span_judge_times(span, to_ms);
            if (!times) {
                std::string around;
                for (const auto& [m, why] : kept)
                    around += "; chord " + std::to_string(replay.chords[m].index) + " stays put, judged from " +
                              std::to_string(judge_range(m).first) + " to " + std::to_string(judge_range(m).second) +
                              " ms, because " + why;
                return refuse("the earlier chords " + names_of(members) + " on its pads cannot all be judged before " +
                              std::to_string(to_ms) + " ms in chart order, each inside its own window, no later "
                              "than it is judged now, and strictly after the one before it" + around);
            }
            for (size_t k = 0; k < members.size(); ++k)
                if (kept.count(members[k]) == 0) place_chord(members[k], (*times)[k]);
            for (size_t k = 0; k < members.size(); ++k)
                if (kept.count(members[k]) == 0)
                    if (std::optional<std::string> why = phrase_refusal(members[k], (*times)[k], false))
                        return refuse(*why);
            // A moved chord now lands earlier, maybe inside the window of an
            // earlier chord on one of its pads that is still unhit then.
            for (size_t k = members.size(); k-- > 0 && !next;) {
                const size_t m = members[k];
                if (kept.count(m) > 0) continue;
                const double t = (*times)[k];
                const std::vector<Pad> pads = pads_of(m);
                const std::optional<std::string> r = far_press_refusal(pad_chords, m, t, t, pads);
                if (!r) continue;
                const std::optional<SamePadFloor> b = same_pad_floor(pad_chords, m, Band{t, t, false}, pads);
                if (!b) return refuse(*r);
                next = b->place;
            }
            if (!next) next = target_blocker();
        }
        for (size_t m : members)
            if (kept.count(m) == 0) moved_to[m] = judged_ms(m);
        return std::nullopt;
    };
    // A chord refused by a run, and the line that says why.
    struct RunRefusal {
        size_t chord = 0;
        std::string line;
    };
    // Moves the later chords a press of chord `i` judged after its own time
    // would take: on one pad the game gives a press to the earliest unhit
    // note whose window holds it (TM-50), so a later same-pad chord pressed
    // no later than chord `i` is judged would hit chord `i`'s note instead.
    // Each such chord moves late, in chart order, strictly after chord `i`'s
    // latest judge time and the one before it, inside its own window; a moved
    // chord's other gems move with it, and the later chords it would take in
    // turn join the run, as far forward as needed. A later chord on its pads
    // that another rule times (early_move_refusal names why) stays put in the
    // span, and the run is placed around it (span_judge_times). The run ends
    // before the next later press on its pads: for a press timed from an end
    // read, before its band's end, since its own pass floors that band after
    // the run; for any other, before the earliest it may be judged. When that
    // next press is a plain one, it joins the run while that gives the run's
    // presses more room, the measure chain_judge_times already makes as large
    // as it can; with no later press in reach, the run ends inside its last
    // chord's window. Unset when nothing needs to move or the run is placed;
    // else the chord that cannot be placed and why, and every chord is back
    // where it was.
    auto move_later_in_order = [&](size_t i) -> std::optional<RunRefusal> {
        const std::pair<double, double> own = judge_range(i);
        const double i_from = own.first;
        const double i_to = own.second;
        if (!(i_to > replay.chords[i].ms)) return std::nullopt;
        const double widest_side = window_side_ms(std::nullopt, std::nullopt);
        const std::string late_press = "chord " + std::to_string(replay.chords[i].index) +
                                       "'s press may be judged as late as " + std::to_string(i_to) +
                                       " ms, after its own time, and the game gives a later same-pad press "
                                       "judged no later than that to its note";
        std::vector<Saved> saved;
        std::vector<size_t> members;  // chart places, in chart order
        auto in_run = [&](size_t j) { return j == i || std::find(members.begin(), members.end(), j) != members.end(); };
        auto stays_put = [&](size_t j) {
            EarlyMoveFacts f = facts_of(j);
            f.late = true;
            return early_move_refusal(f);
        };
        // The later chords, past chord `i`, on the pads of chord `i` and of
        // `run`, that the schedule presses.
        auto later_on_pads = [&](const std::vector<size_t>& run, double reach, const std::function<void(size_t)>& visit) {
            std::vector<Pad> run_pads = pads_of(i);
            for (size_t m : run)
                for (const Pad& p : pads_of(m)) run_pads.push_back(p);
            for (size_t j = i + 1; j < n && replay.chords[j].ms - widest_side <= reach; ++j) {
                if (refused.count(j) > 0 || presses_of.count(j) == 0) continue;
                const std::vector<Pad> pads = pads_of(j);
                if (std::any_of(pads.begin(), pads.end(), [&](const Pad& p) {
                        return has_pad(run_pads, p);
                    }))
                    visit(j);
            }
        };
        auto cap_of = [&](const std::vector<size_t>& run) {
            double cap = i_to;
            for (size_t m : run) cap = std::max(cap, last_judge_ms(replay.chords[m].ms, sides[m]));
            return cap;
        };
        // The span for `run`: chord `i` kept, then each moved chord and each
        // later chord on its pads that stays put, up to its last chord, in
        // chart order.
        struct Span {
            std::vector<size_t> chords;
            std::vector<SpanSlot> slots;
        };
        auto span_of = [&](const std::vector<size_t>& run) {
            Span s;
            s.chords.push_back(i);
            s.slots.push_back(SpanSlot{i_from, i_to, true});
            const size_t last = run.empty() ? i : run.back();
            later_on_pads(run, cap_of(run), [&](size_t j) {
                if (j > last) return;
                const bool moved = std::find(run.begin(), run.end(), j) != run.end();
                if (!moved && !stays_put(j)) return;
                s.chords.push_back(j);
                if (moved) {
                    s.slots.push_back(SpanSlot{first_judge_ms(replay.chords[j].ms, sides[j]),
                                               last_judge_ms(replay.chords[j].ms, sides[j]), false});
                } else {
                    const std::pair<double, double> r = judge_range(j);
                    s.slots.push_back(SpanSlot{r.first, r.second, true});
                }
            });
            return s;
        };
        // The next later press after `run`'s last chord, and the time the run
        // ends before; unset chord when none is in reach.
        struct Next {
            std::optional<size_t> chord;
            double before_ms = 0.0;
        };
        auto next_of = [&](const std::vector<size_t>& run) {
            Next out{std::nullopt, cap_of(run)};
            const size_t last = run.empty() ? i : run.back();
            later_on_pads(run, out.before_ms, [&](size_t j) {
                if (j <= last || out.chord) return;
                const std::pair<double, double> r = judge_range(j);
                out.chord = j;
                out.before_ms = stays_put(j) && floors_own_band(j) ? r.second : r.first;
            });
            return out;
        };
        // The smallest room a placement leaves: from each press to the next,
        // the earliest a kept one may be judged, and from the last to the
        // end, and each moved press's room inside its own slot, the room
        // chain_judge_times makes as large as it can.
        auto room_of = [](const Span& s, const std::vector<double>& t, double before_ms) {
            double room = before_ms - t.back();
            for (size_t k = 1; k < t.size(); ++k) {
                room = std::min(room, (s.slots[k].kept ? s.slots[k].from_ms : t[k]) - t[k - 1]);
                if (!s.slots[k].kept)
                    room = std::min({room, t[k] - s.slots[k].from_ms, s.slots[k].to_ms - t[k]});
            }
            return room;
        };
        // The chords the run as placed must take in: each later one a run
        // chord would take, and each earlier one past chord `i` whose window a
        // moved chord now lands in before that chord is judged.
        auto taken_by_run = [&] {
            std::vector<size_t> taken;
            auto take = [&](size_t j) {
                if (std::find(taken.begin(), taken.end(), j) == taken.end()) taken.push_back(j);
            };
            later_on_pads(members, cap_of(members), [&](size_t j) {
                if (in_run(j) || stays_put(j)) return;
                const std::pair<double, double> r = judge_range(j);
                const std::optional<SamePadFloor> f =
                    same_pad_floor(pad_chords, j, Band{r.first, r.second, false}, pads_of(j));
                if (f && in_run(f->place)) take(j);
            });
            for (size_t m : members) {
                const double t = judged_ms(m);
                const std::vector<Pad> pads = pads_of(m);
                if (!far_press_refusal(pad_chords, m, t, t, pads)) continue;
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, m, Band{t, t, false}, pads);
                if (f && f->place > i && !in_run(f->place) && !stays_put(f->place)) take(f->place);
            }
            return taken;
        };
        auto join = [&](size_t j) {
            saved.push_back(save(j));
            members.insert(std::upper_bound(members.begin(), members.end(), j), j);
        };
        for (size_t tries = 0; tries <= n; ++tries) {
            if (members.empty()) {
                const std::vector<size_t> taken = taken_by_run();
                if (taken.empty()) return std::nullopt;
                for (size_t j : taken) join(j);
                continue;
            }
            const Span span = span_of(members);
            const Next next = next_of(members);
            const std::optional<std::vector<double>> times = span_judge_times(span.slots, next.before_ms);
            // A plain next press joins when the run gets more room with it.
            if (next.chord && !stays_put(*next.chord)) {
                std::vector<size_t> grown = members;
                grown.insert(std::upper_bound(grown.begin(), grown.end(), *next.chord), *next.chord);
                const Span wider = span_of(grown);
                const Next after = next_of(grown);
                const std::optional<std::vector<double>> t = span_judge_times(wider.slots, after.before_ms);
                if (t && (!times || room_of(wider, *t, after.before_ms) > room_of(span, *times, next.before_ms))) {
                    join(*next.chord);
                    continue;
                }
            }
            if (!times) {
                undo(saved);
                for (size_t k = 1; k < span.chords.size(); ++k)
                    if (span.slots[k].kept)
                        return RunRefusal{span.chords[k],
                                          late_press + ", so the later chords " + names_of(members) +
                                              " on its pads move late, and they cannot all be judged after it in "
                                              "chart order, each inside its own window and strictly after the one "
                                              "before it, around chord " + std::to_string(replay.chords[span.chords[k]].index) +
                                              ", which stays put: " + *stays_put(span.chords[k])};
                if (next.chord && stays_put(*next.chord))
                    return RunRefusal{*next.chord,
                                      late_press + ", so the later chords " + names_of(members) +
                                          " on its pads move late, and they cannot all be judged after it and "
                                          "before " + std::to_string(next.before_ms) + " ms, when chord " +
                                          std::to_string(replay.chords[*next.chord].index) +
                                          "'s press must follow them, in chart order, each inside its own window "
                                          "and strictly after the one before it; " + *stays_put(*next.chord)};
                // The first chord whose window closes by then cannot be
                // judged after it at all; else the run is too dense, and its
                // last chord is the one left without room.
                size_t worst = members.back();
                for (size_t m : members)
                    if (last_judge_ms(replay.chords[m].ms, sides[m]) <= i_to) {
                        worst = m;
                        break;
                    }
                return RunRefusal{worst, late_press + ", so the later chords " + names_of(members) +
                                             " on its pads move late, and they cannot all be judged after it in "
                                             "chart order, each inside its own window and strictly after the one "
                                             "before it: chord " + std::to_string(replay.chords[worst].index) +
                                             " is left without room"};
            }
            for (size_t k = 1; k < span.chords.size(); ++k)
                if (!span.slots[k].kept) place_chord(span.chords[k], (*times)[k]);
            for (size_t k = 1; k < span.chords.size(); ++k)
                if (!span.slots[k].kept)
                    if (std::optional<std::string> why = phrase_refusal(span.chords[k], (*times)[k], true)) {
                        undo(saved);
                        return RunRefusal{span.chords[k], late_press + "; " + *why};
                    }
            // Placed, the run may now take later chords it did not before.
            const std::vector<size_t> taken = taken_by_run();
            if (taken.empty()) {
                for (size_t m : members) moved_to[m] = judged_ms(m);
                return std::nullopt;
            }
            for (size_t j : taken) join(j);
        }
        undo(saved);
        return RunRefusal{members.back(), late_press + ", and the later chords " + names_of(members) +
                                              " it takes keep taking more"};
    };
    fill_sends();
    for (const auto& entry : presses_of) {
        // Named, not bound, so the lambdas below may capture it (C++17).
        const size_t i = entry.first;
        const std::vector<size_t>& ks = entry.second;
        if (refused.count(i) > 0) continue;
        const ReplayChord& c = replay.chords[i];
        const std::vector<Pad> pads = pads_of(i);
        // One floor for the whole chord, the latest any of its timed presses
        // must wait for, so every group of it, and a late gem that joins one,
        // waits the same.
        std::optional<double> floor;
        std::optional<std::string> refusal;
        bool banded = false;
        for (size_t k : ks) {
            if (!presses[k].banded || !presses[k].link) continue;
            banded = true;
            const Band band = presses[k].band;
            // The earlier chord the band ends before, while it is unhit.
            auto blocker = [&]() -> std::optional<size_t> {
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, band, pads);
                if (f && band_empty(floored_band(band, f->after_ms))) return f->place;
                return std::nullopt;
            };
            if (const std::optional<size_t> b = blocker()) {
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, band, pads);
                refusal = move_in_order(
                    i, band.to_ms, *b, blocker,
                    "chord " + std::to_string(c.index) + "'s band, from " + std::to_string(band.from_ms) + " to " +
                        std::to_string(band.to_ms) + " ms, ends before the earlier chord " +
                        std::to_string(replay.chords[*b].index) + "'s press on the same pad may be judged (" +
                        std::to_string(f->after_ms) +
                        " ms), and the game gives a press inside both windows to the earlier note");
                if (refusal) break;
            }
            if (const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, band, pads))
                floor = std::max(floor.value_or(f->after_ms), f->after_ms);
        }
        // A press aimed at a point the check reads, such as an anchor led
        // early, that lands inside an earlier same-pad chord's window before
        // that chord's press may be judged.
        const bool point = !banded && std::any_of(ks.begin(), ks.end(), [&](size_t k) { return presses[k].checked; });
        if (!refusal && point) {
            const double t = judged_ms(i);
            auto blocker = [&]() -> std::optional<size_t> {
                if (!far_press_refusal(pad_chords, i, t, t, pads)) return std::nullopt;
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, Band{t, t, false}, pads);
                if (!f) return std::nullopt;  // the far-press check below refuses it, saying why
                return f->place;
            };
            if (const std::optional<size_t> b = blocker()) {
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, Band{t, t, false}, pads);
                refusal = move_in_order(
                    i, t, *b, blocker,
                    "a press of chord " + std::to_string(c.index) + " judged at " + std::to_string(t) +
                        " ms lands inside the window of the earlier chord " +
                        std::to_string(replay.chords[*b].index) + " on the same pad, whose press may be judged " +
                        "as late as " + std::to_string(f->after_ms) +
                        " ms, and the game gives a press inside both windows to the earlier note");
            }
        }
        if (refusal) {
            refuse_chord(i, std::move(*refusal));
            fill_sends();
            continue;
        }
        if (floor) {
            for (size_t k : ks) {
                Press& p = presses[k];
                if (!p.banded || !p.link) continue;
                if (band_empty(floored_band(p.band, *floor))) {
                    refusal = "chord " + std::to_string(c.index) + " must be judged after " +
                              std::to_string(*floor) +
                              " ms, when an earlier chord's press on the same pad may be judged, but one of its "
                              "groups' band ends at " + std::to_string(p.band.to_ms) + " ms";
                    break;
                }
            }
            if (refusal) {
                refuse_chord(i, std::move(*refusal));
                fill_sends();
                continue;
            }
            for (size_t k : ks) {
                Press& p = presses[k];
                if (!p.banded || !p.link) continue;
                p.band = floored_band(p.band, *floor);
                p.aim_ms = middle_aim(p.band, c.ms);
                p.judge_after_ms = *floor;
            }
            fill_sends();
        }
        // With its own time settled, a press judged after it moves the later
        // same-pad chords it would take. Each refusal drops one later chord,
        // so this runs at most once per chord, plus one.
        while (std::optional<RunRefusal> r = move_later_in_order(i)) {
            refuse_chord(r->chord, std::move(r->line));
            fill_sends();
        }
    }
    std::stable_sort(presses.begin(), presses.end(), [&](const Press& x, const Press& y) {
        return replay.chords[x.chord].ms + x.aim_ms < replay.chords[y.chord].ms + y.aim_ms;
    });

    // A press with no room is not written: its chord is refused, naming the
    // stretch and why it is empty (the user's answer to Stop ST1, PF3 of
    // docs/superpowers/plans/2026-11-26-probe-miss-fixes.md). A banded press's
    // stretch is its band; any other press's is its chord's window, and its
    // room there is press_room_ms, the row's room_ms.
    for (const Press& p : presses) {
        if (refused.count(p.chord) > 0) continue;
        const ReplayChord& c = replay.chords[p.chord];
        const double side = sides[p.chord];
        const std::string who = "chord " + std::to_string(c.index) + "'s " + p.rule + " press";
        if (p.banded && (band_empty(p.band) || !(p.band.to_ms > p.band.from_ms))) {
            refuse_chord(p.chord, who + " has no room: its band runs from " + std::to_string(p.band.from_ms) +
                                      " to " + std::to_string(p.band.to_ms) + " ms, " +
                                      (band_empty(p.band) ? "so it holds no judge time" : "a single judge time") +
                                      ", so no aim is clear of both its edges");
            continue;
        }
        if (!(press_room_ms(p.aim_ms, side) > 0.0))
            refuse_chord(p.chord, who + " has no room: it is aimed at " + std::to_string(c.ms + p.aim_ms) +
                                      " ms, and its window runs from " + std::to_string(first_judge_ms(c.ms, side)) +
                                      " to " + std::to_string(last_judge_ms(c.ms, side)) +
                                      " ms, so the aim is on or past the window's edge");
    }

    // A refused press drops its whole chord, and a dropped chord no longer
    // hits its own notes, which can leave a later press inside an unhit
    // window. So the check runs again on what is left until it refuses
    // nothing more: each pass that refuses drops at least one chord, so it
    // runs at most once per chord, plus one.
    // A press timed from the end read after a chord, such as a squeeze timed
    // from its anchor's lead, loses that timing when the chord is refused:
    // the chord is not pressed, so the read it was planned on never happens.
    // Its own chord is refused with it, in the same passes.
    for (bool more = true; more;) {
        more = false;
        for (const Press& p : presses) {
            if (refused.count(p.chord) > 0 || !p.read_after) continue;
            if (*p.read_after < 0 || refused.count(static_cast<size_t>(*p.read_after)) == 0) continue;
            refuse_chord(p.chord, "chord " + std::to_string(replay.chords[p.chord].index) + "'s " + p.rule +
                                      " press is timed from the end read after chord " +
                                      std::to_string(*p.read_after) +
                                      ", and that chord is refused, so it is not pressed");
            more = true;
        }
        for (PadChord& pc : pad_chords) pc.sends.clear();
        for (const Press& p : presses) {
            if (refused.count(p.chord) > 0) continue;
            const double ms = replay.chords[p.chord].ms;
            for (size_t g : p.gems)
                pad_chords[p.chord].sends.push_back(
                    {pad_chords[p.chord].chart_pads[g], p.judged_from_ms(ms), p.judged_to_ms(ms)});
        }
        // A press the check does not read in full, such as a plain press at
        // its own time, is still checked against the earlier presses: one
        // judged late would take it (TM-50).
        for (const Press& p : presses) {
            if (p.gems.empty() || refused.count(p.chord) > 0) continue;
            std::vector<Pad> pads;
            for (size_t g : p.gems) pads.push_back(pad_chords[p.chord].chart_pads[g]);
            const double ms = replay.chords[p.chord].ms;
            if (std::optional<std::string> r =
                    far_press_refusal(pad_chords, p.chord, p.judged_from_ms(ms), p.judged_to_ms(ms), pads,
                                      p.judge_after_ms, !p.checked)) {
                refuse_chord(p.chord, std::move(*r));
                more = true;
            }
        }
    }
    nlohmann::json press_list = nlohmann::json::array();
    for (const Press& p : presses) {
        if (refused.count(p.chord) > 0) continue;  // a refused far press is never written
        const ReplayChord& c = replay.chords[p.chord];
        const double side = sides[p.chord];
        nlohmann::json row{{"chord", c.index},
                           {"gems", p.gems},
                           {"aim_ms", p.aim_ms},
                           {"group", p.group},
                           {"follows", p.follows ? nlohmann::json(*p.follows) : nlohmann::json(nullptr)},
                           {"band", band_json(p.band)},
                           {"window_from_ms", first_judge_ms(c.ms, side)},
                           {"window_to_ms", last_judge_ms(c.ms, side)},
                           {"rule", p.rule},
                           {"timed_from_end", p.act ? nlohmann::json(*p.act) : nlohmann::json(nullptr)},
                           {"end_read_after", or_null(p.read_after)},
                           {"aim_end_ms", p.link ? nlohmann::json(p.link->aim_end_ms) : nlohmann::json(nullptr)},
                           {"own_end_ms", p.link ? nlohmann::json(p.link->own_end_ms) : nlohmann::json(nullptr)},
                           {"read_stored_end_ms",
                            p.link ? nlohmann::json(p.link->read_stored_end_ms) : nlohmann::json(nullptr)},
                           {"own_stored_end_ms",
                            p.link ? nlohmann::json(p.link->own_stored_end_ms) : nlohmann::json(nullptr)},
                           {"conversion", p.link ? scale_json(p.link->conversion) : nlohmann::json(nullptr)},
                           {"conversion_from", p.link ? nlohmann::json("plan") : nlohmann::json(nullptr)},
                           {"read_range_ms", p.link ? nlohmann::json::array({or_null(p.link->read_low_ms),
                                                                             or_null(p.link->read_high_ms)})
                                                    : nlohmann::json(nullptr)},
                           {"room_ms", press_room_ms(p.aim_ms, side)},
                           {"judge_after_ms", or_null(p.judge_after_ms)}};
        if (!p.fallback.is_null()) row["fallback"] = p.fallback;
        press_list.push_back(std::move(row));
    }
    for (size_t i = 0; i < n; ++i) chord_list[i]["refused"] = refused.count(i) > 0;

    // Each moved chord whose Star Power pay the move changes, at the points
    // the engine prices that pay at (pay_changes).
    nlohmann::json overage = nlohmann::json::array();
    int64_t overage_points = 0;
    for (const auto& [j, judge] : moved_to) {
        if (refused.count(j) > 0) continue;
        const ReplayChord& e = replay.chords[j];
        for (const PayChange& pc : pay_changes(e.ms, judge, spans, e, rules.backend_leeway_ms)) {
            overage.push_back(nlohmann::json{{"chord", e.index},
                                             {"planned_judge_ms", e.ms},
                                             {"judge_ms", judge},
                                             {"activation", pc.activation},
                                             {"pay", pc.into_sp ? "into_sp" : "out_of_sp"},
                                             {"points", pc.points}});
            overage_points += pc.points;
        }
    }

    return nlohmann::json{{"hydra_replay_build", replay_build()},
                          {"constants", constants_json()},
                          {"activations", act_list},
                          {"chords", chord_list},
                          {"presses", press_list},
                          {"refusals", refusals},
                          {"overage", overage},
                          {"overage_points", overage_points}};
}

// ---- the command's refusals ------------------------------------------------

std::optional<std::string> path_flag_refusal(const std::string& path_file) {
    if (!path_file.empty()) return std::nullopt;
    return "schedule needs --path <dump.json>: the path it plans is read from a file "
           "hydra_replay dump or target wrote";
}

std::optional<std::string> no_path_refusal(const nlohmann::json& doc, const std::string& path_file) {
    if (doc.is_object() && doc.contains("paths") && doc["paths"].is_array() && !doc["paths"].empty())
        return std::nullopt;
    return "--path file " + path_file + " holds no path, so the chart has no Star Power path to plan";
}

nlohmann::json schedule_for_windows(const Song& song, const SearchSettings& settings,
                                    const std::vector<ReplayWindow>& windows) {
    TargetResult found = search_target(song, settings, pinned_windows(song, windows));
    if (found.paths.empty())
        throw std::runtime_error("the engine cannot realize this path: " + found.failed_reason);
    const Path& path = found.paths.front();
    std::vector<const Activation*> acts;
    for (const Activation& act : path.walk_activations()) acts.push_back(&act);
    const ReplayResult replay = replay_path(song, windows_for_path(path), settings.rules);
    nlohmann::json out = schedule_json(song, acts, replay, settings.rules);
    out["speed_percent"] = song.speed_percent();
    out["safe_paths"] = settings.safe_paths;
    return out;
}

}  // namespace hydra::schedule
