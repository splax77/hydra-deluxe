#include "replay_schedule.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>

#include "app/activation_number.h"  // the number a screen shows
#include "app/ini_errors.h"      // parse_whole_number, the reader of --margin
#include "app/path_view.h"       // squeeze_badge_words, the word a badge says
#include "app/song_length.h"     // song_length_ms, the one song end (D255)
#include "core/pad_order.h"       // pad_press_order_failure (TM-50)
#include "core/scoring.h"         // sqout_late_notes
#include "core/squeeze_rating.h"  // steady_spans, step_transfer_scale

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

std::optional<double> band_aim_ms(const Band& band, double chord_ms) {
    if (before_band_front(band, chord_ms)) return band.from_ms - chord_ms;
    if (chord_ms >= band.to_ms) return std::nullopt;
    return 0.0;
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

// The ready note has to make every fill the activation needs appear: each fill
// it passes over and the fill it lands on. Each one's deadline is the ready
// note's time plus that fill's engine figure, so the tightest is the smallest
// figure: of Activation::e_offset, every Activation::skipped_fill_e_offsets
// entry and Activation::own_fill_e_offset when the engine stamped it.
double tightest_fill_e_offset(const Activation& act) {
    double tightest = act.e_offset;
    for (double figure : act.skipped_fill_e_offsets) tightest = std::min(tightest, figure);
    if (act.own_fill_e_offset) tightest = std::min(tightest, *act.own_fill_e_offset);
    return tightest;
}

// Whether the ready note gets the early-fill press: is_e0 of the tightest
// figure with no skips, at the window the activation's search ran under.
bool tightest_fill_is_early(const Activation& act) {
    return is_e0(tightest_fill_e_offset(act), 0, act.e_window_ms);
}
}  // namespace

// ---- the aims ----------------------------------------------------------------

