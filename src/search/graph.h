// ScoreGraph — a song modelled as a two-track graph (base / SP) of timecode
// nodes joined by advance edges (deeper into the song, accruing points) and
// branch edges (toggling SP without advancing time). The engine in
// search/engine.cpp searches over it.

#ifndef HYDRA_SEARCH_GRAPH_H
#define HYDRA_SEARCH_GRAPH_H

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/model.h"
#include "core/note_window.h"  // ChordTimes
#include "core/rules.h"
#include "core/scoring.h"      // ChordScoreRow
#include "core/song.h"
#include "core/sqout_chord.h"  // PreviousPhrase
#include "core/timing.h"

namespace hydra {

// What the same-pad pay reads (forced_sp_points, core/scoring.h): the song's
// chord list and its chord-score rows, one per Song::sequence entry.
struct SamePadInputs {
    ChordTimes chords;
    std::vector<ChordScoreRow> rows;
};

// Which game version's rule decides whether a drum fill spawns at all.
//
// A fill only appears in-game if the player's SP meter was already full by
// some deadline before the fill. The two versions disagree on that deadline:
//
//   * Ch11 — Clone Hero 1.1 and later: a flat lead in beats before the fill
//     starts (kCh11FillLeadBeats). This is Hydra's normal rule and the
//     default everywhere.
//   * Ch10 — Clone Hero 1.0, from the game's code: about one fill-length of
//     lead time, clamped (activation_fill_deadline_ms).
//
// Ch10 answers "what could a 1.0 player have reached?": the app's 1.0
// setting (its label is app::kLegacyFillsName) and hydra_batch --legacy-fills. A stored result carries the rule it
// ran under in its key (store::Lens::fill_rule, docs/adr/0010). The rule
// also picks the generator of a chart's own fills (Song::check_activations)
// and the version whose mix-marker rule the chart readers in parse/ follow
// (docs/clone-hero/02-note-list.md, NL-18 to NL-21, NL-83, NL-84), so the
// enum itself is declared in core/fill_rule.h, which core/song.h includes.

// The one reading of an on/off fill choice (the settings checkbox or a
// command-line switch): on is the Clone Hero 1.0 rule, off the normal 1.1 rule.
inline FillDeadlineRule fill_rule_for(bool legacy_fills) {
    return legacy_fills ? FillDeadlineRule::Ch10 : FillDeadlineRule::Ch11;
}

// fill_rule_for read backwards: the on/off state that names `rule`. The
// two are the only crossings between a true/false and the rule.
inline bool legacy_fills_for(FillDeadlineRule rule) {
    return fill_rule_for(true) == rule;
}

// How a fill rule's name is written: Long in sentences and labels, Short in
// narrow table columns (D48, Q13).
enum class FillRuleNameStyle { Long, Short };

// The one name of each fill rule wherever it is shown: "Clone Hero 1.0" or
// "Clone Hero 1.1", and "CH 1.0" or "CH 1.1" in the short style. The setting's
// checkbox keeps its own label (app::kLegacyFillsName, docs/adr/0010).
inline const char* fill_rule_name(FillDeadlineRule rule, FillRuleNameStyle style) {
    const bool is_short = style == FillRuleNameStyle::Short;
    if (rule == FillDeadlineRule::Ch10) return is_short ? "CH 1.0" : "Clone Hero 1.0";
    return is_short ? "CH 1.1" : "Clone Hero 1.1";
}

// Clone Hero 1.1's fill deadline: how many beats before a fill starts the SP
// meter must already be full. activation_fill_deadline_ms computes with it
// and fill_rule_description words it.
inline constexpr int kCh11FillLeadBeats = 4;

// Clone Hero 1.0's fill lead is held between these two times, in ms: the
// game's 0.25 s floor and 10 s ceiling (docs/clone-hero/04-fills.md FL-42,
// code/4045/fill_deadline.cs lines 21 to 29). activation_fill_deadline_ms
// clamps with them.
inline constexpr double kCh10FillLeadFloorMs = 250.0;
inline constexpr double kCh10FillLeadCeilingMs = 10000.0;

// Clone Hero 1.0's 64th note, in whole ticks at chart resolution
// `resolution`: how far past its activation chord a 1.0 fill's length runs
// (FL-42). activation_fill_deadline_ms reads it.
int64_t ch10_sixty_fourth_ticks(int64_t resolution);

// One sentence saying when each rule's fill deadline falls. The fill
// comparison report's footer prints it.
inline std::string fill_rule_description(FillDeadlineRule rule) {
    const std::string name = fill_rule_name(rule, FillRuleNameStyle::Long);
    return rule == FillDeadlineRule::Ch10
               ? name + " set the deadline about one fill-length before the fill starts."
               : name + " sets the deadline " + std::to_string(kCh11FillLeadBeats) +
                     " beats before the fill starts.";
}

// The latest a player's SP may become ready and still have this fill spawn.
// `fill_end_tick` is the fill marker's end; `fill_length_ticks` its length.
double activation_fill_deadline_ms(const SongTiming& timing,
                                   int64_t fill_end_tick,
                                   int64_t fill_length_ticks,
                                   FillDeadlineRule rule);

// How many SP bars the meter can hold on a song: its phrase count, held under
// the SP meter cap when there is one (unset: uncapped). ScoreGraph's own
// meter and the pather's graph_build_cap both read it (audit finding 260).
int max_sp_bars(std::optional<int> sp_meter_cap, int sp_phrase_count);

struct ScoreGraphEdge;

// Where one pending SP end moves when a phrase is collected: +2 measures,
// unless the SP cap's ceiling (2 * cap measures past the collecting note) is
// earlier. `clamped` says the ceiling won -- the end is now pinned to the
// collecting note, not to whatever anchored it before. The deactivation edge
// asks extend_deacts for the same answer when it prices a squeeze-in, so the
// two never disagree (finding 37).
struct SpExtension {
    int64_t to_tick = 0;
    bool clamped = false;
    // The end it moved from holds the collecting phrase in its squeeze
    // window, so the graph keeps that end as a node (ScoreGraph::build) and
    // its deactivation edge lists the phrase. Only there can a squeeze-out
    // give this phrase back (D36): the engine copies the answer into the
    // step it writes (EndNode::sqout_at) and never re-derives it.
    bool sqout_node = false;
};

// One phrase chord an SP end can squeeze in or out, as its deactivation edge
// lists it (ScoreGraphEdge::squeeze_choices).
struct SqueezeChoice {
    Timecode chord;
    // The chord's ms minus the SP end's ms: what the search ranks by and the
    // record shows.
    double timing = 0.0;
    // A late chord only: where a squeeze-in on it leaves the SP end,
    // extend_deacts' answer for this end and this chord (finding 37). An
    // early chord has none: its squeeze-in keeps the end its own step
    // already moved (SpExtension::to_tick, D36).
    std::optional<Timecode> sqin_time;
    // After the SP end (core::after_sp_end). Which chord a path is offered,
    // early or late, is core::offered_phrase's answer (D36): an early chord
    // only to the path whose newest step moved its end from here, a late one
    // only to a path whose end is here.
    bool late = false;
};

class ScoreGraph;
struct EngineGraphWalk;  // search/engine.cpp

struct ScoreGraphNode {
    Timecode timecode;
    ScoreGraphEdge* adv_edge = nullptr;
    bool is_sp = false;
    std::optional<Chord> chord;
    // Where this node sits in its graph's node pool, below
    // ScoreGraph::node_pool_size; ScoreGraph::new_node sets it. The engine
    // looks a node up by it instead of hashing its address.
    int32_t pool_index = -1;

private:
    // The edge that toggles SP here: an activation edge on the base track, a
    // deactivation edge on the SP track. ScoreGraph builds it and answers the
    // tests' questions about it (sp_track_start, deact_edges, deact_edge_at);
    // the engine's graph walk is its one other reader.
    ScoreGraphEdge* branch_edge_ = nullptr;

