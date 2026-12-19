// Track state — the chart as a timeline of instants, the way Onyx's previewer
// holds it (its `Map Double (CommonState DrumState)`): one entry per moment
// anything happens, carrying the gems struck then and, for every span-like
// thing (SP phrase, solo, drum lane, fill, Hydra's active SP window and
// activation lane), whether that span starts, ends, restarts, is ongoing, or
// is absent at that moment. The draw code walks the slice of instants inside
// the visible time window and never touches the PreviewScene directly.
//
// Times are seconds (Onyx's unit). Device-free and unit-tested.

#ifndef HYDRA_RENDER_TRACK_STATE_H
#define HYDRA_RENDER_TRACK_STATE_H

#include <array>
#include <optional>
#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>

#include "app/preview_view.h"

namespace hydra::render {

// Onyx's SustainState for a span with no payload: what a span does at an
// instant. Between instants a span is On (ongoing) or Empty (absent).
enum class Toggle { Empty, Start, End, Restart, On };

// Is the span on just after an instant where it does `t`: it starts, restarts
// or goes on there. (End and Empty leave it off.)
inline bool toggle_on_after(Toggle t) {
    return t == Toggle::Start || t == Toggle::Restart || t == Toggle::On;
}

// Hydra marks an SP phrase, a solo or a fill by the tick of its last note;
// Onyx's span reaches past that note. The drawn edge sits this many ticks
// after the last note: past it, and short of any note on the next tick, at
// every resolution and tempo. (A fixed time can't promise that: at 480 ticks
// per beat and 300 BPM one tick is only 0.417 ms.)
constexpr double kSpanEndTicks = 0.5;

// A span's drawn [start, end] in seconds, the edges build_track_state gives
// every SP phrase, solo, drum lane and fill. Its end edge is worked out in
// track_state.cpp from kSpanEndTicks and scene.timing. Throws
// std::invalid_argument when the scene carries no timing.
std::pair<double, double> span_interval(const app::PreviewScene& scene, const app::PreviewSpan& s);

// The four pads, left to right. Kick is separate (TrackGem::kick).
enum class Pad { Red = 0, Yellow = 1, Blue = 2, Green = 3 };

// Every pad, in that order: the one list to loop over (a Pad's value indexes a
// per-pad array of this size).
constexpr std::array<Pad, 4> kPads = {Pad::Red, Pad::Yellow, Pad::Blue, Pad::Green};

enum class Velocity { Ghost, Normal, Accent };

struct TrackGem {
    bool kick = false;
    // A note on no pad (app::PreviewLane::NoPad): build_highway_draws draws
    // it beside the highway and never hits it.
    bool no_pad = false;
    Pad pad = Pad::Red;    // meaningless when kick or no_pad
    bool cymbal = false;   // pro-drums cymbal (never for Red or kick)
    Velocity velocity = Velocity::Normal;
    // A Stage Tour flam gem (app::PreviewNote::flam). build_highway_draws
    // hands each one to its flam hook (FlamMarkHook in highway_draw.h).
    bool flam = false;
};

struct TrackInstant {
    double t = 0.0;  // seconds
    std::vector<TrackGem> notes;
    // SP phrase (Onyx: overdrive), or the star-note part of a phrase that
    // gives none (app::PreviewScene::cancelled_sp_star_spans)
    Toggle overdrive = Toggle::Empty;
    Toggle solo = Toggle::Empty;
    // Clone Hero's drum lanes, one span field per pad (a lane is on in every
    // pad it lights at once). drum_lane_field names each pad's field.
    Toggle drum_lane_red = Toggle::Empty;
    Toggle drum_lane_yellow = Toggle::Empty;
    Toggle drum_lane_blue = Toggle::Empty;
    Toggle drum_lane_green = Toggle::Empty;
    Toggle fill = Toggle::Empty;        // an offered fill (drawn like Onyx's BRE)
    Toggle fill_taken = Toggle::Empty;  // Hydra: a fill the path activates on
    Toggle fill_ghost = Toggle::Empty;  // Hydra: a fill the ghost path activates on
    Toggle sp_active = Toggle::Empty;   // Hydra: the path's active SP window
    Toggle fill_lane = Toggle::Empty;   // Hydra: the activated fill's lit lane
    std::optional<app::PreviewBeatKind> beat;

private:
    // TrackState writes the lit lane's pad and make_lane_bounds reads it;
    // tests read it through a door (tests/doors/track_instant_door.h).
    friend class TrackState;
    friend struct TrackInstantTestDoor;
    std::optional<Pad> fill_lane_pad;  // which lane, while fill_lane != Empty
};

// The span field holding `pad`'s drum lane, for make_toggle_bounds.
inline Toggle TrackInstant::*drum_lane_field(Pad pad) {
    switch (pad) {
        case Pad::Red:    return &TrackInstant::drum_lane_red;
        case Pad::Yellow: return &TrackInstant::drum_lane_yellow;
        case Pad::Blue:   return &TrackInstant::drum_lane_blue;
        case Pad::Green:  return &TrackInstant::drum_lane_green;
    }
    return &TrackInstant::drum_lane_red;
}

struct TrackStateOptions {
    bool pro = true;  // false: every pad draws as a tom (Onyx's 4-lane mode)

