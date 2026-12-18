#include "search/engine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/backend_value.h"
#include "core/note_window.h"
#include "core/replay.h"  // sqin_phrase_ticks
#include "core/scoring.h"  // forced_sp_points, ForcedSpRow
#include "core/sqout_chord.h"
#include "core/squeeze_rating.h"

namespace hydra {

// How the engine's graph walk (enumerate, below) reads a node's branch edge,
// which ScoreGraphNode keeps private. It is defined here and nowhere else.
struct EngineGraphWalk {
    static const ScoreGraphEdge* branch_edge(const ScoreGraphNode& n) { return n.branch_edge_; }
};

namespace {

// "No value" for optional doubles a path carries; every comparison with NaN is
// false, so a missing timing fails loudly rather than quietly.
const double NO_DOUBLE = std::numeric_limits<double>::quiet_NaN();
inline bool has_value(double v) { return !std::isnan(v); }

const int64_t NO_TIME = -1;
const int32_t DEACT_NONE = 0;
const int32_t DEACT_NORMAL = 1;
const int32_t DEACT_SQINOUT = 2;

// Names for the search path's score slots (SearchPath::sc below). The core
// Path's six score fields are the one list of categories; these only name the
// slot that holds each one.
enum ScoreSlot : int {
    kSlotNotes,
    kSlotCombo,
    kSlotSp,
    kSlotSolo,
    kSlotAccents,
    kSlotGhosts,
    kSlotCount
};

const int32_t NODE_BROKEN = -2;

// The early-fill rule lives in core/model.h (has_early_fill, fill_e_offset,
// fill_refuses, is_e0). branch_activate applies it; the search's group key
// (ready_class) counts the upcoming fills it refuses. Both ask it with the
// song's game (Engine::game_) and read the offset from Engine::e_offset_at.

// Which fill an activation's early-fill offset is measured at: the first fill
// the path passed over, or the activation's own fill when it passed none.
// branch_activate and the D38 variant rebuild (own_early_fill) both ask here.
inline double recorded_e_offset(double first_passed, double own) {
    return has_value(first_passed) ? first_passed : own;
}

// ---- the graph, enumerated ----------------------------------------------
// The search is index-based (indices pack into memo keys and the output act
// records), so the graph is enumerated into index->object arrays, plus one
// value-view per node and edge that node()/edge() hand out.

// Cheap value-views over one node/edge, so the ported engine body keeps reading
// `n.tick` / `e.notes_points`. enumerate() builds one per node and edge, once.
struct NodeView {
    int64_t tick;
    int32_t adv_edge, branch_edge, is_sp;
};
struct EdgeView {
    int32_t dest;
    int32_t notes_points, comboscore, spscore, soloscore, accentscore, ghostscore;
    int32_t frontend_sp_points;
    int32_t banked_phrase_ordinal;
    double activation_fill_deadline_ms;
    // A deactivation edge's squeeze choices: Enum::choices[choice_begin,
    // choice_end), in chart order (ScoreGraphEdge::squeeze_choices).
    int32_t choice_begin, choice_end;
};
// One squeeze choice of a deactivation edge, in ticks.
struct ChoiceView {
    int64_t chord;
    double timing;
    int64_t sqin_time;  // a late chord's (SqueezeChoice::sqin_time), else NO_TIME
    int32_t late;
};

struct Enum {
    std::vector<const ScoreGraphNode*> nodes;
    std::vector<const ScoreGraphEdge*> edges;
    // One view per node and per edge, in index order, built once at the end
    // of enumerate(): the hot loop indexes these instead of rebuilding a view
    // through hash-map lookups on every read.
    std::vector<NodeView> node_views;
    std::vector<EdgeView> edge_views;
    // Every deactivation edge's squeeze choices, back to back.
    std::vector<ChoiceView> choices;
    int32_t start = -1;
    // The graph's backend rows; each deactivation edge reads a range of them.
    const std::vector<BackendSqueeze>* all_backends = nullptr;
};

Enum enumerate(const ScoreGraph& graph) {
    Enum en;
    en.all_backends = &graph.all_backends();
    // Each node's and edge's index here, by its place in the graph's pool
    // (pool_index), or -1 until it is reached.
    std::vector<int32_t> node_idx(graph.node_pool_size(), -1);
    std::vector<int32_t> edge_idx(graph.edge_pool_size(), -1);
    std::vector<const ScoreGraphNode*> pend_nodes;
    std::vector<const ScoreGraphEdge*> pend_edges;

    std::function<int32_t(const ScoreGraphNode*)> nid =
        [&](const ScoreGraphNode* n) -> int32_t {
        if (n == nullptr) return -1;
        int32_t& slot = node_idx.at(static_cast<size_t>(n->pool_index));
        if (slot >= 0) return slot;
        slot = static_cast<int32_t>(en.nodes.size());
        en.nodes.push_back(n);
        pend_nodes.push_back(n);
        return slot;
    };
    std::function<int32_t(const ScoreGraphEdge*)> eid =
        [&](const ScoreGraphEdge* e) -> int32_t {
        if (e == nullptr) return -1;
        int32_t& slot = edge_idx.at(static_cast<size_t>(e->pool_index));
        if (slot >= 0) return slot;
        slot = static_cast<int32_t>(en.edges.size());
        en.edges.push_back(e);
        pend_edges.push_back(e);
        return slot;
    };

    en.start = nid(graph.start());
    while (!pend_nodes.empty() || !pend_edges.empty()) {
        while (!pend_nodes.empty()) {
            const ScoreGraphNode* n = pend_nodes.back();
            pend_nodes.pop_back();
            eid(n->adv_edge);
            eid(EngineGraphWalk::branch_edge(*n));
        }
        while (!pend_edges.empty()) {
            const ScoreGraphEdge* e = pend_edges.back();
            pend_edges.pop_back();
            nid(e->dest);
        }
    }

    // Every reachable pointer is indexed now, so each view resolves fully;
    // one that does not is a broken graph and fails here.
    auto indexed = [](const std::vector<int32_t>& idx, int32_t pool_index) -> int32_t {
        const int32_t i = idx.at(static_cast<size_t>(pool_index));
        if (i < 0) throw std::logic_error("enumerate: a graph pointer was never reached");
        return i;
    };
    auto node_of = [&](const ScoreGraphNode* n) -> int32_t {
        return n == nullptr ? -1 : indexed(node_idx, n->pool_index);
    };
    auto edge_of = [&](const ScoreGraphEdge* e) -> int32_t {
        return e == nullptr ? -1 : indexed(edge_idx, e->pool_index);
    };

    en.node_views.reserve(en.nodes.size());
    for (const ScoreGraphNode* o : en.nodes) {
        NodeView v{};
        v.tick = o->timecode.ticks();
        v.adv_edge = edge_of(o->adv_edge);
        v.branch_edge = edge_of(EngineGraphWalk::branch_edge(*o));
        v.is_sp = o->is_sp ? 1 : 0;
        en.node_views.push_back(v);
    }

    en.edge_views.reserve(en.edges.size());
    for (const ScoreGraphEdge* o : en.edges) {
        EdgeView v{};
        v.dest = node_of(o->dest);
        v.notes_points = (int32_t)o->notes_points;
        v.comboscore = (int32_t)o->comboscore;
        v.spscore = (int32_t)o->spscore;
        v.soloscore = (int32_t)o->soloscore;
        v.accentscore = (int32_t)o->accentscore;
        v.ghostscore = (int32_t)o->ghostscore;
        v.frontend_sp_points = o->frontend_sp_points;
        v.banked_phrase_ordinal = o->banked_phrase_ordinal;
        // Unset on advance and deactivation edges. An activation edge without
        // one is refused in index_fills (audit R7.35).
        v.activation_fill_deadline_ms = o->activation_fill_deadline_ms
                                            ? *o->activation_fill_deadline_ms
                                            : NO_DOUBLE;
        v.choice_begin = (int32_t)en.choices.size();
        for (const SqueezeChoice& c : o->squeeze_choices)
            en.choices.push_back(ChoiceView{c.chord.ticks(), c.timing,
                                            c.sqin_time ? c.sqin_time->ticks() : NO_TIME,
                                            c.late ? 1 : 0});
        v.choice_end = (int32_t)en.choices.size();
        en.edge_views.push_back(v);
    }
    return en;
}

// ---- engine data structures ---------------------------------------------

struct Act {
    int32_t parent;
    int32_t act_node;
    // How many fills were passed over before it, for act_within_limit's E0
    // test. The record stores the fills themselves (skip_tail).
    int32_t skips;
    int32_t deact_edge;
    int32_t sq_tail;
    int32_t depth;
    double e_offset;
    // The SP-end steps so far, an index into ends_, or -1. Copied off the
    // live path when the activation closes. The clamp note and the collected
    // phrases are steps of it.
    int32_t end_tail;
    // Where each bar this activation spends arrived (an index into banks_),
    // or -1. Taken off the live path when the activation is made.
    int32_t bank_tail;
    // The fills passed over before this activation (an index into fills_),
    // or -1. Taken off the live path when the activation is made.
    int32_t skip_tail;
    // The phrase chord its closing SqOut squeezed out, or NO_TIME. The deact
    // edge lists several choices; this is the one the window was offered.
    int64_t sqout_phrase;
};
struct SqNode {
    int32_t prev;
    SqueezeKind kind;
    double offset;
};
// One tick in a chain of ticks (a bank arrival or a passed-over fill),
// linked to the one before.
struct ColNode {
    int32_t prev;
    int64_t tick;
};
// One passed-over fill in a chain, linked to the one before: its tick and the
// e_offset branch_activate worked out there.
struct FillNode {
    int32_t prev;
    int64_t tick;
    double e_offset;
};
// One SP-end step of the running activation, linked to the one before.
struct EndNode {
    int32_t prev;
    int64_t tick;
    int64_t end;
    SpEndKind kind;
    // A Collected or Clamped step: the end it moved from, when that end can
    // give this phrase back (SpExtension::sqout_node), else NO_TIME. Only
    // there is the phrase offered as a squeeze (core::offered_phrase, D36).
    // A step relabelled SqIn keeps it: offered_phrase itself skips a phrase
    // the window squeezed in (D34). Engine state only; the record's
    // SpEndStep does not carry it.
    int64_t sqout_at;
};
// A path's six score lines in slot order (ScoreSlot) and its base_unpaid:
// what the engine hands rebuild for one path, and, on a Variant, how far its
// own lines sat from its leader's.
struct ScoreLines {
    int32_t sc[kSlotCount];
    int32_t base_unpaid;
};
// The sum of six lines held in slot order (score_total): the one place the
// slots map onto it. emit_path and the check that a variant ties its parent
// both read it.
inline int64_t slots_total(const int32_t (&sc)[kSlotCount]) {
    return score_total(sc[kSlotNotes], sc[kSlotCombo], sc[kSlotSp], sc[kSlotSolo],
                       sc[kSlotAccents], sc[kSlotGhosts]);
}
inline int64_t lines_total(const ScoreLines& l) { return slots_total(l.sc); }
struct Variant {
    int32_t prev;
    int32_t var_point;
    int32_t act_tail;
    int32_t var_head;
    int32_t tied_count;
    int64_t sp_end;
    int32_t end_tail;
    // Folded while its last activation's SP was still running. From the fold
    // on, the leader's closing of that window is the variant's own (D3).
    bool open_sp;
    // The chart tick of the node both paths stood on at the fold.
    int64_t fold_tick;
    // How many squeezes the leader's running window held at the fold. Any
    // later ones happened after it, on both paths.
    int32_t fold_sq_count;
    // The path had finished the song when it folded.
    bool finished;
    // Its banked bars at the fold (an index into banks_, or -1). For a finished
    // path this is its whole trailing list; between windows, its first m bars.
    int32_t bank_tail;
    // Its own early-fill facts at the fold (D38), for the activation its
    // leader takes next: its SP-ready time, the fills it passed over since
    // its last window (an index into fills_, or -1), and the e_offset at the
    // first of them (NO_DOUBLE when none).
    double sp_ready_ms;
    int32_t skip_tail;
    double skipped_e_offset;
    // Its six lines and base_unpaid less its leader's at the fold. The two
    // tie there, so the six differences add up to zero; they differ when the
    // two passed over different fills before the fold (charge_passed_fill).
    // From the fold on both take the same edges and the same charges, so
    // emit_variant adds this to the leader's final lines.
    ScoreLines gap;
};
// One path's state while the search walks the graph. The core Path
// (core/model.h) is what the search hands back; rebuild below makes those.
struct SearchPath {
    int32_t node;
    int32_t sp_bars;
    int32_t currentskips;
    // Phrases still ahead of the path that a squeeze already accounted for.
    // They are the first phrases on the edges to come, in chart order: the
    // spent ones first, then the banked one.
    //  - spent: late-SqIn phrases (D32, D34). Their SP extension is already
    //    in sp_end_time and their SqIn step is written, so reaching one adds
    //    no step and no bar, on SP or off it.
    //  - banked_ahead: 0 or 1, off SP only. A late squeeze-out's phrase,
    //    whose bar the squeeze-out already banked (it is in sp_bars and
    //    bank_tail). Reaching it adds nothing. An edge that passes without it
    //    hands that bar back, and the phrase's own edge adds it again.
    int32_t spent;
    int32_t banked_ahead;
    int32_t act_tail;
    int32_t var_head;
    int32_t tied_count;
    int32_t sc[kSlotCount];
    int64_t score;
    // What the fills it passed over took off the lines the chart base score
    // sums (charge_passed_fill). Not part of score.
    int32_t base_unpaid;
    int64_t sp_end_time;
    // The running activation's SP-end steps so far (an index into ends_),
    // or -1. Handed to the Act at deactivation.
    int32_t end_tail;
    // The bars banked since the last window closed, one arrival tick each
    // (an index into banks_), or -1. Always holds p.sp_bars entries. Handed to
    // the Act at activation.
    int32_t bank_tail;
    // The fills passed over since the last activation, one tick each (an
    // index into fills_), or -1. Always holds currentskips entries. Handed to
    // the Act at activation.
    int32_t skip_tail;
    // The running activation's banked phrase in squeeze reach (the act
    // edge's banked_phrase_ordinal), 0 for none. Read only while SP runs.
    int32_t banked_phrase_ordinal;
    double sp_ready_ms;
    double skipped_e_offset;
    // Some closed activation already has a timing outside this run's limit
    // (act_within_limit). Once set it stays set.
    bool over_prefix;
    // Under EngineOptions::safe_paths: some timing already on the path holds
    // a row that reads short (Engine::act_is_unsafe). Each timing is judged
    // in the sweep step it joins the path. Once set it stays set.
    bool unsafe;
};

// The decision-log output, rebuilt into core Paths (core/model.h) locally.
struct OutPath {
    // The path's own six lines and Path::base_unpaid, a variant's included
    // (emit_variant).
    ScoreLines lines;
    int32_t var_point, depth, act_begin, act_end;
    // The bars banked after the last window: out_ticks_[bank_begin, bank_end).
    int32_t bank_begin, bank_end;
    // The fills passed over after the last activation:
    // out_ticks_[skip_begin, skip_end).
    int32_t skip_begin, skip_end;
    // On a root path only (depth 0): how many paths the engine folded into it,
    // its own running count for the tie limit. rebuild checks it against the
    // recount of the finished tree (Path::recount_tied_paths), which is the
    // count that is stored. 0 on a variant.
    int32_t tied_count;
};
struct OutAct {
    int32_t act_node, deact_edge, sq_begin, sq_end;
    double e_offset;
    // Only set (non-NO_TIME) on a path's last activation when it never
    // deactivated: the engine's tracked SP end, extensions included.
    int64_t final_sp_end;
    // The SP-end history: out_ends_[end_begin, end_end).
    int32_t end_begin, end_end;
    // Where each bar it spends arrived: out_ticks_[bank_begin, bank_end).
    int32_t bank_begin, bank_end;
    // The fills passed over before it: out_ticks_[skip_begin, skip_end).
    int32_t skip_begin, skip_end;
    // The phrase chord its closing SqOut squeezed out (Act::sqout_phrase).
    int64_t sqout_phrase;
};
struct OutSq {
    SqueezeKind kind;
    double offset;
};

// What one window pays because of the same-pad order (forced_sp_points,
// core/scoring.h), from its squeezed-in chords, its final end and its
// squeezed-out chord. The search's pay (Engine::create_deactivated_path) and
// the record's rows (build_activation) both ask it, so the two never differ.
// Empty when the graph built no inputs (ScoreGraph::same_pad_inputs); a
// squeezed-in chord after the end then means the graph's gate was wrong, so
// it throws std::logic_error instead of paying nothing.
std::vector<ForcedSpRow> window_forced_sp(const ScoreGraph& graph,
                                          const std::vector<int64_t>& sqin_ticks,
                                          int64_t end_tick, std::optional<int64_t> sqout_tick) {
    const SamePadInputs* in = graph.same_pad_inputs();
    if (!in) {
        for (const int64_t t : sqin_ticks)
            if (core::after_sp_end(t, end_tick))
                throw std::logic_error("search: the squeezed-in chord at tick " +
                                       std::to_string(t) +
                                       " sits after its window's end, but the graph built "
                                       "no same-pad inputs");
        return {};
    }
    return forced_sp_points(in->chords, in->rows, sqin_ticks, end_tick, sqout_tick,
                            graph.rules().sqout_rule);
}

// One activation record from the decision log: `oa` and the ranges it names
// in the pools. The copy-out (rebuild) and the safe-paths test
// (Engine::act_is_unsafe) both build their records here, so the record the
// test judges is the record the Paths tab later shows.
Activation build_activation(const ScoreGraph& graph, const Enum& en, const OutAct& oa,
                            const std::vector<OutSq>& out_sqs,
                            const std::vector<SpEndStep>& out_ends,
                            const std::vector<int64_t>& out_ticks,
                            const std::vector<double>& out_tick_e_offsets,
                            const std::vector<BackendSqueeze>& tail_backends,
                            const SongTiming& timing) {
    const ScoreGraphNode* node = en.nodes[(size_t)oa.act_node];

    Activation act;
    act.timecode = node->timecode;
    // An activation node is a chart note, so it always carries the
    // chord hit there.
    act.chord = node->chord.value();
    act.bank_rise_ticks.assign(out_ticks.begin() + oa.bank_begin,
                               out_ticks.begin() + oa.bank_end);
    act.skipped_fill_ticks.assign(out_ticks.begin() + oa.skip_begin,
                                  out_ticks.begin() + oa.skip_end);
    // The activation edge leaving this node, as enumerate indexed it.
    act.frontend_sp_points =
        en.edges[(size_t)en.node_views[(size_t)oa.act_node].branch_edge]->frontend_sp_points;
    // A game with no early fill has no offsets to record: the activation's
    // stays empty, and so does the list beside its skipped fills.
    if (has_early_fill(*graph.song().game_rules)) {
        act.skipped_fill_e_offsets.assign(out_tick_e_offsets.begin() + oa.skip_begin,
                                          out_tick_e_offsets.begin() + oa.skip_end);
        act.e_offset = oa.e_offset;
    } else {
        act.e_offset.reset();
    }
    // The window the engine judged this activation's fill by, the
    // graph's, so the activation's own E tests give the search's answer.
    act.e_window_ms = graph.early_fill_window_ms();
    if (oa.deact_edge >= 0) {
        act.backends = graph.edge_backends(*en.edges[(size_t)oa.deact_edge]);
    } else if (oa.final_sp_end != NO_TIME) {
        // SP outlasted the chart, so no deact edge was ever built and
        // no edge holds these notes. Measure the song's trailing notes
        // against the SP end the search tracked -- the same offset rule
        // (offset_from_sp_end) a deact edge's rows use, just against a
        // node the graph never made.
        const double end_ms = timing.ms_index().at(oa.final_sp_end);
        for (const BackendSqueeze& b : tail_backends) {
            const double off = offset_from_sp_end(b.timecode.ms(), end_ms);
            // D5: the same window as every other row, from this
            // activation's own SP end, not from the song's last note.
            if (!within_squeeze_window(off)) continue;
            BackendSqueeze copy = b;
            copy.set_offset(off);
            act.backends.push_back(copy);
        }
    }
    // The SqIns go in here. A SqOut is always the last squeeze, and
    // set_sqout below builds its entry from its row, so its offset is
    // stored once. The search ranked the path by its own SqOut offset
    // (its squeeze choice's timing), so keep it to check against the row.
    bool took_sqout = false;
    double searched_sqout_ms = 0.0;
    for (int k = oa.sq_begin; k < oa.sq_end; ++k) {
        const OutSq& os = out_sqs[(size_t)k];
        if (os.kind == SqueezeKind::SqOut) {
            took_sqout = true;
            searched_sqout_ms = os.offset;
            continue;
        }
        act.sqinouts.push_back(SPSqueeze{os.kind, os.offset});
    }

    // A squeezed-out note is hit after SP has already ended, and every
    // note past it is hit after it, so nothing beyond the sqout note
    // can be a backend squeeze -- there is no way to still be in SP
    // for it. The deact edge's backend list is shared by every path
    // that deactivates there, squeezing out or not, so the trim
    // belongs here, per activation (set_sqout does it). This mirrors
    // the row loop of create_deactivated_path, which already
    // takes those notes back out of the score. The chord is
    // the one the window was offered (Act::sqout_phrase), not always
    // the window's first.
    if (took_sqout && oa.deact_edge >= 0 && oa.sqout_phrase != NO_TIME) {
        act.set_sqout(oa.sqout_phrase);
        // The record shows the row's offset; the search ranked by
        // its own. They must be the same number, or the record
        // would show a squeeze the search didn't rank.
        const double stored_ms = act.sqout_row()->offset();
        if (stored_ms != searched_sqout_ms)
            throw std::logic_error(
                "rebuild: the search's SqOut offset " +
                std::to_string(searched_sqout_ms) + " ms differs from its row's " +
                std::to_string(stored_ms) + " ms at tick " +
                std::to_string(oa.sqout_phrase));
    }

    // Every place this window's SP end moved, as the search did it.
    // Its last end is the deactivation node D (deact_tick()): the node
    // every backend row's offset was measured against (graph.cpp
    // add_deact_edge), or, when SP outlasted the chart, the end the
    // search tracked. Nothing here invents a value.
    act.set_sp_end_steps(std::vector<SpEndStep>(out_ends.begin() + oa.end_begin,
                                                out_ends.begin() + oa.end_end));
    // D36: a closed window's record ends on its deactivation node, tied
    // variants included (close_folded_act).
    if (oa.deact_edge >= 0 &&
        act.deact_tick() !=
            std::optional<int64_t>(en.edges[(size_t)oa.deact_edge]->dest->timecode.ticks()))
        throw std::logic_error("rebuild: a closed window's record ends off its deactivation node");

    // The rows the same-pad order forces this window to pay, as the search
    // paid them where the window closed (create_deactivated_path).
    if (oa.deact_edge >= 0) {
        const std::vector<ForcedSpRow> forced = window_forced_sp(
            graph, sqin_phrase_ticks(act), en.edges[(size_t)oa.deact_edge]->dest->timecode.ticks(),
            act.squeezed_out_tick());
        for (BackendSqueeze& row : act.backends)
            row.forced_sp_points = forced_on(forced, row.timecode.ticks());
    }

    // Stamp the frontend transfer scales through the one function
    // that computes them, from the SP-end steps just stamped. When the
    // scales can't be computed, every one stays unknown, never a
    // silent x1.00 (D4). No fresh record reaches this: see 'no fresh
    // record stores an unknown transfer scale'.
    if (auto scales = frontend_transfer_scales(act, timing)) {
        act.transfer_post = scales->post;
        for (size_t k = 0; k < act.sqinouts.size(); ++k)
            if (const std::optional<TransferScale> own = scales->sqin(act, k))
                act.sqinouts[k].set_transfer(own);
    }
    return act;
}

// Whether a built activation holds a row that reads short: any squeeze's row
// (squeeze_window_ends) or its early fill row (early_fill_row). An owner that
// gives no row gives nothing short. `timing` is the song's, the one `chords`
// was built under, and `sqout_rule` the search's own (Graph::rules).
bool has_short_row(const Activation& act, const ChordTimes& chords, const SongTiming& timing,
                   core::SqOutRule sqout_rule) {
    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
        const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &timing, sqout_rule);
        if (row && row->is_short()) return true;
    }
    const std::optional<WindowEnds> fill = early_fill_row(act, chords);
    return fill && fill->is_short();
}