    friend class ScoreGraph;
    friend struct EngineGraphWalk;
};

struct ScoreGraphEdge {
    ScoreGraphNode* dest = nullptr;
    // Where this edge sits in its graph's edge pool, below
    // ScoreGraph::edge_pool_size; ScoreGraph::new_edge sets it.
    int32_t pool_index = -1;

    int64_t notes_points = 0;
    int64_t comboscore = 0;
    int64_t spscore = 0;
    int64_t soloscore = 0;
    int64_t accentscore = 0;
    int64_t ghostscore = 0;

    // A time and an extension map per SP phrase collected on this advance edge.
    // The extension map is from_tick -> where that end moves (and whether the
    // cap pinned it there); the engine scans it by key. Only the SP track moves
    // an SP end, so base-track edges leave the map empty and read the times.
    std::vector<std::pair<Timecode, std::map<int64_t, SpExtension>>> sp_times;

    // The frontend chord's SP points: set only on activation edges, 0 elsewhere.
    int frontend_sp_points = 0;
    // Activation edges only: what a path that passes this fill over loses,
    // by score line. The fill chord's ChordScoreRow::fill_note_loss when
    // passed_fill_note_pays_plain says this graph's game version takes it,
    // all zeros otherwise. Engine::branch_activate charges it.
    LineShares fill_note_loss;
    // Deactivation edges only: this SP end's backend rows are the graph's
    // all_backends()[backend_begin, backend_end), each measured against this
    // edge's dest. ScoreGraph::edge_backends lists them with their offsets.
    int32_t backend_begin = 0;
    int32_t backend_end = 0;

