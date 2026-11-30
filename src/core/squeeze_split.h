// The even split of a squeeze's two presses: where the anchor and the
// squeezed note are judged so that both keep the same room inside their own
// windows (the user's "it can be split equally"). The press schedule plays
// this split, and the overlap check places a squeeze's two hits by it.
//
// The window each press sits in is core/note_window.h's, and which way each
// press goes is squeeze_presses there. The end a press moves is the engine's
// end_at_lead_ms (core/squeeze_rating.h). This file adds only the split.

#ifndef HYDRA_CORE_SQUEEZE_SPLIT_H
#define HYDRA_CORE_SQUEEZE_SPLIT_H

#include <cstddef>
#include <cstdint>
#include <optional>

#include "core/model.h"
#include "core/note_window.h"     // ChordTimes, transfer_side, first_judge_ms, last_judge_ms
#include "core/song.h"
#include "core/squeeze_rating.h"  // Press, end_at_lead_ms, squeeze_multiplier

namespace hydra {

// ---- one squeeze's geometry -------------------------------------------------

// One squeeze that needs timing, as its two presses see it: the anchor chord
// (Activation::squeeze_anchor_tick, the overfill chord when the cap clamped,
// else the activation) and the squeeze chord, each with its window side, and
// the end the squeeze is measured against as the engine stored it.
struct SqueezeGeometry {
    // The way the anchor is pressed, squeeze_presses(SPSqueeze).anchor
    // (core/note_window.h). Every way the presses go (early or late, before
    // or after the end) is read off it, never off the squeeze's kind.
    Press anchor_press = Press::Early;
    int anchor_chord = 0;
    double anchor_ms = 0.0;
    double anchor_side_ms = 0.0;
    int squeeze_chord = 0;
    double squeeze_ms = 0.0;
    double squeeze_side_ms = 0.0;
    double end_ms = 0.0;
    TransferScale ratio;  // as stored; the side the anchor moves is read off it
    // The song's timing and the two ticks the end moves by (the own step's
    // Activation::end_anchor_tick and end tick, step_transfer_scale's pair):
    // with them every end moves by the engine's end_at_lead_ms
    // (core/squeeze_rating.h). A geometry built on plain numbers leaves
    // `timing` unset and stands for one steady tempo, where the end moves
    // the ratio times the lead.
    const SongTiming* timing = nullptr;
    int64_t anchor_tick = 0;
    int64_t end_tick = 0;
};

// Squeeze `k` of `act` as a geometry: its anchor and squeezed chords by their
// places in `chords`, their times and sides from that list, its own end's
// time under `timing`, and its stored ratio and anchor press from
// squeeze_multiplier. Unset when `act` has no squeeze `k`, the squeeze needs
// no timing (SPSqueeze::needs_no_timing), squeeze_multiplier is unset for it,
// the record names no end, anchor or chord for it, or no chord in `chords`
// sits on the anchor's or the squeezed note's tick.
std::optional<SqueezeGeometry> squeeze_geometry(const Activation& act, size_t k, const ChordTimes& chords,
                                                const SongTiming& timing);

// ---- the lead and the end it moves ------------------------------------------

// Whether an anchor pressed `anchor_press` goes early. The one place the
// split and the schedule read the anchor's press.
bool anchor_goes_early(Press anchor_press);

// How far an anchor judged `lead_ms` off its chord's time moves the end at
// `end_tick` that the note at `anchor_tick` moves. With `timing` it is the
// engine's end_at_lead_ms (core/squeeze_rating.h) at that lead less its end
// at lead zero, across every tempo and time signature change. With no timing
// it stands for one steady tempo, where that rule moves the end exactly
// `ratio` times the lead, earlier for an anchor pressed early and later for
// one pressed late. The one place the end's shift is worked out.
double end_shift_ms(Press anchor_press, double ratio, const SongTiming* timing, int64_t anchor_tick,
                    int64_t end_tick, double lead_ms);

// The end of `g` once its anchor is judged `lead_ms` off its chord's time,
// the way its press goes: the one end the split and the equal-room lead read.
double squeeze_end_at_lead_ms(const SqueezeGeometry& g, double lead_ms);

// The side of `scale` an anchor pressed `anchor_press` moves an end by:
// transfer_side (core/note_window.h), the same side the Dynamic Hit Window
// row's tag reads.
double moving_side(Press anchor_press, const TransferScale& scale);

// The ratio the anchor's press moves this squeeze's end by: moving_side of
// the squeeze's stored ratio.
double moving_ratio(const SqueezeGeometry& g);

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

// The lead the equal-room split gives the anchor of `g` alone, in ms (always
// how far from the chord's time; the direction is the anchor's press). It
// may be below zero, the other way from the anchor's press; floored_lead_ms
// says what is played then.
double equal_room_lead_ms(const SqueezeGeometry& g);

// The lead an anchor is played at for a wanted lead `lead_ms`: a lead below
// zero would judge the anchor past its own time the other way, so zero is
// the floor. Lead zero judges it on its own time, the plain press.
double floored_lead_ms(double lead_ms);

// ---- bands ------------------------------------------------------------------

// Where a press may be judged, in song ms. `to_ms` is always inside. A late
// gem must be judged after its end, not on it (SP-29 on
// docs/clone-hero/05-star-power.md), so its `from_ms` is strict.
struct Band {
    double from_ms = 0.0;
    double to_ms = 0.0;
    bool from_strict = false;
};

// Whether a song time `ms` comes before `band`'s front edge, by the band's
// own words above. The one place a front edge is read against `from_strict`.
bool before_band_front(const Band& band, double ms);

// Whether a song time `ms` is inside `band`, by the band's own words above.
bool inside_band(const Band& band, double ms);

// The middle of `band`, the same room from each edge (the user's equal
// split): where the split below puts a squeeze press's aim
// (SqueezeSplit::squeeze_aim_ms). The press schedule does not aim a banded
// press here; aim_in_band_ms below is where it aims.
double band_middle_ms(const Band& band);

// The aim of a press banded by `band` on the chord at `chord_ms`, off the
// chord's time. A chord time before the band's front (before_band_front, a
// squeeze-out's late gem) aims at the front. A chord time on the band's last
// point or after it (a note paid on a Star Power end or just after it) has no
// aim: the press goes on the first read inside its band (the user's option
// 3). Any other chord time is the aim, so the aim is 0. The one owner of where
// a press aims inside its band.
std::optional<double> aim_in_band_ms(const Band& band, double chord_ms);

// A press aimed at a point: its band is its chord's whole window.
Band window_band(double chord_ms, double side_ms);

// A press that must be judged by the Star Power end `end_ms` to be paid
// inside: from the window's front edge to that end. A hit in a frame whose
// clock equals the end is paid inside (SP-29), so the end is in the band. An
// end past the window's back edge gives the whole window.
Band end_band(double chord_ms, double side_ms, double end_ms);

// A squeeze-out's late gem: after its own end `end_ms`, up to its window's
// back edge.
Band late_gem_band(double chord_ms, double side_ms, double end_ms);

// ---- the split ----------------------------------------------------------------

// A press's room: how far inside the chord's side `side_ms` a judge time
// `aim_ms` off the chord's time stays.
double press_room_ms(double aim_ms, double side_ms);

// One squeeze's two presses at an anchor lead of `lead_ms`. Whether the
// squeeze fits is not the split's question: that is Hydra's safe sum
// (squeeze_window_ends in core/note_window.h).
struct SqueezeSplit {
    double anchor_aim_ms = 0.0;    // judge target off the anchor chord's time, negative early
    double squeeze_aim_ms = 0.0;   // judge target off the squeeze chord's time: squeeze_band's middle
    Band squeeze_band;             // late_gem_band for a squeeze-out, end_band for a squeeze-in
    double anchor_room_ms = 0.0;   // press_room_ms of the anchor's aim
    double squeeze_room_ms = 0.0;  // press_room_ms at the end the squeeze press must clear
    double planned_end_ms = 0.0;   // the end once the anchor is judged at its aim
    double aim_end_ms = 0.0;       // the end the squeeze press's band assumed
};
SqueezeSplit split_at_lead(const SqueezeGeometry& g, double lead_ms);
SqueezeSplit split_squeeze(const SqueezeGeometry& g);  // at equal_room_lead_ms

// ---- the two judge times ----------------------------------------------------

// Where a squeeze's two hits are judged when `g` alone sets its anchor's lead:
// the lead is floored_lead_ms of equal_room_lead_ms, and the two judge times
// are split_at_lead's aims at that lead, each added to its own chord's time.
// Each hit names its chord by its place in the chord list `g` was built on.
struct SqueezeJudgeTimes {
    double lead_ms = 0.0;
    int anchor_chord = 0;
    double anchor_judge_ms = 0.0;
    int squeeze_chord = 0;
    double squeeze_judge_ms = 0.0;
};
SqueezeJudgeTimes squeeze_judge_times(const SqueezeGeometry& g);

}  // namespace hydra

#endif  // HYDRA_CORE_SQUEEZE_SPLIT_H