class StampMap {
public:
    void reset(size_t want) {
        size_t cap = 16;
        while (cap < want * 2) cap <<= 1;
        if (cap > mask_ + 1) {
            mask_ = cap - 1;
            keys_.assign(cap, 0);
            keys2_.assign(cap, 0);
            vals_.assign(cap, 0);
            stamps_.assign(cap, 0);
            stamp_ = 0;
        }
        if (++stamp_ == 0) {
            std::fill(stamps_.begin(), stamps_.end(), 0u);
            stamp_ = 1;
        }
    }
    int32_t get_or_insert(uint64_t key, int32_t want_value, bool* inserted) {
        return get_or_insert(key, 0, want_value, inserted);
    }
    // A two-word key, compared exactly on both words (the search's group
    // key, D36).
    int32_t get_or_insert(uint64_t key, uint64_t key2, int32_t want_value, bool* inserted) {
        size_t i = hash(key ^ hash(key2)) & mask_;
        for (;;) {
            if (stamps_[i] != stamp_) {
                stamps_[i] = stamp_;
                keys_[i] = key;
                keys2_[i] = key2;
                vals_[i] = want_value;
                *inserted = true;
                return want_value;
            }
            if (keys_[i] == key && keys2_[i] == key2) {
                *inserted = false;
                return vals_[i];
            }
            i = (i + 1) & mask_;
        }
    }

private:
    static uint64_t hash(uint64_t x) {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }
    std::vector<uint64_t> keys_;
    std::vector<uint64_t> keys2_;
    std::vector<int32_t> vals_;
    std::vector<uint32_t> stamps_;
    size_t mask_ = 0;
    uint32_t stamp_ = 0;
};

// ---- the engine ----------------------------------------------------------

class Engine {
public:
    // `options` must outlive the engine: target_act_ticks_ points into it.
    Engine(const ScoreGraph& graph, const Enum& en, bool has_sp_cap, int32_t sp_cap,
           const EngineOptions& options, double backend_leeway_ms,
           int32_t max_tied_paths, double early_fill_window_ms)
        : en_(en),
          backend_leeway_ms_(backend_leeway_ms),
          early_fill_window_ms_(early_fill_window_ms),
          max_tied_paths_(max_tied_paths),
          has_sp_cap_(has_sp_cap),
          sp_cap_(sp_cap),
          depth_mode_(options.depth_mode),
          depth_value_(options.depth_value),
          has_ms_filter_(options.ms_filter.has_value()),
          ms_filter_(options.ms_filter.value_or(0.0)),
          no_skips_(options.no_skips),
          hard_ms_filter_(options.hard_ms_filter()),
          target_act_ticks_(options.target_act_ticks() ? &*options.target_act_ticks()
                                                       : nullptr),
          target_deact_ticks_(options.target_act_ticks() ? &options.target_deact_ticks
                                                         : nullptr),
          free_after_(options.free_after),
          graph_(graph),
          safe_paths_(options.safe_paths),
          game_(graph.song().game_rules) {
        index_fills();
        // The chord list the safe test reads, built once per search and only
        // when the option is on.
        if (safe_paths_) chords_ = chord_times(graph_.song());
    }

    bool run();

    // Optional 0..1 progress sink, called from run()'s BFS sweep as the frontier
    // advances through the chart. Reported values are monotonic non-decreasing.
    void set_progress_cb(std::function<void(float)> cb) { progress_cb_ = std::move(cb); }

    const std::vector<OutPath>& out_paths() const { return out_paths_; }
    const std::vector<OutAct>& out_acts() const { return out_acts_; }
    const std::vector<OutSq>& out_sqs() const { return out_sqs_; }
    const std::vector<SpEndStep>& out_ends() const { return out_ends_; }
    const std::vector<int64_t>& out_ticks() const { return out_ticks_; }
    const std::vector<double>& out_tick_e_offsets() const { return out_tick_e_offsets_; }

private:
    const NodeView& node(int32_t i) const { return en_.node_views[(size_t)i]; }
    const EdgeView& edge(int32_t i) const { return en_.edge_views[(size_t)i]; }
    const ScoreGraphEdge* eobj(int32_t i) const { return en_.edges[(size_t)i]; }

