#include "core/note_window.h"

#include <algorithm>
#include <cmath>

#include "core/pad_order.h"      // chords_share_pad, same_pad_walk, PlacedHit
#include "core/scoring.h"        // sqin_forces_sqout, sqout_late_notes
#include "core/squeeze_split.h"  // squeeze_geometry, squeeze_judge_times

namespace hydra {

// ---- the game's per-note window ------------------------------------------

// TM-19: half the gap, held between the front and the back; a missing
// neighbour, or one at the same time, gives the back.
double half_gap_ms(std::optional<double> gap_ms) {
    if (!gap_ms || *gap_ms == 0.0) return kWindowBackMs;
    return std::min(std::max(*gap_ms / 2.0, kWindowFrontMs), kWindowBackMs);
}

// TM-21. The function has no clamp of its own; its input is clamped by
// half_gap_ms on each side (TM-22).
double whole_window_ms(double x) {
    return (x * kFormulaLinear - x * x * kFormulaSquare) * kFormulaScale - kFormulaOffsetMs;
}

// TM-20: with no fixed side, the note gets half the formula's output on each
// side.
double window_side_ms(std::optional<double> gap_before_ms, std::optional<double> gap_after_ms,
                      const GameRules& game, double speed_ratio) {
    const double side = game.fixed_window_side_ms
                            ? *game.fixed_window_side_ms
                            : whole_window_ms(half_gap_ms(gap_before_ms) + half_gap_ms(gap_after_ms)) / 2.0;
    switch (game.window_speed_scale) {
        case WindowSpeedScale::None: return side;
        case WindowSpeedScale::WidenAboveNormal: return side * std::max(1.0, speed_ratio);
    }
    return side;
}

// TM-51: the neighbours are the nearest notes at another tick, so the
// chords either side.
std::vector<double> chord_sides_ms(const std::vector<double>& chord_ms, const GameRules& game,
                                   double speed_ratio) {
    std::vector<double> sides;
    sides.reserve(chord_ms.size());
    for (size_t i = 0; i < chord_ms.size(); ++i) {
        const std::optional<double> before =
            i > 0 ? std::optional<double>(chord_ms[i] - chord_ms[i - 1]) : std::nullopt;
        const std::optional<double> after = i + 1 < chord_ms.size()
                                                ? std::optional<double>(chord_ms[i + 1] - chord_ms[i])
                                                : std::nullopt;
        sides.push_back(window_side_ms(before, after, game, speed_ratio));
    }
    return sides;
}

// TM-27: a judge time equal to either edge is inside.
double first_judge_ms(double chord_ms, double side_ms) { return chord_ms - side_ms; }
double last_judge_ms(double chord_ms, double side_ms) { return chord_ms + side_ms; }

// ---- a song's chords -------------------------------------------------------

std::optional<int> ChordTimes::at(int64_t tick) const {
    const auto it = std::lower_bound(ticks.begin(), ticks.end(), tick);
    if (it == ticks.end() || *it != tick) return std::nullopt;
    return static_cast<int>(it - ticks.begin());
}

double ChordTimes::widest_side_ms() const { return window_side_ms(std::nullopt, std::nullopt, *game, speed_ratio); }

ChordTimes chord_times(const Song& song) {
    ChordTimes out;
    out.game = song.game_rules;
    // The song's timing is asked for its speed only when the game's window
    // has a speed term; any other game's window never reads it.
    if (out.game->window_speed_scale != WindowSpeedScale::None) out.speed_ratio = song.timing().speed_ratio();
    out.ticks.reserve(song.sequence.size());
    out.ms.reserve(song.sequence.size());
    out.chords.reserve(song.sequence.size());
    for (const SongTimestamp& ts : song.sequence) {
        out.ticks.push_back(ts.timecode.ticks());
        out.ms.push_back(ts.timecode.ms());
        out.chords.push_back(ts.chord);
    }
    out.sides_ms = chord_sides_ms(out.ms, *out.game, out.speed_ratio);
    return out;
}

// ---- the Dynamic Hit Window row --------------------------------------------

double scaled_anchor_ms(double anchor_side_ms, double ratio) { return anchor_side_ms * ratio; }

double squeeze_safe_ms(double anchor_side_ms, double ratio, double squeeze_side_ms, double needed_ms) {
    return scaled_anchor_ms(anchor_side_ms, ratio) + squeeze_side_ms - needed_ms;
}

double early_fill_safe_ms(double ready_side_ms, double early_fill_ms) { return ready_side_ms - early_fill_ms; }

bool safe_is_short(double safe_ms) { return safe_ms < 0.0; }

// ---- which way each squeeze note is pressed ---------------------------------

// The squeeze sentence (app::squeeze_sentences) prints its "early" or "late"
// from this answer, and squeeze_multiplier (core/squeeze_rating.h) hands out
// the anchor's press from it.
SqueezePresses squeeze_presses(const SPSqueeze& q) {
    const bool squeezed_late = (q.kind == SqueezeKind::SqOut) != q.needs_no_timing();
    const Press squeezed = squeezed_late ? Press::Late : Press::Early;
    const Press anchor = squeezed_late ? Press::Early : Press::Late;
    return {squeezed, anchor};
}

double transfer_side(const TransferScale& scale, Press press) {
    return press == Press::Early ? scale.early : scale.late;
}

// ---- the row's word for each note ------------------------------------------

const char* role_word(EndRole role) {
    switch (role) {
        case EndRole::Frontend: return "frontend";
        case EndRole::Backend: return "backend";
        case EndRole::SpReady: return "";
    }
    return "";
}

namespace {

// The side of the chord on `tick`, or unset when no chord sits there.
std::optional<double> side_at(const ChordTimes& chords, std::optional<int64_t> tick) {
    if (!tick) return std::nullopt;
    const std::optional<int> c = chords.at(*tick);
    if (!c) return std::nullopt;
    return chords.sides_ms[static_cast<size_t>(*c)];
}

// The cheap bound: whether some other chord sharing a pad with the chord at
// `place` has a window that reaches into that chord's own window. A hit judged
// anywhere inside its own window can meet only such a chord in
// same_pad_walk, so with none on either hit's chord the walk would pass. The
// scan stops at the widest window side the list's chords can have
// (ChordTimes::widest_side_ms).
bool same_pad_chord_in_reach(const ChordTimes& chords, size_t place) {
    const double widest_side = chords.widest_side_ms();
    const double own_ms = chords.ms[place];
    const double reach = chords.sides_ms[place];
    auto touches = [&](size_t p) {
        return std::abs(chords.ms[p] - own_ms) <= reach + chords.sides_ms[p] && chords_share_pad(chords, place, p);
    };
    for (size_t p = place; p-- > 0;) {
        if (own_ms - chords.ms[p] > reach + widest_side) break;
        if (touches(p)) return true;
    }
    for (size_t p = place + 1; p < chords.ms.size(); ++p) {
        if (chords.ms[p] - own_ms > reach + widest_side) break;
        if (touches(p)) return true;
    }
    return false;
}

// The overlap check: the place of the chord same_pad_walk finds cannot be hit
// with the squeeze's two hits at the even split, or unset when every one can,
// the bound says none is in reach, or there is no placement. A squeeze-out's
// squeezed hit names the gems the squeeze-out rule pays outside
// (sqout_late_notes), the ones really hit late; every other hit names none,
// which walks every note.
std::optional<int> overlap_failure(const Activation& act, size_t k, const ChordTimes& chords,
                                   const SongTiming* timing, core::SqOutRule sqout_rule) {
    if (!timing) return std::nullopt;
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, chords, *timing);
    if (!g) return std::nullopt;
    if (!same_pad_chord_in_reach(chords, static_cast<size_t>(g->anchor_chord)) &&
        !same_pad_chord_in_reach(chords, static_cast<size_t>(g->squeeze_chord)))
        return std::nullopt;
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    const PlacedHit anchor{t.anchor_chord, t.anchor_judge_ms, {}};
    PlacedHit squeezed{t.squeeze_chord, t.squeeze_judge_ms, {}};
    if (!is_sqin_squeeze(act.sqinouts[k]))
        squeezed.notes = sqout_late_notes(chords.chords[static_cast<size_t>(t.squeeze_chord)], sqout_rule);
    if (const std::optional<int> c = same_pad_walk(chords, anchor, squeezed)) return c;
    return same_pad_walk(chords, squeezed, anchor);
}

// The note-order check: whether squeeze `k`, a squeeze-in, forces the
// window's squeezed-out chord past its final end (sqin_forces_sqout).
bool squeeze_forces_sqout(const Activation& act, size_t k, const ChordTimes& chords, int64_t squeezed_tick) {
    if (!is_sqin_squeeze(act.sqinouts[k])) return false;
    const std::optional<int64_t> end = act.deact_tick();
    if (!end) return false;
    return sqin_forces_sqout(chords, squeezed_tick, *end, act.sqout_tick);
}

}  // namespace

