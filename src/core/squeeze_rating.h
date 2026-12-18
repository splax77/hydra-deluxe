// Squeeze rating — how frontend timing error carries to an activation's
// deactivation node, and how the resulting squeezes are judged for display.
//
// One home for all of it: the transfer scales, which scale directions
// matter, which multiplier governs a note, and what its margin is worth on
// the nominal two-hit scale. The search never reads
// the judgement side; difficulty and the ms filter stay raw gap ms (see
// core/model.h).
//
// The deactivation node itself is not worked out here. The search stamps it
// onto every activation it produces, and everything below reads it through
// Activation::deact_tick.
//
// Production code calls rate_activation() for the details display and
// frontend_transfer_scales() for the engine's copy-out stamp, read from the
// stored SP-end steps, so a record's stored ratios and a live recompute
// agree. The Dynamic Hit Window row and the hydra_replay schedule tool read
// stored_scale and squeeze_multiplier, and the schedule tool also reads
// step_transfer_scale. The details display also reads
// is_scaled, PricedScale, kScaleIdentityDigits and
// nominal_budget_ms; the report and Backend rows read the timing tiers
// (timing_tiers, tier_for, beyond_tier, none_tier, beyond_edge_ms); the
// replay dump reads steady_spans. Every other function below is internal,
// declared only so its own tests can reach.

#ifndef HYDRA_CORE_SQUEEZE_RATING_H
#define HYDRA_CORE_SQUEEZE_RATING_H

#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/model.h"
#include "core/rules.h"
#include "core/timing.h"

namespace hydra {

// ---- transfer scales ------------------------------------------------------

// An activation's transfer scales, all from stored ticks: `post` at the
// deact node, and one per SqIn (in sqinouts order) at the end that SqIn's
// offset was measured from. Nothing is stepped back from D.
struct ActTransferScales {
    TransferScale post;

    // Squeeze `k` of `act`'s own scale, found at its SqIn rank (sqin_rank).
    // `act` is the activation these scales were built from. Unset for a
    // SqOut, or when `act` has no squeeze `k`.
    std::optional<TransferScale> sqin(const Activation& act, size_t k) const;
    // How many SqIn scales there are: one per SqIn of the activation.
    size_t sqin_count() const { return sqins.size(); }
    // Calls `f(scale, read)` for each SqIn's scale beside the entry of
    // `reads` at the same SqIn rank, in list order, stopping at the shorter
    // list. ActivationRating::sqins_read is the list it pairs with.
    template <class Read, class F>
    void each_sqin_with(const std::vector<Read>& reads, F f) const {
        for (size_t i = 0; i < sqins.size() && i < reads.size(); ++i) f(sqins[i], reads[i]);
    }

private:
    // The two writers, which build the list in SqIn order.
    friend std::optional<ActTransferScales> frontend_transfer_scales(const Activation& act,
                                                                     const SongTiming& timing);
    friend std::optional<ActTransferScales> stored_transfer_scales(const Activation& act);

