#include "core/squeeze_split.h"

#include <algorithm>
#include <cmath>

namespace hydra {

// ---- one squeeze's geometry -------------------------------------------------

std::optional<SqueezeGeometry> squeeze_geometry(const Activation& act, size_t k, const ChordTimes& chords,
                                                const SongTiming& timing) {
    if (k >= act.sqinouts.size()) return std::nullopt;
    if (act.sqinouts[k].needs_no_timing()) return std::nullopt;
    // Unset exactly when the stored scale is.
    const std::optional<PricedScale> priced = squeeze_multiplier(act, k);
    if (!priced) return std::nullopt;
    // The step of the squeeze's own end; the end and its anchor are read off
    // it, so they are set exactly when it is.
    const std::optional<size_t> own_step = act.squeeze_end_step(k);
    const std::optional<int64_t> anchor_tick = act.squeeze_anchor_tick(k);
    const std::optional<int64_t> chord_tick = act.squeeze_chord_tick(k);
    const std::optional<int64_t> end_tick = act.squeeze_end_tick(k);
    if (!own_step || !anchor_tick || !chord_tick || !end_tick) return std::nullopt;
    const std::optional<int> ca = chords.at(*anchor_tick);
    const std::optional<int> cs = chords.at(*chord_tick);
    if (!ca || !cs) return std::nullopt;
    SqueezeGeometry g;
    g.anchor_press = priced->press;
    g.anchor_chord = *ca;
    g.anchor_ms = chords.ms[static_cast<size_t>(*ca)];
    g.anchor_side_ms = chords.sides_ms[static_cast<size_t>(*ca)];
    g.squeeze_chord = *cs;
    g.squeeze_ms = chords.ms[static_cast<size_t>(*cs)];
    g.squeeze_side_ms = chords.sides_ms[static_cast<size_t>(*cs)];
    g.end_ms = timing.timecode(*end_tick).ms();
    g.ratio = priced->stored;
    // The end the stored ratio was measured on: its own step's, from the note
    // that moves it (step_transfer_scale's pair).
    g.timing = &timing;
    g.anchor_tick = act.end_anchor_tick(*own_step);
    g.end_tick = act.sp_end_steps[*own_step].end_tick;
    return g;
}

// ---- the lead and the end it moves ------------------------------------------

bool anchor_goes_early(Press anchor_press) { return anchor_press == Press::Early; }

double end_shift_ms(Press anchor_press, double ratio, const SongTiming* timing, int64_t anchor_tick,
                    int64_t end_tick, double lead_ms) {
    if (!timing) return anchor_goes_early(anchor_press) ? -ratio * lead_ms : ratio * lead_ms;
    return end_at_lead_ms(anchor_tick, end_tick, anchor_press, lead_ms, *timing) -
           end_at_lead_ms(anchor_tick, end_tick, anchor_press, 0.0, *timing);
}

double squeeze_end_at_lead_ms(const SqueezeGeometry& g, double lead_ms) {
    return g.end_ms + end_shift_ms(g.anchor_press, moving_ratio(g), g.timing, g.anchor_tick, g.end_tick, lead_ms);
}

double moving_side(Press anchor_press, const TransferScale& scale) { return transfer_side(scale, anchor_press); }

double moving_ratio(const SqueezeGeometry& g) { return moving_side(g.anchor_press, g.ratio); }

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

double floored_lead_ms(double lead_ms) { return std::max(0.0, lead_ms); }

// ---- bands ------------------------------------------------------------------

bool before_band_front(const Band& band, double ms) {
    return band.from_strict ? ms <= band.from_ms : ms < band.from_ms;
}

bool inside_band(const Band& band, double ms) { return !before_band_front(band, ms) && ms <= band.to_ms; }

double band_middle_ms(const Band& band) { return (band.from_ms + band.to_ms) / 2.0; }

std::optional<double> aim_in_band_ms(const Band& band, double chord_ms) {
    if (before_band_front(band, chord_ms)) return band.from_ms - chord_ms;
    if (chord_ms >= band.to_ms) return std::nullopt;
    return 0.0;
}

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

// ---- the split ----------------------------------------------------------------

double press_room_ms(double aim_ms, double side_ms) { return side_ms - std::abs(aim_ms); }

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

// ---- the two judge times ----------------------------------------------------

SqueezeJudgeTimes squeeze_judge_times(const SqueezeGeometry& g) {
    SqueezeJudgeTimes t;
    t.lead_ms = floored_lead_ms(equal_room_lead_ms(g));
    const SqueezeSplit s = split_at_lead(g, t.lead_ms);
    t.anchor_chord = g.anchor_chord;
    t.anchor_judge_ms = g.anchor_ms + s.anchor_aim_ms;
    t.squeeze_chord = g.squeeze_chord;
    t.squeeze_judge_ms = g.squeeze_ms + s.squeeze_aim_ms;
    return t;
}

}  // namespace hydra
