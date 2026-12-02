#include "replay_schedule.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

#include "app/activation_number.h"  // the number a screen shows
#include "app/path_view.h"       // squeeze_badge_words, the word a badge says
#include "app/song_length.h"     // song_length_ms, the one song end (D255)
#include "core/count_words.h"     // counted, has_have: a count beside its noun
#include "core/pad_order.h"       // pad_press_order_failure (TM-50)
#include "core/scoring.h"         // sqout_late_notes
#include "core/squeeze_rating.h"  // steady_spans, step_transfer_scale
#include "core/strutil.h"         // parse_finite_number, the reader of --margin
#include "search/graph.h"         // activation_fill_deadline_ms, fill_rule_for

namespace hydra::schedule {

namespace {

// ---- the constants ---------------------------------------------------------
// The file's "constants" object holds the game's window clamps and formula
// constants, which are core/note_window.h's. The squeeze margin is not one
// of them: it is schedule_json's argument, written as "margin_ms" (its
// default, kDefaultMarginMs, is in replay_schedule.h). Every press time is a
// judge time worked out from a chord's time, its window or a Star Power end,
// with that margin past a squeeze press's real limits. When a press is sent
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

// Where a press aims in its band is core's aim_in_band_ms, the order a chord's
// gems go down in is core's press_groups, and the fill the ready note must beat
// is Activation::tightest_fill_e_offset (core/model.h). The schedule calls
// those owners and keeps no copy.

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
    // The collecting note the cap last pinned the end on, its own accessor's.
    const std::optional<int64_t> clamp = act.clamp_tick();
    if (!deact) throw std::runtime_error(who + " has no SP-end steps, so its end is not known");
    const std::optional<int64_t> ready = act.sp_ready_tick();
    if (!ready)
        throw std::runtime_error(who + " has " + std::to_string(act.sp_meter()) +
                                 " stored bar arrivals, fewer than the activation level of " +
                                 std::to_string(kSpActivationBars) + ", so when its meter was ready is not known");

    nlohmann::json squeezes = nlohmann::json::array();
    // The word each squeeze's badge says, so a reader prints the screen's word.
    const std::vector<std::string> words = app::squeeze_badge_words(act);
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
                           {"words", words.at(k)},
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
    // tick, its chord, its own figure, and that its gem is left out. The
    // search records a fill as passed over only when it appeared
    // (search/engine.cpp, branch_activate), so every one has its gem left out.
    nlohmann::json skipped_fills = nlohmann::json::array();
    for (size_t k = 0; k < act.skipped_fill_ticks.size(); ++k) {
        const int64_t t = act.skipped_fill_ticks[k];
        skipped_fills.push_back(nlohmann::json{{"tick", t},
                                               {"chord", or_null(chords.at(t))},
                                               {"e_offset_ms", act.skipped_fill_e_offsets.at(k)},
                                               {"left_out", true}});
    }

    // The tightest figure of the fills the ready note must make appear
    // (tightest_fill_e_offset), whether it needs the ready note hit early
    // (early_fill_needs_timing), and whether it is an early fill, so the
    // ready chord gets the early-fill press (tightest_fill_is_early).
    const double tightest = act.tightest_fill_e_offset();
    const nlohmann::json early_fill{{"e_offset_ms", tightest},
                                    {"needs_early_hit", early_fill_needs_timing(tightest)},
                                    {"e_critical", act.tightest_fill_is_early()},
                                    {"ready_chord", or_null(chords.at(*ready))}};

    return nlohmann::json{
        {"act_tick", act_tick},
        {"chord", or_null(chords.at(act_tick))},
        {"sp_ready_tick", *ready},
        {"sp_ready_ms", ms_of(*ready)},
        {"early_fill", early_fill},
        {"deact_tick", *deact},
        {"deact_ms", ms_of(*deact)},
        {"window_end_tick", window_end ? nlohmann::json(*window_end) : nlohmann::json(nullptr)},
        {"window_end_ms", window_end ? nlohmann::json(ms_of(*window_end)) : nlohmann::json(nullptr)},
        {"clamp_tick", clamp ? nlohmann::json(*clamp) : nlohmann::json(nullptr)},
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
                             const ReplayResult& replay, const core::Rules& rules, FillDeadlineRule fill_rule,
                             double margin_ms, const AnchorTimes& fixed, std::ostream* progress, bool full_rebuild,
                             SolveInput* solve_input) {
    const ChordTimes chords = chord_times(song);
    const SongTiming& timing = song.timing();
    auto ms_of = [&](int64_t tick) { return timing.timecode(tick).ms(); };
    // Every case with no engine owner stops the schedule: it throws, so
    // hydra_replay writes no file and names the chord.
    auto stop = [](const std::string& line) { throw std::runtime_error(line); };

    nlohmann::json act_list = nlohmann::json::array();
    std::map<int64_t, size_t> act_number;  // act tick -> place in path order
    // Every fill the path passed over. Each one appeared (activation_json's
    // skipped_fills), so the schedule leaves its gem out.
    std::set<int64_t> declined;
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
        // The number a reader prints for this activation; the file keeps the
        // place in "index" and the shown number here, so no reader counts.
        one["number"] = app::activation_number(a);
        act_list.push_back(std::move(one));
        act_number[act.timecode.ticks()] = a;
        declined.insert(act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());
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
    for (int64_t t : declined)
        if (!chords.at(t)) stop("no chord at skipped fill " + tick_text(t) + ", so the two inputs are not of one chart");

    auto valid = [&](int chord) { return chord >= 0 && static_cast<size_t>(chord) < n; };
    auto chord_name = [&](size_t i) { return "chord " + std::to_string(replay.chords[i].index); };

    // ---- each activation that is an early fill (E)
    // The ready chord is the one on Activation::sp_ready_tick. It must make
    // every fill the activation needs appear, and the tightest deadline is
    // the ready chord's time plus the smallest figure
    // (tightest_fill_e_offset). When that figure is an early fill
    // (tightest_fill_is_early), the press is judged by that deadline, which
    // the margin rule keeps the margin before (the early-fill press, below).
    struct EarlyFill {
        size_t act;
        double e_offset_ms;  // tightest_fill_e_offset
    };
    std::map<size_t, EarlyFill> early_fill_at;  // ready chord -> its activation
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        if (!act.tightest_fill_is_early()) continue;
        const double figure = act.tightest_fill_e_offset();
        const std::string who = "the activation at " + tick_text(act.timecode.ticks());
        const int64_t ready = *act.sp_ready_tick();
        const std::optional<int> rc = chords.at(ready);
        if (!rc || !valid(*rc))
            stop(who + "'s fill is an early fill, and no chord sits on its ready " + tick_text(ready) +
                 " (the bar arrived at an earlier Star Power end), so no press can be timed for it");
        const size_t r = static_cast<size_t>(*rc);
        if (early_fill_at.count(r) > 0)
            stop(chord_name(r) + " makes Star Power ready for two activations whose fills are early fills; no "
                 "rule times both");
        early_fill_at[r] = EarlyFill{a, figure};
    }