    int32_t new_act(int32_t parent, int32_t act_node, int32_t skips, double e_offset) {
        Act a;
        a.parent = parent;
        a.act_node = act_node;
        a.skips = skips;
        a.deact_edge = -1;
        a.sq_tail = -1;
        a.depth = (parent < 0 ? 0 : acts_[(size_t)parent].depth) + 1;
        a.e_offset = e_offset;
        a.end_tail = -1;
        a.bank_tail = -1;
        a.skip_tail = -1;
        a.sqout_phrase = NO_TIME;
        acts_.push_back(a);
        return (int32_t)acts_.size() - 1;
    }
    int32_t clone_tail(int32_t tail) {
        if (tail < 0) return -1;
        acts_.push_back(acts_[(size_t)tail]);
        return (int32_t)acts_.size() - 1;
    }
    int32_t push_sq(int32_t prev, SqueezeKind kind, double offset) {
        SqNode s;
        s.prev = prev;
        s.kind = kind;
        s.offset = offset;
        sqs_.push_back(s);
        return (int32_t)sqs_.size() - 1;
    }
    int32_t push_end(int32_t prev, int64_t tick, int64_t end, SpEndKind kind,
                     int64_t sqout_at = NO_TIME) {
        // Written field by field in the list's own slot: a step built in a
        // temporary and then copied in makes the CPU wait on that copy.
        EndNode& s = ends_.emplace_back();
        s.prev = prev;
        s.tick = tick;
        s.end = end;
        s.kind = kind;
        s.sqout_at = sqout_at;
        return (int32_t)ends_.size() - 1;
    }
    // Where the path's newest step can still be squeezed out (EndNode::
    // sqout_at), while that SP end is ahead of `tick`; NO_TIME otherwise.
    // The one future fact the squeeze rule reads that the SP end alone does
    // not say, so the group key holds it (reduce_iteration_paths, D36).
    int64_t pending_sqout_at(const SearchPath& p, int64_t tick) const {
        if (p.end_tail < 0) return NO_TIME;
        const int64_t at = ends_[(size_t)p.end_tail].sqout_at;
        return at != NO_TIME && at > tick ? at : NO_TIME;
    }
    // A squeeze-out gives its phrase back, and with it every step at or after
    // the squeezed-out chord. The one statement of that rule: trim_ends and
    // close_folded_act both ask it.
    static bool given_back(int64_t step_tick, int64_t sqout_phrase) {
        return step_tick >= sqout_phrase;
    }
    // An early SqIn's step is the step on the squeezed-in chord's tick: a
    // phrase the gauge received, so Collected, or Clamped when the cap pinned
    // the end on that phrase. A lone path's is its newest step (D36), and
    // never an SqIn step: a phrase it squeezed in is never offered again. A folded variant
    // can, when its own window squeezed the phrase in before the fold
    // (extreme tempos only); the step stays SqIn. Never the Activation step, which stays
    // first in the window's history. The one statement of that rule:
    // relabel_sqin and close_folded_act both ask it.
    static bool is_sqin_step(int64_t step_tick, bool step_is_activation, int64_t sqin_tick) {
        return step_tick == sqin_tick && !step_is_activation;
    }
    // The chain without the steps a squeeze-out at `tick` gives back.
    int32_t trim_ends(int32_t tail, int64_t tick) const {
        while (tail >= 0 && given_back(ends_[(size_t)tail].tick, tick))
            tail = ends_[(size_t)tail].prev;
        return tail;
    }
    // The chain with the step at `tick` relabelled SqIn. Nodes are shared
    // between paths, so the steps from it on are copied, never edited. An
    // early SqIn's phrase was collected before this point, so an SqIn step
    // (is_sqin_step) must sit at `tick`. When none does the state is
    // impossible: this returns false,
    // leaves `tail` alone, and the caller marks the path broken (the run then
    // throws, as for every other impossible state).
    bool relabel_sqin(int32_t& tail, int64_t tick) {
        std::vector<EndNode> after;
        int32_t t = tail;
        while (t >= 0 && ends_[(size_t)t].tick > tick) {
            after.push_back(ends_[(size_t)t]);
            t = ends_[(size_t)t].prev;
        }
        if (t < 0 ||
            !is_sqin_step(ends_[(size_t)t].tick, is_activation_kind(ends_[(size_t)t].kind), tick))
            return false;
        const EndNode found = ends_[(size_t)t];
        int32_t out = push_end(found.prev, found.tick, found.end, SpEndKind::SqIn, found.sqout_at);
        for (size_t k = after.size(); k-- > 0;)
            out = push_end(out, after[k].tick, after[k].end, after[k].kind, after[k].sqout_at);
        tail = out;
        return true;
    }
    // Whether the running window already squeezed the phrase on `tick` in:
    // it holds an SqIn step there. Steps run in tick order, so the walk stops
    // at the first one before `tick`.
    bool squeezed_in(const SearchPath& p, int64_t tick) const {
        for (int32_t t = p.end_tail; t >= 0; t = ends_[(size_t)t].prev) {
            const EndNode& s = ends_[(size_t)t];
            if (s.tick < tick) return false;
            if (is_sqin_step_on(s.tick, s.kind, tick)) return true;
        }
        return false;
    }
    int32_t act_count(const SearchPath& p) const {
        return p.act_tail < 0 ? 0 : acts_[(size_t)p.act_tail].depth;
    }
    // The deactivation node the running window is pinned to end on
    // (EngineOptions::target_deact_ticks), looked up by its activation's
    // tick; nullopt when it is not pinned or no target was given.
    std::optional<int64_t> pinned_end(const SearchPath& p) const {
        if (!target_deact_ticks_ || target_deact_ticks_->empty() || p.act_tail < 0)
            return std::nullopt;
        const std::optional<size_t> i = pin_index(act_fill_tick(p.act_tail));
        if (!i || *i >= target_deact_ticks_->size()) return std::nullopt;
        return (*target_deact_ticks_)[*i];
    }
    // The one lookup of a fill tick in EngineOptions::target_act_ticks: its
    // place in the list, or nullopt when the run pins no activation there.
    std::optional<size_t> pin_index(int64_t fill_tick) const {
        if (!target_act_ticks_) return std::nullopt;
        const auto it =
            std::lower_bound(target_act_ticks_->begin(), target_act_ticks_->end(), fill_tick);
        if (it == target_act_ticks_->end() || *it != fill_tick) return std::nullopt;
        return (size_t)(it - target_act_ticks_->begin());
    }
    bool is_pinned_fill(int64_t fill_tick) const { return pin_index(fill_tick).has_value(); }
    // The tick of the fill activation `act` started on.
    int64_t act_fill_tick(int32_t act) const { return node(acts_[(size_t)act].act_node).tick; }
    // Whether the caller pinned activation `act` (EngineOptions::target_act_ticks).
    // The caller chose it, so the Path limit (act_within_limit) does not judge
    // it. Safe paths (judge_safe) judges every activation and does not ask.
    // False for no activation.
    bool is_pinned_act(int32_t act) const {
        return act >= 0 && is_pinned_fill(act_fill_tick(act));
    }
    // Whether the fill on `fill_tick` follows the caller's pins rather than
    // branching freely: every fill of a targeted search, or with
    // EngineOptions::free_after only those at or before the last pin.
    bool follows_pins(int64_t fill_tick) const {
        if (!target_act_ticks_) return false;
        if (!free_after_) return true;
        return !target_act_ticks_->empty() && fill_tick <= target_act_ticks_->back();
    }
    int32_t sq_count(int32_t sq_tail) const {
        int32_t n = 0;
        for (int32_t s = sq_tail; s >= 0; s = sqs_[(size_t)s].prev) ++n;
        return n;
    }

    void advance(SearchPath& p);
    // The e_offset at a fill, for a game with an early fill (has_early_fill):
    // callers ask it only then. A game without one has no deadline to measure
    // from and no offset (Activation::e_offset stays empty). Every e_offset the
    // search works out comes from here, so branch_activate and the group key
    // (ready_class) agree.
    double e_offset_at(double deadline_ms, double ready_ms) const {
        return fill_e_offset(deadline_ms, ready_ms);
    }
    bool branch_activate(SearchPath& p, SearchPath* child);
    bool branch_deactivate(SearchPath& p, SearchPath* child, bool* has_child);
    // `sq` is the squeeze choice a SqOut child squeezes out; nullptr for a
    // plain end.
    void create_deactivated_path(const SearchPath& p, SearchPath* child, const ChoiceView* sq);
    // `*offered` is set to the choice the path is offered, when the answer
    // is DEACT_SQINOUT.
    int32_t deactivation_type(const EdgeView& e, const SearchPath& p,
                              const ChoiceView** offered) const;

    // Is every timing of this activation inside this run's limit? True for
    // no activation, and for every activation when the run has no limit.
    bool act_within_limit(int32_t act) const;
    bool passes_ms_filter(const SearchPath& p) const;

    // Under EngineOptions::safe_paths: whether activation `act`, built into
    // its record the copy-out's way (build_activation), holds a row that
    // reads short (has_short_row). `live_end_tail` is the running window's
    // SP-end steps on the live path, or -1 for a closed window, whose steps
    // are its own. The pools are left as they were.
    bool act_is_unsafe(int32_t act, int32_t live_end_tail);
    // Marks `p` unsafe when its newest activation is (act_is_unsafe). Called
    // in the sweep step a timing joins the path; does nothing with the
    // option off. A pinned activation is judged like any other.
    void judge_safe(SearchPath& p, int32_t live_end_tail);

    // The fills on the base track in chart order, for ready_class.
    void index_fills();
    uint64_t ready_class(const SearchPath& p, uint64_t* passable = nullptr) const;
    void close_last_activation(SearchPath& p) const;

    void reduce_iteration_paths();
    void reduce_group(const int32_t* members, int32_t n);
    bool outside_depth_band(int64_t score, int64_t best, int32_t outscored_by) const;
    bool can_outscore(int32_t idx) const;
    std::optional<int64_t> best_eligible_score(const int32_t* members, int32_t n) const;

    void emit_path(const SearchPath& p);
    // A parent's trailing lists in out_ticks_: its banked bars and its
    // passed-over fills after its last window.
    struct Trail {
        int32_t bank_begin, bank_end, skip_begin, skip_end;
    };
    // parent_lines is the parent's final lines, by value: out_paths_ grows
    // while the variants are written.
    void emit_variant(int32_t v, int32_t depth, const std::vector<int32_t>& parent_walk,
                      Trail parent_trail, ScoreLines parent_lines);
    void close_folded_act(int32_t own, int32_t lead, const Variant& var);
    void own_early_fill(const Variant& var, OutAct* next);
    // The deadline of the base-track fill on `tick` (index_fills' list).
    double fill_deadline_at(int64_t tick) const {
        const auto it = std::lower_bound(fill_tick_.begin(), fill_tick_.end(), tick);
        if (it == fill_tick_.end() || *it != tick)
            throw std::logic_error("no fill on a passed-over fill's tick");
        return fill_deadline_[(size_t)(it - fill_tick_.begin())];
    }
    void emit_acts(int32_t act_tail, int64_t sp_end_time, int32_t end_tail,
                   int32_t* begin, int32_t* end);
    // One activation's decision log entry, its squeezes, steps and ticks
    // copied into the out_ pools. emit_acts and act_is_unsafe both use it.
    OutAct emit_act(const Act& a);
    int32_t push_tick(std::vector<ColNode>& pool, int32_t prev, int64_t tick) {
        pool.push_back(ColNode{prev, tick});
        return (int32_t)pool.size() - 1;
    }
    int32_t push_fill(int32_t prev, int64_t tick, double e_offset) {
        fills_.push_back(FillNode{prev, tick, e_offset});
        return (int32_t)fills_.size() - 1;
    }
    // One entry of out_ticks_ and its out_tick_e_offsets_ entry, pushed
    // together so the two stay the same length.
    void push_out_tick(int64_t tick, double e_offset) {
        out_ticks_.push_back(tick);
        out_tick_e_offsets_.push_back(e_offset);
    }
    // A bank chain copied out in order, into out_ticks_[*begin, *end).
    void emit_ticks(const std::vector<ColNode>& pool, int32_t tail, int32_t* begin, int32_t* end) {
        tick_scratch_.clear();
        for (int32_t c = tail; c >= 0; c = pool[(size_t)c].prev) tick_scratch_.push_back(c);
        *begin = (int32_t)out_ticks_.size();
        for (size_t k = tick_scratch_.size(); k-- > 0;)
            push_out_tick(pool[(size_t)tick_scratch_[k]].tick, NO_DOUBLE);
        *end = (int32_t)out_ticks_.size();
    }
    // A passed-over fill chain copied out in order, each fill's tick and its
    // e_offset, into out_ticks_[*begin, *end).
    void emit_fills(int32_t tail, int32_t* begin, int32_t* end) {
        tick_scratch_.clear();
        for (int32_t c = tail; c >= 0; c = fills_[(size_t)c].prev) tick_scratch_.push_back(c);
        *begin = (int32_t)out_ticks_.size();
        for (size_t k = tick_scratch_.size(); k-- > 0;) {
            const FillNode& f = fills_[(size_t)tick_scratch_[k]];
            push_out_tick(f.tick, f.e_offset);
        }
        *end = (int32_t)out_ticks_.size();
    }
    // A variant folded between windows (or at the song's end): its own banked
    // bars at the fold, m of them, then the leader's list from position m on,
    // into out_ticks_[*begin, *end). Both held m bars at the fold, and the
    // leader's list only grew after it (a bar is handed back only on the edge
    // after a squeeze-out, and the search never folds a path holding a
    // banked or spent phrase ahead), so its
    // first m are its own past. Counting, not ticks, marks the split: a
    // squeezed-out bar can sit past the fold node.
    void splice_bank(int32_t own_tail, int32_t lead_begin, int32_t lead_end,
                     int32_t* begin, int32_t* end) {
        tick_scratch_.clear();
        for (int32_t c = own_tail; c >= 0; c = banks_[(size_t)c].prev) tick_scratch_.push_back(c);
        const int32_t m = (int32_t)tick_scratch_.size();
        if (lead_end - lead_begin < m)
            throw std::logic_error("a folded variant banked more bars than its leader");
        *begin = (int32_t)out_ticks_.size();
        for (size_t k = tick_scratch_.size(); k-- > 0;)
            push_out_tick(banks_[(size_t)tick_scratch_[k]].tick, NO_DOUBLE);
        for (int32_t k = lead_begin + m; k < lead_end; ++k) {
            // Copied to a local first: the push can reallocate out_ticks_.
            const int64_t t = out_ticks_[(size_t)k];
            push_out_tick(t, NO_DOUBLE);
        }
        *end = (int32_t)out_ticks_.size();
    }
    // The fills on a leader's list out_ticks_[lead_begin, lead_end) that a
    // variant folded between windows passed too: those past the fold tick
    // (D38). Before the fold its passed fills are its own (Variant::
    // skip_tail). Ticks, not counting, mark the split: the two paths may have
    // passed different numbers of fills before the fold.
    std::vector<int64_t> skips_after_fold(const Variant& var, int32_t lead_begin,
                                          int32_t lead_end) const {
        std::vector<int64_t> shared;
        for (int32_t k = lead_begin; k < lead_end; ++k)
            if (out_ticks_[(size_t)k] > var.fold_tick) shared.push_back(out_ticks_[(size_t)k]);
        return shared;
    }
    // A variant folded between windows: its own passed fills, then the
    // shared ones (skips_after_fold), into out_ticks_[*begin, *end). Its own
    // keep the e_offset branch_activate stamped on them; a shared one gets
    // the variant's own, from its ready time (variant_e_offset), as
    // own_early_fill reads it.
    // A variant not ready at the fold (sp_ready_ms unset) takes the leader's
    // figure, and that figure is its own (D38). The fold code proves it:
    //  1. Off SP, sp_ready_ms is set exactly when the meter holds
    //     kSpActivationBars or more. advance sets it where the meter first
    //     reaches that level ("if (kept < kSpActivationBars && sp_bars >=
    //     kSpActivationBars)"). branch_activate clears it on the activating
    //     child ("c.sp_ready_ms = NO_DOUBLE"), and create_deactivated_path
    //     leaves that child a meter of 0 or 1 ("c.sp_bars = sq ? 1 : 0").
    //     Off SP the meter falls only by handing back a squeeze-out's bar,
    //     on the first edge after the window, when it holds at most that bar.
    //  2. Two paths fold only inside one group of reduce_iteration_paths.
    //     Off SP the group key holds the meter ("sp_value = ... p.sp_bars"),
    //     and a path with a spent or banked phrase ahead joins no group
    //     ("if (p.spent != 0 || p.banked_ahead != 0) continue;"). So the
    //     leader's meter is the variant's, under kSpActivationBars, and
    //     neither has a spent or banked phrase ahead.
    //  3. Both stand on the same node. Each step of run() moves every live
    //     path one edge. ScoreGraph::advance_tracks gives the base and SP
    //     tracks one node each per tick, the activation and deactivation
    //     edges cross between them at one tick, and the key's SP bit names
    //     the track.
    //  4. From the fold on, the variant's edges are the leader's. advance's
    //     meter update reads only sp_bars, spent, banked_ahead and the edge,
    //     all equal here, so the leader reaches the level on the phrase the
    //     variant would and sets the sp_ready_ms the variant would.
    //  5. branch_activate passes no fill under kSpActivationBars ("if
    //     (p.sp_bars < kSpActivationBars) return false;"). So the leader
    //     passed every shared fill after that point, and push_fill stamped it
    //     with fill_e_offset on that ready time: the variant's own figure.
    // The same holds for both callers: own_early_fill (whose throw covers an
    // activation's first figure) and emit_variant's branch where the leader
    // never activated again. The corpus test "Skipped fills: every corpus
    // activation keeps one e_offset per passed-over fill" checks every
    // figure against the early-fill rule on the path's own ready time.
    void splice_skips(const Variant& var, int32_t lead_begin, int32_t lead_end,
                      int32_t* begin, int32_t* end) {
        // Read before the pushes below, which can reallocate out_ticks_ and
        // out_tick_e_offsets_.
        const std::vector<int64_t> shared = skips_after_fold(var, lead_begin, lead_end);
        std::vector<double> lead_figures;
        for (int32_t k = lead_begin; k < lead_end; ++k)
            if (out_ticks_[(size_t)k] > var.fold_tick)
                lead_figures.push_back(out_tick_e_offsets_[(size_t)k]);
        emit_fills(var.skip_tail, begin, end);
        for (size_t i = 0; i < shared.size(); ++i) {
            const double own = variant_e_offset(var, fill_deadline_at(shared[i]));
            push_out_tick(shared[i], has_value(own) ? own : lead_figures[i]);
        }
        *end = (int32_t)out_ticks_.size();
    }
    // The e_offset at a fill with deadline `deadline`, from a folded
    // variant's own SP-ready time (D38), or NO_DOUBLE when it was not ready
    // at the fold.
    double variant_e_offset(const Variant& var, double deadline) const {
        return has_early_fill(*game_) && has_value(var.sp_ready_ms)
                   ? e_offset_at(deadline, var.sp_ready_ms)
                   : NO_DOUBLE;
    }
    void emit_ends(int32_t tail, int32_t* begin, int32_t* end) {
        end_scratch_.clear();
        for (int32_t s = tail; s >= 0; s = ends_[(size_t)s].prev) end_scratch_.push_back(s);
        *begin = (int32_t)out_ends_.size();
        for (size_t k = end_scratch_.size(); k-- > 0;) {
            const EndNode& e = ends_[(size_t)end_scratch_[k]];
            out_ends_.push_back(SpEndStep{e.tick, e.end, e.kind});
        }
        *end = (int32_t)out_ends_.size();
    }