    std::vector<TransferScale> sqins;
};

// The transfer scale between two ticks: mspm(end)/mspm(anchor), probed at
// the tick (late direction) and tick-1 (early direction). nullopt when any
// of the four measure lengths is not a positive finite number.
std::optional<TransferScale> transfer_scale_between(int64_t anchor_tick,
                                                    int64_t end_tick,
                                                    const SongTiming& timing);

// The step scale: the transfer scale of step `step_index` (Activation::sp_end_step),
// transfer_scale_between from the note that moves that step's end
// (Activation::end_anchor_tick) to that end. The one owner of a step's
// ratio; frontend_transfer_scales reads every stored scale through it.
// nullopt for a step index past the list's end, or when
// transfer_scale_between gives none.
std::optional<TransferScale> step_transfer_scale(const Activation& act,
                                                 size_t step_index,
                                                 const SongTiming& timing);

// The activation's transfer scales, from the stored SP-end steps only, each
// through step_transfer_scale: `post` for the last step, each SqIn for the
// step Activation::squeeze_end_step(k) names. The engine stamps the stored
// scales through this function at copy-out. nullopt when the steps are
// empty, a SqIn has no step, or a measure length is not a positive finite
// number.
std::optional<ActTransferScales> frontend_transfer_scales(const Activation& act,
                                                          const SongTiming& timing);

// The scales the search stored on the activation (transfer_post and each
// SqIn's transfer), or nothing when any one is unknown: all or nothing, so a
// reader never mixes a stored scale with a missing one (D4).
std::optional<ActTransferScales> stored_transfer_scales(const Activation& act);

// How far, in ms, a transfer scale between an anchor tick and an end tick
// stays exact: on each side of each tick, the distance to the nearest tick
// where the measure length in ms (ms_per_measure_at's two inputs, the tempo
// and the count's ticks per measure) changes value. transfer_scale_between
// probes the late side at the tick and the early side at tick - 1, so a
// change exactly on the tick starts the late side's section: it bounds
// neither side, and each side measures to the next change past the tick. A
// side with no change on it is unset. The dump writes these beside the end's
// ratios (tools/replay_json.cpp).
struct SteadySpans {
    std::optional<double> before_anchor_ms;
    std::optional<double> after_anchor_ms;
    std::optional<double> before_end_ms;
    std::optional<double> after_end_ms;
};
SteadySpans steady_spans(int64_t anchor_tick, int64_t end_tick, const SongTiming& timing);

// The same two sides around a moment `at_ms` that need not sit on a tick,
// such as an end a lead has moved: back to the last change strictly before
// it and on to the first change strictly after it, each unset when there is
// none. The schedule's read ranges around a planned end read it
// (tools/replay_schedule.cpp, end_link).
std::pair<std::optional<double>, std::optional<double>> steady_spans_at_ms(double at_ms,
                                                                           const SongTiming& timing);

// ---- rating pieces --------------------------------------------------------

// The identity transfer scale, x1.00: frontend timing that stretches nothing.
constexpr double kIdentityScale = 1.0;

// A backend squeeze's raw ms mapped onto the nominal budget the ratings
// assume (nominal_budget_ms). With frontend timing scaling by r at the SP
// end, the real combined squeeze budget is squeeze_budget_ms(r) instead,
// so a raw |offset| is rescaled by nominal_budget_ms over squeeze_budget_ms
// at r. The timing step (kTimingStepMs) cancels in that ratio.
double effective_backend_ms(double offset_ms, double transfer_r);
double squeeze_budget_ms(double transfer_r);
// The two-hit budget at the identity scale: squeeze_budget_ms at
// kIdentityScale. The Insane+ cutoff and the "normal scale" tooltip read it.
double nominal_budget_ms();

// A multiplier counts as no scale when it is less than the tolerance away
// from 1; at the tolerance or beyond it is scaled. The user chose a
// thousandth (docs/audit/2026-10-03-fix-decisions.md, D256): MIDI files store
// tempos in whole microseconds, so two bars meant to be equal can differ by a
// few parts per million, and that rounding must not show as a scale.
constexpr double kScaleIdentityTolerance = 1e-3;
// The stored double of a decimal like 1.001 can sit just under the
// tolerance's distance from 1. Near 1 that storage error is at most half a
// unit in the last place of the multiplier, below one machine epsilon, so
// the comparison gives back that much and no more.
constexpr double kScaleStorageAllowance = std::numeric_limits<double>::epsilon();
// The smallest distance from 1 that is_scaled counts as scaled.
constexpr double kScaledMinDistance = kScaleIdentityTolerance - kScaleStorageAllowance;
inline bool is_scaled(double r) { return std::abs(r - kIdentityScale) >= kScaledMinDistance; }

// The most decimals the scale line needs so a scaled multiplier never prints
// as 1: rounding to d decimals moves a value by at most half a unit,
// 0.5 * 10^-d, and a scaled value sits at least kScaledMinDistance from 1,
// so d must bring half a unit strictly below that distance. Derived from the
// tolerance, so lowering it raises this (1e-3 gives 3).
constexpr int kScaleIdentityDigits = [] {
    int digits = 0;
    double half_unit = 0.5;
    while (half_unit >= kScaledMinDistance) {
        half_unit /= 10.0;
        ++digits;
    }
    return digits;
}();

// ---- the multiplier a squeeze or a row reads -------------------------------
// The one owner of which stored multiplier belongs to a squeeze or a Backend
// timings row, which side of it counts, and whether that side is worth
// showing. The badge's safe sum (squeeze_window_ends), the rating below and
// the hydra_replay schedule tool all ask it.

// Which way a note is pressed off its chart time. squeeze_presses
// (core/note_window.h) says which way each of a squeeze's two notes goes, and
// transfer_side gives the number on that side of a stored scale.
enum class Press { Early, Late };

// Where the end at `end_tick` lands, in ms, once the note at `anchor_tick`
// that moves it is judged `lead_ms` off its own time, early or late as
// `press` says. Star Power runs a whole number of measures on the continuous
// count (MeasureCount), so the end stays the same measures past the moved
// press: the press time turns into a measure position, the end is that many
// measures on, and that turns back into ms, across every tempo and time
// signature change between. transfer_scale_between is this rule's slope at a
// lead of zero, so inside the steady spans the end moves exactly the ratio
// times the lead. A lead of zero gives the end's own time. Off the scoring
// surface, like measures_at_tick_f: it never feeds the graph or a record.
double end_at_lead_ms(int64_t anchor_tick, int64_t end_tick, Press press, double lead_ms,
                      const SongTiming& timing);

// The same for step `step_index` (Activation::sp_end_step), from the note that
// moves that step's end (Activation::end_anchor_tick) to that end: the pair
// step_transfer_scale reads. Unset for a step index past the list's end.
std::optional<double> step_end_at_lead_ms(const Activation& act, size_t step_index, Press press,
                                          double lead_ms, const SongTiming& timing);

// One stored multiplier, priced: the stored scale with both sides, the side
// that counts, and the number on that side.
struct PricedScale {
    TransferScale stored;  // the squeeze's or row's stored scale, both sides
    Press press;           // the side that counts
    double ratio;          // the number on that side of `stored`
    // Whether the screen shows this multiplier: is_scaled of `ratio`. The
    // scale lines, the eff. figures and the Effective line all read it.
    bool shown() const;
    // The multiplier a squeeze's safe sum counts (squeeze_window_ends):
    // `ratio` when shown(), else exactly kIdentityScale. The user's ruling of
    // 2026-10-21 counts a scale less than .001 from 1 as no scale, so a
    // hidden one never moves the badge's figure. Both games' rows read it.
    double counted_ratio() const;
};

// Squeeze `k`'s stored scale: Activation::transfer_post for a squeeze out,
// the squeeze's own stored scale (SPSqueeze::set_transfer) for a squeeze in.
// Unset when that scale is unset or `act` has no squeeze `k`. The one reader
// of a squeeze's own scale.
const std::optional<TransferScale>& stored_scale(const Activation& act, size_t k);

// Squeeze `k`'s multiplier: its stored_scale, priced on the side of its
// anchor's press (squeeze_presses). The badge's rule, used as it is. Unset
// when the stored scale is unset.
std::optional<PricedScale> squeeze_multiplier(const Activation& act, size_t k);

// One Backend timings row's multiplier. The squeezed-out row
// (Activation::is_sqout_backend) is its squeeze out's note, so it is that
// squeeze's squeeze_multiplier. A plain row is priced on
// Activation::transfer_post, on the early side when the engine counts it
// without a squeeze (core::counted_without_squeeze, with `leeway_ms` and the
// row's forced_sp_points) and on the late side when it does not. Unset when
// the row has no offset or the
// scale it reads is unset.
std::optional<PricedScale> row_multiplier(const Activation& act, const BackendSqueeze& row,
                                          double leeway_ms);

// One note's rating at a Star Power end. Which side of the end's scale
// governs is the owner's answer above (squeeze_multiplier, row_multiplier);
// the rating only reads it.
struct NoteRating {
    bool early = false;                  // which side of the end's TransferScale governs
    double scale = kIdentityScale;       // that side's stored multiplier, full precision
    double budget_ms = 0.0;              // squeeze_budget_ms(scale)
    std::optional<double> effective_ms;  // set exactly when PricedScale::shown()
};

// offset_ms: the note's ms minus the deact node's ms (negative = before it).
// priced: the note's multiplier, from squeeze_multiplier or row_multiplier.
NoteRating rate_note(double offset_ms, const PricedScale& priced);

// ---- rate_activation ------------------------------------------------------

// One backend table row, resolved: the display row, whether it is the
// squeezed-out note, and its rating at the deact-node end. A row with no
// offset keeps the default rating (x1.00, no figure).
struct BackendRating {
    BackendSqueeze row;
    bool squeezed_out = false;
    // Left at its defaults when the row has no offset or the activation's
    // scales are unknown: then budget_ms is 0.0 and scale x1.00, not real
    // values. Read them only behind effective_ms.
    NoteRating note;
};

// Whether the frontend decides this row: it was squeezed out, or the engine
// does not count it without a squeeze (core::counted_without_squeeze, the
// row's forced_sp_points included). The overfill
// warning fires only for an activation that has such a row or a SqIn/SqOut.
bool is_frontend_decided(const BackendRating& row, double backend_leeway_ms);

// Which sides of one end's TransferScale the owner priced (PricedScale::press),
// gathered over the rows and squeezes measured from that end.
struct SidesRead {
    bool early = false;
    bool late = false;
};

// The full transfer-scale story for one activation, as the details display
// tells it.
struct ActivationRating {
    // The scales the search stored on the activation (transfer_post and
    // each SqIn's transfer), through stored_transfer_scales. Unset when any
    // one is unknown: then no row or SqIn gets a figure (D4).
    std::optional<ActTransferScales> scales;
    // The sides the backend rows and the squeeze out read of scales->post,
    // and one entry per SqIn scale of `scales`, in SqIn order, for the side
    // its SqIn read. Empty when scales is unset. A row with no offset, or
    // anything on an activation with unknown scales, reads nothing.
    SidesRead post_read;
    std::vector<SidesRead> sqins_read;
    // True when the SP cap clamped this activation's window AND the frontend
    // decides at least one of its squeezes: any SqIn/SqOut, or any row
    // is_frontend_decided accepts. Drives the overfill warning.
    bool cap_clamped = false;
    // One entry per act.display_backends() row, in that order.
    std::vector<BackendRating> backends;
    // One entry per act.sqinouts, in that order: a SqIn's figure, rated at
    // its own stored scale. Always empty for a SqOut, whose note is its
    // squeezed-out backend row and is rated there.
    std::vector<std::optional<double>> note_effective_ms;
};

// The display's whole view of an activation's squeezes: it builds the backend
// rows itself (act.display_backends()), so the caller renders and nothing
// more. It reads the scales the search stored on the activation. Backend
// rows are judged at the post (deact-node) end, each SqIn phrase note at
// its own end's scale.
// backend_leeway_ms: Rules::backend_leeway_ms. A plain row less than this
// past the deact node is counted by the engine, so it is not a late squeeze.
ActivationRating rate_activation(
    const Activation& act,
    double backend_leeway_ms = core::default_rules().backend_leeway_ms);

// ---- timing tiers ---------------------------------------------------------

// The report's timing tiers: raw squeeze ms banded against the two-hit
// budget (nominal_budget_ms), quarters of it after the kDifficultMs
// "Normal" floor. kTimingStepMs sets those quarters. In payload order.
// `cutoff` is the band's upper edge, and a timing exactly on it belongs to
// this band, not the next (D48 Q3): 2.0 ms is Normal, and a timing exactly
// on the two-hit budget is Insane+. It is unset for the open "Beyond" band
// and the "None" (no squeeze) entry.
struct TimingTier { const char* name; const char* tok; std::optional<double> cutoff; };

// The ladder timing_tiers builds. A range for walks every tier in payload
// order: the banded tiers from the lowest up, then Beyond, then None. It has
// no index, so the two open bands are reached only through beyond_tier and
// none_tier, and a tier's position only through place.
class TimingLadder {
public:
    // A forward walk over the ladder; it offers no index.
    class const_iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = TimingTier;
        using difference_type = std::ptrdiff_t;
        using pointer = const TimingTier*;
        using reference = const TimingTier&;