    friend bool operator==(const TrackStateOptions& a, const TrackStateOptions& b) {
        return a.pro == b.pro;
    }
    friend bool operator!=(const TrackStateOptions& a, const TrackStateOptions& b) {
        return !(a == b);
    }
};

// A [t1, t2) stretch of the visible window with one span state, from
// make_toggle_bounds.
struct ToggleSpan {
    double t1 = 0.0, t2 = 0.0;
    bool on = false;
};

// A [t1, t2) stretch of the visible window where the activated fill's lane is
// lit, and which pad it lights, from make_lane_bounds.
struct LaneSpan {
    double t1 = 0.0, t2 = 0.0;
    Pad pad = Pad::Red;
};

// Onyx's makeToggle for one span field: the state of the span at time t,
// given its [start, end] intervals. Built once, it answers any time in any
// order. At t it needs three facts: does
// some interval start at t, does some end at t, and is t strictly inside some
// interval. Inside wins (an edge inside another interval of the same span is
// not an edge of the merged span: the span simply goes on), then start and
// end together are a Restart, then Start, then End, else Empty.
class SpanSweep {
public:
    SpanSweep() = default;  // no intervals: Empty everywhere
    explicit SpanSweep(const std::vector<std::pair<double, double>>& intervals);
    Toggle at(double t) const;

private:
    std::vector<double> starts_, ends_, zeros_;  // well-formed intervals only
    std::vector<double> all_starts_, all_ends_;  // every interval's edges
};

// The sp_active field's state at time t, from the path's SP windows (each
// activation's sp_window, in seconds). It keeps no rule of its own: each
// window is asked app::sp_running_in at t and at the double just before t.
// Those answers say whether t is inside a window, starts one or ends one,
// and SpanSweep's Toggle order turns the three into the state.
class SpRunSweep {
public:
    SpRunSweep() = default;  // no windows: Empty everywhere
    explicit SpRunSweep(std::vector<std::pair<double, double>> windows)
        : windows_(std::move(windows)) {}
    Toggle at(double t) const;

private:
    std::vector<std::pair<double, double>> windows_;
};

// The instants one frame draws, near < t < far, as a view into the track
// state: nothing is copied. When no instant falls inside, it holds one
// synthesized instant at the window's midpoint instead (Onyx's zoomMap
// fallback). Valid while the TrackState it came from is alive and unchanged.
class TrackWindow {
public:
    TrackWindow(const TrackInstant* first, const TrackInstant* last)
        : first_(first), last_(last) {}
    explicit TrackWindow(TrackInstant synthesized) : synth_(std::move(synthesized)) {}