    const Enum& en_;
    // hydra_rules.ini: the backend leeway edge and the tied-path fold limit.
    double backend_leeway_ms_;
    // The early-fill window, in ms, from the search graph
    // (ScoreGraph::early_fill_window_ms). Every early-fill question this
    // engine asks passes it, and every activation it copies out carries it.
    double early_fill_window_ms_;
    int32_t max_tied_paths_;
    bool has_sp_cap_;
    int32_t sp_cap_;
    DepthMode depth_mode_;
    int32_t depth_value_;
    bool has_ms_filter_;
    double ms_filter_;
    // Every activation must fit the all-0 rule (allzero_activation: no skips,
    // or an E1): the declining parent is dropped whenever branch_activate
    // produced a real child, unless the fill it passed is its early fill.
    // BFS only.
    bool no_skips_;
    // Treat ms_filter_ as a requirement rather than a preference
    // (EngineOptions::hard_ms_filter): a path over the limit is dropped
    // outright instead of surviving while nothing outscores it. BFS only. See
    // reduce_iteration_paths for why this is exact.
    bool hard_ms_filter_;
    // When set, the exact node ticks the search must activate at, ascending.
    // Every other fill is declined. Owned by the caller for the run's duration.
    const std::vector<int64_t>* target_act_ticks_ = nullptr;
    // EngineOptions::target_deact_ticks, read only with target_act_ticks_.
    // Owned by the caller for the run's duration.
    const std::vector<int64_t>* target_deact_ticks_ = nullptr;
    // EngineOptions::free_after, read only with target_act_ticks_ (follows_pins).
    bool free_after_ = false;
    // The graph the search runs on: act_is_unsafe builds its records from it.
    const ScoreGraph& graph_;
    // EngineOptions::safe_paths, and the song's chords it reads (set only
    // when it is on).
    bool safe_paths_ = false;
    ChordTimes chords_;
    // The song's game (Song::game_rules). Every early-fill rule the search
    // asks (core/model.h) is asked under it, and e_offset_at reads it.
    const GameRules* game_;

    std::vector<Act> acts_;
    std::vector<SqNode> sqs_;
    // Every SP-end step any path took, as linked chains.
    std::vector<EndNode> ends_;
    // Every bank arrival any path made, as linked chains.
    std::vector<ColNode> banks_;
    // Every fill any path passed over, as linked chains.
    std::vector<FillNode> fills_;
    std::vector<Variant> variants_;

    std::vector<SearchPath>cur_;
    std::vector<SearchPath>next_;

    std::vector<uint8_t> filtered_;
    std::vector<uint8_t> removed_;
    std::vector<int32_t> owner_;
    std::vector<int32_t> counts_;
    std::vector<int32_t> group_members_;
    std::vector<int32_t> group_begin_;
    std::vector<int32_t> group_end_;
    std::vector<int32_t> survivors_;
    std::vector<int64_t> beating_;
    std::vector<int64_t> dominating_;
    StampMap group_map_;
    StampMap tie_map_;

    bool has_optimal_ = false;
    int64_t optimal_score_ = 0;

    std::vector<OutPath> out_paths_;
    std::vector<OutAct> out_acts_;
    std::vector<OutSq> out_sqs_;
    std::vector<SpEndStep> out_ends_;
    // Every tick list copied out (bank arrivals, passed-over fills), as ranges.
    std::vector<int64_t> out_ticks_;
    // Beside out_ticks_, one per entry: a passed-over fill's e_offset, or
    // NO_DOUBLE on a bank arrival. Pushed only through push_out_tick.
    std::vector<double> out_tick_e_offsets_;
    std::vector<int32_t> chain_scratch_;
    std::vector<int32_t> sq_scratch_;
    std::vector<int32_t> end_scratch_;
    std::vector<int32_t> tick_scratch_;

    std::function<void(float)> progress_cb_;
    float progress_reported_ = -1.0f;

    // The base track's fills in chart order: each one's deadline, and the
    // earliest deadline from it on (so ready_class can stop early). Per node,
    // the first fill after it. Built once, by index_fills.
    std::vector<int64_t> fill_tick_;
    std::vector<double> fill_deadline_;
    std::vector<double> fill_min_deadline_;
    std::vector<int32_t> next_fill_;
};

// --- index_fills ---------------------------------------------------------
void Engine::index_fills() {
    std::vector<std::pair<int64_t, double>> fills;  // tick, deadline
    for (const NodeView& n : en_.node_views) {
        if (n.is_sp || n.branch_edge < 0) continue;
        const double deadline = edge(n.branch_edge).activation_fill_deadline_ms;
        // A NaN deadline would read as "no fill to time" at every check
        // downstream, so a fill with no deadline refuses the graph here.
        if (!has_value(deadline))
            throw std::logic_error("the activation edge at tick " + std::to_string(n.tick) +
                                   " has no fill deadline");
        fills.emplace_back(n.tick, deadline);
    }
    std::sort(fills.begin(), fills.end());
    std::vector<int64_t>& ticks = fill_tick_;
    ticks.reserve(fills.size());
    fill_deadline_.reserve(fills.size());
    for (const auto& f : fills) {
        ticks.push_back(f.first);
        fill_deadline_.push_back(f.second);
    }
    fill_min_deadline_ = fill_deadline_;
    for (size_t k = fill_min_deadline_.size(); k-- > 1;)
        fill_min_deadline_[k - 1] = std::min(fill_min_deadline_[k - 1], fill_min_deadline_[k]);
    next_fill_.reserve(en_.node_views.size());
    for (const NodeView& n : en_.node_views)
        next_fill_.push_back(
            (int32_t)(std::upper_bound(ticks.begin(), ticks.end(), n.tick) - ticks.begin()));
}

// --- ready_class ---------------------------------------------------------
// What a waiting path's SP-ready time decides about its future, as a group
// key part. Two paths with the same meter, standing on the same node, can
// differ only in which upcoming fills spawn for them (the early-fill rule)
// and, under an ms limit, which of those early fills would put them over it
// (an E0's difficulty is its ready time past the deadline). Each of those is
// one cut-off ready time per fill: a later ready time is refused, or over
// the limit, at every fill an earlier one is, and more. So the number of
// upcoming fills on the far side of each cut-off names the set exactly, and
// two paths with equal counts are interchangeable. Low 16 bits: fills whose
// early fill would be over the limit (only while nothing was passed over, so
// the next activation can be an E0). High 16: fills that refuse it. 0 for a
// path under kSpActivationBars: its ready time is not set yet.
// `passable`, when given, gets the count of upcoming fills the path could
// pass over and still be all-0 (allzero_activation, D102). While it has
// passed none those are the fills for which is_e0 holds, so the same cut-off
// argument holds (a later ready time makes is_e0 true at every fill an
// earlier one does); once it has passed one there are none. Only the
// all-0 pass asks for it (no_skips_ in the group key).
uint64_t Engine::ready_class(const SearchPath& p, uint64_t* passable) const {
    if (passable) *passable = 0;
    if (p.sp_bars < kSpActivationBars || !has_value(p.sp_ready_ms)) return 0;
    // No early fill: no fill refuses, can be passed for free or is over a limit.
    if (!has_early_fill(*game_)) return 0;
    uint64_t refused = 0, over = 0, can_pass = 0;
    for (size_t k = (size_t)next_fill_[(size_t)p.node]; k < fill_deadline_.size(); ++k) {
        // Every deadline from here on is at least this one. When even this
        // one leaves too much time to spare for an E0, none is an E0, and none
        // refuses (is_e0 holds for every fill that refuses).
        if (!is_e0(*game_, e_offset_at(fill_min_deadline_[k], p.sp_ready_ms), 0,
                   early_fill_window_ms_))
            break;
        const double e_offset = e_offset_at(fill_deadline_[k], p.sp_ready_ms);
        if (fill_refuses(*game_, e_offset, early_fill_window_ms_)) ++refused;
        if (allzero_activation(*game_, recorded_e_offset(p.skipped_e_offset, e_offset),
                               p.currentskips + 1, early_fill_window_ms_))
            ++can_pass;
        // A pinned fill is never over the limit (act_within_limit), so the
        // count skips it and the key agrees with the filter.
        if (has_ms_filter_ && !is_pinned_fill(fill_tick_[k]) &&
            !fill_within_limit(*game_, e_offset, p.currentskips, ms_filter_, early_fill_window_ms_))
            ++over;
    }
    if (refused > 0xFFFF || over > 0xFFFF) throw std::logic_error("search group key out of range");
    if (passable) *passable = can_pass;
    return (refused << 16) | over;
}

// --- Star Power points ---------------------------------------------------
// The one place a path's Star Power bonus points (an activation's, a
// squeeze's rows) join its running total. The SP category and the score move
// together here, which emit_path's running-total check relies on. advance's
// per-edge add of all six categories goes through score_total instead.
static void add_sp_points(SearchPath& p, int32_t points) {
    p.sc[kSlotSp] += points;
    p.score += points;
}

// --- a passed-over fill's note -------------------------------------------
// The one place a path pays for a fill it passed over: the activation edge's
// loss (ScoreGraphEdge::fill_note_loss) leaves the four lines it sits in and
// the running score together, as emit_path's check needs. Its part in the
// base score's lines goes to base_unpaid, which Path::chart_base_score adds
// back.
static void charge_passed_fill(SearchPath& p, const LineShares& loss) {
    p.sc[kSlotNotes] -= loss.notes;
    p.sc[kSlotCombo] -= loss.combo;
    p.sc[kSlotAccents] -= loss.accent;
    p.sc[kSlotGhosts] -= loss.ghost;
    p.score -= loss.total();
    p.base_unpaid += static_cast<int32_t>(loss.in_base());
}