    // ---- the ready press's front
    // A fill the search refused for an activation's ready time
    // (fill_refuses over fill_e_offset, at the window that search ran under,
    // Activation::e_window_ms) is neither activated on nor passed over, so
    // the path does not list it and the schedule sends its chord whole. The
    // game keeps a fill only when the clock at the ready hit, plus the lead,
    // is before the fill's start (FL-24 on docs/clone-hero/04-fills.md), so
    // a ready hit judged before a refused fill's deadline would show that
    // fill and the kit would hit its activation gem. The phrase is credited on
    // the gem hit last (SP-35 on docs/clone-hero/05-star-power.md). So every
    // press of the ready chord gets a front no earlier than the deadline of
    // each such fill that falls inside the chord's window. The front is not
    // strict: the game clears a fill whose start equals the clock plus the
    // lead. build_presses sets it before the margin rule, which keeps the
    // margin after it like any other front. Each fill's deadline is the
    // graph's own (activation_fill_deadline_ms, one per fill, under the
    // search's fill rule), and the ready time is the one the file writes as
    // "sp_ready_ms". The activation row writes the latest such deadline as
    // "ready_not_before_ms", or null when there is none or no chord sits on
    // the ready tick.
    std::vector<double> fill_deadlines;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation())
            fill_deadlines.push_back(
                activation_fill_deadline_ms(timing, ts.timecode.ticks(), *ts.activation_length, fill_rule));
    std::map<size_t, double> ready_front;  // ready chord -> the front its presses get
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        // activation_json stopped on an activation with no ready tick.
        const int64_t ready = *act.sp_ready_tick();
        const double ready_ms = ms_of(ready);
        std::optional<double> latest;
        if (const std::optional<int> rc = chords.at(ready); rc && valid(*rc)) {
            const size_t r = static_cast<size_t>(*rc);
            const Band window = window_band(replay.chords[r].ms, sides[r]);
            for (double deadline : fill_deadlines)
                if (fill_refuses(fill_e_offset(deadline, ready_ms), act.e_window_ms) && inside_band(window, deadline))
                    latest = latest ? std::max(*latest, deadline) : deadline;
            if (latest) {
                const auto [it, fresh] = ready_front.try_emplace(r, *latest);
                if (!fresh) it->second = std::max(it->second, *latest);
            }
        }
        act_list[a]["ready_not_before_ms"] = or_null(latest);
    }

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
                // The row's one answer (WindowEnds::is_short), the same call
                // a timed squeeze makes; a squeeze the engine gives no row
                // for has nothing that marks it short.
                feasible = ends ? !ends->is_short() : true;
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

    // ---- where an anchor is judged
    // anchor_off holds each timed squeeze's anchor's judge time as a signed
    // offset off its chord's time (negative early, as
    // SqueezeSplit::anchor_aim_ms gives it). It starts on the equal split
    // (squeeze_judge_times); the anchor's span (below) then moves it to the
    // nearest point of the span when the split is outside it. Any other
    // anchor is judged on its own time. This is the one place the schedule
    // reads an anchor's judge time: the anchor's own press, its squeeze's
    // split and every end it moves read it here.
    std::map<int, double> anchor_off;  // anchor chord -> its offset
    for (const Timed& q : timed) anchor_off[q.g.anchor_chord] = q.split.anchor_aim_ms;
    // While a chord's presses are built, the anchors of anchor_off they read
    // (build_presses keeps them, so it rebuilds a chord only when one of them
    // moved); unset outside a build.
    std::set<int>* reading = nullptr;
    auto anchor_aim_off_ms = [&](int chord) -> double {
        const auto off = anchor_off.find(chord);
        if (off == anchor_off.end()) return 0.0;
        if (reading) reading->insert(chord);
        return off->second;
    };
    auto anchor_judge_ms = [&](int chord) -> double {
        return replay.chords[static_cast<size_t>(chord)].ms + anchor_aim_off_ms(chord);
    };
    // Squeeze q's split with its anchor judged where anchor_off says: the
    // lead split_at_lead takes is the offset the way the anchor's press goes.
    auto split_now = [&](const Timed& q) {
        const double off = anchor_aim_off_ms(q.g.anchor_chord);
        return split_at_lead(q.g, anchor_goes_early(q.g.anchor_press) ? -off : off);
    };

    // ---- the end a step has once its anchor is judged
    // Step `step` of activation a's end history lands where the engine puts it
    // once the note that moves it is judged at its aim, `late_ms` later still
    // (step_end_at_lead_ms, core/squeeze_rating.h; the press Late takes the
    // signed offset as it is). A press goes down at or after its aim, never
    // before, so an anchor can only land late: a press that must follow the
    // end reads it at `late_ms` = the margin, and one judged by the end reads
    // it at 0, since a late anchor only gives it more room.
    //
    // The end is a function of the activation, the step, `late_ms` and the
    // anchor's offset alone, so end_cache keeps each one with the offset it
    // was worked out at, and a call at the same offset reads it back. The
    // offset is still read through anchor_aim_off_ms on every call, so a
    // build that reads a kept end still counts as reading the anchor.
    // `full_rebuild` works every end out afresh.
    struct KeptEnd {
        double aim;
        double end;
    };
    std::vector<std::map<std::pair<size_t, double>, KeptEnd>> end_cache(acts.size());  // (step, late_ms) -> end
    auto end_at = [&](size_t a, size_t step, double late_ms) {
        const Activation& act = *acts[a];
        double aim = 0.0;
        if (const std::optional<int> ca = chords.at(act.end_anchor_tick(step))) aim = anchor_aim_off_ms(*ca);
        std::map<std::pair<size_t, double>, KeptEnd>& kept = end_cache[a];
        if (!full_rebuild)
            if (const auto k = kept.find({step, late_ms}); k != kept.end() && k->second.aim == aim) return k->second.end;
        const std::optional<double> end = step_end_at_lead_ms(act, step, hydra::Press::Late, aim + late_ms, timing);
        if (!end)
            stop("the activation at " + tick_text(act.timecode.ticks()) + " has no SP-end step " +
                 std::to_string(step) + ", so where that end lands is not known");
        if (!full_rebuild) kept[{step, late_ms}] = KeptEnd{aim, *end};
        return *end;
    };
    // The activation's final end: its last step.
    auto final_end_at = [&](size_t a, double late_ms) {
        const Activation& act = *acts[a];
        if (act.sp_end_steps.empty())
            stop("the activation at " + tick_text(act.timecode.ticks()) +
                 " has no SP-end step, so where its end lands is not known");
        return end_at(a, act.sp_end_steps.size() - 1, late_ms);
    };
    // Squeeze k's own end (Activation::squeeze_end_step; activation_json
    // stopped on a squeeze with no end).
    auto squeeze_end_at = [&](size_t a, size_t k, double late_ms) {
        return end_at(a, *acts[a]->squeeze_end_step(k), late_ms);
    };
    // The chord whose judge time moves step `step` of activation a
    // (Activation::end_anchor_tick), unset when no chord sits on it.
    auto step_anchor = [&](size_t a, size_t step) { return chords.at(acts[a]->end_anchor_tick(step)); };
    auto final_anchor = [&](size_t a) -> std::optional<int> {
        if (acts[a]->sp_end_steps.empty()) return std::nullopt;
        return step_anchor(a, acts[a]->sp_end_steps.size() - 1);
    };
    // The activation a payment names, by its place in path order.
    auto act_of = [&](int64_t act_tick, size_t i) {
        const auto an = act_number.find(act_tick);
        if (an == act_number.end())
            stop(chord_name(i) + " is paid by a window at " + tick_text(act_tick) +
                 " that is not one of the path's activations, so the two inputs are not of one path");
        return an->second;
    };

    // ---- the end a chord paid inside is timed by
    // Each window that pays a chord inside (ReplayChord::paid_by) names one
    // end: the deactivation node of its payment, as its anchor's judge time
    // moves it (final_end_at). A press judged past that end is paid without Star
    // Power (SP-29 on docs/clone-hero/05-star-power.md), so a chord whose
    // window's last judged point (last_judge_ms) is later than that end is
    // banded by end_band at it. Unset when no payment's end falls inside the
    // chord's window that way; the activation and that end otherwise.
    // `only`, when given, is set to the gems those payments pay
    // (ReplayPayment::forced_notes) when every one of them pays only forced
    // gems, and left unset when one pays the whole chord.
    auto end_of = [&](size_t i, std::optional<std::set<size_t>>* only =
                                    nullptr) -> std::optional<std::pair<size_t, double>> {
        std::optional<std::pair<size_t, double>> out;
        bool whole = false;
        std::set<size_t> forced;
        if (only) only->reset();
        const double last = last_judge_ms(replay.chords[i].ms, sides[i]);
        for (const ReplayPayment& p : replay.chords[i].paid_by) {
            const size_t a = act_of(p.act_tick, i);
            // An activation with no end history has no deactivation node, so
            // the check below stops on it when its end falls in the window.
            const double end = acts[a]->sp_end_steps.empty() ? ms_of(p.deact_tick) : final_end_at(a, 0.0);
            if (!(last > end)) continue;
            if (acts[a]->deact_tick() != std::optional<int64_t>(p.deact_tick))
                stop(chord_name(i) + "'s payment names the end at " + tick_text(p.deact_tick) +
                     ", and its activation's deactivation node is another tick; the replay and the path give two "
                     "ends");
            if (out && out->second != end)
                stop(chord_name(i) + " is paid on two Star Power ends, at " + std::to_string(out->second) + " and " +
                     std::to_string(end) + " ms; no press is judged by both");
            out = std::pair<size_t, double>{a, end};
            if (p.forced_notes.empty()) whole = true;
            forced.insert(p.forced_notes.begin(), p.forced_notes.end());
        }
        if (only && out && !whole) *only = std::move(forced);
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

    // ---- the presses, chord by chord
    // Each press holds gems of one chord that share one band, from one
    // engine owner: window_band for a plain press, end_band at the end its
    // payment names (end_of), late_gem_band or end_band from the engine's
    // squeeze split. The schedule places nothing: each press's range is its
    // band with the margin rule applied, the solver (solve_press_ranges,
    // core/pad_order.h) cuts that range by the presses it must follow and be
    // followed by, and the aim is read against the solved range (the aims,
    // below).
    struct Press {
        size_t chord = 0;
        std::vector<size_t> gems;
        Band band;                       // its engine band; after the solver, its written band (the aims)
        Band aim_band;                   // an anchor's: the band aim_in_band_ms reads for its aim
        std::optional<double> aim_ms;    // off its chord's time, set from the solved range; unset: no aim
        size_t group = 0;                // its place among its chord's groups
        std::optional<size_t> follows;   // the group it goes down the frame after
        std::optional<size_t> follows_press;  // that group's press, by its place in `presses`
        const char* rule = "plain";
        std::optional<size_t> act;       // timed_from_end
        std::optional<ChordNote> pad;    // a skip_fill press's one pad; it has no gems
        // The Star Power end or fill deadline that must judge it, which the
        // margin rule keeps the margin before; unset when none does.
        std::optional<double> judged_by_ms;
        bool anchor = false;             // an anchor sits on its judge time and takes no margin
        std::optional<SolvedPress> solved;  // unset for a press the solver does not place
        // The anchor chord whose judge time moves the end that bands this
        // press, and whether the press must be judged after that end (a late
        // gem, a chord paid outside) rather than by it; unset when no
        // anchor's end bands it. The anchor's span reads these.
        std::optional<int> moved_by;
        bool after_end = false;
    };
    // Every press in chart order, as the solver and the file read them
    // (assemble_presses fills it from chord_presses).
    std::vector<Press> presses;
    // Each chord's own presses, by chord place; a press's `follows_press`
    // counts from its chord's first press here.
    std::vector<std::vector<Press>> chord_presses(n);
    // The chord whose presses are being built: its place in chord_presses.
    std::vector<Press>* built = nullptr;
    // Marks every press of the chord being built from place `first` on as
    // banded by an end that the anchor `by` moves.
    auto mark_moved = [&](size_t first, std::optional<int> by, bool after_end) {
        for (size_t x = first; x < built->size(); ++x) {
            (*built)[x].moved_by = by;
            (*built)[x].after_end = after_end;
        }
    };
    // Every group of one chord in one call shares its band. A later group goes
    // down the frame after the group before it, so the game scores the gems in
    // the groups' order (SC-38 on docs/clone-hero/06-scoring.md): its row names
    // that group, and the solver keeps it after that group.
    auto add_groups = [&](size_t i, const std::vector<std::vector<size_t>>& groups, const Band& band,
                          const char* rule, std::optional<size_t> act = std::nullopt,
                          std::optional<double> judged_by_ms = std::nullopt) {
        for (size_t g = 0; g < groups.size(); ++g) {
            Press p;
            p.chord = i;
            p.gems = groups[g];
            p.band = band;
            p.group = g;
            if (g > 0) {
                p.follows = g - 1;
                p.follows_press = built->size() - 1;
            }
            p.rule = rule;
            p.act = act;
            p.judged_by_ms = judged_by_ms;
            built->push_back(std::move(p));
        }
    };
    // The band a chord Hydra pays outside every window gets (paid_by empty),
    // and the anchor that moves it. A press judged past a Star Power end is
    // paid without Star Power (SP-29), and the end lands later the later its
    // anchor is judged (step_end_at_lead_ms). So a chord after an
    // activation's stored end whose window reaches that activation's final end, as
    // its anchor moves it, is banded after that end the way a squeeze-out's
    // late gem is: late_gem_band at the end with the anchor on its aim,
    // starting no earlier than the end it gives landing the margin late.
    // When the end comes past the window's back edge the band holds no time,
    // and the anchor's span keeps the anchor early enough to give it some.
    // Any other chord paid outside keeps its whole window.
    //
    // latest_clears holds, for each activation, the latest its final end can
    // land the margin late at any offset the schedule gives its anchor. An
    // anchor's offset is only ever its split's aim, the offset `fixed` names,
    // or a time inside its own window (the anchor's span, below), so the
    // latest is the largest of those, and a later anchor never gives an
    // earlier end (step_end_at_lead_ms). An activation whose latest is before
    // a chord's first judged point cannot band it at any offset, so the chord
    // skips it without reading its anchor. `full_rebuild` visits every
    // activation.
    std::map<int, double> latest_off;  // timed anchor chord -> the latest offset it is given
    for (const Timed& q : timed) {
        const int anchor = q.g.anchor_chord;
        const double anchor_ms = replay.chords[static_cast<size_t>(anchor)].ms;
        double m = std::max(window_band(anchor_ms, sides[static_cast<size_t>(anchor)]).to_ms - anchor_ms,
                            q.split.anchor_aim_ms);
        if (const auto f = fixed.find(anchor); f != fixed.end()) m = std::max(m, f->second - anchor_ms);
        latest_off[anchor] = m;
    }
    std::vector<double> latest_clears(acts.size(), std::numeric_limits<double>::infinity());
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        if (act.sp_end_steps.empty()) continue;
        const size_t step = act.sp_end_steps.size() - 1;
        double off = 0.0;
        if (const std::optional<int> ca = chords.at(act.end_anchor_tick(step)))
            if (const auto m = latest_off.find(*ca); m != latest_off.end()) off = m->second;
        // No end leaves the activation unbounded, so final_end_at stops on it.
        if (const std::optional<double> end =
                step_end_at_lead_ms(act, step, hydra::Press::Late, off + margin_ms, timing))
            latest_clears[a] = *end;
    }
    auto outside_band = [&](size_t i) -> std::pair<Band, std::optional<int>> {
        const ReplayChord& c = replay.chords[i];
        Band band = window_band(c.ms, sides[i]);
        std::optional<int> by;
        bool banded = false;  // whether some activation's end bands it
        for (size_t a = 0; a < acts.size(); ++a) {
            // Only a chord that sits after the activation's stored end
            // (Activation::deact_tick, the node Hydra pays against).
            const std::optional<int64_t> deact = acts[a]->deact_tick();
            if (acts[a]->sp_end_steps.empty() || !deact || c.tick <= *deact) continue;
            if (!full_rebuild && latest_clears[a] < first_judge_ms(c.ms, sides[i])) continue;
            const double clears = final_end_at(a, margin_ms);
            if (clears < first_judge_ms(c.ms, sides[i])) continue;
            Band after = late_gem_band(c.ms, sides[i], final_end_at(a, 0.0));
            if (clears > after.from_ms) {
                after.from_ms = clears;
                after.from_strict = true;
            }
            if (!banded || after.from_ms > band.from_ms) {
                band = after;
                by = final_anchor(a);
                banded = true;
            }
        }
        return {band, by};
    };
    // The margin rule reads each press's reach (reach_from_ms, below).
    const std::vector<double> reach = reach_from_ms(chords);
    // Brings every chord's presses to what a build with each anchor judged
    // where anchor_off says gives, with the margin rule applied. The anchor's
    // span calls it at each judge time it tries; the schedule calls it once
    // more at the chosen times. A chord's presses are a function of the
    // anchors of anchor_off its build read (anchor_aim_off_ms keeps them), so
    // the first call builds every chord and each later call rebuilds only the
    // chords that read an anchor whose offset moved since; with
    // `full_rebuild` every call builds every chord. The chords are built in
    // chart order either way, so a stop names the same chord.
    std::vector<std::set<int>> chord_reads(n);  // the anchors each chord's build read
    std::map<int, std::set<size_t>> readers;    // anchor -> the chords whose build read it
    std::map<int, double> built_off;            // anchor_off as the presses were last built
    bool built_once = false;
    auto build_presses = [&]() {
    std::set<size_t> todo;
    if (!built_once || full_rebuild) {
        for (size_t i = 0; i < n; ++i) todo.insert(i);
    } else {
        for (const auto& [a, off] : anchor_off) {
            const auto was = built_off.find(a);
            if (was != built_off.end() && was->second == off) continue;
            if (const auto r = readers.find(a); r != readers.end()) todo.insert(r->second.begin(), r->second.end());
        }
    }
    for (size_t i : todo) {
        for (int a : chord_reads[i]) readers[a].erase(i);
        chord_reads[i].clear();
        chord_presses[i].clear();
    }
    for (size_t i : todo) {
        reading = &chord_reads[i];
        built = &chord_presses[i];
        const ReplayChord& c = replay.chords[i];
        const int ci = static_cast<int>(i);
        const auto early = early_fill_at.find(i);
        // The ready chord of an early fill takes the early-fill press; a
        // chord that another rule times too stops. One judged by a Star Power
        // end as well is no stop: its press meets both deadlines (the
        // early-fill press, below).
        if (early != early_fill_at.end()) {
            const char* other = by_anchor.count(ci) > 0     ? "leads a squeeze"
                                : squeeze_at.count(ci) > 0  ? "is a squeeze"
                                : declined.count(c.tick) > 0 ? "is a skipped fill"
                                                            : nullptr;
            if (other)
                stop(chord_name(i) + " makes Star Power ready for the activation at " +
                     tick_text(acts[early->second.act]->timecode.ticks()) + ", whose fill is an early fill, and " +
                     other + "; no rule times both");
        }
        if (gets_no_press(i)) continue;
        const double side = sides[i];
        const bool on_end = final_ends.count(c.tick) > 0;
        const Band window = window_band(c.ms, side);
        // Each gem's multiplier as the replay paid it, by its place.
        std::vector<int> mults;
        for (const ReplayNote& note : c.notes) mults.push_back(note.multiplier);

        if (by_anchor.count(ci) > 0) {
            if (squeeze_at.count(ci) > 0 || on_end)
                stop(chord_name(i) + " leads a squeeze and is also a squeeze or an end; no rule times both");
            // Only the gem whose hit moves the end is judged at the anchor's
            // time. The end is measured from the latest clamp at or before
            // the squeeze's step, else from the activation
            // (Activation::end_anchor_tick). A clamp's phrase is credited on
            // the gem hit last (SP-35 on docs/clone-hero/05-star-power.md),
            // so that is the chord's last group. Star Power starts on the
            // activating gem's hit (SP-17), the group Chord::activation_note
            // puts first (flagged).
            const Timed& q = timed[by_anchor.at(ci)];
            const Activation& anchor_act = *acts[q.act];
            const size_t step = *anchor_act.squeeze_end_step(q.k);
            std::optional<int64_t> clamp;
            for (size_t s = 0; s <= step && s < anchor_act.sp_end_steps.size(); ++s)
                if (is_clamp_kind(anchor_act.sp_end_steps[s].kind)) clamp = anchor_act.sp_end_steps[s].tick;
            if (clamp && *clamp == anchor_act.timecode.ticks())
                stop(chord_name(i) + " anchors a squeeze and is both its activation and its clamped phrase, so the "
                     "gem that moves its end is the activating gem (SP-17) and the gem hit last (SP-35); no owner "
                     "says which");
            const std::vector<std::vector<size_t>> groups = press_groups(mults, sent[i], flagged(i));
            std::optional<size_t> moving;  // the group whose hit moves the end
            if (clamp) {
                moving = groups.size() - 1;
            } else if (const std::optional<size_t> top = flagged(i)) {
                for (size_t g = 0; g < groups.size(); ++g)
                    if (std::find(groups[g].begin(), groups[g].end(), *top) != groups[g].end()) moving = g;
            }
            if (!moving)
                stop(chord_name(i) + " anchors a squeeze on its activation, and no press of it sends the activating "
                     "gem (Chord::activation_note), so no press moves the end");
            // That group's range is the one point it is judged at
            // (anchor_judge_ms), since every end it moves was read there
            // (end_at), so no end judges it; its written band takes its late
            // room after the solver ("the aims"). The chord's other groups are
            // linked to it in firing order and banded the way any other
            // chord is: by the end their payment names (end_of) when their
            // window reaches past it, as an sp_end press, else on their
            // window.
            const double judge = anchor_judge_ms(ci);
            const size_t first = built->size();
            if (const auto e = end_of(i)) {
                add_groups(i, groups, end_band(c.ms, side, e->second), "sp_end", e->first, e->second);
                mark_moved(first, final_anchor(e->first), false);
            } else {
                add_groups(i, groups, window, "plain");
            }
            Press& pin = (*built)[first + *moving];
            pin.band = Band{judge, judge, false};
            pin.aim_band = window;
            pin.rule = "anchor";
            pin.anchor = true;
            pin.act = std::nullopt;
            pin.judged_by_ms = std::nullopt;
            pin.moved_by = std::nullopt;
            pin.after_end = false;
            continue;
        }

        if (squeeze_at.count(ci) > 0) {
            const auto [a, k] = squeeze_at[ci];
            // A squeeze that needs no timing is not led for: its anchor is
            // judged at its own aim, and the end that aim gives
            // (squeeze_end_at) bands a squeeze-in and a squeeze-out's late
            // gems.
            const bool untimed = acts[a]->sqinouts[k].needs_no_timing();
            // The anchor whose judge time moves this squeeze's own end.
            const std::optional<int> own_anchor = step_anchor(a, *acts[a]->squeeze_end_step(k));
            if (untimed && acts[a]->sqinouts[k].kind == SqueezeKind::SqIn) {
                // Judged by that end, as an sp_end press is by its end.
                const double end = squeeze_end_at(a, k, 0.0);
                const size_t first = built->size();
                add_groups(i, press_groups(mults, sent[i], flagged(i)), end_band(c.ms, side, end), "needs_no_timing",
                           a, end);
                mark_moved(first, own_anchor, false);
                continue;
            }
            const Timed* t = untimed ? nullptr : &timed[timed_of.at({a, k})];
            // The split with the anchor judged where anchor_off says.
            const std::optional<SqueezeSplit> split = t ? std::optional<SqueezeSplit>(split_now(*t)) : std::nullopt;
            if (acts[a]->sqinouts[k].kind == SqueezeKind::SqOut) {
                // The late gems are the ones the rules pay outside
                // (sqout_late_notes), by their place in Chord::note_list(true),
                // the order of ReplayChord::notes.
                std::vector<size_t> late_gems;
                // A squeeze-out that is also a skipped fill sends only its
                // kept gems (kept_gems). When the gem the fill leaves out is a
                // late one of a timed squeeze-out, no press both skips the
                // fill and pays it outside; one that needs no timing sends
                // the late gems it keeps, as it sends every other kept gem.
                for (size_t g : sqout_late_notes(song.sequence[i].chord, rules.sqout_rule)) {
                    if (sends(i, g))
                        late_gems.push_back(g);
                    else if (t)
                        stop(chord_name(i) + " is a squeeze-out and a skipped fill, and its late gem " +
                             std::to_string(g) + " is the activation note the fill leaves out, so no press both "
                             "skips the fill and pays that gem outside Star Power");
                }
                // Every other sent gem is an inside gem.
                std::vector<size_t> inside;
                for (size_t g : sent[i])
                    if (std::find(late_gems.begin(), late_gems.end(), g) == late_gems.end()) inside.push_back(g);
                // A squeeze-out that needs no timing keeps its inside gems on
                // their whole window, aimed on time. A timed squeeze-out's
                // inside gems are judged by the one end every payment names,
                // the deactivation node as its anchor's lead moves it
                // (end_of), and the split's end must be that same end, or Star
                // Power would have two ends.
                if (!inside.empty() && untimed) {
                    add_groups(i, press_groups(mults, inside, flagged(i)), window, "needs_no_timing");
                } else if (!inside.empty()) {
                    const double inside_end = final_end_at(a, 0.0);
                    // The two ends are one end when the squeeze's own step is
                    // the activation's last step: the same anchor and end
                    // tick give the same end at every judge time. Their ms
                    // are two arithmetics of one value (step_end_at_lead_ms
                    // and squeeze_end_at_lead_ms), so a compare of the ms
                    // could throw on rounding at a time the anchor's span
                    // tries.
                    const Activation& sq_act = *acts[a];
                    const size_t own_step = *sq_act.squeeze_end_step(k);
                    const size_t last_step = sq_act.sp_end_steps.size() - 1;
                    const bool one_end = sq_act.end_anchor_tick(own_step) == sq_act.end_anchor_tick(last_step) &&
                                         sq_act.sp_end_steps[own_step].end_tick == sq_act.sp_end_steps[last_step].end_tick;
                    if (!one_end)
                        stop(chord_name(i) + " is a squeeze-out whose inside gems are paid by the end at " +
                             std::to_string(inside_end) + " ms, and its squeeze split puts the end at " +
                             std::to_string(split->aim_end_ms) + " ms; no press is judged by two ends");
                    const size_t first = built->size();
                    add_groups(i, press_groups(mults, inside, std::nullopt), end_band(c.ms, side, split->aim_end_ms),
                               "squeeze_out_inside", a, split->aim_end_ms);
                    mark_moved(first, final_anchor(a), false);
                }
                if (untimed && late_gems.empty()) continue;
                // The end with its anchor at its aim.
                const double end_ms = squeeze_end_at(a, k, 0.0);
                // The late press goes after the end, not the frame after the
                // inside groups, so it names no group to follow. It must clear
                // the end its anchor gives landing the margin late, so that
                // end is its first point; the margin rule then keeps the
                // margin past it. An end before its window opens leaves the
                // whole window after it, since no press is judged outside its
                // own window.
                Press late;
                late.chord = i;
                late.gems = late_gems;
                late.band = split                     ? split->squeeze_band
                            : end_ms < window.from_ms ? window
                                                      : late_gem_band(c.ms, side, end_ms);
                if (const double clears = squeeze_end_at(a, k, margin_ms); clears > late.band.from_ms) {
                    late.band.from_ms = clears;
                    late.band.from_strict = true;
                }
                late.group = 0;
                for (auto p = built->rbegin(); p != built->rend() && p->chord == i; ++p)
                    late.group = std::max(late.group, p->group + 1);
                late.rule = untimed ? "needs_no_timing_late" : "squeeze_out_late";
                late.act = a;
                late.moved_by = own_anchor;
                late.after_end = true;
                built->push_back(std::move(late));
            } else {
                const SqueezeSplit& s = *split;
                const size_t first = built->size();
                add_groups(i, press_groups(mults, sent[i], std::nullopt), s.squeeze_band, "squeeze_in", a,
                           s.aim_end_ms);
                mark_moved(first, t->g.anchor_chord, false);
            }
            continue;
        }

        const std::vector<std::vector<size_t>> groups = press_groups(mults, sent[i], flagged(i));
        if (early != early_fill_at.end()) {
            // Every gem shares the aim: the phrase is credited on the gem hit
            // last (SP-35 on docs/clone-hero/05-star-power.md). The press is
            // judged by the fill's deadline the way an sp_end press is judged
            // by its end: end_band at the deadline. Its aim is read against
            // its solved range like any press that is not an anchor (the
            // aims, below). A chord that is also judged
            // by a Star Power end (end_of) has both deadlines, each from its
            // own owner, and is judged by whichever comes first; the anchor
            // that moves that end then counts it among the presses its end
            // judges, as it does an sp_end press.
            const double deadline = c.ms + early->second.e_offset_ms;
            const std::optional<std::pair<size_t, double>> sp_end = end_of(i);
            const double judged_by = sp_end ? std::min(deadline, sp_end->second) : deadline;
            const size_t first = built->size();
            add_groups(i, groups, end_band(c.ms, side, judged_by), "early_fill",
                       sp_end ? std::optional<size_t>(sp_end->first) : std::nullopt, judged_by);
            if (sp_end) mark_moved(first, final_anchor(sp_end->first), false);
            continue;
        }
        std::optional<std::set<size_t>> only;  // the gems the end pays, when it pays only forced ones
        if (const auto e = end_of(i, &only)) {
            // A chord the end pays only some gems of (ReplayPayment::forced_notes)
            // holds just those by the end. Its other gems are paid outside, so
            // they are timed the way a chord paid outside is (outside_band),
            // each group after the one before it.
            std::vector<size_t> held, outside;
            for (size_t g : sent[i]) (only && only->count(g) == 0 ? outside : held).push_back(g);
            const size_t first = built->size();
            if (!held.empty()) {
                add_groups(i, press_groups(mults, held, flagged(i)), end_band(c.ms, side, e->second), "sp_end",
                           e->first, e->second);
                mark_moved(first, final_anchor(e->first), false);
            }
            if (!outside.empty()) {
                const size_t base = built->size() - first;  // the groups already built for this chord
                const size_t at = built->size();
                const auto [band, by] = outside_band(i);
                add_groups(i, press_groups(mults, outside, flagged(i)), band, "plain");
                for (size_t x = at; x < built->size(); ++x) {
                    Press& p = (*built)[x];
                    p.group += base;
                    if (p.follows) *p.follows += base;
                }
                if (base > 0) {
                    (*built)[at].follows = base - 1;
                    (*built)[at].follows_press = at - 1;
                }
                if (by) mark_moved(at, by, true);
            }
            continue;
        }
        if (c.paid_by.empty()) {
            const auto [band, by] = outside_band(i);
            const size_t first = built->size();
            add_groups(i, groups, band, "plain");
            if (by) mark_moved(first, by, true);
            continue;
        }
        add_groups(i, groups, window, "plain");
    }
    reading = nullptr;
    built = nullptr;

    // ---- the margin: one rule
    // A press stays the margin after the first point it can be judged, and
    // the margin before any Star Power end or fill deadline that must judge
    // it. The first point is the later of its band's front and the point its
    // note can first be reached (reach_from_ms, core/pad_order.h). A window's
    // own back edge takes none. An anchor takes none: it sits on its judge
    // time. A link takes none: a press held behind another inherits that
    // press's range, which already holds the margin.
    for (size_t i : todo) {
        // The ready press's front, before the margin rule ("the ready
        // press's front", above).
        if (const auto rf = ready_front.find(i); rf != ready_front.end())
            for (Press& p : chord_presses[i])
                if (p.band.from_ms < rf->second) {
                    p.band.from_ms = rf->second;
                    p.band.from_strict = false;
                }
        for (Press& p : chord_presses[i]) {
            if (p.anchor) continue;
            const double front = std::max(p.band.from_ms, reach.at(p.chord)) + margin_ms;
            if (front > p.band.from_ms) {
                p.band.from_ms = front;
                p.band.from_strict = false;
            }
            if (p.judged_by_ms) p.band.to_ms = std::min(p.band.to_ms, *p.judged_by_ms - margin_ms);
        }
        for (int a : chord_reads[i]) readers[a].insert(i);
    }
    built_off = anchor_off;
    if (!built_once && progress) *progress << "schedule: built " << n << " chords' presses\n" << std::flush;
    built_once = true;
    };  // build_presses

    // Every chord's presses in chart order, into `presses`, each
    // `follows_press` moved to count from the list's start.
    auto assemble_presses = [&]() {
        presses.clear();
        for (size_t i = 0; i < n; ++i) {
            const size_t base = presses.size();
            for (Press p : chord_presses[i]) {
                if (p.follows_press) *p.follows_press += base;
                presses.push_back(std::move(p));
            }
        }
    };

    // ---- the activations a press follows
    // Star Power turns on inside the activating gem's hit (SP-17 on
    // docs/clone-hero/05-star-power.md), so a chord an activation pays
    // (ReplayChord::paid_by) that is judged before that hit is paid without
    // it. So every press that heads a chord such an activation pays goes down
    // after that activation's activating press, on any pad: the press of the
    // activation's chord that sends the gem `flagged` names. The chord's later
    // groups follow its head already. An activation's own chord is skipped,
    // since `flagged` already puts its activating gem first.
    auto heads_its_chord = [](const Press& p) { return !p.gems.empty() && !p.follows; };
    // The activations, by place in path order, whose activating press the
    // presses heading chord `i` follow, in the order paid_by lists them.
    auto after_activations = [&](size_t i) {
        std::vector<size_t> out;
        for (const ReplayPayment& p : replay.chords[i].paid_by)
            if (p.act_tick != replay.chords[i].tick) out.push_back(act_of(p.act_tick, i));
        return out;
    };
    // Activation `a`'s activating press, as its chord's place and the press's
    // place among that chord's presses (chord_presses), for chord `paid`,
    // which `a` pays.
    auto activating_press = [&](size_t a, size_t paid) {
        const std::optional<int> at = chords.at(acts[a]->timecode.ticks());
        if (!at)
            stop("activation " + std::to_string(app::activation_number(a)) + " sits on no chord, so " +
                 chord_name(paid) + ", which it pays, has no activating gem to follow");
        const size_t ac = static_cast<size_t>(*at);
        if (ac > paid)
            stop(chord_name(paid) + " is paid by the activation on " + chord_name(ac) +
                 ", which comes after it, so the replay and the path disagree on where Star Power starts");
        std::optional<std::pair<size_t, size_t>> found;
        if (const std::optional<size_t> gem = flagged(ac))
            for (size_t x = 0; x < chord_presses[ac].size() && !found; ++x) {
                const std::vector<size_t>& gems = chord_presses[ac][x].gems;
                if (std::find(gems.begin(), gems.end(), *gem) != gems.end()) found = std::pair<size_t, size_t>{ac, x};
            }
        if (!found)
            stop(chord_name(ac) + " is an activation's chord, and no press of it sends the activating gem "
                 "(Chord::activation_note), so " + chord_name(paid) + ", which it pays, has no press to follow");
        return *found;
    };
    // Adds to `r` (press `p`'s RangedPress) each activating press `p` follows.
    // `place` gives a press's place in the solver's input from its chord's
    // place and its place among that chord's presses, or unset when that
    // press is not in the input.
    auto follow_activations = [&](const Press& p, RangedPress& r, auto&& place) {
        if (!heads_its_chord(p)) return;
        for (size_t a : after_activations(p.chord)) {
            const auto [ac, x] = activating_press(a, p.chord);
            if (const std::optional<size_t> at = place(ac, x)) r.follows.push_back(*at);
        }
    };

    // ---- the solver's input
    // One RangedPress per press with gems; the solver adds the pad order
    // (TM-50) itself, so `follows` holds a chord's later group after the
    // group before it and a paid chord's head after each activating press it
    // follows (follow_activations). The anchor's span and the solver below
    // both read it: ranged_input over `presses`, ranged_of_chords over the
    // chords `keep` takes from places `begin` to `end`, in chart order, from
    // chord_presses. An activating press before `begin` is not in the
    // stretch, and the link to it is left out: the span's stretch starts at a
    // cut, where every link across holds wherever its presses are placed
    // ("the anchor's span").
    auto ranged_of_chords = [&](size_t begin, size_t end, auto&& keep) {
        std::vector<RangedPress> out;
        // Each kept chord's presses -> their places in `out`, by chord place
        // less `begin`.
        std::vector<std::vector<std::optional<size_t>>> at(end - begin);
        auto place = [&](size_t ci, size_t x) -> std::optional<size_t> {
            if (ci < begin || ci >= end || x >= at[ci - begin].size()) return std::nullopt;
            return at[ci - begin][x];
        };
        for (size_t i = begin; i < end; ++i) {
            if (!keep(i)) continue;
            const std::vector<Press>& own = chord_presses[i];
            at[i - begin].assign(own.size(), std::nullopt);
            for (size_t x = 0; x < own.size(); ++x) {
                const Press& p = own[x];
                if (p.gems.empty()) continue;
                RangedPress r;
                r.chord_place = static_cast<int>(p.chord);
                r.notes = p.gems;
                r.band = p.band;
                if (p.follows_press)
                    if (const std::optional<size_t> f = place(i, *p.follows_press)) r.follows.push_back(*f);
                follow_activations(p, r, place);
                at[i - begin][x] = out.size();
                out.push_back(std::move(r));
            }
        }
        return out;
    };
    struct RangedInput {
        std::vector<RangedPress> ranged;
        std::vector<size_t> of;  // the press each RangedPress came from
    };
    auto ranged_input = [&]() {
        RangedInput in;
        std::map<size_t, size_t> ranged_at;  // press -> its place in `ranged`
        // Each chord's first press, by its place in `presses`, which
        // assemble_presses fills in chord_presses' order.
        std::vector<std::optional<size_t>> first_of(n);
        auto place = [&](size_t ci, size_t x) -> std::optional<size_t> {
            if (!first_of[ci]) return std::nullopt;
            const auto f = ranged_at.find(*first_of[ci] + x);
            return f != ranged_at.end() ? std::optional<size_t>(f->second) : std::nullopt;
        };
        for (size_t x = 0; x < presses.size(); ++x) {
            const Press& p = presses[x];
            if (!first_of[p.chord]) first_of[p.chord] = x;
            // RangedPress reads no notes as every note, so a press with none
            // is not the solver's.
            if (p.gems.empty()) continue;
            RangedPress r;
            r.chord_place = static_cast<int>(p.chord);
            r.notes = p.gems;
            r.band = p.band;
            if (p.follows_press)
                if (const auto f = ranged_at.find(*p.follows_press); f != ranged_at.end())
                    r.follows.push_back(f->second);
            follow_activations(p, r, place);
            ranged_at[x] = in.ranged.size();
            in.of.push_back(x);
            in.ranged.push_back(std::move(r));
        }
        return in;
    };

    // ---- the anchor's span
    // Each timed squeeze's anchor may be judged anywhere in its own window.
    // Its span is the run of judge times at which every press its judge time
    // moves fits: every press built at that time (build_presses) and the
    // solver (solve_press_ranges) finding none of those without time, the
    // answer the schedule gives for them at its chosen time. The times that
    // fit form one run
    // (P30 in the range-and-order plan, checked over the corpus by the
    // anchor-span test in test_schedule_from_engine.cpp), so each end of the
    // span is found by halving (last_lead_that_fits, core/squeeze_split.h)
    // out from one time known to fit.
    //
    // That time comes from each press's own room. A press judged by an end
    // the anchor moves needs that end late enough to leave its own band some
    // time, and a press judged after such an end needs it early enough; a
    // later anchor always gives a later end (step_end_at_lead_ms), so these
    // give one earliest and one latest time, found by halving the same way.
    // The search starts at squeeze_judge_times' time moved to the nearest
    // point between those two. When those two leave no time, or the solver
    // finds no fit at the start, the anchor is named in the stop, which says
    // which time was tried. The anchor aims at squeeze_judge_times' time
    // when it is in the span, else at the nearest point of the span. An
    // anchor `fixed` names is judged there instead, and its span is not
    // searched. Anchors are searched in chart order, each with the anchors
    // before it already placed.
    //
    // A search moves only its own anchor, so a time it tries rebuilds only
    // the chords whose build read that anchor (build_presses). `varying`
    // holds them, from the search's first build: a chord that did not read
    // the anchor then cannot read it at any other time, since its build ran
    // the same way without it. Every other press is the same at every time
    // tried; together they are `rest`.
    //
    // The solver is run on a stretch, not every press. Its earliest and
    // latest are bounds every placement keeps, and judging each press at its
    // earliest keeps every band and link when every press fits
    // (solve_press_ranges, core/pad_order.cpp), so every press fits exactly
    // when some placement keeps every band and link. Its links run from a
    // chord's group to its later group, from an activating press to the
    // heads of the later chords its activation pays (follow_activations), and,
    // on each pad, from a press to the next one in chart order, so every link
    // runs forward in chart order. A cut between two chords is a place where
    // every press before it has a band that ends before every press after it
    // begins, so every link across it holds wherever the two presses are
    // placed in their bands. Cut at the latest cut at or before the first
    // varying chord and the first one after the last: the presses between
    // are the ones the anchor's judge time can move or squeeze, and whether
    // they fit does not depend on the presses before and after. So a time
    // fits when that stretch fits. A press stuck outside the stretch is the
    // same at every time tried, so no anchor time can free it; the solver's
    // run on every press, after the search, names it in the schedule's stop.
    // `full_rebuild` works the cuts out afresh at every time.
    std::vector<std::string> no_span;      // the stop's line for each anchor with an empty span
    std::vector<int> no_span_chords;       // each such anchor's chord (ReplayChord::index)
    for (const Timed& q : timed) {
        const int anchor = q.g.anchor_chord;
        const size_t ai = static_cast<size_t>(anchor);
        const double anchor_ms = replay.chords[ai].ms;
        nlohmann::json& row = act_list[q.act]["squeezes"][q.k];
        if (const auto f = fixed.find(anchor); f != fixed.end()) {
            anchor_off[anchor] = f->second - anchor_ms;
            row["anchor_span"] = nullptr;
            row["anchor_judge_ms"] = f->second;
            continue;
        }
        std::optional<std::set<size_t>> varying;  // the chords whose build reads this anchor
        struct Cuts {
            std::vector<double> to_before;   // the latest back edge of `rest`'s chords before place c
            std::vector<double> from_after;  // the earliest front of `rest`'s chords at place c and after
        };
        std::optional<Cuts> rest_cuts;
        // Builds every press with the anchor judged `off` off its time.
        auto trial = [&](double off) {
            anchor_off[anchor] = off;
            build_presses();
            if (!varying) {
                const auto r = readers.find(anchor);
                varying = r != readers.end() ? r->second : std::set<size_t>{};
            }
            if (full_rebuild) assemble_presses();
        };
        // Whether every press the anchor's ends band on the given side keeps
        // time to be judged, with the anchor judged `off` off its time. Every
        // press whose moved_by names the anchor was banded by an end or split
        // its build read the anchor for, so it is a varying chord's.
        auto room = [&](double off, bool after_end) {
            trial(off);
            auto keeps = [&](const Press& p) {
                return !(p.moved_by == std::optional<int>(anchor) && p.after_end == after_end &&
                         !inside_band(p.band, p.band.to_ms));
            };
            if (full_rebuild) {
                for (const Press& p : presses)
                    if (!keeps(p)) return false;
                return true;
            }
            for (size_t i : *varying)
                for (const Press& p : chord_presses[i])
                    if (!keeps(p)) return false;
            return true;
        };
        auto progress_line = [&](const std::string& what) {
            if (progress) *progress << "schedule: anchor " << chord_name(ai) << ": " << what << "\n" << std::flush;
        };
        const Band own = window_band(anchor_ms, sides[ai]);
        const double lo = own.from_ms - anchor_ms;
        const double hi = own.to_ms - anchor_ms;
        std::optional<double> from;  // the earliest offset the presses judged by its ends allow
        std::optional<double> to;    // the latest offset the presses judged after its ends allow
        if (room(hi, false))
            from = room(lo, false) ? lo : -last_lead_that_fits(-hi, -lo, [&](double u) { return room(-u, false); });
        if (room(lo, true))
            to = room(hi, true) ? hi : last_lead_that_fits(lo, hi, [&](double off) { return room(off, true); });
        if (!from || !to || *from > *to) {
            anchor_off[anchor] = q.split.anchor_aim_ms;
            row["anchor_span"] = nullptr;
            row["anchor_judge_ms"] = nullptr;
            std::string why = chord_name(ai) + "'s anchor press has no judge time inside its window (" +
                              std::to_string(own.from_ms) + " to " + std::to_string(own.to_ms) +
                              " ms) at which every press its Star Power ends band keeps time to be judged";
            if (from && to)
                why += ": the presses judged by its ends need it no earlier than " +
                       std::to_string(anchor_ms + *from) + " ms, and those judged after them no later than " +
                       std::to_string(anchor_ms + *to) + " ms";
            else if (!from)
                why += ": the presses judged by its ends have no time even with it judged at its window's back edge";
            else
                why += ": the presses judged after its ends have no time even with it judged at its window's front";
            no_span.push_back(why);
            no_span_chords.push_back(replay.chords[ai].index);
            progress_line("no span (its ends leave some press no time)");
            continue;
        }
        // Whether the stretch the anchor moves fits with the anchor judged
        // `off` off its time.
        auto fits = [&](double off) {
            trial(off);
            if (varying->empty()) return true;
            // Each chord's earliest band front and latest band back edge
            // among the presses the solver reads, then the cuts.
            const double inf = std::numeric_limits<double>::infinity();
            auto edges = [&](size_t i) {
                std::pair<double, double> e{inf, -inf};
                for (const Press& p : chord_presses[i]) {
                    if (p.gems.empty()) continue;
                    e.first = std::min(e.first, p.band.from_ms);
                    e.second = std::max(e.second, p.band.to_ms);
                }
                return e;
            };
            // `rest`'s part of the cuts is the same at every time tried, so
            // it is worked out once; `full_rebuild` works it out afresh.
            if (!rest_cuts || full_rebuild) {
                rest_cuts.emplace();
                rest_cuts->to_before.assign(n + 1, -inf);
                for (size_t c = 0; c < n; ++c)
                    rest_cuts->to_before[c + 1] =
                        std::max(rest_cuts->to_before[c], varying->count(c) > 0 ? -inf : edges(c).second);
                rest_cuts->from_after.assign(n + 1, inf);
                for (size_t c = n; c-- > 0;)
                    rest_cuts->from_after[c] =
                        std::min(rest_cuts->from_after[c + 1], varying->count(c) > 0 ? inf : edges(c).first);
            }
            double varying_from = inf;
            double varying_to = -inf;
            for (size_t i : *varying) {
                const auto [f, t] = edges(i);
                varying_from = std::min(varying_from, f);
                varying_to = std::max(varying_to, t);
            }
            // At a place at or before the first varying chord every varying
            // chord is at or after it; at a place past the last, every one is
            // before it.
            const std::vector<double>& to_before = rest_cuts->to_before;
            const std::vector<double>& from_after = rest_cuts->from_after;
            auto is_cut_before = [&](size_t c) {
                return c == 0 || c == n || to_before[c] < std::min(from_after[c], varying_from);
            };
            auto is_cut_past = [&](size_t c) {
                return c == 0 || c == n || std::max(to_before[c], varying_to) < from_after[c];
            };
            size_t first = *varying->begin();
            while (!is_cut_before(first)) --first;
            size_t past = *varying->rbegin() + 1;
            while (!is_cut_past(past)) ++past;
            return solve_press_ranges(chords, ranged_of_chords(first, past, [](size_t) { return true; })).no_fit.empty();
        };
        const double start = std::clamp(q.split.anchor_aim_ms, *from, *to);
        if (!fits(start)) {
            anchor_off[anchor] = start;
            row["anchor_span"] = nullptr;
            row["anchor_judge_ms"] = nullptr;
            no_span.push_back(chord_name(ai) + "'s anchor press was tried at " + std::to_string(anchor_ms + start) +
                              " ms, the time nearest its aim at which every press its Star Power ends band keeps "
                              "time of its own, and the presses its judge time moves do not all fit there; no other "
                              "time was tried");
            no_span_chords.push_back(replay.chords[ai].index);
            progress_line("no span (the presses it moves do not all fit at " + std::to_string(anchor_ms + start) +
                          " ms)");
            continue;
        }
        const double earliest = fits(lo) ? lo : -last_lead_that_fits(-start, -lo, [&](double u) { return fits(-u); });
        const double latest = fits(hi) ? hi : last_lead_that_fits(start, hi, fits);
        anchor_off[anchor] = std::clamp(q.split.anchor_aim_ms, earliest, latest);
        row["anchor_span"] = nlohmann::json{{"from_ms", anchor_ms + earliest}, {"to_ms", anchor_ms + latest}};
        row["anchor_judge_ms"] = anchor_ms + anchor_off[anchor];
        progress_line("span " + std::to_string(anchor_ms + earliest) + " to " + std::to_string(anchor_ms + latest) +
                      " ms");
    }
    build_presses();
    assemble_presses();

    // ---- the solver: every press's earliest and latest
    // A press with no time left stops the schedule, and the one stop names
    // every such press with the press that binds it.
    const RangedInput input = ranged_input();
    const std::vector<RangedPress>& ranged = input.ranged;
    const std::vector<size_t>& ranged_of = input.of;
    const PressSolution solution = solve_press_ranges(chords, ranged);
    // The caller's copy of what was solved, each press named by the "chord"
    // and "group" its row writes (SolveInput, replay_schedule.h).
    if (solve_input) {
        solve_input->chords = chords;
        solve_input->presses = ranged;
        solve_input->rows.clear();
        for (size_t x : ranged_of) solve_input->rows.emplace_back(replay.chords[presses[x].chord].index, presses[x].group);
    }
    auto point_text = [](const RangePoint& pt) {
        return std::to_string(pt.ms) + " ms" +
               (pt.steps > 0 ? " (just after)" : pt.steps < 0 ? " (just before)" : "");
    };
    auto press_name = [&](size_t x) {
        return chord_name(presses[x].chord) + "'s " + presses[x].rule + " press";
    };
    if (!solution.no_fit.empty() || !no_span.empty()) {
        std::string line;
        std::vector<int> named;
        if (!solution.no_fit.empty()) {
            const int64_t count = static_cast<int64_t>(solution.no_fit.size());
            line = counted(count, "press", "presses") + " " + has_have(count) + " no time left to be judged at the " +
                   std::to_string(margin_ms) + " ms margin: ";
        }
        for (size_t k = 0; k < solution.no_fit.size(); ++k) {
            const size_t r = solution.no_fit[k];
            const SolvedPress& s = solution.presses[r];
            const size_t x = ranged_of[r];
            named.push_back(replay.chords[presses[x].chord].index);
            line += (k > 0 ? "; " : "") + press_name(x) + " can be judged no earlier than " + point_text(s.earliest) +
                    (s.earliest_from ? ", after " + press_name(ranged_of[*s.earliest_from]) : std::string(", its own band's front")) +
                    ", and no later than " + point_text(s.latest) +
                    (s.latest_from ? ", before " + press_name(ranged_of[*s.latest_from]) : std::string(", its own band's back edge"));
        }
        // The stop claims no other anchor time fails: it says where each
        // anchor was judged when the solver ran.
        if (!solution.no_fit.empty() && !timed.empty()) {
            line += "; the anchors were judged at";
            for (size_t k = 0; k < timed.size(); ++k)
                line += (k > 0 ? ", " : " ") + chord_name(static_cast<size_t>(timed[k].g.anchor_chord)) + " " +
                        std::to_string(anchor_judge_ms(timed[k].g.anchor_chord)) + " ms";
        }
        // Each anchor whose span is empty, after the presses; the solver ran
        // with that anchor on the equal split.
        for (size_t k = 0; k < no_span.size(); ++k) {
            line += (line.empty() ? "" : "; ") + no_span[k];
            named.push_back(no_span_chords[k]);
        }
        throw NoFitStop(line, std::move(named));
    }

    // ---- the aims
    // Each press's written band is its solved range; its front is strict only
    // where its own strict front set it. A press that is not an anchor aims
    // where aim_in_band_ms puts it in that range, and has no aim where it
    // gives none, so it goes on the first read inside its range. A press whose
    // solved latest carries steps (another press must go down after it before
    // the same edge) has no aim either: the solver vouches only for judging
    // each press at its earliest (solve_press_ranges), and a step holds no ms.
    // An anchor aims where aim_in_band_ms puts it in its chord's window, moved
    // onto its one judge point.
    //
    // The solver is handed an anchor's one judge point, so every press ahead
    // of it is solved to go before that point. The written band is wider: an
    // anchor goes down on the first read at or after its judge time, so it
    // lands late and never early, and every press its ends band was built for
    // it landing up to the margin late (end_at's `late_ms`; a press judged by
    // an end only gains room from a later end). So its written band runs from
    // its judge point to the margin after it, cut at its window's back edge,
    // since no press is judged outside its own window. At margin 0 it stays
    // one point.
    for (size_t r = 0; r < ranged.size(); ++r) {
        Press& p = presses[ranged_of[r]];
        const SolvedPress& s = solution.presses[r];
        p.solved = s;
        const double t = replay.chords[p.chord].ms;
        p.band = Band{s.earliest.ms, s.latest.ms, s.earliest_from ? false : p.band.from_strict};
        if (!p.anchor) {
            p.aim_ms = s.latest.steps < 0 ? std::optional<double>{} : aim_in_band_ms(p.band, t);
            continue;
        }
        const std::optional<double> own = aim_in_band_ms(p.aim_band, t);
        if (!own) {
            p.aim_ms.reset();
            continue;
        }
        p.aim_ms = std::clamp(t + *own, s.earliest.ms, s.latest.ms) - t;
        p.band.to_ms = std::max(p.band.to_ms, std::min(s.latest.ms + margin_ms, p.aim_band.to_ms));
    }

    // ---- the presses that share one song time with a press they follow
    // On one pad, or after the group before it, a press placed at the same
    // song time as the press it follows goes down one pad read after it
    // (press_schedule.ts in tools/ch_mcp/agent), just after it with no number
    // of ms. A press is placed at its aim, or at the first point of its solved
    // range when it has none; an anchor at its one solved point, its judge
    // time, which its aim holds off its chord's time. The file lists each such
    // press so its chains can be counted.
    nlohmann::json at_one_point = nlohmann::json::array();
    {
        auto judged = [&](size_t x) {
            const Press& q = presses[x];
            if (q.anchor) return q.solved->earliest.ms;
            return q.aim_ms ? replay.chords[q.chord].ms + *q.aim_ms : q.solved->earliest.ms;
        };
        std::map<uint32_t, std::vector<size_t>> by_pad;  // each pad's solved presses, in chart order
        for (size_t x = 0; x < presses.size(); ++x) {
            if (!presses[x].solved) continue;
            const Chord::NoteList notes = chords.chords[presses[x].chord].note_list(true);
            for (size_t g : presses[x].gems) by_pad[lane_bit(notes[g])].push_back(x);
        }
        std::map<size_t, std::set<size_t>> after;  // press -> the presses it shares a time with and follows
        for (const auto& [pad, xs] : by_pad)
            for (size_t k = 1; k < xs.size(); ++k)
                if (judged(xs[k]) == judged(xs[k - 1])) after[xs[k]].insert(xs[k - 1]);
        for (size_t x = 0; x < presses.size(); ++x) {
            const Press& p = presses[x];
            if (!p.solved || !p.follows_press || !presses[*p.follows_press].solved) continue;
            if (judged(*p.follows_press) == judged(x)) after[x].insert(*p.follows_press);
        }
        for (const auto& [x, befores] : after)
            for (size_t b : befores)
                // Named by chord and group, which the skip_fill presses
                // added below do not renumber.
                at_one_point.push_back(nlohmann::json{{"chord", replay.chords[presses[x].chord].index},
                                                      {"group", presses[x].group},
                                                      {"after_chord", replay.chords[presses[b].chord].index},
                                                      {"after_group", presses[b].group},
                                                      {"ms", judged(x)}});
    }

    // ---- a wrong-pad press for each fill whose gem is left out
    // The left-out gem would sit unhit, and the next press on its pad would
    // take it instead of its own note. So one more press goes at the fill
    // chord's time on a pad no note in an open window has: the game gives that
    // leftover press to the fill's activation gem and does not activate (TM-50
    // and TM-71 on docs/clone-hero/03-timing.md, FL-46 on 04-fills.md). The pad
    // is picked from the engine's own answers and nothing else: which windows
    // are open (first_judge_ms, last_judge_ms), which pad each gem is on
    // (lane_bit) and which gem activates (Chord::activation_note). The user's
    // words are filed in docs/agents/rulings/clone-hero.md.
    if (!declined.empty()) {
        double widest_side = 0.0;
        for (size_t i = 0; i < n; ++i) widest_side = std::max(widest_side, sides[i]);
        // Every pad, one note of each, in lane-bit order. A cymbal pad's note
        // is made by the one writer of the flag (set_lane_flag).
        std::vector<ChordNote> every_pad;
        for (NoteColor col : {NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue, NoteColor::Green}) {
            every_pad.push_back(ChordNote{col});
            if (allows_cymbals(col)) {
                ChordNote cym{col};
                set_lane_flag(cym);
                every_pad.push_back(cym);
            }
        }
        std::sort(every_pad.begin(), every_pad.end(),
                  [](const ChordNote& a, const ChordNote& b) { return lane_bit(a) < lane_bit(b); });

        // When each chord's last press is due: an aimed press at its aim, a
        // press with no aim at its band's front, the first point it may go.
        std::vector<std::optional<double>> last_due(n);
        for (const Press& p : presses) {
            const double due = p.aim_ms ? replay.chords[p.chord].ms + *p.aim_ms : p.band.from_ms;
            if (!last_due[p.chord] || due > *last_due[p.chord]) last_due[p.chord] = due;
        }
        // The chords whose gem is a fill's activation gem the game may hold in
        // a window: each left-out fill gem, and each activation's chord.
        std::vector<size_t> activation_gems;
        for (size_t i = 0; i < n; ++i)
            if (declined.count(replay.chords[i].tick) > 0 || act_number.count(replay.chords[i].tick) > 0)
                activation_gems.push_back(i);

        std::vector<Press> skips;
        for (size_t i = 0; i < n; ++i) {
            const ReplayChord& c = replay.chords[i];
            if (declined.count(c.tick) == 0) continue;
            const double t = c.ms;
            const double first = first_judge_ms(c.ms, sides[i]);
            const double last = last_judge_ms(c.ms, sides[i]);
            // Two activation gems in one window: the game gives a leftover
            // press to the later one (TM-50), so no wrong pad is safe.
            for (size_t j : activation_gems) {
                if (j == i) continue;
                const bool overlaps = first_judge_ms(replay.chords[j].ms, sides[j]) <= last &&
                                      first <= last_judge_ms(replay.chords[j].ms, sides[j]);
                if (overlaps)
                    stop(chord_name(i) + " is a skipped fill whose gem is left out, and its window overlaps the window "
                         "of " + chord_name(j) + ", which holds an activation gem too, so a wrong-pad press for " +
                         chord_name(i) + " may go to " + chord_name(j) + "'s gem (TM-50)");
            }
            // The pads taken at time t: the fill chord's own gems, with the
            // activation gem's pad named by its owner; every later chord whose
            // window has opened by t (equal is inside, TM-27); every earlier
            // chord whose window is still open at t and that still has a press
            // due or a gem left out.
            std::set<uint32_t> taken;
            taken.insert(lane_bit(song.sequence[i].chord.activation_note()));
            auto take_gems = [&](size_t j) {
                for (const ChordNote& note : chords.chords[j].note_list(true)) taken.insert(lane_bit(note));
            };
            take_gems(i);
            for (size_t j = i + 1; j < n && replay.chords[j].ms - widest_side <= t; ++j)
                if (first_judge_ms(replay.chords[j].ms, sides[j]) <= t) take_gems(j);
            for (size_t j = i; j-- > 0 && replay.chords[j].ms + widest_side >= t;) {
                if (last_judge_ms(replay.chords[j].ms, sides[j]) < t) continue;
                const bool waiting = (last_due[j] && *last_due[j] >= t) || declined.count(replay.chords[j].tick) > 0;
                if (waiting) take_gems(j);
            }
            const auto free_pad = std::find_if(every_pad.begin(), every_pad.end(),
                                               [&](const ChordNote& pad) { return taken.count(lane_bit(pad)) == 0; });
            if (free_pad == every_pad.end())
                stop(chord_name(i) + " is a skipped fill whose gem is left out, and every pad is on a gem of a chord "
                     "whose window is open at its time, so no wrong-pad press is free to take that gem");
            Press p;
            p.chord = i;
            const Band window = window_band(c.ms, sides[i]);
            p.aim_ms = aim_in_band_ms(window, c.ms);
            p.band = window;
            p.group = 0;
            for (const Press& q : presses)
                if (q.chord == i) p.group = std::max(p.group, q.group + 1);
            p.rule = "skip_fill";
            p.pad = *free_pad;
            skips.push_back(std::move(p));
        }
        // Each skip_fill press goes after its chord's own presses, so the
        // list stays in chart order.
        presses.insert(presses.end(), std::make_move_iterator(skips.begin()), std::make_move_iterator(skips.end()));
        std::stable_sort(presses.begin(), presses.end(), [](const Press& a, const Press& b) { return a.chord < b.chord; });
    }

    // The presses are in chart order, each chord's groups in their order: a
    // press with no aim has no time to sort by, and the order on each pad is
    // chart order.
    nlohmann::json press_list = nlohmann::json::array();
    for (const Press& p : presses) {
        const ReplayChord& c = replay.chords[p.chord];
        const double side = sides[p.chord];
        nlohmann::json row{{"chord", c.index},
                           {"gems", p.gems},
                           {"aim_ms", p.aim_ms ? nlohmann::json(*p.aim_ms) : nlohmann::json(nullptr)},
                           {"group", p.group},
                           {"follows", p.follows ? nlohmann::json(*p.follows) : nlohmann::json(nullptr)},
                           {"band", band_json(p.band)},
                           {"window_from_ms", first_judge_ms(c.ms, side)},
                           {"window_to_ms", last_judge_ms(c.ms, side)},
                           {"rule", p.rule},
                           {"timed_from_end", p.act ? nlohmann::json(*p.act) : nlohmann::json(nullptr)},
                           {"room_ms", p.aim_ms ? nlohmann::json(press_room_ms(*p.aim_ms, side)) : nlohmann::json(nullptr)}};
        if (p.pad) {
            // A skip_fill press has no gems: its pad is written the way a gem's is.
            row["pad"] = lane_bit(*p.pad);
            row["color"] = color_str(p.pad->colortype);
            row["cymbal"] = p.pad->is_cymbal();
        }
        // The solver's earliest and latest; a press the solver does not
        // place (a skip_fill press, which has no gems) has its band's edges.
        row["earliest_ms"] = p.solved ? p.solved->earliest.ms : p.band.from_ms;
        row["latest_ms"] = p.solved ? p.solved->latest.ms : p.band.to_ms;
        // The solver's step counts at those two points; null for a press it
        // does not place.
        row["earliest_steps"] = p.solved ? nlohmann::json(p.solved->earliest.steps) : nlohmann::json(nullptr);
        row["latest_steps"] = p.solved ? nlohmann::json(p.solved->latest.steps) : nlohmann::json(nullptr);
        // The activations whose activating press this press follows
        // (follow_activations), by their "index"; empty when none.
        row["after_activations"] = heads_its_chord(p) ? after_activations(p.chord) : std::vector<size_t>{};
        press_list.push_back(std::move(row));
    }

    return nlohmann::json{{"hydra_replay_build", replay_build()},
                          {"constants", constants_json()},
                          // The `kind` a squeeze-in carries, in the engine's
                          // spelling, so a reader tells in from out by it.
                          {"squeeze_in_kind", SPSqueeze{SqueezeKind::SqIn, 0.0}.type_name()},
                          // The margin the presses above were placed with.
                          {"margin_ms", margin_ms},
                          {"activations", act_list},
                          {"chords", chord_list},
                          {"presses", press_list},
                          {"presses_at_one_point", at_one_point}};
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