    // Set only on activation edges; absent (nullopt / empty) otherwise.
    std::optional<double> activation_fill_deadline_ms;
    std::map<int, Timecode> activation_initial_end_times;  // SP meter -> Timecode
    // Activation edges only: which banked phrase a later SP end of this
    // activation could still have in its squeeze window
    // (core::banked_phrase_in_reach), as its 1-based place among the chart's
    // phrase chords; 0 when none. The engine groups running paths by it.
    int banked_phrase_ordinal = 0;

    // Deactivation edges only: every phrase chord in this SP end's squeeze
    // window, in chart order (core::squeeze_window_phrases). The engine
    // offers a path at most one of them (core::offered_phrase, D36).
    // Each late choice carries where a squeeze-in on it moves this SP end
    // (SqueezeChoice::sqin_time): under a cap it depends on the chord.
    std::vector<SqueezeChoice> squeeze_choices;
};

// How far one of a deactivation edge's rows sits from that edge's SP end:
// the offset its row carries (ScoreGraph::edge_backends) and the one the
// engine prices it by.
inline double edge_row_offset(const ScoreGraphEdge& e, const BackendSqueeze& row) {
    return offset_from_sp_end(row.timecode.ms(), e.dest->timecode.ms());
}

struct SearchSettings;  // search/pather.h; search_graph's friend line names it

class ScoreGraph {
public:
    ScoreGraphNode* start() const { return start_; }
    // How many nodes and edges the graph made: every pool_index is below
    // these.
    size_t node_pool_size() const { return node_pool_.size(); }
    size_t edge_pool_size() const { return edge_pool_.size(); }
    std::optional<int> sp_meter_cap() const { return sp_meter_cap_; }
    const core::Rules& rules() const { return rules_; }
    // The early-fill window, in ms, every search on this graph runs under.
    double early_fill_window_ms() const { return early_fill_window_ms_; }
    const SongTiming& timing() const { return song_.timing(); }
    // The song this graph was built from. The safe-paths search reads its
    // chords through it (EngineOptions::safe_paths).
    const Song& song() const { return song_; }
    // The chart's note total, Song::note_count. Every path covers the whole
    // chart, so the engine stores this one number on each.
    int note_count() const { return song_.note_count(); }
    // The chart's multiplier squeezes, in chart order. One list: the combo
    // that decides them never depends on the path.
    const std::vector<MultSqueeze>& multsqueezes() const { return multsqueezes_; }

    // The notes left in the squeeze window (kSqueezeWindowMs) before the song's
    // last timestamp, i.e. the trailing notes no deactivation edge ever got to
    // claim. offset_ms is unset on these: offsets are only stamped on an
    // edge's rows (edge_backends), measured against that edge's own
    // destination. This list
    // is wider than any one activation needs: the engine narrows it to the
    // window around each activation's own SP end (within_squeeze_window)
    // when it copies the rows in.
    const std::vector<BackendSqueeze>& tail_backends() const {
        return tail_backends_;
    }

    // One row per chart timestamp, in chart order, offset_ms unset. Every
    // deactivation edge's rows are a range of this list.
    const std::vector<BackendSqueeze>& all_backends() const { return all_backends_; }
    // A deactivation edge's rows, each with its offset from the edge's SP end.
    std::vector<BackendSqueeze> edge_backends(const ScoreGraphEdge& e) const;

    // The same-pad pay's inputs, or null. They are built only when some late
    // squeeze choice's moved end lands at or before its chord
    // (sqin_end_by_phrase in graph.cpp): without one, no squeezed-in chord
    // can sit after its window's end, and the search skips the pay.
    const SamePadInputs* same_pad_inputs() const {
        return same_pad_inputs_ ? &*same_pad_inputs_ : nullptr;
    }

    // Where the SP track starts: the SP track is one chain, opened by the
    // first branch edge on the base track (the first activation). nullptr
    // when the base track has no branch edge.
    const ScoreGraphNode* sp_track_start() const;
    // Every deactivation edge, walking the SP track from sp_track_start: each
    // SP-track node's branch edge, in track order.
    std::vector<const ScoreGraphEdge*> deact_edges() const;
    // The deactivation edge whose SP end is `end_tick`: the first of
    // deact_edges whose destination sits at that tick. nullptr when there is
    // none.
    const ScoreGraphEdge* deact_edge_at(int64_t end_tick) const;

private:
    // Only the two friends at the end of the class call this: search_graph
    // (search/pather.cpp) and the tests' door.
    // sp_meter_cap: bars the meter holds, or nullopt for no ceiling.
    // rule: which game version decides when a fill spawns (default Ch11).
    // rules: the user's rule choices; the graph prices squeeze-outs by
    // rules.sqout_rule and hands the rest to the engine through rules().
    // early_fill_window_ms: the early-fill window the search runs under
    // (SearchSettings::early_fill_window_ms). The graph does not read it; it
    // carries it to every engine run on this graph (run_search).
    ScoreGraph(const Song& song, std::optional<int> sp_meter_cap,
               FillDeadlineRule rule = FillDeadlineRule::Ch11,
               const core::Rules& rules = core::default_rules(),
               double early_fill_window_ms = kDefaultEarlyFillWindowMs);