// --- advance -------------------------------------------------------------
void Engine::advance(SearchPath& p) {
    if (p.node < 0) return;

    const NodeView n = node(p.node);
    if (n.adv_edge < 0) {
        p.node = -1;
        return;
    }

    const EdgeView e = edge(n.adv_edge);
    const ScoreGraphEdge* eo = eobj(n.adv_edge);

    p.sc[kSlotNotes] += e.notes_points;
    p.sc[kSlotCombo] += e.comboscore;
    p.sc[kSlotSp] += e.spscore;
    p.sc[kSlotSolo] += e.soloscore;
    p.sc[kSlotAccents] += e.accentscore;
    p.sc[kSlotGhosts] += e.ghostscore;
    p.score += score_total(e.notes_points, e.comboscore, e.spscore, e.soloscore,
                           e.accentscore, e.ghostscore);

    const int32_t sp_n = (int32_t)eo->sp_times.size();

    if (n.is_sp) {
        // A squeeze-out's banked bar exists only between its SP end and the
        // first edge off SP, which settles it (below).
        if (p.banked_ahead != 0) throw std::logic_error("a banked squeeze-out phrase on SP");
        if (sp_n > 0) {
            int32_t spent = p.spent;
            int64_t sp_end_time = p.sp_end_time;
            for (int32_t i = 0; i < sp_n; ++i) {
                // A spent (late-SqIn) phrase's extension is already in
                // sp_end_time, and its step was written at the deact node.
                if (spent > 0) {
                    --spent;
                    continue;
                }
                const auto& emap = eo->sp_times[(size_t)i].second;
                auto mit = emap.find(sp_end_time);
                if (mit == emap.end()) {
                    p.node = NODE_BROKEN;
                    return;
                }
                // The step remembers the end it moved, while the old end is
                // still at hand, when that end can give the phrase back
                // (D36; this also tells two ends clamped to one tick apart,
                // finding 37).
                const int64_t moved_from = sp_end_time;
                sp_end_time = mit->second.to_tick;
                // Every other phrase the gauge receives is one step: Clamped
                // when the cap pinned the end to it, else Collected.
                p.end_tail = push_end(p.end_tail, eo->sp_times[(size_t)i].first.ticks(),
                                      sp_end_time,
                                      mit->second.clamped ? SpEndKind::Clamped
                                                          : SpEndKind::Collected,
                                      mit->second.sqout_node ? moved_from : NO_TIME);
            }
            p.sp_end_time = sp_end_time;
            p.spent = spent;
        }
    } else {
        // The edge's phrases, in chart order: first any spent ones, then the
        // banked one, then fresh phrases. D32/D34: a path that late-squeezed
        // phrases in can end SP before reaching them (deactivation_type), so
        // spent phrases can still be ahead here, with the meter empty or
        // holding only a squeeze-out's bar. A spent phrase adds nothing when
        // its edge comes; until then it stays spent. A banked phrase not on
        // this edge hands its bar back (the only loss) and its own edge adds
        // it again as a fresh phrase. Either way the spent or banked phrases
        // this edge passes without stay first in line, so nothing fresh can
        // be on it.
        const int32_t old_sp = p.sp_bars;
        const int32_t spent_here = std::min(sp_n, p.spent);
        const int32_t banked_here = std::min(sp_n - spent_here, p.banked_ahead);
        const int32_t fresh = sp_n - spent_here - banked_here;
        const int32_t handed_back = p.banked_ahead - banked_here;
        const int32_t kept = old_sp - handed_back;
        // The meter holds the banked bar it hands back, so this never goes
        // below zero. If it does, the bookkeeping above is wrong: fail loudly
        // instead of quietly skipping a phrase the path should bank.
        if (kept < 0) throw std::logic_error("the SP meter went below zero off SP");
        int32_t sp_bars = kept + fresh;
        if (has_sp_cap_ && sp_bars > sp_cap_) sp_bars = sp_cap_;
        p.sp_bars = sp_bars;
        // Keep the banked bars in step with p.sp_bars: the handed-back bar is the
        // newest (a squeeze-out banks onto an empty list), and each gain is a
        // fresh phrase past the spent and banked ones.
        for (int32_t k = 0; k < handed_back; ++k)
            p.bank_tail = banks_[(size_t)p.bank_tail].prev;
        for (int32_t k = 0; k < sp_bars - kept; ++k)
            p.bank_tail = push_tick(
                banks_, p.bank_tail,
                eo->sp_times[(size_t)(spent_here + banked_here + k)].first.ticks());

        if (kept < kSpActivationBars && sp_bars >= kSpActivationBars) {
            const int32_t k = spent_here + banked_here + (kSpActivationBars - 1) - kept;
            if (k < 0 || k >= sp_n) {
                p.node = NODE_BROKEN;
                return;
            }
            p.sp_ready_ms = eo->sp_times[(size_t)k].first.ms();
        }
        p.spent -= spent_here;
        p.banked_ahead = 0;
    }

    p.node = e.dest;
}

// --- branch_activate -----------------------------------------------------
bool Engine::branch_activate(SearchPath& p, SearchPath* child) {
    const NodeView n = node(p.node);
    if (n.branch_edge < 0) return false;
    if (p.sp_bars < kSpActivationBars) return false;

    const EdgeView e = edge(n.branch_edge);
    const ScoreGraphEdge* eo = eobj(n.branch_edge);

    // No early fill, no offset: the pools hold their no-figure slot (NO_DOUBLE)
    // and every rule asked with the game passes over it.
    const double e_offset = has_early_fill(*game_)
                                ? e_offset_at(e.activation_fill_deadline_ms, p.sp_ready_ms)
                                : NO_DOUBLE;
    if (fill_refuses(*game_, e_offset, early_fill_window_ms_)) return false;

    // activation_initial_end_times, keyed by SP meter. The flat form was a list
    // with NO_TIME gaps in range [0, top]; here the map has meters
    // kSpActivationBars..max.
    int64_t aiet_val = NO_TIME;
    bool in_range = false;
    if (!eo->activation_initial_end_times.empty()) {
        int top = eo->activation_initial_end_times.rbegin()->first;
        if (p.sp_bars >= 0 && p.sp_bars <= top) {
            in_range = true;
            auto ait = eo->activation_initial_end_times.find(p.sp_bars);
            aiet_val = (ait == eo->activation_initial_end_times.end())
                           ? NO_TIME
                           : ait->second.ticks();
        }
    }
    if (!in_range || aiet_val == NO_TIME) {
        p.node = NODE_BROKEN;
        return false;
    }

    // The child is built in the caller's slot (Engine::run hands one in its
    // next_ list), never in a local copied in afterwards.
    SearchPath& c = *child;
    c = p;
    c.node = e.dest;
    c.currentskips = 0;
    c.sp_bars = 0;

    close_last_activation(c);

    c.act_tail = new_act(p.act_tail, p.node, p.currentskips,
                         recorded_e_offset(p.skipped_e_offset, e_offset));
    acts_[(size_t)c.act_tail].bank_tail = p.bank_tail;
    c.bank_tail = -1;
    acts_[(size_t)c.act_tail].skip_tail = p.skip_tail;
    c.skip_tail = -1;
    add_sp_points(c, e.frontend_sp_points);
    c.skipped_e_offset = NO_DOUBLE;
    c.sp_ready_ms = NO_DOUBLE;
    c.sp_end_time = aiet_val;
    c.end_tail = push_end(-1, n.tick, aiet_val, SpEndKind::Activation);
    c.banked_phrase_ordinal = e.banked_phrase_ordinal;
    // The early fill is known now: its bars, skips and offset are set.
    judge_safe(c, c.end_tail);

    p.currentskips += 1;
    // The fill just passed over, for the record: the Preview lights it. Its
    // e_offset is kept beside it (Activation::skipped_fill_e_offsets).
    p.skip_tail = push_fill(p.skip_tail, n.tick, e_offset);
    charge_passed_fill(p, eo->fill_note_loss);

    if (!has_value(p.skipped_e_offset)) p.skipped_e_offset = e_offset;

    return true;
}

int32_t Engine::deactivation_type(const EdgeView& e, const SearchPath& p,
                                  const ChoiceView** offered) const {
    // The edge lists the phrase chords in this SP end's window. The path is
    // offered at most one (core::offered_phrase, D36): its newest phrase,
    // when that phrase's step moved its end from this node (EndNode::
    // sqout_at) and it has not squeezed that phrase in, or, when its end is
    // this node, the first phrase after it that it has not squeezed in
    // (D34). A late SqIn's phrase still ahead of the path (SearchPath::spent)
    // holds its SqIn step already, so it is skipped (D32: squeezing that
    // phrase in a second time at the next end breaks the search).
    // The newest-step rule also tells apart two ends that move to one tick:
    // two clamped to one ceiling, or a plain bar tying it (finding 37), or
    // two ends a tick apart (plusmeasure's rounding). Each offers the phrase
    // only to the path that moved from it. The graph keeps an end as a node,
    // and lists the phrase on its edge, exactly when the step says so
    // (SpExtension::sqout_node), so offered_phrase is asked on an empty
    // list too: it throws when the step's phrase is missing.
    const int64_t d = node(e.dest).tick;
    const EndNode& newest = ends_[(size_t)p.end_tail];
    const ChoiceView* first = en_.choices.data() + e.choice_begin;
    const ChoiceView* last = en_.choices.data() + e.choice_end;
    const ChoiceView* c = core::offered_phrase(
        first, last, d, p.sp_end_time, newest.tick,
        newest.sqout_at == NO_TIME ? std::nullopt : std::optional<int64_t>(newest.sqout_at),
        [](const ChoiceView& v) { return v.chord; },
        [this, &p](int64_t tick) { return squeezed_in(p, tick); });
    if (c != last) {
        *offered = c;
        return DEACT_SQINOUT;
    }
    // Otherwise SP ends here exactly when the path's end is this node. D32:
    // that includes a path whose end is this node while the window holds a
    // chord it could squeeze. At a normal tempo no such path exists: its end
    // sits at least one SP bar past that chord, and one bar outlasts the
    // squeeze window. When it does not, the path must still end here: running
    // on past its own end breaks the search.
    return p.sp_end_time == node(e.dest).tick ? DEACT_NORMAL : DEACT_NONE;
}

// --- create_deactivated_path ---------------------------------------------
void Engine::create_deactivated_path(const SearchPath& p, SearchPath* child,
                                     const ChoiceView* sq) {
    const int32_t deact_edge = node(p.node).branch_edge;
    const EdgeView e = edge(deact_edge);
    const ScoreGraphEdge* eo = eobj(deact_edge);

    // Built in the caller's slot, as branch_activate builds its child.
    SearchPath& c = *child;
    c = p;
    c.node = e.dest;
    c.sp_bars = sq ? 1 : 0;
    c.sp_end_time = NO_TIME;
    c.end_tail = -1;
    // A squeeze-out banks one bar, credited on the squeezed chord's own hit
    // (docs/clone-hero/05-star-power.md, SP-35), whether the chord is early
    // or late.
    c.bank_tail = sq ? push_tick(banks_, -1, sq->chord) : -1;

    c.act_tail = clone_tail(p.act_tail);
    if (c.act_tail >= 0) {
        Act& a = acts_[(size_t)c.act_tail];
        a.deact_edge = deact_edge;
        // A squeeze-out gives back its phrase and everything after it, so
        // the activation keeps only the steps before it.
        // D36: what is left ends on this node. An early squeeze-out gives
        // back only its own step, the newest, which moved the end from here.
        // rebuild checks it once for every stored window, variants included.
        a.end_tail = sq ? trim_ends(p.end_tail, sq->chord) : p.end_tail;
        if (sq) {
            a.sq_tail = push_sq(a.sq_tail, SqueezeKind::SqOut, sq->timing);
            a.sqout_phrase = sq->chord;
        }
    }
    // A squeeze out is known when its window closes, here.
    if (sq) judge_safe(c, -1);

    // Each row adds what it is worth on this path minus what the SP walk
    // already paid for it. The walk pays rows at or before the SP end in
    // full; core::backend_row_value is the one place that says what a row
    // is worth, shared with the replay and the details table.
    const std::optional<int64_t> sqout_phrase =
        sq ? std::optional<int64_t>(sq->chord) : std::nullopt;
    // The notes the same-pad order forces inside (window_forced_sp), read
    // from the closing activation's own steps. Only a graph that built the
    // inputs can hold any, so every other search skips the walk.
    std::vector<ForcedSpRow> forced;
    if (graph_.same_pad_inputs() && c.act_tail >= 0) {
        std::vector<int64_t> sqin_ticks;
        for (int32_t s = acts_[(size_t)c.act_tail].end_tail; s >= 0; s = ends_[(size_t)s].prev)
            if (is_sqin_kind(ends_[(size_t)s].kind)) sqin_ticks.push_back(ends_[(size_t)s].tick);
        forced = window_forced_sp(graph_, sqin_ticks, node(e.dest).tick, sqout_phrase);
    }
    size_t forced_rows = 0;
    int32_t sp_delta = 0;
    // The edge's rows are a range of the graph's rows, read in place rather
    // than copied (ScoreGraph::edge_backends copies them for the record).
    for (int32_t bi = eo->backend_begin; bi < eo->backend_end; ++bi) {
        const BackendSqueeze& beo = (*en_.all_backends)[(size_t)bi];
        const double be_offset = edge_row_offset(*eo, beo);
        const core::SqOutPosition pos =
            core::sqout_position(beo.timecode.ticks(), sqout_phrase);
        const int32_t already_paid =
            core::paid_by_sp_walk(be_offset) ? beo.sp_points : 0;
        const int forced_sp = forced.empty() ? 0 : forced_on(forced, beo.timecode.ticks());
        forced_rows += forced_sp > 0 ? 1 : 0;
        sp_delta += core::backend_row_value(be_offset, beo.sp_points,
                                            beo.sqout_sp_points, pos,
                                            backend_leeway_ms_, forced_sp) -
                    already_paid;
    }
    // Every forced chord sits within the squeeze window after this end, so
    // it is one of the edge's rows; one that is not would go unpaid here
    // while the replay pays it.
    if (forced_rows != forced.size())
        throw std::logic_error("search: a chord the same-pad order forces is not a row of its "
                               "window's deactivation edge");

    add_sp_points(c, sp_delta);
}