        const_iterator() = default;
        reference operator*() const { return ladder_->at_place(place_); }
        pointer operator->() const { return &ladder_->at_place(place_); }
        const_iterator& operator++() {
            ++place_;
            return *this;
        }
        const_iterator operator++(int) {
            const_iterator was = *this;
            ++place_;
            return was;
        }
        friend bool operator==(const const_iterator& a, const const_iterator& b) {
            return a.ladder_ == b.ladder_ && a.place_ == b.place_;
        }
        friend bool operator!=(const const_iterator& a, const const_iterator& b) { return !(a == b); }

    private:
        friend class TimingLadder;
        const_iterator(const TimingLadder* ladder, std::size_t place) : ladder_(ladder), place_(place) {}
        const TimingLadder* ladder_ = nullptr;
        std::size_t place_ = 0;
    };

    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, size()); }
    // How many tiers the ladder holds, the two open bands included.
    std::size_t size() const { return banded_.size() + 2; }
    // The lowest band, the one whose edge is the difficult floor.
    const TimingTier& first() const { return banded_.front(); }
    // A tier's position in payload order, found by its name; nullopt when no
    // tier has that name. The Timing column sorts on it.
    std::optional<std::size_t> place(std::string_view name) const;

private:
    TimingLadder(std::vector<TimingTier> banded, TimingTier beyond, TimingTier none)
        : banded_(std::move(banded)), beyond_(beyond), none_(none) {}
    const TimingTier& at_place(std::size_t place) const;

    std::vector<TimingTier> banded_;  // each with a cutoff, lowest first
    TimingTier beyond_;
    TimingTier none_;

    friend TimingLadder timing_tiers();
    friend const TimingTier& beyond_tier(const TimingLadder& tiers);
    friend const TimingTier& none_tier(const TimingLadder& tiers);
};

TimingLadder timing_tiers();

// The ladder's two open bands, the one answer to which entries they are:
// Beyond, past the last cutoff, and None, a path with no squeeze. tier_for
// labels with them, the report's tiles count the Beyond rows and the path
// report view names both.
const TimingTier& beyond_tier(const TimingLadder& tiers);
const TimingTier& none_tier(const TimingLadder& tiers);

// (label, token) for a timing in ms on a timing_tiers ladder, e.g.
// (Extreme, t2); nullopt reads None. The one lookup on the ladder: the
// report labels each path's hardest squeeze with it, and
// BackendSqueeze::summarystr each Backend timings row.
std::pair<std::string, std::string> tier_for(const std::optional<double>& ms,
                                             const TimingLadder& tiers);

// Where the report's "Beyond" tier starts: the last finite cutoff of
// timing_tiers. The footer and the page script both print this number.
double beyond_edge_ms();

}  // namespace hydra

#endif  // HYDRA_CORE_SQUEEZE_RATING_H