// The activating gem goes first because Chord::activation_note names the gem
// the game activates on. The rest go lower multiplier first, because the game
// scores a chord's gems in the order they go down (SC-38 on
// docs/clone-hero/06-scoring.md), and the multiplier each was paid at is the
// replay's (ReplayNote::multiplier). The user's "Only where it matters" is why
// gems that share one multiplier stay one group. Within a group the gems keep
// the order of `places`, Chord::note_list(true)'s.
std::vector<std::vector<size_t>> press_groups(const std::vector<int>& multipliers, const std::vector<size_t>& places,
                                              std::optional<size_t> first) {
    if (places.empty()) return std::vector<std::vector<size_t>>(1);
    std::vector<std::vector<size_t>> groups;
    std::vector<size_t> rest;
    for (size_t p : places)
        if (!first || p != *first) rest.push_back(p);
    if (first && std::find(places.begin(), places.end(), *first) != places.end()) groups.push_back({*first});
    std::set<int> levels;
    for (size_t p : rest) levels.insert(multipliers.at(p));
    for (int m : levels) {
        std::vector<size_t> g;
        for (size_t p : rest)
            if (multipliers.at(p) == m) g.push_back(p);
        groups.push_back(std::move(g));
    }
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
    const double tightest = tightest_fill_e_offset(act);
    const nlohmann::json early_fill{{"e_offset_ms", tightest},
                                    {"needs_early_hit", early_fill_needs_timing(tightest)},
                                    {"e_critical", tightest_fill_is_early(act)},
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
                             const ReplayResult& replay, const core::Rules& rules, double margin_ms) {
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
    // (tightest_fill_is_early), the press is judged by that deadline with the
    // margin before it (the early-fill press, below).
    struct EarlyFill {
        size_t act;
        double e_offset_ms;  // tightest_fill_e_offset
    };
    std::map<size_t, EarlyFill> early_fill_at;  // ready chord -> its activation
    for (size_t a = 0; a < acts.size(); ++a) {
        const Activation& act = *acts[a];
        if (!tightest_fill_is_early(act)) continue;
        const double figure = tightest_fill_e_offset(act);
        const std::string who = "the activation at " + tick_text(act.timecode.ticks());
        const int64_t ready = *act.sp_ready_tick();
        const std::optional<int> rc = chords.at(ready);
        if (!rc || !valid(*rc))
            stop(who + "'s fill is an early fill, and no chord sits on its ready " + tick_text(ready) +
                 " (the bar arrived at an earlier Star Power end), so no press can be timed for it");
        const size_t r = static_cast<size_t>(*rc);
        // A fill that needs the early hit has its deadline at or before the
        // chord's time. A press aimed on the deadline is judged on it, where
        // the game clears the fill (FL-19 on docs/clone-hero/04-fills.md),
        // and no engine owner says how much earlier is early enough.
        if (early_fill_needs_timing(figure) && !(margin_ms > 0.0))
            throw EarlyFillNoRoom(chord_name(r) + " makes Star Power ready for " + who +
                                      ", whose fill needs it hit early, and the margin is 0 ms, so its press would "
                                      "aim on the fill's deadline, where the fill no longer appears",
                                  replay.chords[r].index);
        if (early_fill_at.count(r) > 0)
            stop(chord_name(r) + " makes Star Power ready for two activations whose fills are early fills; no "
                 "rule times both");
        early_fill_at[r] = EarlyFill{a, figure};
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

    // ---- the end a squeeze has once its anchor is judged
    // Squeeze k of activation a is measured against its own end, which moves
    // with its anchor's judge time the engine's way (end_shift_ms). The anchor
    // is judged at its aim: the split's when a timed squeeze leads it
    // (squeeze_judge_times), else on its own time. `late_ms` judges it that
    // much later still. A press goes down at or after its aim, never before,
    // so an anchor can only land late: a press that must follow the end
    // clears the end at `late_ms` = the margin, and one judged by the end
    // reads it at 0, since a late anchor only gives it more room.
    auto squeeze_end_at = [&](size_t a, size_t k, double late_ms) {
        const Activation& act = *acts[a];
        // activation_json stopped on a squeeze with no end or anchor.
        const size_t step = *act.squeeze_end_step(k);
        const int64_t anchor_tick = act.end_anchor_tick(step);
        const int64_t end_tick = act.sp_end_steps[step].end_tick;
        double aim = 0.0;  // off the anchor's time, negative early
        if (const std::optional<int> ca = chords.at(anchor_tick))
            if (const auto led = by_anchor.find(*ca); led != by_anchor.end()) aim = timed[led->second].split.anchor_aim_ms;
        // With the song's timing, end_shift_ms reads no ratio; the press Late
        // takes the signed judge offset as it is.
        return ms_of(end_tick) + end_shift_ms(Press::Late, 0.0, &timing, anchor_tick, end_tick, aim + late_ms);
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
    // end: the deactivation node of its payment, as its anchor's lead moves
    // it (final_shift). A press judged past that end is paid without Star
    // Power (SP-29 on docs/clone-hero/05-star-power.md), so a chord whose
    // window's last judged point (last_judge_ms) is later than that end is
    // banded by end_band at it. Unset when no payment's end falls inside the
    // chord's window that way; the activation and that end otherwise.
    auto end_of = [&](size_t i) -> std::optional<std::pair<size_t, double>> {
        std::optional<std::pair<size_t, double>> out;
        const double last = last_judge_ms(replay.chords[i].ms, sides[i]);
        for (const ReplayPayment& p : replay.chords[i].paid_by) {
            const size_t a = act_of(p.act_tick, i);
            const double end = ms_of(p.deact_tick) + final_shift[a];
            if (!(last > end)) continue;
            if (acts[a]->deact_tick() != std::optional<int64_t>(p.deact_tick))
                stop(chord_name(i) + "'s payment names the end at " + tick_text(p.deact_tick) +
                     ", and its activation's deactivation node is another tick; the replay and the path give two "
                     "ends");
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

    // ---- the presses, chord by chord
    // Each press holds gems of one chord that share one band, from one
    // engine owner: window_band for a plain press, end_band at the end its
    // payment names (end_of), late_gem_band or end_band from the engine's
    // squeeze split. Its aim is band_aim_ms of that band, or the split's
    // judge target for an anchor; a press with no aim goes on the first read
    // inside its band. The schedule places nothing: it moves no press for
    // another and takes no point of a band but its chord's time or its front,
    // past which the margin then moves it (the margin, below).
    // Which margin a press carries: none, the one before the end that judges
    // it (an end_band press), or the one after the end it must follow (a
    // squeeze-out's late gem, late_gem_band).
    enum class Margin { None, ByEnd, LateGem };
    struct Press {
        size_t chord = 0;
        std::vector<size_t> gems;
        std::optional<double> aim_ms;    // off its chord's time; unset: no aim
        Band band;
        size_t group = 0;                // its place among its chord's groups
        std::optional<size_t> follows;   // the group it goes down the frame after
        const char* rule = "plain";
        std::optional<size_t> act;       // timed_from_end
        std::optional<ChordNote> pad;    // a skip_fill press's one pad; it has no gems
        Margin margin = Margin::None;
        // A late gem's: the end it must clear, its squeeze's end with the
        // anchor the margin late (squeeze_end_at), and whether an aim that
        // already clears it by the margin stays where it is.
        double clears_ms = 0.0;
        bool keeps_aim_when_clear = false;
    };
    std::vector<Press> presses;
    // Every group of one chord in one call shares its aim and band. A later
    // group goes down the frame after the group before it, so the game
    // scores the gems in the groups' order (SC-38 on
    // docs/clone-hero/06-scoring.md): its row names that group.
    auto add_groups = [&](size_t i, const std::vector<std::vector<size_t>>& groups, std::optional<double> aim_ms,
                          const Band& band, const char* rule, std::optional<size_t> act = std::nullopt,
                          Margin margin = Margin::None) {
        for (size_t g = 0; g < groups.size(); ++g) {
            Press p;
            p.chord = i;
            p.gems = groups[g];
            p.aim_ms = aim_ms;
            p.band = band;
            p.group = g;
            if (g > 0) p.follows = g - 1;
            p.rule = rule;
            p.act = act;
            p.margin = margin;
            presses.push_back(std::move(p));
        }
    };
    for (size_t i = 0; i < n; ++i) {
        const ReplayChord& c = replay.chords[i];
        const int ci = static_cast<int>(i);
        const auto early = early_fill_at.find(i);
        // The ready chord of an early fill takes the early-fill press; a
        // chord that another rule times too stops.
        if (early != early_fill_at.end()) {
            const char* other = by_anchor.count(ci) > 0     ? "leads a squeeze"
                                : squeeze_at.count(ci) > 0  ? "is a squeeze"
                                : declined.count(c.tick) > 0 ? "is a skipped fill"
                                : end_of(i)                 ? "is judged by a Star Power end"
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
            if (squeeze_at.count(ci) > 0 || on_end || end_of(i))
                stop(chord_name(i) + " leads a squeeze and is also a squeeze or an end; no rule times both");
            const Timed& t = timed[by_anchor.at(ci)];
            add_groups(i, press_groups(mults, sent[i], flagged(i)), t.t.anchor_judge_ms - c.ms, window, "anchor");
            continue;
        }

        if (squeeze_at.count(ci) > 0) {
            const auto [a, k] = squeeze_at[ci];
            // A squeeze that needs no timing is not led for: its anchor is
            // judged at its own aim, and the end that aim gives
            // (squeeze_end_at) bands a squeeze-in and a squeeze-out's late
            // gems. Those presses are aimed on time and moved by the margin
            // pass only when on time would not keep the margin.
            const bool untimed = acts[a]->sqinouts[k].needs_no_timing();
            if (untimed && acts[a]->sqinouts[k].kind == SqueezeKind::SqIn) {
                // Judged by that end, as an sp_end press is by its end.
                const Band band = end_band(c.ms, side, squeeze_end_at(a, k, 0.0));
                add_groups(i, press_groups(mults, sent[i], flagged(i)), band_aim_ms(band, c.ms), band,
                           "needs_no_timing", a, Margin::ByEnd);
                continue;
            }
            const Timed* t = untimed ? nullptr : &timed[timed_of.at({a, k})];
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
                    add_groups(i, press_groups(mults, inside, flagged(i)), band_aim_ms(window, c.ms), window,
                               "needs_no_timing");
                } else if (!inside.empty()) {
                    const double inside_end = ms_of(*acts[a]->deact_tick()) + final_shift[a];
                    if (inside_end != t->split.aim_end_ms)
                        stop(chord_name(i) + " is a squeeze-out whose inside gems are paid by the end at " +
                             std::to_string(inside_end) + " ms, and its squeeze split puts the end at " +
                             std::to_string(t->split.aim_end_ms) + " ms; no press is judged by two ends");
                    const Band inside_band = end_band(c.ms, side, t->split.aim_end_ms);
                    add_groups(i, press_groups(mults, inside, std::nullopt), band_aim_ms(inside_band, c.ms),
                               inside_band, "squeeze_out_inside", a, Margin::ByEnd);
                }
                if (untimed && late_gems.empty()) continue;
                // The end with its anchor at its aim.
                const double end_ms = squeeze_end_at(a, k, 0.0);
                // The late press goes after the end, not the frame after the
                // inside groups, so it names no group to follow. It must clear
                // the end its anchor gives landing the margin late. An end
                // before its window opens leaves the whole window after it,
                // since no press is judged outside its own window.
                Press late;
                late.chord = i;
                late.gems = late_gems;
                late.band = t                         ? t->split.squeeze_band
                            : end_ms < window.from_ms ? window
                                                      : late_gem_band(c.ms, side, end_ms);
                late.aim_ms = band_aim_ms(late.band, c.ms);
                late.group = 0;
                for (auto p = presses.rbegin(); p != presses.rend() && p->chord == i; ++p)
                    late.group = std::max(late.group, p->group + 1);
                late.rule = untimed ? "needs_no_timing_late" : "squeeze_out_late";
                late.act = a;
                late.margin = Margin::LateGem;
                late.clears_ms = squeeze_end_at(a, k, margin_ms);
                late.keeps_aim_when_clear = untimed;
                presses.push_back(std::move(late));
            } else {
                const SqueezeSplit& s = t->split;
                add_groups(i, press_groups(mults, sent[i], std::nullopt), band_aim_ms(s.squeeze_band, c.ms),
                           s.squeeze_band, "squeeze_in", a, Margin::ByEnd);
            }
            continue;
        }

        const std::vector<std::vector<size_t>> groups = press_groups(mults, sent[i], flagged(i));
        if (early != early_fill_at.end()) {
            // Every gem shares the aim: the phrase is credited on the gem hit
            // last (SP-35 on docs/clone-hero/05-star-power.md). The press is
            // judged by the fill's deadline the way an sp_end press is judged
            // by its end: end_band at the deadline, aimed on time, and the
            // margin pass moves that aim to the margin before the band's end
            // when on time would not keep it.
            const Band band = end_band(c.ms, side, c.ms + early->second.e_offset_ms);
            add_groups(i, groups, band_aim_ms(window, c.ms), band, "early_fill", std::nullopt, Margin::ByEnd);
            continue;
        }
        if (const auto e = end_of(i)) {
            const Band band = end_band(c.ms, side, e->second);
            add_groups(i, groups, band_aim_ms(band, c.ms), band, "sp_end", e->first, Margin::ByEnd);
            continue;
        }
        add_groups(i, groups, band_aim_ms(window, c.ms), window, "plain");
    }

    // ---- the margin: margin_ms past each real limit
    // A squeeze press depends on three limits, each with its owner: the end
    // that judges it or that it must follow (its band's edge from end_band or
    // late_gem_band), its own window's edges (first_judge_ms, last_judge_ms),
    // and the opening of every earlier chord's window, before which a press
    // reaches no note (first_judge_ms of each earlier chord, TM-50's walk
    // exit). reach_from[i] is the latest of chord i's own front edge and every
    // earlier chord's opening.
    const double margin = margin_ms;
    // A press that cannot keep the margin clear of both limits stops the
    // schedule with MarginStop, which names the chord and the two limits.
    auto margin_stop = [&](size_t i, const std::string& line, double first_ms, double last_ms) {
        throw MarginStop(line, replay.chords[i].index, first_ms, last_ms);
    };
    std::vector<double> reach_from(n);
    for (size_t i = 0; i < n; ++i) {
        const double own = first_judge_ms(replay.chords[i].ms, sides[i]);
        reach_from[i] = i == 0 ? own : std::max(reach_from[i - 1], own);
    }
    // A press with no aim may go down from the margin after reach_from, never
    // later than its band's back edge.
    auto hold_front = [&](Press& p) {
        const double front = reach_from[p.chord] + margin;
        if (front > p.band.from_ms) {
            p.band.from_ms = front;
            p.band.from_strict = false;
        }
        if (p.band.from_ms > p.band.to_ms)
            margin_stop(p.chord,
                        chord_name(p.chord) + "'s " + p.rule + " press may not go before " + std::to_string(front) +
                            " ms (the margin after " + std::to_string(reach_from[p.chord]) +
                            " ms, where it can first reach its note) and must be judged by " +
                            std::to_string(p.band.to_ms) + " ms, so no press keeps the margin",
                        reach_from[p.chord], p.band.to_ms);
    };
    for (Press& p : presses) {
        if (p.margin == Margin::None) continue;
        const double t = replay.chords[p.chord].ms;
        const double from = reach_from[p.chord];
        if (p.margin == Margin::LateGem) {
            // After the latest of the end it must clear (clears_ms, the end
            // with its anchor the margin late), its band's front, its own
            // front edge and every earlier chord's opening, with room before
            // its own back edge.
            const double earliest = std::max({p.clears_ms, p.band.from_ms, from});
            if (p.band.to_ms - earliest < margin)
                margin_stop(p.chord,
                            chord_name(p.chord) + "'s late gem can first be judged at " + std::to_string(earliest) +
                                " ms and its window closes at " + std::to_string(p.band.to_ms) +
                                " ms, so it cannot be the margin clear of both",
                            earliest, p.band.to_ms);
            // A squeeze-out that needs no timing stays on its aim when that
            // already keeps the margin; any other late gem aims the margin
            // after `earliest`.
            if (!(p.keeps_aim_when_clear && p.aim_ms && t + *p.aim_ms - earliest >= margin))
                p.aim_ms = earliest + margin - t;
            continue;
        }
        // Judged by an end: the band's back edge is that end, or its own
        // window's back edge when that comes first (end_band).
        const double end = p.band.to_ms;
        if (end - from < 2 * margin)
            margin_stop(p.chord,
                        chord_name(p.chord) + "'s " + p.rule + " press can first reach its note at " +
                            std::to_string(from) + " ms and must be judged by " + std::to_string(end) +
                            " ms, so it cannot be the margin clear of both",
                        from, end);
        if (!p.aim_ms)
            hold_front(p);
        else if (end - (t + *p.aim_ms) < margin)
            p.aim_ms = end - margin - t;
    }
    // On one pad, taken in chart order, an aimed press not strictly after the
    // aimed press before it gives up its aim when it does not carry the
    // margin, so chart order stays with the guard below and the kit agent and
    // no gap is added. Of two end-judged presses the earlier gives it up;
    // after a late gem the later press does. A press that gives up its aim
    // keeps its band, from hold_front. Every group of the chord's call gives
    // it up with it, since the groups share one aim and band.
    auto loser = [&](size_t a, size_t b) -> std::optional<size_t> {
        const Margin ma = presses[a].margin;
        const Margin mb = presses[b].margin;
        if (ma == Margin::None && mb == Margin::None) return std::nullopt;  // the guard's to stop
        if (ma == Margin::LateGem || mb == Margin::None) return b;
        if (ma == Margin::None || mb == Margin::ByEnd) return a;
        stop(chord_name(presses[a].chord) + "'s end-judged press and " + chord_name(presses[b].chord) +
             "'s late gem are out of chart order on one pad, and both carry the margin");
        return std::nullopt;
    };
    for (bool changed = true; changed;) {
        changed = false;
        std::map<uint32_t, std::vector<size_t>> aimed;  // each pad's aimed presses, in chart order
        for (size_t x = 0; x < presses.size(); ++x) {
            if (!presses[x].aim_ms) continue;
            const Chord::NoteList notes = chords.chords[presses[x].chord].note_list(true);
            for (size_t g : presses[x].gems) aimed[lane_bit(notes[g])].push_back(x);
        }
        auto judged = [&](size_t x) { return replay.chords[presses[x].chord].ms + *presses[x].aim_ms; };
        for (const auto& [pad, xs] : aimed) {
            for (size_t k = 1; k < xs.size() && !changed; ++k) {
                if (judged(xs[k]) > judged(xs[k - 1])) continue;
                const std::optional<size_t> out = loser(xs[k - 1], xs[k]);
                if (!out) continue;
                const Press lost = presses[*out];
                if (std::string_view(lost.rule) == "anchor")
                    stop(chord_name(lost.chord) + "'s anchor press is out of chart order on pad " + std::to_string(pad) +
                         " beside a press that carries the margin, and its squeeze depends on its aim");
                for (Press& q : presses)
                    if (q.chord == lost.chord && std::string_view(q.rule) == lost.rule && q.aim_ms) {
                        q.aim_ms.reset();
                        hold_front(q);
                    }
                changed = true;
            }
            if (changed) break;
        }
    }

    // ---- the guard: on each pad, every aimed press inside its own window
    // and strictly after the one before it in chart order
    // (pad_press_order_failure, the one home of TM-50). A press with no aim
    // has no planned judge time, so the guard has none to check for it.
    std::map<uint32_t, std::vector<PlacedHit>> by_pad;
    std::map<uint32_t, std::vector<size_t>> press_of;  // the press each of by_pad's hits came from
    for (size_t x = 0; x < presses.size(); ++x) {
        const Press& p = presses[x];
        if (!p.aim_ms) continue;
        const Chord::NoteList notes = chords.chords[p.chord].note_list(true);
        for (size_t g : p.gems) {
            by_pad[lane_bit(notes[g])].push_back(
                PlacedHit{static_cast<int>(p.chord), replay.chords[p.chord].ms + *p.aim_ms, {}});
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
            p.aim_ms = band_aim_ms(window, c.ms);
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
        // A late gem's aim is measured past this end as well as its band's
        // front, so the file records it.
        if (p.margin == Margin::LateGem) row["clears_ms"] = p.clears_ms;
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

double margin_from_flag(const std::optional<std::string>& flag) {
    if (!flag) return kDefaultMarginMs;
    // A whole number, read by app::parse_whole_number, the reader --cap uses.
    const std::optional<int> n = app::parse_whole_number(*flag);
    if (!n || *n < 0)
        throw std::runtime_error("--margin needs a whole number of ms, 0 or more; got \"" + *flag + "\"");
    return static_cast<double>(*n);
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
    nlohmann::json out = schedule_json(song, acts, replay, settings.rules, margin_ms);
    out["speed_percent"] = song.speed_percent();
    out["safe_paths"] = settings.safe_paths;
    return out;
}

}  // namespace hydra::schedule