// --- branch_deactivate ---------------------------------------------------
bool Engine::branch_deactivate(SearchPath& p, SearchPath* child, bool* has_child) {
    *has_child = false;

    const NodeView n = node(p.node);
    if (n.branch_edge < 0) return true;

    const EdgeView e = edge(n.branch_edge);
    const ChoiceView* sq = nullptr;
    const int32_t deact_type = deactivation_type(e, p, &sq);

    if (deact_type == DEACT_NONE) return true;

    if (deact_type == DEACT_NORMAL) {
        create_deactivated_path(p, child, nullptr);
        *has_child = true;
        return false;
    }

    create_deactivated_path(p, child, sq);
    *has_child = true;

    p.act_tail = clone_tail(p.act_tail);
    if (p.act_tail >= 0) {
        Act& a = acts_[(size_t)p.act_tail];
        a.sq_tail = push_sq(a.sq_tail, SqueezeKind::SqIn, sq->timing);
    }

    // The squeeze-in's step. A late one's phrase comes after this node and is
    // spent, so advance skips it: its step is written here, on the phrase.
    // An early one's phrase is already a Collected step (advance collected it
    // before this branch point, and the SqOut child above shares that step):
    // relabel it on this branch only. Its end is already the moved one (D36).
    if (sq->late) {
        p.end_tail = push_end(p.end_tail, sq->chord, sq->sqin_time, SpEndKind::SqIn);
        p.sp_end_time = sq->sqin_time;
    } else if (!relabel_sqin(p.end_tail, sq->chord)) {
        p.node = NODE_BROKEN;  // run() sees it and refuses the search
        return false;
    }
    // A squeeze in is known once its own step is written: its scale is
    // measured at that step.
    judge_safe(p, p.end_tail);

    // The path may already hold a late SqIn's phrase ahead of it, spent, when
    // this one is offered after it (D34). Both branches keep those spent. A
    // late phrase is the next one in line: this branch spends it too, and the
    // SqOut child holds it banked (its bar is already in the child's meter).
    child->spent = p.spent;
    child->banked_ahead = sq->late;
    p.spent += sq->late;
    return true;
}

// --- difficulty ----------------------------------------------------------
// The engine's own walk of an activation's timings (audit finding 152). Each
// squeeze answers through SPSqueeze::within_limit and the early fill through
// fill_within_limit, the pieces Activation::within_ms_limit asks too.
bool Engine::act_within_limit(int32_t act) const {
    if (act < 0 || !has_ms_filter_) return true;
    if (is_pinned_act(act)) return true;
    const Act& a = acts_[(size_t)act];
    for (int32_t s = a.sq_tail; s >= 0; s = sqs_[(size_t)s].prev) {
        const SPSqueeze sq{sqs_[(size_t)s].kind, sqs_[(size_t)s].offset};
        if (!sq.within_limit(ms_filter_)) return false;
    }
    return fill_within_limit(*game_, a.e_offset, a.skips, ms_filter_, early_fill_window_ms_);
}

void Engine::close_last_activation(SearchPath& p) const {
    if (!act_within_limit(p.act_tail)) p.over_prefix = true;
}

bool Engine::passes_ms_filter(const SearchPath& p) const {
    return !p.over_prefix && act_within_limit(p.act_tail);
}

// --- safe paths ----------------------------------------------------------
// The record is copied into the out_ pools the way the copy-out copies it,
// built by the copy-out's own function, judged, and the pools cut back.
bool Engine::act_is_unsafe(int32_t act, int32_t live_end_tail) {
    if (act < 0) return false;
    const size_t sqs0 = out_sqs_.size();
    const size_t ends0 = out_ends_.size();
    const size_t ticks0 = out_ticks_.size();
    OutAct oa = emit_act(acts_[(size_t)act]);
    // A running window's steps are on the live path, as emit_acts reads them
    // for a window still running at the song's end.
    if (live_end_tail >= 0) emit_ends(live_end_tail, &oa.end_begin, &oa.end_end);
    const Activation record =
        build_activation(graph_, en_, oa, out_sqs_, out_ends_, out_ticks_, out_tick_e_offsets_,
                         graph_.tail_backends(), graph_.timing());
    out_sqs_.erase(out_sqs_.begin() + (std::ptrdiff_t)sqs0, out_sqs_.end());
    out_ends_.erase(out_ends_.begin() + (std::ptrdiff_t)ends0, out_ends_.end());
    out_ticks_.erase(out_ticks_.begin() + (std::ptrdiff_t)ticks0, out_ticks_.end());
    out_tick_e_offsets_.erase(out_tick_e_offsets_.begin() + (std::ptrdiff_t)ticks0,
                              out_tick_e_offsets_.end());
    return has_short_row(record, chords_, graph_.timing(), graph_.rules().sqout_rule);
}

void Engine::judge_safe(SearchPath& p, int32_t live_end_tail) {
    if (!safe_paths_ || p.unsafe) return;
    if (act_is_unsafe(p.act_tail, live_end_tail)) p.unsafe = true;
}

// --- reduce_group --------------------------------------------------------

// How many distinct scores in `sorted` (ascending, no repeats) are above
// `score`.
static int32_t scores_above(const std::vector<int64_t>& sorted, int64_t score) {
    return (int32_t)(sorted.end() - std::upper_bound(sorted.begin(), sorted.end(), score));
}

// The depth band the user chose, said once: a path is outside it when it is
// more than depth_value_ points under `best` ("Within N points"), or when more
// than depth_value_ distinct scores outscore it ("Within N scores").
// `outscored_by` counts those scores in the same list `best` tops.
bool Engine::outside_depth_band(int64_t score, int64_t best, int32_t outscored_by) const {
    if (depth_mode_ == DepthMode::Points) return score + depth_value_ < best;
    return outscored_by > depth_value_;
}

// Whether a path's score may eliminate another path in its group: it is
// inside the Path limit, or it ties the optimal score (D51 call 2: an
// over-limit path that ties the optimal score stays kept).
bool Engine::can_outscore(int32_t idx) const {
    return !filtered_[(size_t)idx] ||
           (has_optimal_ && cur_[(size_t)idx].score == optimal_score_);
}

// The best score among the group's paths that may eliminate a path
// (can_outscore), or none when no path in the group may.
std::optional<int64_t> Engine::best_eligible_score(const int32_t* members, int32_t n) const {
    std::optional<int64_t> top;
    for (int32_t k = 0; k < n; ++k) {
        const int32_t idx = members[k];
        if (!can_outscore(idx)) continue;
        if (!top || cur_[(size_t)idx].score > *top) top = cur_[(size_t)idx].score;
    }
    return top;
}

void Engine::reduce_group(const int32_t* members, int32_t n) {
    // An over-limit path below the group's best eligible score is beaten
    // (D55 item 5), whether it ties an inside leader or leads its own score.
    // Both places that drop one ask `outscored`.
    const std::optional<int64_t> top = best_eligible_score(members, n);
    const auto outscored = [&top](int64_t score) { return top && score < *top; };

    // Fold ties. D51 call 1: the tie limit (max_tied_paths_) is one count per
    // score, so a complete path inside the Path limit meets a complete
    // over-limit path at the same score. The inside paths are offered first
    // and the over-limit ones after, so an inside path leads whenever one
    // exists, and when the limit is reached the paths left out are over-limit
    // ones. Each side keeps the group's own order.
    // D55 item 5: a running over-limit path keeps a key of its own. A later
    // group may still outscore it, and filed under an inside path as a
    // variant it could no longer be dropped then. It meets the inside paths
    // at its score once it is complete, where scores are final.
    survivors_.clear();
    tie_map_.reset((size_t)n);
    for (int32_t k = 0; k < 2 * n; ++k) {
        const int32_t idx = members[k % n];
        const bool over_limit_pass = k >= n;
        if ((filtered_[(size_t)idx] != 0) != over_limit_pass) continue;
        const bool apart = over_limit_pass && cur_[(size_t)idx].node >= 0;
        const uint64_t key = ((uint64_t)cur_[(size_t)idx].score << 1) | (apart ? 1ull : 0ull);

        bool inserted = false;
        const int32_t leader_idx = tie_map_.get_or_insert(key, idx, &inserted);
        if (inserted) {
            survivors_.push_back(idx);
            continue;
        }

        SearchPath& leader = cur_[(size_t)leader_idx];
        const SearchPath& p = cur_[(size_t)idx];
        // D55 item 5: a complete over-limit path tied with an inside leader
        // rides as its variant only at the top score. Below it the path is
        // dropped, as it would be if it led its own score. An over-limit
        // leader that is beaten goes in the final loop below, after its score
        // has counted toward the depth band.
        if (over_limit_pass && !filtered_[(size_t)leader_idx] && outscored(p.score)) {
            removed_[(size_t)idx] = 1;
            continue;
        }
        // Two running paths whose newest phrase can still be squeezed out at
        // different SP ends never meet here: the group key holds that end
        // (pending_sqout_at, D36), so a variant never takes its leader's
        // squeeze (the tied-clamps test, finding 37).
        if (leader.tied_count + p.tied_count <= max_tied_paths_) {
            Variant v;
            v.prev = leader.var_head;
            v.var_point = act_count(leader);
            v.act_tail = p.act_tail;
            v.var_head = p.var_head;
            v.tied_count = p.tied_count;
            v.sp_end = p.sp_end_time;
            v.end_tail = p.end_tail;
            // Both paths stand on the same node. On an SP node the window is
            // still open, and the leader will close it for both.
            v.open_sp = p.node >= 0 && node(p.node).is_sp && leader.act_tail >= 0;
            v.fold_tick = p.node >= 0 ? node(p.node).tick : NO_TIME;
            v.fold_sq_count =
                v.open_sp ? sq_count(acts_[(size_t)leader.act_tail].sq_tail) : 0;
            v.finished = p.node < 0;
            v.bank_tail = p.bank_tail;
            v.sp_ready_ms = p.sp_ready_ms;
            v.skip_tail = p.skip_tail;
            v.skipped_e_offset = p.skipped_e_offset;
            for (int s = 0; s < kSlotCount; ++s) v.gap.sc[s] = p.sc[s] - leader.sc[s];
            v.gap.base_unpaid = p.base_unpaid - leader.base_unpaid;
            variants_.push_back(v);
            leader.var_head = (int32_t)variants_.size() - 1;
            leader.tied_count += p.tied_count;
        }
        removed_[(size_t)idx] = 1;
    }

    // A lone leader has nothing to compete with.
    if (survivors_.size() < 2) return;

    // From here on each survivor is a leader with its tied variants riding
    // along. A complete leader is filtered only when every path at its score
    // is over the limit: an inside path at that score would have led. A
    // running over-limit leader may share its score with an inside one.

    // Distinct scores over the whole group, achievable or not. A filtered
    // leader stays only while it is within the depth band here -- while it
    // could still be the single best path, which is shown even when
    // unachievable. Without this band a filtered path is dropped only when an
    // achievable path beats it, and on an uncapped chart the achievable
    // frontier scores far below the hard paths, so they all survive and the
    // frontier explodes. The band collapses each group back to the depth
    // setting, as an unfiltered search does, and cannot drop the eventual
    // best path (score dominance keeps the top band at every step).
    dominating_.clear();
    for (size_t i = 0; i < survivors_.size(); ++i) {
        dominating_.push_back(cur_[(size_t)survivors_[i]].score);
    }
    std::sort(dominating_.begin(), dominating_.end());
    dominating_.erase(std::unique(dominating_.begin(), dominating_.end()),
                      dominating_.end());
    const int64_t best_all = dominating_.back();

    // The distinct scores allowed to eliminate an achievable path
    // (can_outscore), for the "Within N scores" count; `top` heads them. An
    // over-limit path riding as an inside leader's variant got here only at
    // `top`, and its leader is outscored by nothing either.
    // May be empty mid-search (every live path in this group is filtered):
    // there is then no achievable path to prune, and the band above still
    // reins the filtered ones in.
    beating_.clear();
    for (size_t i = 0; i < survivors_.size(); ++i) {
        const int32_t idx = survivors_[i];
        if (can_outscore(idx)) beating_.push_back(cur_[(size_t)idx].score);
    }
    std::sort(beating_.begin(), beating_.end());
    beating_.erase(std::unique(beating_.begin(), beating_.end()),
                   beating_.end());

    for (size_t i = 0; i < survivors_.size(); ++i) {
        const int32_t idx = survivors_[i];
        const int64_t score = cur_[(size_t)idx].score;
        bool drop;
        if (filtered_[(size_t)idx]) {
            // An over-limit leader goes as soon as an achievable score beats
            // it, else when it leaves the band over every score.
            drop = outscored(score) ||
                   outside_depth_band(score, best_all, scores_above(dominating_, score));
        } else {
            // An inside leader may eliminate, so `top` is set.
            drop = outside_depth_band(score, *top, scores_above(beating_, score));
        }
        if (drop) removed_[(size_t)idx] = 1;
    }
}