    const TrackInstant* begin() const { return synth_ ? &*synth_ : first_; }
    const TrackInstant* end() const { return synth_ ? &*synth_ + 1 : last_; }
    std::reverse_iterator<const TrackInstant*> rbegin() const {
        return std::reverse_iterator<const TrackInstant*>(end());
    }
    std::reverse_iterator<const TrackInstant*> rend() const {
        return std::reverse_iterator<const TrackInstant*>(begin());
    }
    size_t size() const { return static_cast<size_t>(end() - begin()); }
    bool empty() const { return size() == 0; }
    const TrackInstant& front() const { return *begin(); }
    const TrackInstant& operator[](size_t i) const { return begin()[i]; }

private:
    const TrackInstant* first_ = nullptr;
    const TrackInstant* last_ = nullptr;
    std::optional<TrackInstant> synth_;
};

class TrackState {
public:
    TrackState() = default;

    const std::vector<TrackInstant>& instants() const { return instants_; }

    // Onyx's zoomMap: the instants with near < t < far. When none fall inside,
    // one synthesized instant at the window's midpoint carries the
    // ongoing/absent state of every span so the floor and lanes still draw.
    TrackWindow window(double near_s, double far_s) const;

    // The state of every span at t (no notes, no beat), from the same lookup
    // the instants were filled from. window() uses it for the empty-window
    // fallback.
    TrackInstant synthesize(double t) const;

    // Onyx's makeToggleBounds over one span field: consecutive spans covering
    // [near, far] with that field on or off, adjacent equal states merged.
    std::vector<ToggleSpan> make_toggle_bounds(const TrackWindow& win,
                                               double near_s, double far_s,
                                               Toggle TrackInstant::*field) const;

    // The stretches of [near, far] where the activated fill's lane is lit,
    // each with the pad it lights. They cover the same time as
    // make_toggle_bounds's lit fill_lane stretches, but a change of pad at an
    // instant ends one stretch and starts the next, so two taken fills that
    // touch each light their own lane. A stretch entering the window takes
    // the pad in force before it: the pad of the last instant at or before
    // near.
    std::vector<LaneSpan> make_lane_bounds(const TrackWindow& win, double near_s,
                                           double far_s) const;

    // The fill lit at time t, offered or taken, as its index into the
    // scene's fills; none when no fill is lit there. "Lit" is the highway's
    // own reading of the fill and fill_taken sweeps (toggle_on_after of their
    // state at t, as make_toggle_bounds walks them), so the answer matches
    // the strip drawn on screen. Which of the lit intervals is named follows
    // LaneSweep::at; a taken fill answers before an offered one, as it draws
    // over it. A hidden fill is never lit.
    std::optional<size_t> fill_at(double t) const;

private:
    friend TrackState build_track_state(const app::PreviewScene&, const TrackStateOptions&);
    friend void rebuild_overlay_fields(TrackState&, const app::PreviewScene&);

    using Interval = std::pair<double, double>;  // [start, end] seconds
    struct LaneInterval {
        Interval span;
        Pad pad;
    };

    // Which interval of a list holds a time; the rule is in LaneSweep::at.
    // The activated fill's lane pad (lane_pad) and the fill a time falls in
    // (fill_at) both ask it. Holds its own copy of the spans, so a copied
    // TrackState reads its own.
    class LaneSweep {
    public:
        LaneSweep() = default;
        explicit LaneSweep(std::vector<Interval> ivs) : ivs_(std::move(ivs)) {}
        std::optional<size_t> at(double t) const;  // index into fill_lane_

    private:
        std::vector<Interval> ivs_;
    };