std::optional<WindowEnds> squeeze_window_ends(const Activation& act, size_t k, const ChordTimes& chords,
                                              const SongTiming* timing, core::SqOutRule sqout_rule) {
    if (k >= act.sqinouts.size()) return std::nullopt;
    const SPSqueeze& q = act.sqinouts[k];
    const std::optional<PricedScale> priced = squeeze_multiplier(act, k);
    if (!priced || !act.squeeze_end_tick(k)) return std::nullopt;
    const std::optional<int64_t> anchor_tick = act.squeeze_anchor_tick(k);
    const std::optional<int64_t> squeezed_tick = act.squeeze_chord_tick(k);
    const std::optional<double> anchor = side_at(chords, anchor_tick);
    const std::optional<double> squeezed = side_at(chords, squeezed_tick);
    if (!anchor || !squeezed) return std::nullopt;
    WindowEnds out;
    out.ends.push_back(WindowEnd{EndRole::Frontend, *anchor_tick, *anchor});
    out.ends.push_back(WindowEnd{EndRole::Backend, *squeezed_tick, *squeezed});
    out.priced = priced;
    out.frontend_effective_ms = scaled_anchor_ms(*anchor, priced->ratio);
    out.safe_ms = squeeze_safe_ms(*anchor, priced->ratio, *squeezed, q.difficulty());
    // A short sum reads short whatever the checks say, so they are not asked.
    if (safe_is_short(out.safe_ms)) return out;
    out.overlap_chord = overlap_failure(act, k, chords, timing, sqout_rule);
    out.forces_sqout = squeeze_forces_sqout(act, k, chords, *squeezed_tick);
    return out;
}

std::optional<WindowEnds> early_fill_window_end(const Activation& act, const ChordTimes& chords) {
    const std::optional<int64_t> tick = act.sp_ready_tick();
    const std::optional<double> ready = side_at(chords, tick);
    if (!ready) return std::nullopt;
    WindowEnds out;
    out.ends.push_back(WindowEnd{EndRole::SpReady, *tick, *ready});
    out.safe_ms = early_fill_safe_ms(*ready, *act.e_difficulty(/*verbose=*/true));
    return out;
}

bool has_early_fill(const GameRules& game) { return game.fill_deadline == FillDeadline::ByFillRule; }

double early_fill_offset(const GameRules& game, double deadline_ms, double ready_ms,
                         double window_ms) {
    return has_early_fill(game) ? fill_e_offset(deadline_ms, ready_ms) : window_ms;
}

std::optional<WindowEnds> early_fill_row(const Activation& act, const ChordTimes& chords) {
    if (!has_early_fill(*chords.game) || !act.is_e_critical()) return std::nullopt;
    return early_fill_window_end(act, chords);
}

}  // namespace hydra