// --- reduce_iteration_paths ----------------------------------------------
void Engine::reduce_iteration_paths() {
    const int32_t n = (int32_t)cur_.size();

    filtered_.assign((size_t)n, 0);
    removed_.assign((size_t)n, 0);

    if (has_ms_filter_) {
        for (int32_t i = 0; i < n; ++i) {
            if (!passes_ms_filter(cur_[(size_t)i])) filtered_[(size_t)i] = 1;
        }
    }

    has_optimal_ = false;
    optimal_score_ = 0;

    owner_.assign((size_t)n, -1);
    group_map_.reset((size_t)n);
    int32_t n_groups = 0;

    for (int32_t i = 0; i < n; ++i) {
        const SearchPath& p = cur_[(size_t)i];
        const bool is_complete = p.node < 0;

        // Hard mode kills an over-limit path here instead of handing it to
        // reduce_group, which keeps one while nothing outscores it -- a
        // preference, not a requirement. Dropping it now is exact:
        // over_prefix only ever gets set in close_last_activation, and a
        // tail's squeeze list only grows, so a path already outside the limit
        // can never come back inside it. It also prunes, since the whole
        // subtree below it is outside too.
        if (hard_ms_filter_ && filtered_[(size_t)i]) {
            removed_[(size_t)i] = 1;
            continue;
        }
        // Safe paths drops a path with a short row the same way, and for the
        // same reason it is exact: the verdict was given in the step the
        // timing joined the path (judge_safe), it never clears, and every
        // path below it holds that timing too. It reads no part of the Path
        // limit, whose own rule (filtered_, reduce_group) is unchanged.
        if (safe_paths_ && p.unsafe) {
            removed_[(size_t)i] = 1;
            continue;
        }

        if (is_complete && (!has_optimal_ || p.score > optimal_score_)) {
            has_optimal_ = true;
            optimal_score_ = p.score;
        }

        if (p.spent != 0 || p.banked_ahead != 0) continue;

        // Group by what decides the path's future: its SP meter, or its SP end
        // while active. While waiting, also which upcoming fills its SP-ready
        // time decides (ready_class), not the time itself: branch_activate
        // reads it for the early-fill rule, and a higher-scoring path that
        // became ready later must not knock out one an upcoming fill still
        // spawns for. The raw time in the key would split paths no fill tells
        // apart, and that grows the frontier.
        // This key found the same best paths (7 higher at cap 2, none at
        // cap 4) with the frontier 0.15% larger at cap 2 and unchanged at 4.
        // While SP runs, the activation's banked phrase in squeeze reach is
        // part of that future too: two activations that differ there can
        // face different squeeze choices at the same SP end
        // (core::banked_phrase_in_reach). It is 0 on almost every path, which
        // leaves the groups as they were. The key keeps the SP end's low 47
        // bits, the ordinal (a phrase count) in 16 and the SP flag in 1. Any
        // 2^47 consecutive values differ in their low 47 bits, so an end in
        // [-2^46, 2^46) packs exactly; the check below refuses the rest.
        // These widths, the meter's 2^30 and ready_class's 16 bits per count
        // are decision D40 (recorded in ADR 0014).
        // While SP runs, the key's second word is the SP end where the
        // path's newest phrase can still be squeezed out, while that end is
        // ahead (pending_sqout_at, D36): the one other fact the squeeze rule
        // reads. Two paths at one node with one SP end and one such end face
        // the same offers, because their newest phrase is the same. It is
        // NO_TIME on almost every path, which leaves the groups as they were.
        // A second word, not more bits in the first: no lossy packing.
        const bool is_sp = !is_complete && node(p.node).is_sp;
        uint64_t key2 = is_sp ? (uint64_t)pending_sqout_at(p, node(p.node).tick)
                              : (uint64_t)NO_TIME;
        const int64_t sp_value =
            is_complete ? 0 : (is_sp ? p.sp_end_time : (int64_t)p.sp_bars);
        uint64_t key_value = (uint64_t)sp_value;
        if (is_sp) {
            if (sp_value < -(int64_t(1) << 46) || sp_value >= (int64_t(1) << 46) ||
                p.banked_phrase_ordinal < 0 || p.banked_phrase_ordinal > 0xFFFF)
                throw std::logic_error("search group key out of range");
            key_value = (key_value << 16) | (uint64_t)p.banked_phrase_ordinal;
        } else if (!is_complete) {
            // The meter in the high bits, ready_class's 32 below it.
            if (p.sp_bars < 0 || p.sp_bars >= (1 << 30))
                throw std::logic_error("search group key out of range");
            uint64_t passable = 0;
            key_value = (key_value << 32) | ready_class(p, no_skips_ ? &passable : nullptr);
            // In the all-0 pass, a waiting path's second word is how many
            // upcoming fills it may still pass over (ready_class, D102). A
            // path that has passed its early fill must activate on the next
            // one, so it must not knock out one that can still pass its own.
            if (no_skips_) key2 = passable;
        }
        const uint64_t key = (key_value << 1) | (is_sp ? 1ull : 0ull);

        bool inserted = false;
        const int32_t g = group_map_.get_or_insert(key, key2, n_groups, &inserted);
        if (inserted) ++n_groups;
        owner_[(size_t)i] = g;
    }

    counts_.assign((size_t)n_groups, 0);
    for (int32_t i = 0; i < n; ++i) {
        if (owner_[(size_t)i] >= 0) ++counts_[(size_t)owner_[(size_t)i]];
    }
    group_begin_.assign((size_t)n_groups, 0);
    group_end_.assign((size_t)n_groups, 0);
    int32_t running = 0;
    for (int32_t g = 0; g < n_groups; ++g) {
        group_begin_[(size_t)g] = running;
        group_end_[(size_t)g] = running;
        running += counts_[(size_t)g];
    }
    group_members_.assign((size_t)running, 0);
    for (int32_t i = 0; i < n; ++i) {
        const int32_t g = owner_[(size_t)i];
        if (g >= 0) group_members_[(size_t)group_end_[(size_t)g]++] = i;
    }

    for (int32_t g = 0; g < n_groups; ++g) {
        const int32_t begin = group_begin_[(size_t)g], end = group_end_[(size_t)g];
        if (end - begin > 1) {
            reduce_group(&group_members_[(size_t)begin], end - begin);
        }
    }

    int32_t w = 0;
    for (int32_t i = 0; i < n; ++i) {
        if (!removed_[(size_t)i]) {
            if (w != i) cur_[(size_t)w] = cur_[(size_t)i];
            ++w;
        }
    }
    cur_.resize((size_t)w);
}

// --- output --------------------------------------------------------------
OutAct Engine::emit_act(const Act& a) {
    sq_scratch_.clear();
    for (int32_t s = a.sq_tail; s >= 0; s = sqs_[(size_t)s].prev) {
        sq_scratch_.push_back(s);
    }

    OutAct oa;
    oa.act_node = a.act_node;
    oa.deact_edge = a.deact_edge;
    oa.e_offset = a.e_offset;
    oa.sq_begin = (int32_t)out_sqs_.size();
    for (size_t k = sq_scratch_.size(); k-- > 0;) {
        OutSq os;
        os.kind = sqs_[(size_t)sq_scratch_[k]].kind;
        os.offset = sqs_[(size_t)sq_scratch_[k]].offset;
        out_sqs_.push_back(os);
    }
    oa.sq_end = (int32_t)out_sqs_.size();
    oa.final_sp_end = NO_TIME;
    oa.sqout_phrase = a.sqout_phrase;
    emit_ends(a.end_tail, &oa.end_begin, &oa.end_end);
    emit_ticks(banks_, a.bank_tail, &oa.bank_begin, &oa.bank_end);
    emit_fills(a.skip_tail, &oa.skip_begin, &oa.skip_end);
    return oa;
}

void Engine::emit_acts(int32_t act_tail, int64_t sp_end_time, int32_t end_tail,
                       int32_t* begin, int32_t* end) {
    chain_scratch_.clear();
    for (int32_t a = act_tail; a >= 0; a = acts_[(size_t)a].parent) {
        chain_scratch_.push_back(a);
    }

    *begin = (int32_t)out_acts_.size();
    for (size_t i = chain_scratch_.size(); i-- > 0;) {
        out_acts_.push_back(emit_act(acts_[(size_t)chain_scratch_[i]]));
    }
    *end = (int32_t)out_acts_.size();

    // The newest activation is the only one that can still be running at the
    // end of the song. When it is (no deact edge), hand the rebuild step the
    // SP end the search tracked, so it can measure the trailing notes.
    if (*end > *begin) {
        OutAct& last = out_acts_[(size_t)(*end - 1)];
        if (last.deact_edge < 0) {
            last.final_sp_end = sp_end_time;
            // Still running at the song's end: its steps are on the live path.
            emit_ends(end_tail, &last.end_begin, &last.end_end);
        }
    }
}

// D3: the variant was folded while its last activation's SP was running. From
// the fold node on, both paths met the same notes with the same SP end, so the
// leader's closing of that window is the variant's: its later SP end steps,
// its deactivation and (D7) its closing squeeze. Before the fold the variant
// keeps its own: activation, bank, skips, early-fill offset, squeezes, steps.
// `own` and `lead` index out_acts_. `lead` is the same window on the path the
// variant folded into, already closed.
void Engine::close_folded_act(int32_t own_i, int32_t lead_i, const Variant& var) {
    // Work on copies and write back once. Each entry is copied to a local
    // before its push, because a push can reallocate the vector it reads.
    const OutAct lead = out_acts_[(size_t)lead_i];
    OutAct own = out_acts_[(size_t)own_i];

    own.deact_edge = lead.deact_edge;
    own.sqout_phrase = lead.sqout_phrase;
    // Set only when the leader's SP outlasted the chart: the end it tracked.
    own.final_sp_end = lead.final_sp_end;

    const int32_t sq_begin = (int32_t)out_sqs_.size();
    for (int32_t k = own.sq_begin; k < own.sq_end; ++k) {
        const OutSq s = out_sqs_[(size_t)k];
        out_sqs_.push_back(s);
    }
    for (int32_t k = lead.sq_begin + var.fold_sq_count; k < lead.sq_end; ++k) {
        const OutSq s = out_sqs_[(size_t)k];
        out_sqs_.push_back(s);
    }
    own.sq_begin = sq_begin;
    own.sq_end = (int32_t)out_sqs_.size();

    // A closing SqOut gives back its phrase and the steps given_back names,
    // the trim create_deactivated_path makes (trim_ends). The leader's
    // sqout_phrase is the squeezed-out chord.
    int64_t give_back = NO_TIME;
    for (int32_t k = own.sq_begin; k < own.sq_end; ++k)
        if (out_sqs_[(size_t)k].kind == SqueezeKind::SqOut && own.deact_edge >= 0)
            give_back = own.sqout_phrase;

    // An early SqIn the leader took after the fold may sit on a phrase from
    // before the fold. branch_deactivate relabels that step SqIn on the
    // leader (relabel_sqin); the variant's own step there gets the same label.
    // The variant always holds that step: it ran SP over the phrase, so the
    // gauge received it. The step is Collected, or Clamped when the cap pinned
    // its end there (test_sp_end_clamp.cpp's folded variant case). is_sqin_step
    // accepts both, as relabel_sqin does on a lone path. A path that banked the
    // phrase before activating cannot squeeze it
    // (core::activation_can_squeeze), and while SP runs the group key keeps it
    // apart from one that can (banked_phrase_ordinal; the folded_sqin test
    // charts). It can still fold after SP, but that fold is not open_sp, so
    // its window stays its own and never comes here. So no variant here lacks
    // the step. The n-th SqIn in the leader's list owns its n-th SqIn step, so
    // the SqIns from the fold on own the leader's SqIn steps from that rank on.
    const auto lead_sqs = out_sqs_.begin() + lead.sq_begin;
    const size_t sqins_before_fold =
        sqin_rank(lead_sqs, lead_sqs + var.fold_sq_count,
                  [](const auto& sq) { return sq.kind == SqueezeKind::SqIn; });
    std::vector<int64_t> relabel_at;
    const auto lead_last = out_ends_.begin() + lead.end_end;
    for (auto s = nth_sqin_step(out_ends_.begin() + lead.end_begin, lead_last, sqins_before_fold);
         s != lead_last; ++s)
        if (s->is_sqin() && s->tick <= var.fold_tick) relabel_at.push_back(s->tick);

    const int32_t end_begin = (int32_t)out_ends_.size();
    for (int32_t k = own.end_begin; k < own.end_end; ++k) {
        SpEndStep s = out_ends_[(size_t)k];
        if (s.tick > var.fold_tick)
            throw std::logic_error("a folded variant holds a step past its fold");
        if (give_back != NO_TIME && given_back(s.tick, give_back)) continue;
        const auto sqin =
            std::find_if(relabel_at.begin(), relabel_at.end(),
                         [&s](int64_t t) { return is_sqin_step(s.tick, s.is_activation(), t); });
        if (sqin != relabel_at.end()) {
            s.relabel_sqin();
            relabel_at.erase(sqin);
        }
        out_ends_.push_back(s);
    }
    if (!relabel_at.empty())
        throw std::logic_error("a folded variant holds no SqIn step on its leader's SqIn phrase");
    for (int32_t k = lead.end_begin; k < lead.end_end; ++k) {
        const SpEndStep s = out_ends_[(size_t)k];
        if (s.tick > var.fold_tick) out_ends_.push_back(s);
    }
    own.end_begin = end_begin;
    own.end_end = (int32_t)out_ends_.size();

    out_acts_[(size_t)own_i] = own;
}

// D38: the leader's next activation, as the variant folded between windows
// reaches it. From the fold on both paths met the same notes and passed the
// same fills, so the activation itself and the fills passed after the fold
// are shared. Before the fold the variant had its own SP-ready time and its
// own passed fills, so its early-fill facts are its own: its passed fills,
// then the shared ones, and the e_offset the early-fill rule
// (core/model.h) gives its ready time at the first fill it passed, or at the
// activation's fill when it passed none.
void Engine::own_early_fill(const Variant& var, OutAct* next) {
    const std::vector<int64_t> shared = skips_after_fold(var, next->skip_begin, next->skip_end);

    // The offset at a fill, from the variant's own ready time.
    const auto at_ready = [&](double deadline) { return variant_e_offset(var, deadline); };
    // The first fill it passed is its own, else the first shared one.
    const double first_passed =
        has_value(var.skipped_e_offset) ? var.skipped_e_offset
        : shared.empty()                ? NO_DOUBLE
                                        : at_ready(fill_deadline_at(shared.front()));
    const double own = at_ready(edge(node(next->act_node).branch_edge).activation_fill_deadline_ms);
    if (has_value(first_passed) || has_value(own)) {
        next->e_offset = recorded_e_offset(first_passed, own);
    } else if (has_early_fill(*game_) &&
               (var.skip_tail >= 0 || (int32_t)shared.size() != next->skip_end - next->skip_begin)) {
        // A game with no early fill measures no figure at all, so a missing
        // one says nothing about the variant.
        // Under kSpActivationBars at the fold, as its leader was (same meter): neither
        // could have passed a fill yet, and both became ready later, at the
        // same phrase. The leader's offset is the variant's.
        throw std::logic_error("a variant under kSpActivationBars at its fold passed a fill");
    }

    splice_skips(var, next->skip_begin, next->skip_end, &next->skip_begin, &next->skip_end);
}