    // Every span field's lookup, built from the final intervals by
    // sweep_span_fields. The one answer to "the state of a span at t":
    // set_span_fields reads it for the instants and for synthesize.
    struct FieldSweep {
        SpanSweep overdrive, solo, fill, fill_taken, fill_ghost, fill_lane;
        SpRunSweep sp_active;  // asks the one SP-running rule, app::sp_running_in
        std::array<SpanSweep, kPads.size()> drum_lane;  // indexed by Pad
        LaneSweep lane_pad;
        LaneSweep fill_pick, fill_taken_pick;  // over fill_ and fill_taken_
    };

    std::vector<TrackInstant> instants_;
    // One entry per instant: the time the instant would have from the scene's
    // path-free moments alone (its notes, its beat, SP phrase, solo and drum
    // lane edges), or NaN when only overlay edges put it there. This is what
    // lets merge_overlay_edges drop an old overlay's instants and restore the
    // time of the ones it keeps.
    std::vector<double> base_t_;
    std::vector<Interval> overdrive_, solo_, fill_, fill_taken_, fill_ghost_, sp_active_;
    // Each fill_ and fill_taken_ interval's index into the scene's fills,
    // entry for entry.
    std::vector<size_t> fill_scene_, fill_taken_scene_;
    // The drum lanes' spans, one list per pad (indexed by Pad). Path-free.
    std::array<std::vector<Interval>, kPads.size()> drum_lane_;
    std::vector<LaneInterval> fill_lane_;
    std::vector<Interval> fill_lane_ivs_;  // fill_lane_'s spans alone, built once
    FieldSweep sweep_;

    // The overlay's intervals (fill, fill_taken, fill_ghost, sp_active,
    // fill_lane), cleared and rebuilt from the scene's fill states, ghost
    // fills and activations.
    void set_overlay_intervals(const app::PreviewScene& scene);
    // Merge the overlay's edges into the path-free instants (dropping any
    // instant only an old overlay made), then sweep every span field.
    // Only rebuild_overlay_fields calls it; build_track_state goes through that.
    void merge_overlay_edges();
    // Build sweep_ from the intervals, then set every instant's span fields
    // from it.
    void sweep_span_fields();
    // An instant's span fields at its own time, from sweep_.
    void set_span_fields(TrackInstant& inst) const;

    // The first instant with t > near_s (Onyx's zoomMap's lower bound).
    std::vector<TrackInstant>::const_iterator first_after(double near_s) const;
};

// Build the timeline from a scene. SP phrases, solos, drum lanes and fills end
// kSpanEndTicks past their last note (through scene.timing), so that note reads as inside
// and a note on the next tick reads as outside (Hydra marks a phrase by its
// last note; Onyx's phrase extends past it). A scene with spans must carry
// its timing; build_preview_scene always sets it, and a scene with spans but
// no timing throws std::invalid_argument. Active SP
// windows end exactly at the window's end (Activation::window_end_tick). Offered fills drive `fill` and taken
// ones `fill_taken`; hidden fills produce no intervals at all, since the game
// would never have shown them. The ghost path's fills drive `fill_ghost` over
// the windows the scene gives them (ghost_fill_spans), whatever their state.
// The activated fill's lane comes from the activation
// at the fill's end note.
TrackState build_track_state(const app::PreviewScene& scene, const TrackStateOptions& opts);

// Swap a timeline's path overlay for `scene`'s, keeping everything else. The
// overlay is the fill, fill_taken, fill_ghost, sp_active and fill_lane spans
// (they read the fill states, ghost fills and activations, see
// app::apply_preview_overlay). `state` must
// have been built by build_track_state from a scene with the same path-free
// half as `scene` (same notes, beats, SP phrases, solos, drum lanes, fill
// windows and timing), under the options `state` should keep. The result equals
// build_track_state(scene, those options): instants only the old overlay put
// there are dropped, the new overlay's edges become instants, and every
// instant's span fields are swept again. Notes and beats are moved, never
// rebuilt.
void rebuild_overlay_fields(TrackState& state, const app::PreviewScene& scene);

}  // namespace hydra::render

#endif  // HYDRA_RENDER_TRACK_STATE_H
