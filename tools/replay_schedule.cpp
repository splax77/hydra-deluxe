#include "replay_schedule.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>

#include "app/song_length.h"     // song_length_ms, the one song end (D255)
#include "core/backend_value.h"   // paid_by_sp and paid_by_sp_walk, the SP edge and pay at an end
#include "core/pad_order.h"       // same_pad_walk, notes_on_pad and pad_press_order_failure (TM-50)
#include "core/scoring.h"         // sqout_late_notes, forced_on
#include "core/squeeze_rating.h"  // steady_spans, step_transfer_scale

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

namespace {

// A gem's band with both edges' strictness: core's Band holds the front
// edge's, and a same-pad walk's span (WalkSpan) may also make the back edge
// strict, which `to_strict` holds.
struct GemBand {
    Band band;
    bool to_strict = false;
};

bool same_band(const GemBand& a, const GemBand& b) {
    return a.band.from_ms == b.band.from_ms && a.band.to_ms == b.band.to_ms &&
           a.band.from_strict == b.band.from_strict && a.to_strict == b.to_strict;
}

// Where both bands allow a press: the later front edge and the earlier back
// edge. Where both bands share an edge, the stricter one holds.
GemBand overlap_band(const GemBand& a, const GemBand& b) {
    GemBand out;
    if (a.band.from_ms != b.band.from_ms) {
        const GemBand& later = a.band.from_ms > b.band.from_ms ? a : b;
        out.band.from_ms = later.band.from_ms;
        out.band.from_strict = later.band.from_strict;
    } else {
        out.band.from_ms = a.band.from_ms;
        out.band.from_strict = a.band.from_strict || b.band.from_strict;
    }
    if (a.band.to_ms != b.band.to_ms) {
        const GemBand& earlier = a.band.to_ms < b.band.to_ms ? a : b;
        out.band.to_ms = earlier.band.to_ms;
        out.to_strict = earlier.to_strict;
    } else {
        out.band.to_ms = a.band.to_ms;
        out.to_strict = a.to_strict || b.to_strict;
    }
    return out;
}

// Whether no time is left inside `b`.
bool band_is_empty(const GemBand& b) {
    if (b.band.from_ms != b.band.to_ms) return b.band.from_ms > b.band.to_ms;
    return b.band.from_strict || b.to_strict;
}

}  // namespace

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
// schedule times no early hit, so whether the fill appears in the run is
// that function's answer too. The caller has checked that the two lists are
// the same length (check_skipped_fill_figures).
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

