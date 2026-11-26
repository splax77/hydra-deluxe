#include "replay_schedule.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

#include "app/song_length.h"     // song_length_ms, the one song end (D255)
#include "core/scoring.h"         // sqout_late_notes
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
// equal-room lead, the caps, the reads and the final-end chord's band all
// call it.
double end_shift_ms(Press anchor_press, double ratio, const SongTiming* timing, int64_t anchor_tick,
                    int64_t end_tick, double lead_ms) {
    if (!timing) return anchor_goes_early(anchor_press) ? -ratio * lead_ms : ratio * lead_ms;
    return hydra::end_at_lead_ms(anchor_tick, end_tick, anchor_press, lead_ms, *timing) -
           hydra::end_at_lead_ms(anchor_tick, end_tick, anchor_press, 0.0, *timing);
}

// How far the read end of `g` moves at `lead_ms`, at its own step's scale.
double read_end_shift_ms(const SqueezeGeometry& g, const ReadEnd& read, double lead_ms) {
    return end_shift_ms(g.anchor_press, moving_side(g.anchor_press, read.ratio), g.timing, read.anchor_tick,
                        read.tick, lead_ms);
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
    const bool is_out = anchor_goes_early(need->anchor_press);
    const char* way = is_out ? "early" : "late";
    const char* end_name = is_out ? "before_end_ms" : "after_end_ms";
    // Equal room is a choice, not a requirement: any lead from zero up to the
    // largest the ends' steady spans allow is a split the player can time.
    // So the lead is the one in that range closest to equal room.
    //
    // A lead below zero would judge the anchor past its own time the other
    // way, so zero is the floor. A lead of zero judges it on its own time,
    // which moves no end on either side, so it is the plain press.
    //
    // The anchor's own side sets no cap: every end moves by the engine's
    // rule at the lead (end_shift_ms), across any tempo or time signature
    // change the moved press crosses. The ends' sides do. The player turns
    // the read end the game shows into each own end by the file's
    // conversion, one ratio per side (own_end_now_ms in
    // tools/ch_probe/experiments/play_chart.py), and that holds only while
    // both ends stay inside their steady spans (steady_spans; design point 5
    // of `docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`
    // (removed; `git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`)).
    // So each squeeze's own end and each read end caps the lead where it
    // reaches its span, as end_shift_ms moves it; `cap_line` names the span
    // that sets the cap.
    std::optional<double> cap;
    std::string cap_line;
    auto limit = [&](const std::optional<double>& span, const std::string& line, auto shift_at) {
        if (!span || std::abs(shift_at(lead)) <= *span) return;
        const double most = last_lead_that_fits(0.0, lead, [&](double l) { return std::abs(shift_at(l)) <= *span; });
        if (!cap || most < *cap) {
            cap = most;
            cap_line = line + " is " + std::to_string(*span) + " ms";
        }
    };
    if (lead > 0.0) {
        for (const SqueezeGeometry& g : on_one_anchor) {
            const std::string chord = " for chord " + std::to_string(g.squeeze_chord);
            limit(is_out ? g.steady.before_end_ms : g.steady.after_end_ms,
                  "the steady span " + std::string(end_name) + chord,
                  [&](double l) { return squeeze_end_at_lead_ms(g, l) - g.end_ms; });
            if (g.read_end) {
                const ReadEnd& r = *g.read_end;
                limit(is_out ? r.steady.before_end_ms : r.steady.after_end_ms,
                      "the read end at " + tick_text(r.tick) + "'s steady span " + end_name + chord,
                      [&](double l) { return read_end_shift_ms(g, r, l); });
            }
        }
    }
    const double chosen = std::max(0.0, cap ? std::min(lead, *cap) : lead);
    if (chosen == lead) return lead;
    // Away from equal room one press gains room and the other loses it, so a
    // moved lead is kept only when every squeeze on the anchor still has
    // room on both presses (press_room_ms, as split_at_lead measures it).
    const std::string why = lead < 0.0 ? "the equal-room lead " + std::to_string(lead) +
                                             " ms would press it the other way, so the lead is 0 ms"
                                       : "the equal-room lead " + std::to_string(lead) +
                                             " ms moves an end past a tempo or time signature change (" + cap_line +
                                             "), so the lead is at most " + std::to_string(chosen) + " ms";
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

TransferScale end_conversion(const TransferScale& own, const TransferScale& read) {
    return TransferScale{own.early / read.early, own.late / read.late};
}

// The player's sum (retime_from_end in tools/ch_probe/experiments/
// play_chart.py), solved for the read.
double read_at_own_ms(const EndLink& link, double own_ms) {
    const double c = own_ms >= link.own_stored_end_ms ? link.conversion.late : link.conversion.early;
    return link.read_stored_end_ms + (own_ms - link.own_stored_end_ms) / c;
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
                                             std::optional<double> judge_after_ms) {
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
    auto has = [](const std::vector<Pad>& list, const Pad& p) {
        return std::find(list.begin(), list.end(), p) != list.end();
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
            if (!has(before.chart_pads, pad) || !meets(before)) continue;
            std::optional<double> pressed_ms;
            for (const PadSend& s : before.sends)
                if (s.pad == pad && (!pressed_ms || s.to_ms < *pressed_ms)) pressed_ms = s.to_ms;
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
            if (std::find(before.chart_pads.begin(), before.chart_pads.end(), pad) == before.chart_pads.end())
                continue;
            if (band.from_ms > last_judge_ms(before.ms, before.side_ms) ||
                band.to_ms < first_judge_ms(before.ms, before.side_ms))
                continue;
            // The first press on the pad is the one that hits the note.
            std::optional<double> pressed_ms;
            for (const PadSend& s : before.sends)
                if (s.pad == pad && (!pressed_ms || s.to_ms < *pressed_ms)) pressed_ms = s.to_ms;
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

double own_at_read_ms(const EndLink& link, double read_ms) {
    const double c = read_ms >= link.read_stored_end_ms ? link.conversion.late : link.conversion.early;
    return link.own_stored_end_ms + c * (read_ms - link.read_stored_end_ms);
}

std::optional<double> floor_empties_end_band(const EndLink& link, double window_to_ms, double after_ms) {
    if (!link.read_low_ms) return std::nullopt;
    const double to = std::min(own_at_read_ms(link, *link.read_low_ms), window_to_ms);
    if (to > after_ms) return std::nullopt;
    return *link.read_low_ms;
}

double moved_early_judge_ms(double window_from_ms, double later_to_ms) { return (window_from_ms + later_to_ms) / 2.0; }

std::optional<std::string> early_move_refusal(const EarlyMoveFacts& f) {
    const std::string who = "chord " + std::to_string(f.chord) + "'s press cannot move early: ";
    if (!f.all_plain) return who + "it is not a plain press, so another rule times it";
    if (f.activates) return who + "an activation is on its chord";
    if (f.end_read) return who + "the player reads a Star Power end after it, so its time moves that read";
    if (f.on_end) return who + "a Star Power end is on its chord";
    if (f.sp_point_in_window_ms)
        return who + "an activation or Star Power end at " + std::to_string(*f.sp_point_in_window_ms) +
               " ms lies inside its window, so a move could change whether Star Power pays it";
    return std::nullopt;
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
                             const ReplayResult& replay, const core::Rules& rules) {
    const ChordTimes chords = chord_times(song);
    std::vector<std::string> refusals;
    // The chords the schedule writes no press for. Every branch that drops
    // one goes through refuse_chord, so its row says refused and a line
    // says why.
    std::set<size_t> refused;
    auto refuse_chord = [&](size_t chord, std::string line) {
        refusals.push_back(std::move(line));
        refused.insert(chord);
    };

    nlohmann::json act_list = nlohmann::json::array();
    std::map<int64_t, size_t> act_number;  // act tick -> place in path order
    std::set<int64_t> declined;
    // Two sets, each read from its own owner and neither from the other.
    // final_ends holds each window's deactivation node, the node the press
    // timing below measures from (on_end). sp_ends holds where each window's
    // Star Power is over as played, which the chord row's "ends_sp" prints.
    std::set<int64_t> final_ends;
    std::set<int64_t> sp_ends;
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        nlohmann::json one = activation_json(act, chords, song.timing(), refusals);
        one["index"] = a;
        act_list.push_back(std::move(one));
        act_number[act.timecode.ticks()] = a;
        declined.insert(act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());
        if (const std::optional<int64_t> d = act.deact_tick()) final_ends.insert(*d);
        if (const std::optional<int64_t> e = act.window_end_tick()) sp_ends.insert(*e);
    }

    std::vector<double> chord_ms;
    chord_ms.reserve(replay.chords.size());
    for (const ReplayChord& c : replay.chords) chord_ms.push_back(c.ms);
    const std::vector<double> sides = chord_sides_ms(chord_ms);
    const size_t n = replay.chords.size();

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
    for (int64_t t : declined)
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
            g.steady = steady_spans(q["anchor_tick"].get<int64_t>(), q["end_tick"].get<int64_t>(), timing);
            // The end the stored ratio was measured on: its own step's, from
            // the note that moves it (step_transfer_scale's pair).
            g.timing = &timing;
            g.anchor_tick = act.end_anchor_tick(*own_step);
            g.end_tick = act.sp_end_steps[*own_step].end_tick;
            // The read end, as the reads below find it. Unset here, the read
            // after the anchor is not planned and its refusal says why.
            const int64_t anchor_tick = replay.chords[static_cast<size_t>(ca)].tick;
            if (const std::optional<size_t> rs = step_on(act, anchor_tick)) {
                if (const std::optional<TransferScale> rr = step_transfer_scale(act, *rs, timing)) {
                    const int64_t read_tick = act.sp_end_steps[*rs].end_tick;
                    g.read_end = ReadEnd{read_tick, *rr, steady_spans(anchor_tick, read_tick, timing),
                                         act.end_anchor_tick(*rs)};
                }
            }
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
        TransferScale scale;
        SteadySpans steady;  // steady_spans(chord, the step's end)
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
            read_plan[{a, x}] = ReadPlan{stored, stored + shift, *scale,
                                         steady_spans(tick, act.sp_end_steps[*step].end_tick, timing)};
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
    // planned or the own step has no scale.
    auto end_link = [&](size_t a, int x, size_t own_step, double own_stored_ms, double own_ms,
                        bool moved) -> std::optional<EndLink> {
        const auto it = read_plan.find({a, x});
        if (it == read_plan.end()) return std::nullopt;
        const std::optional<TransferScale> own = step_transfer_scale(*acts[a], own_step, timing);
        if (!own) return std::nullopt;
        EndLink l;
        l.read_stored_end_ms = it->second.stored_ms;
        l.aim_end_ms = moved ? it->second.planned_ms : it->second.stored_ms;
        l.own_stored_end_ms = own_stored_ms;
        l.own_end_ms = own_ms;
        l.conversion = end_conversion(*own, it->second.scale);
        const SteadySpans& s = it->second.steady;
        if (s.before_end_ms) l.read_low_ms = it->second.stored_ms - *s.before_end_ms;
        if (s.after_end_ms) l.read_high_ms = it->second.stored_ms + *s.after_end_ms;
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
    // frame pick takes the frame nearest the aim), or the band it is aimed
    // at the middle of (the frame pick may land anywhere in it).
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
                // The freak-fixes plan's question 3 (a): once the own end
                // reaches the window's back edge the late gem's band is empty,
                // so it is paid inside and the row says retimed=inside. It
                // joins the last inside group; with none, it takes an end-band
                // of its own, from the window's front edge to its own end.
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
                // Question 3 (a): once the own end is before the window's
                // front edge the band is empty, so the chord is pressed plain
                // at its own time, so it scores and the combo holds.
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
            if (c.ms <= moved_end) continue;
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
    // ---- same-pad floors (TM-50). A press timed from an end read may have a
    // band that starts before an earlier chord's press on one of its pads is
    // judged. When the band has room after that press, the press is judged
    // strictly after it (judge_after_ms) and aims at the floored band's
    // middle. When it has none, the earlier chord's plain press moves early,
    // halfway from its window's front edge to the band's end, if nothing
    // about its scoring rests on its time (early_move_refusal); otherwise the
    // later chord is refused with that reason.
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
    // Every activation's chord time and every Star Power end, the points an
    // early move must not cross.
    std::vector<double> sp_points;
    for (size_t a = 0; a < acts.size(); ++a) {
        sp_points.push_back(ms_of(acts[a]->timecode.ticks()));
        if (const std::optional<int64_t> d = acts[a]->deact_tick()) sp_points.push_back(ms_of(*d) + final_shift[a]);
        for (const auto& step : acts[a]->sp_end_steps) sp_points.push_back(ms_of(step.end_tick));
    }
    std::set<int> read_after_chords;
    for (const auto& [key, plan] : read_plan) read_after_chords.insert(key.second);
    std::map<size_t, std::vector<size_t>> presses_of;  // chord -> its presses
    for (size_t k = 0; k < presses.size(); ++k) presses_of[presses[k].chord].push_back(k);
    fill_sends();
    for (const auto& [i, ks] : presses_of) {
        if (refused.count(i) > 0) continue;
        const ReplayChord& c = replay.chords[i];
        std::vector<Pad> pads;
        for (size_t k : ks)
            for (size_t g : presses[k].gems) pads.push_back(pad_chords[i].chart_pads[g]);
        // One floor for the whole chord, the latest any of its timed presses
        // must wait for, so every group of it, and a late gem that joins one,
        // waits the same.
        std::optional<double> floor;
        std::optional<std::string> refusal;
        for (size_t k : ks) {
            if (!presses[k].banded || !presses[k].link) continue;
            // Each move judges the earlier chord sooner, so it can block no
            // longer; the cap is one try per earlier chord.
            for (size_t tries = 0; tries <= i && !refusal; ++tries) {
                const Band& band = presses[k].band;
                const std::optional<SamePadFloor> f = same_pad_floor(pad_chords, i, band, pads);
                if (!f) break;
                if (!band_empty(floored_band(band, f->after_ms))) {
                    floor = std::max(floor.value_or(f->after_ms), f->after_ms);
                    break;
                }
                const size_t j = f->place;
                const ReplayChord& e = replay.chords[j];
                const double from = first_judge_ms(e.ms, sides[j]);
                const double to = last_judge_ms(e.ms, sides[j]);
                EarlyMoveFacts facts;
                facts.chord = e.index;
                const auto ej = presses_of.find(j);
                for (size_t q : ej->second)
                    if (std::string(presses[q].rule) != "plain") facts.all_plain = false;
                facts.activates = act_number.count(e.tick) > 0;
                facts.end_read = read_after_chords.count(static_cast<int>(j)) > 0;
                facts.on_end = final_ends.count(e.tick) > 0;
                for (double t : sp_points)
                    if (t >= from && t <= to) facts.sp_point_in_window_ms = t;
                if (std::optional<std::string> why = early_move_refusal(facts)) {
                    refusal = "chord " + std::to_string(c.index) + "'s band, from " + std::to_string(band.from_ms) +
                              " to " + std::to_string(band.to_ms) + " ms, ends before the earlier chord " +
                              std::to_string(e.index) + "'s press on the same pad may be judged (" +
                              std::to_string(f->after_ms) + " ms), and the game gives a press inside both "
                              "windows to the earlier note; " + *why;
                    break;
                }
                const double moved = moved_early_judge_ms(from, band.to_ms);
                for (size_t q : ej->second) {
                    presses[q].aim_ms = moved - e.ms;
                    presses[q].checked = true;  // it now may meet its own earlier chords
                }
                fill_sends();
            }
            if (refusal) break;
        }
        if (refusal) {
            refuse_chord(i, std::move(*refusal));
            fill_sends();
            continue;
        }
        if (!floor) continue;
        for (size_t k : ks) {
            Press& p = presses[k];
            if (!p.banded || !p.link) continue;
            if (band_empty(floored_band(p.band, *floor))) {
                refusal = "chord " + std::to_string(c.index) + " must be judged after " + std::to_string(*floor) +
                          " ms, when an earlier chord's press on the same pad may be judged, but one of its "
                          "groups' band ends at " + std::to_string(p.band.to_ms) + " ms";
                break;
            }
            // An end-band ends at the own end, which moves with the read; the
            // floored band must hold a judge time at every read the file
            // allows. A late gem's band ends at its window's back edge, which
            // no read moves.
            if (!p.band.from_strict) {
                if (const std::optional<double> r =
                        floor_empties_end_band(*p.link, last_judge_ms(c.ms, sides[i]), *floor)) {
                    refusal = "chord " + std::to_string(c.index) + " must be judged after " + std::to_string(*floor) +
                              " ms, when an earlier chord's press on the same pad may be judged (the game gives a "
                              "press inside both windows to the earlier note), but at the read " +
                              std::to_string(*r) + " ms, the low end of its read_range_ms, its own end is " +
                              std::to_string(own_at_read_ms(*p.link, *r)) + " ms, so no judge time is left";
                    break;
                }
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
    std::stable_sort(presses.begin(), presses.end(), [&](const Press& x, const Press& y) {
        return replay.chords[x.chord].ms + x.aim_ms < replay.chords[y.chord].ms + y.aim_ms;
    });

    // A refused press drops its whole chord, and a dropped chord no longer
    // hits its own notes, which can leave a later press inside an unhit
    // window. So the check runs again on what is left until it refuses
    // nothing more: each pass that refuses drops at least one chord, so it
    // runs at most once per chord, plus one.
    for (bool more = true; more;) {
        more = false;
        for (PadChord& pc : pad_chords) pc.sends.clear();
        for (const Press& p : presses) {
            if (refused.count(p.chord) > 0) continue;
            const double ms = replay.chords[p.chord].ms;
            for (size_t g : p.gems)
                pad_chords[p.chord].sends.push_back(
                    {pad_chords[p.chord].chart_pads[g], p.judged_from_ms(ms), p.judged_to_ms(ms)});
        }
        for (const Press& p : presses) {
            if (!p.checked || p.gems.empty() || refused.count(p.chord) > 0) continue;
            std::vector<Pad> pads;
            for (size_t g : p.gems) pads.push_back(pad_chords[p.chord].chart_pads[g]);
            const double ms = replay.chords[p.chord].ms;
            if (std::optional<std::string> r =
                    far_press_refusal(pad_chords, p.chord, p.judged_from_ms(ms), p.judged_to_ms(ms), pads,
                                      p.judge_after_ms)) {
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
                           {"read_range_ms", p.link ? nlohmann::json::array({or_null(p.link->read_low_ms),
                                                                             or_null(p.link->read_high_ms)})
                                                    : nlohmann::json(nullptr)},
                           {"room_ms", press_room_ms(p.aim_ms, side)},
                           {"judge_after_ms", or_null(p.judge_after_ms)}};
        if (!p.fallback.is_null()) row["fallback"] = p.fallback;
        press_list.push_back(std::move(row));
    }
    for (size_t i = 0; i < n; ++i) chord_list[i]["refused"] = refused.count(i) > 0;

    return nlohmann::json{{"hydra_replay_build", replay_build()},
                          {"constants", constants_json()},
                          {"activations", act_list},
                          {"chords", chord_list},
                          {"presses", press_list},
                          {"refusals", refusals}};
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