    // Graph construction.
    void build();

    void store_soloscore(int64_t points);
    void store_notes_points(int64_t points);
    void store_comboscore(int64_t points);
    void store_spscore(int64_t points);
    void store_accentscore(int64_t points);
    void store_ghostscore(int64_t points);
    void store_multsqueeze(const MultSqueeze& msq);
    void store_new_backend(const SongTimestamp& ts, int sp_points,
                           int sqout_sp_points);

    int max_sp_bars() const;
    // One moved end per given deact timecode, in order: where it goes and
    // whether the SP cap's ceiling (measured from sp_timecode) is what put
    // it there.
    struct DeactExtension {
        Timecode from;
        Timecode to;
        bool clamped = false;
    };
    std::vector<DeactExtension> extend_deacts(
        const std::vector<Timecode>& deact_tcs, const Timecode& sp_timecode);

    bool is_recent_to_head(const Timecode& tc) const;
    void set_head_time(const Timecode& tc);
    void handle_deact(const Timecode& deact_tc,
                      const std::optional<Chord>& chord);
    void advance_tracks(const Timecode& tc, const std::optional<Chord>& chord);
    ScoreGraphEdge* add_act_edge(int frontend_sp_points, int64_t fill_length_ticks);
    void add_deact_edge();

    Timecode plusmeasure(const Timecode& tc, int64_t add_measures);

    ScoreGraphNode* new_node(const Timecode& tc, bool is_sp);
    ScoreGraphEdge* new_edge();

    const Song& song_;
    std::optional<int> sp_meter_cap_;
    FillDeadlineRule rule_ = FillDeadlineRule::Ch11;
    core::Rules rules_;
    double early_fill_window_ms_ = kDefaultEarlyFillWindowMs;

    // Stable-address storage for the graph. deque never invalidates element
    // references on push_back.
    std::deque<ScoreGraphNode> node_pool_;
    std::deque<ScoreGraphEdge> edge_pool_;

    ScoreGraphNode* start_ = nullptr;

    // Processing state.
    Timecode head_time_;
    ScoreGraphNode* base_track_head_ = nullptr;
    ScoreGraphNode* sp_track_head_ = nullptr;
    std::vector<MultSqueeze> multsqueezes_;
    // The Song's sp_phrase_count(), kept here for max_sp_bars() -- not tallied
    // by this graph itself.
    int sp_phrase_count_ = 0;
    // The song's previous-phrase table (core::previous_phrases), made once
    // for every activation edge's banked phrase (add_act_edge).
    std::vector<core::PreviousPhrase> previous_phrases_;
    // The pending SP ends, one per tick, kept sorted by tick in one block
    // (graph.cpp's tick-list helpers). No reader depends on their order.
    std::vector<Timecode> pending_deacts_;
    // Where build gathers the next pending list when a phrase moves the
    // ends; swapped with pending_deacts_ so neither block is freed.
    std::vector<Timecode> new_pending_;
    std::vector<Timecode> deact_heap_;  // min-heap on ticks
    std::vector<ScoreGraphEdge*> recent_deact_edges_;
    // The rows still near the head are all_backends_[recent_lo_, end): the
    // head only moves forward, so rows leave the window oldest first.
    std::vector<BackendSqueeze> all_backends_;
    size_t recent_lo_ = 0;
    // The rows still near the head when the build ended (tail_backends).
    std::vector<BackendSqueeze> tail_backends_;
    ScoreGraphEdge* proto_base_edge_ = nullptr;
    ScoreGraphEdge* proto_sp_edge_ = nullptr;

    // plusmeasure's answers, sorted by (start tick, measures added) in one
    // block. Read only by key.
    struct MeasureStep {
        int64_t ticks;
        int64_t measures;
        Timecode result;
    };
    std::vector<MeasureStep> plusmeasure_cache_;

    // Set by add_deact_edge when a late choice's moved end lands at or
    // before its chord; build then fills same_pad_inputs_.
    bool sqin_end_by_phrase_seen_ = false;
    std::optional<SamePadInputs> same_pad_inputs_;

    // The one builder of a graph (search/pather.cpp), and the door tests use
    // (tests/doors/score_graph_door.h).
    friend ScoreGraph search_graph(const Song& song, const SearchSettings& settings);
    friend struct ScoreGraphTestDoor;
};

}  // namespace hydra

#endif  // HYDRA_SEARCH_GRAPH_H