void Engine::emit_variant(int32_t v, int32_t depth, const std::vector<int32_t>& parent_walk,
                          Trail parent_trail, ScoreLines parent_lines) {
    std::vector<int32_t> order;
    for (int32_t i = v; i >= 0; i = variants_[(size_t)i].prev)
        order.push_back(i);

    for (size_t k = order.size(); k-- > 0;) {
        const Variant& var = variants_[(size_t)order[k]];
        // A variant ties its parent's score, but its lines are its own: the
        // parent's final lines plus the gap taken at the fold (Variant::gap).
        // prepare_variants copies only the note count and the shared
        // activations. Its banked bars are its own too (D3, finding 89), set
        // below.
        OutPath op{};
        for (int s = 0; s < kSlotCount; ++s)
            op.lines.sc[s] = parent_lines.sc[s] + var.gap.sc[s];
        op.lines.base_unpaid = parent_lines.base_unpaid + var.gap.base_unpaid;
        if (lines_total(op.lines) != lines_total(parent_lines))
            throw std::logic_error("a variant's six lines total " +
                                   std::to_string(lines_total(op.lines)) + ", not its parent's " +
                                   std::to_string(lines_total(parent_lines)));
        op.var_point = var.var_point;
        op.depth = depth;
        emit_acts(var.act_tail, var.sp_end, var.end_tail, &op.act_begin, &op.act_end);
        // At the fold the leader held var_point activations and its newest was
        // the open one. In the leader's final walk that window, now closed,
        // sits at var_point - 1.
        if (var.open_sp) {
            if (op.act_end <= op.act_begin || var.var_point < 1 ||
                (size_t)var.var_point > parent_walk.size())
                throw std::logic_error("a variant folded mid-SP has no window to close");
            close_folded_act(op.act_end - 1, parent_walk[(size_t)var.var_point - 1], var);
        }

        // The variant's banked bars (D3, finding 89) and the fills it passed
        // over after its last window. Which are its own depends on where it
        // folded; the two lists split the same way.
        if (var.finished) {
            // Both had finished the song: its lists at the fold are its whole
            // trailing lists, whatever the leader's hold.
            emit_ticks(banks_, var.bank_tail, &op.bank_begin, &op.bank_end);
            emit_fills(var.skip_tail, &op.skip_begin, &op.skip_end);
        } else if (var.open_sp) {
            // Folded inside SP, where both banks and both passed-fill lists
            // are empty (an activation resets them, and only a fill off SP
            // adds a passed one): everything after is shared.
            if (var.skip_tail >= 0)
                throw std::logic_error("a variant folded inside SP passed a fill in it");
            op.bank_begin = parent_trail.bank_begin;
            op.bank_end = parent_trail.bank_end;
            op.skip_begin = parent_trail.skip_begin;
            op.skip_end = parent_trail.skip_end;
        } else if ((size_t)var.var_point < parent_walk.size()) {
            // Folded between windows, and the leader activated again. That
            // activation spent the variant's own bars up to the fold, so the
            // variant stores its own copy of it and reads its parent from the
            // one after. The copy lands right after the variant's own
            // activations (nothing else is pushed to out_acts_ in between),
            // so [act_begin, act_end) stays one range. After it both banks
            // and both passed-fill lists reset, so later activations and the
            // trailing lists stay shared.
            if (op.act_end != (int32_t)out_acts_.size())
                throw std::logic_error("a variant's activations are not one range");
            OutAct next = out_acts_[(size_t)parent_walk[(size_t)var.var_point]];
            splice_bank(var.bank_tail, next.bank_begin, next.bank_end, &next.bank_begin,
                        &next.bank_end);
            own_early_fill(var, &next);
            out_acts_.push_back(next);
            op.act_end = (int32_t)out_acts_.size();
            op.var_point = var.var_point + 1;
            op.bank_begin = parent_trail.bank_begin;
            op.bank_end = parent_trail.bank_end;
            op.skip_begin = parent_trail.skip_begin;
            op.skip_end = parent_trail.skip_end;
        } else {
            // Folded between windows; the leader never activated again.
            splice_bank(var.bank_tail, parent_trail.bank_begin, parent_trail.bank_end,
                        &op.bank_begin, &op.bank_end);
            splice_skips(var, parent_trail.skip_begin, parent_trail.skip_end, &op.skip_begin,
                         &op.skip_end);
        }
        out_paths_.push_back(op);

        // This variant's activations as its own variants read them: its own,
        // then its parent's from its var_point on (prepare_variants' order).
        std::vector<int32_t> walk;
        for (int32_t j = op.act_begin; j < op.act_end; ++j) walk.push_back(j);
        for (size_t j = (size_t)op.var_point; j < parent_walk.size(); ++j)
            walk.push_back(parent_walk[j]);
        emit_variant(var.var_head, depth + 1, walk,
                     Trail{op.bank_begin, op.bank_end, op.skip_begin, op.skip_end}, op.lines);
    }
}

void Engine::emit_path(const SearchPath& p) {
    // The search ranks by its running p.score; the record stores the six
    // categories. Every stored total passes through here (a variant's lines are
    // its root's plus its gaps, emit_variant), so this is where the two must
    // agree (audit 165).
    const int64_t six = slots_total(p.sc);
    if (p.score != six)
        throw std::logic_error("copy-out: the search's running score " +
                               std::to_string(p.score) +
                               " differs from its six categories' total " +
                               std::to_string(six));
    OutPath op;
    for (int s = 0; s < kSlotCount; ++s) op.lines.sc[s] = p.sc[s];
    op.lines.base_unpaid = p.base_unpaid;
    op.var_point = -1;
    op.depth = 0;
    op.tied_count = p.tied_count;
    emit_ticks(banks_, p.bank_tail, &op.bank_begin, &op.bank_end);
    emit_fills(p.skip_tail, &op.skip_begin, &op.skip_end);
    emit_acts(p.act_tail, p.sp_end_time, p.end_tail, &op.act_begin, &op.act_end);
    out_paths_.push_back(op);

    std::vector<int32_t> walk;
    for (int32_t j = op.act_begin; j < op.act_end; ++j) walk.push_back(j);
    emit_variant(p.var_head, 1, walk, Trail{op.bank_begin, op.bank_end, op.skip_begin, op.skip_end},
                 op.lines);
}

// --- BFS driver ----------------------------------------------------------
bool Engine::run() {
    SearchPath root;
    std::memset(&root, 0, sizeof(root));
    root.node = en_.start;
    root.act_tail = -1;
    root.var_head = -1;
    root.tied_count = 1;
    root.sp_end_time = NO_TIME;
    root.end_tail = -1;
    root.bank_tail = -1;
    root.skip_tail = -1;
    root.sp_ready_ms = NO_DOUBLE;
    root.skipped_e_offset = NO_DOUBLE;
    root.over_prefix = false;
    root.unsafe = false;

    cur_.clear();
    cur_.push_back(root);

    for (;;) {
        bool any_live = false;
        int32_t furthest = 0;
        for (size_t i = 0; i < cur_.size(); ++i) {
            if (cur_[i].node >= 0) {
                any_live = true;
                if (cur_[i].node > furthest) furthest = cur_[i].node;
            }
        }
        if (!any_live) break;

        // Report how far the frontier has advanced through the chart. Node
        // indices increase along the timeline, so the furthest live node over
        // the node count is a fair progress fraction; clamp it monotonic so a
        // finishing lead path can't make the bar step backward.
        if (progress_cb_ && !en_.nodes.empty()) {
            float f = static_cast<float>(furthest) / static_cast<float>(en_.nodes.size());
            // Report every half percent: fine enough for a smooth bar, and it
            // bounds the callback (which may throw to cancel) to 200 calls.
            if (f >= progress_reported_ + 0.005f) {
                progress_reported_ = f;
                progress_cb_(f);
            }
        }

        next_.clear();
        next_.reserve(cur_.size() * 2);

        for (size_t i = 0; i < cur_.size(); ++i) {
            // The path is advanced in its own slot of next_, and its child is
            // built in the slot after it, so neither is built in a local and
            // copied in afterwards (the CPU waits on such a copy). Both slots
            // are taken before either is referenced, so neither moves while
            // the other is written; the end of this loop body gives back the
            // slots of whatever did not survive.
            const size_t at = next_.size();
            next_.push_back(cur_[i]);
            next_.emplace_back();
            SearchPath& p = next_[at];
            SearchPath& child = next_[at + 1];
            advance(p);
            if (p.node == NODE_BROKEN) return false;

            if (p.node < 0) {
                next_.pop_back();
                continue;
            }

            bool keep_parent = false;
            bool has_child = false;
            if (node(p.node).is_sp) {
                // Read the end this node offers before branching, as the
                // fill's tick is read below.
                const int32_t end_edge = node(p.node).branch_edge;
                bool can_extend = branch_deactivate(p, &child, &has_child);
                if (p.node == NODE_BROKEN) return false;
                if (end_edge >= 0) {
                    if (const std::optional<int64_t> pinned = pinned_end(p)) {
                        // A window pinned in full (EngineOptions::
                        // target_deact_ticks) answers this node's choice:
                        // before its end only the path that keeps going
                        // survives, on it only the one that ends here, and
                        // past it neither.
                        const int64_t here = node(edge(end_edge).dest).tick;
                        if (here < *pinned) {
                            has_child = false;
                        } else if (here == *pinned) {
                            can_extend = false;
                        } else {
                            can_extend = false;
                            has_child = false;
                        }
                    }
                }
                keep_parent = can_extend;
            } else {
                // Read the fill's tick before branching: a refused activation
                // can leave p.node as NODE_BROKEN.
                const int64_t fill_tick = node(p.node).tick;
                has_child = branch_activate(p, &child);
                if (p.node == NODE_BROKEN) return false;
                if (follows_pins(fill_tick)) {
                    // A targeted search follows the caller's activation set and
                    // nothing else, up to its last pin under free_after. On a
                    // listed fill only the activating child
                    // survives; if the engine refused that activation there is
                    // no child and this path simply dies. On any other fill only
                    // the declining parent survives -- branch_activate has
                    // already charged it the skip, which is the right
                    // bookkeeping, since skips count fills passed while
                    // activation was possible.
                    if (!is_pinned_fill(fill_tick)) {
                        keep_parent = true;
                        has_child = false;
                    }
                } else if (!(no_skips_ && has_child &&
                             !allzero_activation(*game_, p.skipped_e_offset, p.currentskips,
                                                 early_fill_window_ms_))) {
                    // The parent is the path that declined this opportunity, and
                    // branch_activate has just charged it a skip. Under no_skips_
                    // that parent can still reach an all-0 path only when this
                    // was its early fill, its first and only skip (an E1, D102).
                    // Otherwise drop it and keep only the activating child.
                    // branch_activate charges the
                    // skip solely on the branch that produced a child -- a refused
                    // opportunity (no branch edge, SP under kSpActivationBars, blown fill
                    // deadline) leaves currentskips alone, so the surviving path is
                    // still free to activate later and still read as 0 skips.
                    keep_parent = true;
                }
            }
            // next_ keeps a surviving parent before its child. A child whose
            // parent did not survive moves into the parent's slot.
            if (!has_child) next_.pop_back();
            if (!keep_parent) {
                if (has_child) next_[at] = next_[at + 1];
                next_.pop_back();
            }
        }

        cur_.swap(next_);
        reduce_iteration_paths();

        if (cur_.empty()) return false;
    }

    std::vector<int32_t> order(cur_.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int32_t)i;
    std::stable_sort(order.begin(), order.end(), [this](int32_t a, int32_t b) {
        return cur_[(size_t)a].score > cur_[(size_t)b].score;
    });

    for (size_t i = 0; i < order.size(); ++i)
        emit_path(cur_[(size_t)order[i]]);
    return true;
}

// ---- rebuild the decision log into core Paths (core/model.h) -------------
// Inflates the engine's flat decision log back into hydra::Path objects,
// reading the graph objects straight off the enumeration.

// One rebuilt path plus its variant children, referenced by index so the pool
// can reallocate freely.
struct BuildNode {
    Path path;
    std::vector<int> children;
};

std::vector<Path> rebuild(const ScoreGraph& graph, const Enum& en,
                           const std::vector<OutPath>& out_paths,
                           const std::vector<OutAct>& out_acts,
                           const std::vector<OutSq>& out_sqs,
                           const std::vector<SpEndStep>& out_ends,
                           const std::vector<int64_t>& out_ticks,
                           const std::vector<double>& out_tick_e_offsets,
                           const std::vector<BackendSqueeze>& tail_backends,
                           const SongTiming& timing, int note_count) {
    std::vector<BuildNode> pool;
    pool.reserve(out_paths.size());
    std::vector<int> top_level;
    // The engine's running tie count for each root, in top_level's order.
    std::vector<int32_t> engine_tied;
    std::vector<int> by_depth;

    for (const OutPath& op : out_paths) {
        Path path;
        // A variant's lines are its own as well as a root's (emit_variant).
        path.notes_points = op.lines.sc[kSlotNotes];
        path.score_combo = op.lines.sc[kSlotCombo];
        path.score_sp = op.lines.sc[kSlotSp];
        path.score_solo = op.lines.sc[kSlotSolo];
        path.score_accents = op.lines.sc[kSlotAccents];
        path.score_ghosts = op.lines.sc[kSlotGhosts];
        path.base_unpaid = op.lines.base_unpaid;
        // Every path covers the whole chart, so its note total is the
        // chart's (ScoreGraph::note_count).
        path.notecount = note_count;
        path.trailing_bank_ticks.assign(out_ticks.begin() + op.bank_begin,
                                        out_ticks.begin() + op.bank_end);
        path.trailing_skipped_fill_ticks.assign(out_ticks.begin() + op.skip_begin,
                                                out_ticks.begin() + op.skip_end);

        for (int j = op.act_begin; j < op.act_end; ++j)
            path.activations.push_back(build_activation(graph, en, out_acts[(size_t)j], out_sqs,
                                                        out_ends, out_ticks, out_tick_e_offsets,
                                                        tail_backends, timing));

        int depth = op.depth;
        int idx = static_cast<int>(pool.size());
        BuildNode bn;
        bn.path = std::move(path);
        pool.push_back(std::move(bn));

        if (depth == 0) {
            top_level.push_back(idx);
            engine_tied.push_back(op.tied_count);
        } else {
            pool[(size_t)idx].path.var_point = op.var_point;
            pool[(size_t)by_depth[(size_t)(depth - 1)]].children.push_back(idx);
        }

        if (static_cast<int>(by_depth.size()) == depth)
            by_depth.push_back(idx);
        else
            by_depth[(size_t)depth] = idx;
    }

    std::function<Path(int)> assemble = [&](int i) -> Path {
        Path p = std::move(pool[(size_t)i].path);
        for (int c : pool[(size_t)i].children)
            p.variants.push_back(assemble(c));
        return p;
    };

    std::vector<Path> result;
    result.reserve(top_level.size());
    for (size_t k = 0; k < top_level.size(); ++k) {
        Path p = assemble(top_level[k]);
        // Finding 179: the recount of the finished tree is the count stored
        // and shown; the engine's running sum only enforced the tie limit.
        // They must be the same number, or the limit the engine enforced is
        // not the one the record shows.
        const int recounted = p.recount_tied_paths();
        if (recounted != engine_tied[k])
            throw std::logic_error("rebuild: the search counted " + std::to_string(engine_tied[k]) +
                                   " tied paths but the stored tree holds " +
                                   std::to_string(recounted));
        p.prepare_variants();
        result.push_back(std::move(p));
    }
    return result;
}

}  // namespace

std::vector<Path> run_search(const ScoreGraph& graph, const EngineOptions& options,
                              const std::function<void(float)>& on_progress) {
    Enum en = enumerate(graph);

    const bool has_cap = graph.sp_meter_cap().has_value();
    const int32_t cap = static_cast<int32_t>(graph.sp_meter_cap().value_or(0));

    Engine engine(graph, en, has_cap, cap, options, graph.rules().backend_leeway_ms,
                  static_cast<int32_t>(graph.rules().max_tied_paths),
                  graph.early_fill_window_ms());
    if (on_progress) engine.set_progress_cb(on_progress);

    if (!engine.run())
        throw KindedError(ErrorKind::SearchBroken, "search reached a broken state");

    return rebuild(graph, en, engine.out_paths(), engine.out_acts(), engine.out_sqs(),
                   engine.out_ends(), engine.out_ticks(), engine.out_tick_e_offsets(),
                   graph.tail_backends(),
                   graph.timing(), graph.note_count());
}

}  // namespace hydra