double margin_from_flag(const std::optional<std::string>& flag) {
    if (!flag) return kDefaultMarginMs;
    // A decimal number such as 0.35, read by parse_finite_number, the reader
    // of every hand-written number (core/strutil.h).
    const std::optional<double> n = parse_finite_number(*flag);
    if (!n || *n < 0.0)
        throw std::runtime_error("--margin needs a number of ms, 0 or more, such as 5 or 0.35; got \"" + *flag + "\"");
    return *n;
}

std::optional<std::string> rooms_margin_refusal(bool rooms, const std::optional<std::string>& margin_flag) {
    if (!rooms || !margin_flag) return std::nullopt;
    return "--rooms reports every press's range at margin 0, so it takes no --margin";
}

nlohmann::json rooms_json(const nlohmann::json& schedule) {
    nlohmann::json rows = nlohmann::json::array();
    for (const nlohmann::json& p : schedule.at("presses"))
        rows.push_back(nlohmann::json{{"chord", p.at("chord")},
                                      {"group", p.at("group")},
                                      {"rule", p.at("rule")},
                                      {"earliest_ms", p.at("earliest_ms")},
                                      {"latest_ms", p.at("latest_ms")}});
    auto span = [](const nlohmann::json& r) {
        return r.at("latest_ms").get<double>() - r.at("earliest_ms").get<double>();
    };
    std::stable_sort(rows.begin(), rows.end(),
                     [&](const nlohmann::json& a, const nlohmann::json& b) { return span(a) < span(b); });
    return nlohmann::json{{"margin_ms", schedule.at("margin_ms")}, {"rooms", rows}};
}

nlohmann::json schedule_for_windows(const Song& song, const SearchSettings& settings,
                                    const std::vector<ReplayWindow>& windows, double margin_ms) {
    TargetResult found = search_target(song, settings, pinned_windows(song, windows));
    if (found.paths.empty())
        throw std::runtime_error("the engine cannot realize this path: " + found.failed_reason);
    const Path& path = found.paths.front();
    std::vector<const Activation*> acts;
    for (const Activation& act : path.walk_activations()) acts.push_back(&act);
    const ReplayResult replay = replay_path(song, windows_for_path(path), settings.rules);
    nlohmann::json out = schedule_json(song, acts, replay, settings.rules, fill_rule_for(settings.legacy_fills),
                                       margin_ms, {}, &std::cerr);
    out["speed_percent"] = song.speed_percent();
    out["safe_paths"] = settings.safe_paths;
    return out;
}

}  // namespace hydra::schedule