// The activating gem goes first because Chord::activation_note names the gem
// the game activates on. No engine owner groups the other gems, so they go
// as one press.
std::vector<std::vector<size_t>> press_groups(const std::vector<size_t>& places, std::optional<size_t> first) {
    if (places.empty()) return std::vector<std::vector<size_t>>(1);
    std::vector<std::vector<size_t>> groups;
    std::vector<size_t> rest;
    for (size_t p : places)
        if (!first || p != *first) rest.push_back(p);
    if (first && std::find(places.begin(), places.end(), *first) != places.end()) groups.push_back({*first});
    if (!rest.empty()) groups.push_back(std::move(rest));
    return groups;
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

nlohmann::json activation_json(const Activation& act, const ChordTimes& chords, const SongTiming& timing) {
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

    // One accessor per question (core/model.h): deact_tick is the node the
    // offsets and press timing measure from, window_end_tick where Star Power
    // is over as played.
    const std::optional<int64_t> deact = act.deact_tick();
    const std::optional<int64_t> window_end = act.window_end_tick();
    if (!deact) throw std::runtime_error(who + " has no SP-end steps, so its end is not known");
    const std::optional<int64_t> ready = act.sp_ready_tick();
    if (!ready)
        throw std::runtime_error(who + " has " + std::to_string(act.sp_meter()) +
                                 " stored bar arrivals, fewer than the activation level of " +
                                 std::to_string(kSpActivationBars) + ", so when its meter was ready is not known");

    nlohmann::json squeezes = nlohmann::json::array();
    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
        const SPSqueeze& q = act.sqinouts[k];
        const std::optional<int64_t> end = act.squeeze_end_tick(k);
        const std::optional<int64_t> anchor = act.squeeze_anchor_tick(k);
        const std::optional<int64_t> chord_tick = act.squeeze_chord_tick(k);
        const std::string what = who + "'s " + q.type_name() + " " + std::to_string(k);
        if (!chord_tick) throw std::runtime_error(what + " names no chord in the record");
        if (!end || !anchor) throw std::runtime_error(what + " has no end in the record");

        // The ratios as stored; stored_scale owns which one is this squeeze's.
        const std::optional<TransferScale>& ratio = stored_scale(act, k);
        if (!ratio) {
            // stored_scale returns the field itself, so the field it names is
            // read from its answer, not picked again by kind.
            const char* field = &ratio == &act.transfer_post ? "Activation::transfer_post" : "SPSqueeze::transfer";
            throw std::runtime_error(what + " has no stored ratio (" + field +
                                     " is unset), so its lead cannot be planned");
        }

        nlohmann::json one{{"index", k},
                           {"kind", q.type_name()},
                           {"offset_ms", q.offset()},
                           {"chord_tick", *chord_tick},
                           {"chord", or_null(chords.at(*chord_tick))},
                           {"end_tick", *end},
                           {"end_ms", ms_of(*end)},
                           {"anchor_tick", *anchor},
                           {"anchor_chord", or_null(chords.at(*anchor))},
                           {"ratio", scale_json(ratio)},
                           {"needs_no_timing", q.needs_no_timing()}};
        one["steady"] = spans_json(steady_spans(*anchor, *end, timing));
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
        {"sp_ready_tick", *ready},
        {"sp_ready_ms", ms_of(*ready)},
        {"deact_tick", *deact},
        {"deact_ms", ms_of(*deact)},
        {"window_end_tick", window_end ? nlohmann::json(*window_end) : nlohmann::json(nullptr)},
        {"window_end_ms", window_end ? nlohmann::json(ms_of(*window_end)) : nlohmann::json(nullptr)},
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
                             const ReplayResult& replay, const core::Rules& rules) {
    const ChordTimes chords = chord_times(song);
    const SongTiming& timing = song.timing();
    auto ms_of = [&](int64_t tick) { return timing.timecode(tick).ms(); };
    // Every case with no engine owner stops the schedule: it throws, so
    // hydra_replay writes no file and names the chord.
    auto stop = [](const std::string& line) { throw std::runtime_error(line); };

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
        nlohmann::json one = activation_json(act, chords, timing);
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
        stop("the replay has " + std::to_string(n) + " chords and the song " + std::to_string(sides.size()) +
             ", so the two inputs are not of one chart");

    // The gems the player sends for each chord: every gem, or a declined
    // chord's kept gems.
    std::vector<std::vector<size_t>> sent(n);
    for (size_t i = 0; i < n; ++i) {
        const ReplayChord& c = replay.chords[i];
        if (declined.count(c.tick) > 0) {
            sent[i] = kept_gems(song.sequence[i].chord, c.notes).places;
        } else {
            for (size_t k = 0; k < c.notes.size(); ++k) sent[i].push_back(k);
        }
    }
    auto sends = [&](size_t i, size_t gem) { return std::find(sent[i].begin(), sent[i].end(), gem) != sent[i].end(); };

    nlohmann::json chord_list = nlohmann::json::array();
    for (size_t i = 0; i < n; ++i) {
        const ReplayChord& c = replay.chords[i];
        // ReplayChord::notes is in Chord::note_list(true) order, so place k is
        // the same gem in both; lane_bit is the one answer to its pad.
        const std::vector<ChordNote> chart_notes = song.sequence[i].chord.notes(true);
        if (chart_notes.size() != c.notes.size())
            stop("chord " + std::to_string(c.index) + " has " + std::to_string(c.notes.size()) +
                 " gems in the replay and " + std::to_string(chart_notes.size()) +
                 " in the song, so the two inputs are not of one chart");
        nlohmann::json gems = nlohmann::json::array();
        for (size_t k = 0; k < c.notes.size(); ++k) {
            nlohmann::json g = replay_note_json(c.notes[k]);
            g["place"] = k;
            g["pad"] = lane_bit(chart_notes[k]);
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
        chord_list.push_back(std::move(row));
    }

    // Every skipped fill must sit on a chord, or the two inputs are not of
    // one chart.
    for (int64_t t : passed_over)
        if (!chords.at(t)) stop("no chord at skipped fill " + tick_text(t) + ", so the two inputs are not of one chart");

    auto valid = [&](int chord) { return chord >= 0 && static_cast<size_t>(chord) < n; };
    auto chord_name = [&](size_t i) { return "chord " + std::to_string(replay.chords[i].index); };

    // ---- each squeeze: its two judge times, its split and its anchor
    // The two hits are judged where the engine's split puts them
    // (squeeze_judge_times), and the squeeze press's band is the split's at
    // that same lead (split_at_lead).
    struct Timed {
        size_t act;
        size_t k;
        SqueezeGeometry g;
        SqueezeJudgeTimes t;
        SqueezeSplit split;
    };
    std::vector<Timed> timed;
    std::map<int, size_t> by_anchor;                         // anchor chord -> its one timed squeeze
    std::map<int, std::pair<size_t, size_t>> squeeze_at;     // squeeze chord -> (activation, squeeze)
    std::map<std::pair<size_t, size_t>, size_t> timed_of;    // (activation, squeeze) -> timed
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            // activation_json stopped on a squeeze with no chord, end or anchor.
            const std::string what = "the activation at " + tick_text(act.timecode.ticks()) + "'s squeeze " +
                                     std::to_string(k);
            const std::optional<int> cs = chords.at(*act.squeeze_chord_tick(k));
            const std::optional<int> ca = chords.at(*act.squeeze_anchor_tick(k));
            if (!cs || !ca || !valid(*cs) || !valid(*ca))
                stop(what + " names a squeezed or anchor tick with no chord among the replay's " +
                     std::to_string(n) + " chords, so the two inputs are not of one chart");
            if (squeeze_at.count(*cs) > 0) stop(chord_name(static_cast<size_t>(*cs)) + " is two squeezes; no rule times both");
            squeeze_at[*cs] = {a, k};
            // Whether the squeeze fits is Hydra's safe sum, the one the
            // Dynamic Hit Window row prints (squeeze_window_ends). A squeeze
            // Hydra marks not feasible cannot be played as Hydra plans it, so
            // it is never timed.
            const std::optional<WindowEnds> ends = squeeze_window_ends(act, k, chords, &timing, rules.sqout_rule);
            nlohmann::json& row = act_list[a]["squeezes"][k];
            row["safe_ms"] = ends ? nlohmann::json(ends->safe_ms) : nlohmann::json(nullptr);
            bool feasible = false;
            if (act.sqinouts[k].needs_no_timing()) {
                // No press is moved, so no overlap check runs; the one check
                // left is the forced squeezed-out chord (WindowEnds::forces_sqout).
                feasible = !(ends && ends->forces_sqout);
            } else {
                if (!ends)
                    stop(what + " has no safe sum (squeeze_window_ends gives none), so whether it fits is not known");
                feasible = !ends->is_short();
            }
            row["feasible"] = feasible;
            if (!feasible) {
                std::string why = "its safe sum is " + (ends ? std::to_string(ends->safe_ms) + " ms" : std::string("not known"));
                if (ends && ends->overlap_chord)
                    why += ", and its overlap check finds " + chord_name(static_cast<size_t>(*ends->overlap_chord)) +
                           " cannot be hit";
                if (ends && ends->forces_sqout) why += ", and it forces its window's squeezed-out chord";
                stop(chord_name(static_cast<size_t>(*cs)) + " is " + what + " (a " + act.sqinouts[k].type_name() +
                     ", anchor " + chord_name(static_cast<size_t>(*ca)) + "), and Hydra marks it not feasible (" +
                     why + ", squeeze_window_ends), so the path cannot be played as Hydra plans it");
            }
            if (act.sqinouts[k].needs_no_timing()) continue;
            const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, chords, timing);
            if (!g)
                stop(chord_name(static_cast<size_t>(*cs)) + " is " + what +
                     ", which needs timing, and the engine builds no geometry for it (squeeze_geometry), so its "
                     "press time is not known");
            if (const auto other = by_anchor.find(g->anchor_chord); other != by_anchor.end())
                stop("anchor " + chord_name(static_cast<size_t>(g->anchor_chord)) + " leads two squeezes, " +
                     chord_name(static_cast<size_t>(timed[other->second].g.squeeze_chord)) + " and " +
                     chord_name(static_cast<size_t>(g->squeeze_chord)) +
                     "; no engine owner times one anchor for both");
            const SqueezeJudgeTimes t = squeeze_judge_times(*g);
            timed_of[{a, k}] = timed.size();
            by_anchor[g->anchor_chord] = timed.size();
            timed.push_back({a, k, *g, t, split_at_lead(*g, t.lead_ms)});
        }
    }

    for (const Timed& q : timed) {
        nlohmann::json& row = act_list[q.act]["squeezes"][q.k];
        row["anchor_aim_ms"] = q.split.anchor_aim_ms;
        row["squeeze_aim_ms"] = q.split.squeeze_aim_ms;
        row["anchor_room_ms"] = q.split.anchor_room_ms;
        row["squeeze_room_ms"] = q.split.squeeze_room_ms;
        row["planned_end_ms"] = q.split.planned_end_ms;
        row["aim_end_ms"] = q.split.aim_end_ms;
    }

    // ---- each activation's final end as its anchor's lead moves it
    // The final end moves with its anchor's lead, early or late, at the last
    // step's own scale (end_shift_ms). A plain-pressed anchor leaves it as
    // stored.
    std::vector<double> final_shift(acts.size(), 0.0);
    std::vector<std::optional<int>> final_anchor(acts.size());
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        if (const std::optional<int64_t> t = act.deact_anchor_tick()) final_anchor[a] = chords.at(*t);
        if (!final_anchor[a] || by_anchor.count(*final_anchor[a]) == 0 || act.sp_end_steps.empty()) continue;
        const Timed& led = timed[by_anchor.at(*final_anchor[a])];
        const size_t last = act.sp_end_steps.size() - 1;
        const std::optional<TransferScale> own = step_transfer_scale(act, last, timing);
        if (!own) {
            if (led.t.lead_ms > 0.0)
                stop("the activation at " + tick_text(act.timecode.ticks()) + "'s final end moves with anchor " +
                     chord_name(static_cast<size_t>(*final_anchor[a])) +
                     ", which is led off its time, and its last SP-end step has no scale (step_transfer_scale "
                     "gives none), so where that end lands is not known");
            continue;
        }
        const Press way = led.g.anchor_press;
        final_shift[a] = end_shift_ms(way, moving_side(way, *own), &timing, act.end_anchor_tick(last),
                                      act.sp_end_steps[last].end_tick, led.t.lead_ms);
    }
    // The activation a payment names, by its place in path order.
    auto act_of = [&](int64_t act_tick, size_t i) {
        const auto an = act_number.find(act_tick);
        if (an == act_number.end())
            stop(chord_name(i) + " is paid by a window at " + tick_text(act_tick) +
                 " that is not one of the path's activations, so the two inputs are not of one path");
        return an->second;
    };

    // ---- rule 8: a chord paid inside on a Star Power end, or just after it
    // A payment whose offset is zero or more (on the end, or after it under
    // the leeway) must be judged by that end, as its anchor's lead moved it.
    // Unset when no payment is; the activation and that end otherwise.
    auto rule8_end = [&](size_t i) -> std::optional<std::pair<size_t, double>> {
        std::optional<std::pair<size_t, double>> out;
        for (const ReplayPayment& p : replay.chords[i].paid_by) {
            if (p.offset_ms < 0.0) continue;
            const size_t a = act_of(p.act_tick, i);
            if (acts[a]->deact_tick() != std::optional<int64_t>(p.deact_tick))
                stop(chord_name(i) + "'s payment names the end at " + tick_text(p.deact_tick) +
                     ", and its activation's deactivation node is another tick; the replay and the path give two "
                     "ends");
            const double end = ms_of(p.deact_tick) + final_shift[a];
            if (out && out->second != end)
                stop(chord_name(i) + " is paid on two Star Power ends, at " + std::to_string(out->second) + " and " +
                     std::to_string(end) + " ms; no press is judged by both");
            out = std::pair<size_t, double>{a, end};
        }
        return out;
    };

    // The activating note goes first on an activation's chord
    // (Chord::activation_note names it).
    auto flagged = [&](size_t i) -> std::optional<size_t> {
        const ReplayChord& c = replay.chords[i];
        if (act_number.count(c.tick) == 0 || c.notes.empty()) return std::nullopt;
        const NoteColor top = song.sequence[i].chord.activation_note().colortype;
        for (size_t k = 0; k < c.notes.size(); ++k)
            if (c.notes[k].color == top) return k;
        return std::nullopt;
    };

    // A chord that gets no press: a skipped fill with no gem left to send
    // (D354 item 1); its chord row already says it is declined. A timed
    // squeeze-out is the one exception: it goes on to the squeeze branch,
    // which stops when the fill leaves out its late gem.
    auto gets_no_press = [&](size_t i) {
        if (declined.count(replay.chords[i].tick) == 0 || !sent[i].empty()) return false;
        const auto sq = squeeze_at.find(static_cast<int>(i));
        if (sq == squeeze_at.end()) return true;
        const SPSqueeze& q = acts[sq->second.first]->sqinouts[sq->second.second];
        return !(q.kind == SqueezeKind::SqOut && !q.needs_no_timing());
    };

    // ---- rule 8's presses: each chord the press loop times by its end
    // Its own band is the one end_band gives for that end. A gem of it that
    // also waits behind a moved hit takes the overlap of that band and its
    // spans (gem_band below). An anchor or a squeeze is timed by its own
    // branch, so it is not one of these.
    struct EndPress {
        size_t act = 0;
        Band band;
    };
    std::map<size_t, EndPress> end_presses;  // chord -> its rule-8 press
    for (size_t i = 0; i < n; ++i) {
        const int ci = static_cast<int>(i);
        if (by_anchor.count(ci) > 0 || squeeze_at.count(ci) > 0 || gets_no_press(i)) continue;
        if (const std::optional<std::pair<size_t, double>> end = rule8_end(i))
            end_presses[i] = EndPress{end->first, end_band(replay.chords[i].ms, sides[i], end->second)};
    }

    // ---- the notes that wait behind a moved hit (TM-50)
    // A moved hit is walked exactly as the engine's overlap check walks a
    // squeeze's (overlap_failure in core/note_window.cpp), so the schedule
    // and the check ask one question. A walk that finds a chord it cannot hit
    // stops the schedule. Each span the walk returns is one more band for the
    // gems of its chord on the walked pad (notes_on_pad).
    //
    // A gem's press counts only where every band the engine gives it allows,
    // so its band is the overlap (overlap_band) of its own band and every
    // span it was given, and it aims at that overlap's middle. Its own band
    // is its end_band for a rule-8 gem and its window_band otherwise.
    using GemKey = std::pair<size_t, size_t>;      // (chord, gem place)
    std::map<GemKey, std::vector<GemBand>> given;  // the spans each gem was given
    auto own_band = [&](size_t p) {
        const auto e = end_presses.find(p);
        return GemBand{e != end_presses.end() ? e->second.band : window_band(replay.chords[p].ms, sides[p]), false};
    };
    auto band_text = [](const GemBand& b) {
        return std::string(b.band.from_strict ? "after " : "from ") + std::to_string(b.band.from_ms) +
               (b.to_strict ? " to before " : " to ") + std::to_string(b.band.to_ms) + " ms";
    };
    // The overlap of a gem's bands; a gem with no room left in it cannot be
    // pressed where it counts, so the schedule stops.
    auto gem_band = [&](size_t p, size_t gem) {
        GemBand out = own_band(p);
        const auto g = given.find(GemKey{p, gem});
        if (g == given.end()) return out;
        for (const GemBand& s : g->second) out = overlap_band(out, s);
        if (band_is_empty(out)) {
            std::string all = band_text(own_band(p));
            for (const GemBand& s : g->second) all += "; " + band_text(s);
            stop(chord_name(p) + "'s gem " + std::to_string(gem) + " has no time every band it is given allows (" +
                 all + "), so it cannot be pressed where it counts");
        }
        return out;
    };
    // Whether a gem is a moved hit of its own: every rule-8 gem is one, and
    // so is a gem whose overlap differs from each of its bands taken alone,
    // because then the overlap is what moves its aim.
    auto moved_by_bands = [&](size_t p, size_t gem, const GemBand& final_band) {
        if (end_presses.count(p) > 0) return true;
        const auto g = given.find(GemKey{p, gem});
        if (g == given.end()) return false;
        if (same_band(final_band, own_band(p))) return false;
        for (const GemBand& s : g->second)
            if (same_band(final_band, s)) return false;
        return true;
    };
    // The chords whose own walk has run, at the aims their bands gave then.
    std::set<size_t> settled;
    // ---- the fixed hits a walk meets
    // Some presses keep their time when a walk meets them, and the walk holds
    // each one the way same_pad_walk holds a squeeze's other hit: it is given
    // no span, and the later notes on its pad must fit after it. Two kinds
    // are fixed. A squeeze press keeps the time the engine's split gives it
    // (squeeze_judge_times): an anchor's press, a squeeze-in's press and a
    // squeeze-out's late press; a squeeze that needs no timing keeps its
    // plain press at its chart time. An activation chord's activating gem
    // (Chord::activation_note) keeps its plain press at its chart time,
    // because moving it moves its Star Power's end (SP-39 on
    // docs/clone-hero/05-star-power.md).
    struct Fixed {
        double judge_ms = 0.0;
        std::string what;  // the press, for a stop's text
    };
    // The fixed hit, if any, of the gems the schedule sends of chord `p` on
    // the pad of `pad`, met by the walk `walker` names. Stops when the gems on
    // that pad are pressed at a time no rule holds fixed.
    auto fixed_on_pad = [&](size_t p, const ChordNote& pad, const std::string& walker) -> std::optional<Fixed> {
        std::vector<size_t> on;
        for (size_t gem : notes_on_pad(chords, p, pad))
            if (sends(p, gem)) on.push_back(gem);
        if (on.empty()) return std::nullopt;
        const int cp = static_cast<int>(p);
        if (const auto an = by_anchor.find(cp); an != by_anchor.end())
            return Fixed{timed[an->second].t.anchor_judge_ms, chord_name(p) + "'s anchor press"};
        if (const auto sq = squeeze_at.find(cp); sq != squeeze_at.end()) {
            const auto [a, k] = sq->second;
            const SPSqueeze& q = acts[a]->sqinouts[k];
            if (q.needs_no_timing())
                return Fixed{replay.chords[p].ms, chord_name(p) + "'s squeeze press, which needs no timing"};
            if (q.kind == SqueezeKind::SqOut) {
                const std::vector<size_t> late = sqout_late_notes(song.sequence[p].chord, rules.sqout_rule);
                for (size_t gem : on)
                    if (std::find(late.begin(), late.end(), gem) == late.end())
                        stop(walker + " meets " + chord_name(p) + "'s gem " + std::to_string(gem) +
                             ", a squeeze-out's inside gem, which is judged by the squeeze's end, not at a time "
                             "squeeze_judge_times gives; no rule times both");
            }
            return Fixed{timed[timed_of.at({a, k})].t.squeeze_judge_ms, chord_name(p) + "'s squeeze press"};
        }
        const std::optional<size_t> first = flagged(p);
        if (!first || std::find(on.begin(), on.end(), *first) == on.end()) return std::nullopt;
        if (end_presses.count(p) > 0)
            stop(walker + " meets " + chord_name(p) + "'s activating gem, which stays at its chart time, and " +
                 chord_name(p) + " is also timed off its chart time as a Star Power end; no rule times both");
        return Fixed{replay.chords[p].ms, chord_name(p) + "'s activating gem"};
    };
    auto walk_moved = [&](const PlacedHit& moved, const std::optional<PlacedHit>& other, const std::string& why) {
        const size_t mc = static_cast<size_t>(moved.chord_place);
        const Chord::NoteList moved_notes = chords.chords[mc].note_list(true);
        auto walk_failed = [&](int f) {
            stop(chord_name(static_cast<size_t>(f)) + " cannot be hit inside its own window in chart order on "
                 "its pad once " + chord_name(mc) + " is judged at " + std::to_string(moved.judge_ms) + " ms " + why +
                 " (same_pad_walk)");
        };
        const std::string walker = chord_name(mc) + "'s walk " + why;
        // same_pad_walk holds one fixed hit, and its pads are walked apart
        // from each other, so each pad is walked on its own: a fixed hit
        // then holds only its own pad, and its chord's other gems may still
        // wait.
        std::vector<size_t> walked = moved.notes;
        if (walked.empty())
            for (size_t k = 0; k < moved_notes.size(); ++k) walked.push_back(k);
        std::vector<WalkSpan> spans;
        for (size_t note : walked) {
            const PlacedHit one{moved.chord_place, moved.judge_ms, {note}};
            const ChordNote& pad = moved_notes[note];
            // The first chord in `pad_spans` with a fixed hit on this pad that
            // the walk did not already hold.
            auto first_fixed = [&](const std::vector<WalkSpan>& pad_spans)
                -> std::optional<std::pair<const WalkSpan*, Fixed>> {
                for (const WalkSpan& s : pad_spans) {
                    if (s.is_other) continue;
                    if (std::optional<Fixed> f = fixed_on_pad(static_cast<size_t>(s.chord_place), pad, walker))
                        return std::pair<const WalkSpan*, Fixed>{&s, std::move(*f)};
                }
                return std::nullopt;
            };
            std::vector<WalkSpan> pad_spans;
            if (const std::optional<int> f = same_pad_walk(chords, one, other, &pad_spans)) walk_failed(*f);
            if (const auto met = first_fixed(pad_spans)) {
                const int cp = met->first->chord_place;
                const std::string held = met->second.what + " keeps its time, and " + walker + " meets it";
                const auto other_met = std::find_if(pad_spans.begin(), pad_spans.end(),
                                                    [](const WalkSpan& s) { return s.is_other; });
                if (other_met != pad_spans.end())
                    stop(held + " on the pad where it already holds " +
                         chord_name(static_cast<size_t>(other_met->chord_place)) +
                         " fixed; same_pad_walk holds one fixed hit, so no rule times both");
                // The walk met no other hit on this pad, and it meets a held
                // hit wherever it is in reach, so this hit can take the one
                // held place without dropping one this pad needs.
                const PlacedHit fixed{cp, met->second.judge_ms, {}};
                std::vector<WalkSpan> held_spans;
                if (const std::optional<int> f = same_pad_walk(chords, one, fixed, &held_spans)) walk_failed(*f);
                if (const auto again = first_fixed(held_spans))
                    stop(held + ", and it also meets " + again->second.what +
                         " on that pad, which keeps its time too; same_pad_walk holds one fixed hit, so no rule "
                         "times both");
                pad_spans = std::move(held_spans);
            }
            spans.insert(spans.end(), pad_spans.begin(), pad_spans.end());
        }
        for (const WalkSpan& s : spans) {
            if (s.is_other) continue;
            const size_t p = static_cast<size_t>(s.chord_place);
            const GemBand w{Band{s.start_ms, s.end_ms, s.start_strict}, s.end_strict};
            for (size_t gem : notes_on_pad(chords, p, moved_notes[s.pad_note])) {
                if (!sends(p, gem)) continue;  // a skipped fill leaves this gem out
                if (settled.count(p) == 0) {
                    given[GemKey{p, gem}].push_back(w);
                    continue;
                }
                // A chord whose walk already ran used its band as it was then.
                // A span that changes the band of a gem that walks gives that
                // walk a new aim, and one pass cannot redo it.
                const GemBand before = gem_band(p, gem);
                const bool walked_before = moved_by_bands(p, gem, before);
                given[GemKey{p, gem}].push_back(w);
                const GemBand after = gem_band(p, gem);
                if (!same_band(before, after) && (walked_before || moved_by_bands(p, gem, after)))
                    stop(chord_name(p) + "'s gem " + std::to_string(gem) + " was settled at its band " +
                         band_text(before) + ", and " + chord_name(static_cast<size_t>(moved.chord_place)) +
                         "'s walk, run later, changes it to " + band_text(after) +
                         ", which moves a walked hit; settling both needs another pass, and no rule bounds "
                         "the passes");
            }
        }
    };
    // Each squeeze's two hits, each walked with the other as its other hit.
    // Their judge times are squeeze_judge_times', which no band moves.
    for (const Timed& q : timed) {
        const PlacedHit anchor{q.t.anchor_chord, q.t.anchor_judge_ms, {}};
        PlacedHit squeezed{q.t.squeeze_chord, q.t.squeeze_judge_ms, {}};
        if (!is_sqin_squeeze(acts[q.act]->sqinouts[q.k]))
            squeezed.notes = sqout_late_notes(chords.chords[static_cast<size_t>(q.t.squeeze_chord)], rules.sqout_rule);
        walk_moved(anchor, squeezed, "for its squeeze");
        walk_moved(squeezed, anchor, "for its squeeze");
    }
    // A squeeze press and an activating gem never wait: a walk holds each one
    // fixed (fixed_on_pad), so only a plain or a rule-8 press is given spans.
    // Every other moved hit, latest chord first, each walked at the aim its
    // final band gives, with the gems hit there and no other hit. A walk
    // moved early gives spans only to earlier chords, which have not walked
    // yet; a span that reaches a chord already walked is checked above.
    for (size_t i = n; i-- > 0;) {
        const int ci = static_cast<int>(i);
        if (by_anchor.count(ci) > 0 || squeeze_at.count(ci) > 0 || gets_no_press(i)) continue;
        std::vector<std::pair<GemBand, std::vector<size_t>>> hits;  // a band and its gems that walk
        for (size_t gem : sent[i]) {
            const GemBand b = gem_band(i, gem);
            if (!moved_by_bands(i, gem, b)) continue;
            const auto same = std::find_if(hits.begin(), hits.end(), [&](const auto& x) { return same_band(x.first, b); });
            if (same == hits.end()) hits.push_back({b, {gem}});
            else same->second.push_back(gem);
        }
        for (const auto& [b, gems] : hits)
            walk_moved(PlacedHit{ci, band_middle_ms(b.band), gems}, std::nullopt,
                       end_presses.count(i) > 0 ? "for its Star Power end" : "at the overlap of its spans");
        settled.insert(i);
    }
    // Each waiting gem's final band.
    std::map<GemKey, GemBand> waits;
    for (const auto& [key, spans] : given) {
        waits[key] = gem_band(key.first, key.second);
    }

    // ---- the presses, chord by chord
    // A press's aim is its judge target off its chord's time. Its band is
    // where it may be judged: its window for a press aimed at a point (the
    // kit agent takes the first pad read at or past the aim), or the band it
    // is aimed at the middle of.
    struct Press {
        size_t chord = 0;
        std::vector<size_t> gems;
        double aim_ms = 0.0;
        Band band;
        bool to_strict = false;          // the band's end may not be judged on
        size_t group = 0;                // its place among its chord's groups
        std::optional<size_t> follows;   // the group it goes down the frame after
        const char* rule = "plain";
        std::optional<size_t> act;       // timed_from_end
        bool off_time = false;           // aimed off its chord's time by the span or an end
    };
    std::vector<Press> presses;
    // Every group of one chord shares its aim and band. A later group goes
    // down the frame after the group before it, so the game scores the gems
    // in the groups' order (SC-38 on docs/clone-hero/06-scoring.md): its row
    // names that group and carries no gap of its own.
    auto add_groups = [&](size_t i, const std::vector<std::vector<size_t>>& groups, double aim_ms,
                          std::optional<Band> band, const char* rule, std::optional<size_t> act = std::nullopt,
                          bool off_time = false) {
        const ReplayChord& c = replay.chords[i];
        for (size_t g = 0; g < groups.size(); ++g) {
            Press p;
            p.chord = i;
            p.gems = groups[g];
            p.aim_ms = aim_ms;
            p.band = band ? *band : window_band(c.ms, sides[i]);
            p.group = g;
            if (g > 0) p.follows = g - 1;
            p.rule = rule;
            p.act = act;
            p.off_time = off_time;
            presses.push_back(std::move(p));
        }
    };
    // A press aimed at the middle of `band`, off the chord at `chord_ms`.
    auto middle_aim = [](const Band& band, double chord_ms) { return band_middle_ms(band) - chord_ms; };
    for (size_t i = 0; i < n; ++i) {
        const ReplayChord& c = replay.chords[i];
        const int ci = static_cast<int>(i);
        if (gets_no_press(i)) continue;
        const double side = sides[i];
        const bool on_end = final_ends.count(c.tick) > 0;

        // The gems that wait behind a moved hit go in their own presses, one
        // per span; the rest keep this chord's own press.
        std::vector<size_t> own_gems;
        std::vector<std::pair<GemBand, std::vector<size_t>>> waiting;
        for (size_t gem : sent[i]) {
            const auto w = waits.find({i, gem});
            if (w == waits.end()) {
                own_gems.push_back(gem);
                continue;
            }
            const auto same = std::find_if(waiting.begin(), waiting.end(),
                                           [&](const auto& x) { return same_band(x.first, w->second); });
            if (same == waiting.end()) waiting.push_back({w->second, {gem}});
            else same->second.push_back(gem);
        }
        const std::vector<std::vector<size_t>> groups = press_groups(own_gems, flagged(i));
        // The waiting gems' presses, one per final band, after the chord's
        // own groups, which are aimed at `own_aim_ms`. The activating gem
        // never waits (a walk holds it fixed, fixed_on_pad), so it is in the own
        // groups, and it goes first in its chord (Chord::activation_note): a
        // waiting gem aimed at or before it stops the schedule.
        const std::optional<size_t> first = flagged(i);
        auto add_waiting = [&](const char* rule, std::optional<size_t> act, double own_aim_ms) {
            size_t group = own_gems.empty() && !waiting.empty() ? 0 : groups.size();
            for (const auto& [w, gems] : waiting) {
                const double aim = middle_aim(w.band, c.ms);
                if (first && sends(i, *first) && aim <= own_aim_ms)
                    stop(chord_name(i) + "'s waiting gems are aimed at " + std::to_string(c.ms + aim) +
                         " ms, at or before its activating gem's press at " + std::to_string(c.ms + own_aim_ms) +
                         " ms, and the activating gem Chord::activation_note names goes first; no rule times both");
                Press p;
                p.chord = i;
                p.gems = gems;
                p.aim_ms = aim;
                p.band = w.band;
                p.to_strict = w.to_strict;
                p.group = group++;
                p.rule = rule;
                p.act = act;
                p.off_time = true;
                presses.push_back(std::move(p));
            }
        };

        if (by_anchor.count(ci) > 0) {
            if (squeeze_at.count(ci) > 0 || on_end || rule8_end(i))
                stop(chord_name(i) + " leads a squeeze and is also a squeeze or an end; no rule times both");
            const Timed& t = timed[by_anchor.at(ci)];
            add_groups(i, groups, t.t.anchor_judge_ms - c.ms, std::nullopt, "anchor");
            continue;
        }

        if (squeeze_at.count(ci) > 0) {
            const auto [a, k] = squeeze_at[ci];
            if (acts[a]->sqinouts[k].needs_no_timing()) {
                add_groups(i, groups, 0.0, std::nullopt, "needs_no_timing");
                continue;
            }
            const Timed& t = timed[timed_of.at({a, k})];
            const SqueezeSplit& s = t.split;
            if (acts[a]->sqinouts[k].kind == SqueezeKind::SqOut) {
                // The late gems are the ones the rules pay outside
                // (sqout_late_notes), by their place in Chord::note_list(true),
                // the order of ReplayChord::notes.
                const std::vector<size_t> late_gems = sqout_late_notes(song.sequence[i].chord, rules.sqout_rule);
                // A squeeze-out that is also a skipped fill sends only its
                // kept gems (kept_gems). When the gem the fill leaves out is a
                // late one, no press both skips the fill and pays it outside.
                for (size_t g : late_gems)
                    if (!sends(i, g))
                        stop(chord_name(i) + " is a squeeze-out and a skipped fill, and its late gem " +
                             std::to_string(g) + " is the activation note the fill leaves out, so no press both "
                             "skips the fill and pays that gem outside Star Power");
                // Every other sent gem is judged by the squeeze's end, aimed
                // at the middle of the band from the window's front edge to it.
                std::vector<size_t> inside;
                for (size_t g : sent[i])
                    if (std::find(late_gems.begin(), late_gems.end(), g) == late_gems.end()) inside.push_back(g);
                if (!inside.empty()) {
                    const Band inside_band = end_band(c.ms, side, s.aim_end_ms);
                    add_groups(i, std::vector<std::vector<size_t>>{inside}, middle_aim(inside_band, c.ms), inside_band, "squeeze_out_inside", a);
                }
                Press late;
                late.chord = i;
                late.gems = late_gems;
                late.aim_ms = s.squeeze_aim_ms;
                late.band = s.squeeze_band;
                late.group = inside.empty() ? 0 : 1;
                late.rule = "squeeze_out_late";
                late.act = a;
                presses.push_back(std::move(late));
            } else {
                add_groups(i, press_groups(sent[i], std::nullopt), s.squeeze_aim_ms, s.squeeze_band, "squeeze_in", a);
            }
            continue;
        }

        if (const auto e = end_presses.find(i); e != end_presses.end()) {
            // The gems given no span take the end band alone; each waiting
            // gem's final band already holds it (gem_band).
            const Band& band = e->second.band;
            if (!own_gems.empty() || waiting.empty()) add_groups(i, groups, middle_aim(band, c.ms), band, "sp_end", e->second.act, true);
            add_waiting("sp_end", e->second.act, middle_aim(band, c.ms));
            continue;
        }

        // A chord paid inside whose own time falls after an end its anchor's
        // lead moved earlier, without sitting on that end, has no engine
        // owner for its time.
        for (const ReplayPayment& pay : c.paid_by) {
            const size_t a = act_of(pay.act_tick, i);
            if (final_shift[a] >= 0.0) continue;
            if (chords.at(pay.act_tick) == std::optional<int>(ci)) continue;
            const double moved_end = ms_of(pay.deact_tick) + final_shift[a];
            if (!core::paid_by_sp_walk(offset_from_sp_end(c.ms, moved_end)))
                stop(chord_name(i) + " is paid inside the activation at " + tick_text(pay.act_tick) +
                     ", and its own time falls after that activation's end as its anchor's lead moves it earlier, "
                     "without sitting on that end; no engine owner times it");
        }
        if (!own_gems.empty() || waiting.empty()) add_groups(i, groups, 0.0, std::nullopt, "plain");
        add_waiting("same_pad_wait", std::nullopt, 0.0);
    }

    // ---- a press aimed off its chord's time keeps the pay Hydra's path gave
    // Each window is asked the replay's own question (core::paid_by_sp, with
    // the values replay_path priced it with, ReplayWindowPrice) at the press's
    // judge time, against the window's end as its anchor's lead moves it. A
    // window that opened by the chord's tick may pay it; an answer that
    // differs from the chord's paid_by has no engine owner.
    for (const Press& p : presses) {
        if (!p.off_time) continue;
        const ReplayChord& c = replay.chords[p.chord];
        const double judge = c.ms + p.aim_ms;
        for (const ReplayWindowPrice& w : replay.windows) {
            if (c.tick < w.act_tick) continue;
            const size_t a = act_of(w.act_tick, p.chord);
            const double offset = offset_from_sp_end(judge, w.deact_ms + final_shift[a]);
            const bool paid =
                core::paid_by_sp(offset, c.sp_value, c.sqout_sp_value, core::sqout_position(c.tick, w.sqout_tick),
                                 rules.backend_leeway_ms, forced_on(w.forced, c.tick));
            const bool listed = std::any_of(c.paid_by.begin(), c.paid_by.end(), [&](const ReplayPayment& x) {
                return x.act_tick == w.act_tick && x.deact_tick == w.deact_tick;
            });
            if (paid != listed)
                stop(chord_name(p.chord) + "'s " + p.rule + " press judged at " + std::to_string(judge) +
                     " ms is " + (paid ? "paid" : "not paid") + " by the activation at " + tick_text(w.act_tick) +
                     ", and Hydra's path " + (listed ? "pays" : "does not pay") +
                     " it there; no engine owner prices the move");
        }
    }

    // ---- the guard: on each pad, every press inside its own window and
    // strictly after the one before it in chart order
    // (pad_press_order_failure, the one home of TM-50).
    std::map<uint32_t, std::vector<PlacedHit>> by_pad;
    std::map<uint32_t, std::vector<size_t>> press_of;  // the press each of by_pad's hits came from
    for (size_t x = 0; x < presses.size(); ++x) {
        const Press& p = presses[x];
        const Chord::NoteList notes = chords.chords[p.chord].note_list(true);
        for (size_t g : p.gems) {
            by_pad[lane_bit(notes[g])].push_back(
                PlacedHit{static_cast<int>(p.chord), replay.chords[p.chord].ms + p.aim_ms, {}});
            press_of[lane_bit(notes[g])].push_back(x);
        }
    }
    for (const auto& [pad, hits] : by_pad) {
        const std::optional<int> f = pad_press_order_failure(chords, hits);
        if (!f) continue;
        // The guard's chart order (by chord place) puts the press before the
        // failing one next to it. A chord has one gem on a pad, so the failing
        // chord has one hit here.
        std::vector<size_t> order(hits.size());
        for (size_t k = 0; k < order.size(); ++k) order[k] = k;
        std::stable_sort(order.begin(), order.end(),
                         [&](size_t a, size_t b) { return hits[a].chord_place < hits[b].chord_place; });
        const auto at = std::find_if(order.begin(), order.end(), [&](size_t k) { return hits[k].chord_place == *f; });
        const size_t fp = static_cast<size_t>(*f);
        if (at == order.end())
            stop(chord_name(fp) + " is named by the guard on pad " + std::to_string(pad) +
                 " and has no press there (pad_press_order_failure)");
        const Press& bad = presses[press_of.at(pad)[*at]];
        // The guard asked of the press alone checks only its window.
        const bool outside = pad_press_order_failure(chords, {hits[*at]}).has_value();
        std::string before = "no press before it on that pad";
        if (at != order.begin()) {
            const size_t k = *std::prev(at);
            const Press& prev = presses[press_of.at(pad)[k]];
            before = "the press before it on that pad is " + chord_name(prev.chord) + "'s " + prev.rule +
                     " press judged at " + std::to_string(hits[k].judge_ms) + " ms";
        }
        stop(chord_name(fp) + "'s press on pad " + std::to_string(pad) + " (its " + bad.rule + " press, judged at " +
             std::to_string(hits[*at].judge_ms) + " ms) " +
             (outside ? "is outside its own window" : "is not strictly after the press before it on that pad in chart order") +
             " (pad_press_order_failure): its window is " + std::to_string(first_judge_ms(replay.chords[fp].ms, sides[fp])) +
             " to " + std::to_string(last_judge_ms(replay.chords[fp].ms, sides[fp])) + " ms, and " + before);
    }

    std::stable_sort(presses.begin(), presses.end(), [&](const Press& x, const Press& y) {
        return replay.chords[x.chord].ms + x.aim_ms < replay.chords[y.chord].ms + y.aim_ms;
    });
    nlohmann::json press_list = nlohmann::json::array();
    for (const Press& p : presses) {
        const ReplayChord& c = replay.chords[p.chord];
        const double side = sides[p.chord];
        nlohmann::json band = band_json(p.band);
        band["to_strict"] = p.to_strict;
        nlohmann::json row{{"chord", c.index},
                           {"gems", p.gems},
                           {"aim_ms", p.aim_ms},
                           {"group", p.group},
                           {"follows", p.follows ? nlohmann::json(*p.follows) : nlohmann::json(nullptr)},
                           {"band", band},
                           {"window_from_ms", first_judge_ms(c.ms, side)},
                           {"window_to_ms", last_judge_ms(c.ms, side)},
                           {"rule", p.rule},
                           {"timed_from_end", p.act ? nlohmann::json(*p.act) : nlohmann::json(nullptr)},
                           {"room_ms", press_room_ms(p.aim_ms, side)}};
        press_list.push_back(std::move(row));
    }

    return nlohmann::json{{"hydra_replay_build", replay_build()},
                          {"constants", constants_json()},
                          {"activations", act_list},
                          {"chords", chord_list},
                          {"presses", press_list}};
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
