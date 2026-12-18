#include "search/graph.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>

#include "core/backend_value.h"
#include "core/scoring.h"
#include "core/sqout_chord.h"

namespace hydra {

// kSqueezeWindowMs (core/model.h) is how far apart (ms) a note and a
// deactivation can be and still be a SqIn/SqOut, and how far back a
// deactivation edge's rows (ScoreGraph::edge_backends) must stay complete.
namespace {
// Min-heap comparator on ticks (std::*_heap build a max-heap by default, so
// `greater` yields a min-heap whose front() is the earliest tick).
struct TickGreater {
    bool operator()(const Timecode& a, const Timecode& b) const {
        return a.ticks() > b.ticks();
    }
};

// A list of SP ends sorted by tick, at most one per tick
// (ScoreGraph::pending_deacts_). Every lookup is a binary search.
std::vector<Timecode>::const_iterator tick_place(const std::vector<Timecode>& list,
                                                 int64_t ticks) {
    return std::lower_bound(
        list.begin(), list.end(), ticks,
        [](const Timecode& tc, int64_t t) { return tc.ticks() < t; });
}

bool holds_tick(const std::vector<Timecode>& list, int64_t ticks) {
    auto it = tick_place(list, ticks);
    return it != list.end() && it->ticks() == ticks;
}

// Puts `tc` in its place, or writes it over the end already at its tick.
void put_tick(std::vector<Timecode>& list, const Timecode& tc) {
    auto it = tick_place(list, tc.ticks());
    if (it != list.end() && it->ticks() == tc.ticks()) {
        list[static_cast<size_t>(it - list.begin())] = tc;
        return;
    }
    list.insert(it, tc);
}

void erase_tick(std::vector<Timecode>& list, int64_t ticks) {
    auto it = tick_place(list, ticks);
    if (it != list.end() && it->ticks() == ticks) list.erase(it);
}

// D32: whether a squeeze-in's new SP end, one SP bar past an SP end, lands
// at or before the phrase that squeezes in. The graph builds nodes in chart
// order, so a node for such an end has to be added when the SP end it moves
// is handled (add_deact_edge), not when the phrase comes up (build), which is
// too late: the node would then sit behind the phrase on the track. Only
// possible when 500 ms spans more than one SP bar; no library chart is that
// fast. The one statement of the test: build and add_deact_edge both ask it.
// An end exactly on its phrase counts as by it (decision D40, ADR 0014).
bool sqin_end_by_phrase(int64_t end_tick, int64_t phrase_tick) {
    return end_tick <= phrase_tick;
}
}  // namespace

ScoreGraphNode* ScoreGraph::new_node(const Timecode& tc, bool is_sp) {
    node_pool_.emplace_back();
    ScoreGraphNode* n = &node_pool_.back();
    n->pool_index = static_cast<int32_t>(node_pool_.size() - 1);
    n->timecode = tc;
    n->is_sp = is_sp;
    return n;
}

ScoreGraphEdge* ScoreGraph::new_edge() {
    edge_pool_.emplace_back();
    ScoreGraphEdge* e = &edge_pool_.back();
    e->pool_index = static_cast<int32_t>(edge_pool_.size() - 1);
    return e;
}

Timecode ScoreGraph::plusmeasure(const Timecode& tc, int64_t add_measures) {
    const int64_t ticks = tc.ticks();
    auto it = std::lower_bound(
        plusmeasure_cache_.begin(), plusmeasure_cache_.end(), ticks,
        [add_measures](const MeasureStep& s, int64_t t) {
            return s.ticks < t || (s.ticks == t && s.measures < add_measures);
        });
    if (it != plusmeasure_cache_.end() && it->ticks == ticks && it->measures == add_measures)
        return it->result;
    Timecode r = song_.timing().plusmeasure(tc, add_measures);
    plusmeasure_cache_.insert(it, MeasureStep{ticks, add_measures, r});
    return r;
}

double activation_fill_deadline_ms(const SongTiming& timing,
                                   int64_t fill_end_tick,
                                   int64_t fill_length_ticks,
                                   FillDeadlineRule rule) {
    if (rule == FillDeadlineRule::Ch11) {
        // The E threshold: a fixed lead in beats before the fill marker.
        int64_t tick_E = fill_start_tick(fill_end_tick, fill_length_ticks) -
                         kCh11FillLeadBeats * timing.tick_resolution();
        return timing.timecode(tick_E).ms();
    }

    // Clone Hero 1.0, copied from the game's code (docs/clone-hero/04-fills.md
    // FL-42): the lead is the fill's length in real time, from its start to a
    // 64th note past its activation chord, held by the clamp and taken off
    // the fill's start. The game's generator works the length out
    // (code/4045/fill_generator.cs lines 41 and 69) and its deadline check
    // applies it (code/4045/fill_deadline.cs lines 21 to 29). A 1.0 result is
    // stored under its own key, beside the 1.1 results
    // (store::Lens::legacy_fills, docs/adr/0010).
    const int64_t start_tick = fill_start_tick(fill_end_tick, fill_length_ticks);
    const double start_ms = timing.ms_index().at(start_tick);
    const double end_ms =
        timing.ms_index().at(fill_end_tick + ch10_sixty_fourth_ticks(timing.tick_resolution()));
    const double lead_ms =
        std::max(kCh10FillLeadFloorMs, std::min(end_ms - start_ms, kCh10FillLeadCeilingMs));
    return start_ms - lead_ms;
}

int64_t ch10_sixty_fourth_ticks(int64_t resolution) {
    // The game's Mathf.RoundToInt(12f * resolution / 192f) (fill_generator.cs
    // line 41), which rounds a half to even (fill_generator.md, F13). 12 / 192
    // is 1 / 16, so the value before rounding is a whole number of 16ths of a
    // tick: exact in a float, and the rounding is done here on integers.
    const int64_t whole = resolution / 16;
    const int64_t sixteenths = resolution % 16;
    if (sixteenths > 8) return whole + 1;
    if (sixteenths == 8) return whole + (whole % 2);
    return whole;
}

ScoreGraph::ScoreGraph(const Song& song, std::optional<int> sp_meter_cap,
                       FillDeadlineRule rule, const core::Rules& rules,
                       double early_fill_window_ms)
    : song_(song),
      sp_meter_cap_(sp_meter_cap),
      rule_(rule),
      rules_(rules),
      early_fill_window_ms_(early_fill_window_ms) {
    // The engine asks the song's game whether an activation has an early fill
    // (Engine::game_), and an Activation's readers ask its chord's, so the two
    // must be one game.
    song_.require_chords_carry_game();
    start_ = new_node(song_.start_time(), false);
    base_track_head_ = start_;
    sp_track_head_ = new_node(song_.start_time(), true);
    proto_base_edge_ = new_edge();
    proto_sp_edge_ = new_edge();
    sp_phrase_count_ = song.sp_phrase_count();
    previous_phrases_ = core::previous_phrases(song_);

    build();
}

void ScoreGraph::build() {
    TickGreater cmp;

    // The loop below stores one row per chord (store_new_backend), so the
    // list is sized once instead of growing a row at a time.
    all_backends_.reserve(song_.sequence.size());

    // Every chord's points come off the chart's one chord-score table
    // (core/scoring.h), the same table replay_path prices chords from.
    const ChordScoreTable table = chord_score_table(song_, rules_.sqout_rule);
    // Asked once: whether a passed-over fill's note loses its row's
    // fill_note_loss under the game version this graph was built for.
    const bool passed_fill_pays_plain = passed_fill_note_pays_plain(rule_);

    for (size_t i = 0; i < song_.sequence.size(); ++i) {
        const SongTimestamp& timestamp = song_.sequence[i];
        const ChordScoreRow& sg = table.rows[i];
        // SP can fall off between timestamps: handle deacts due before this one.
        while (!deact_heap_.empty() &&
               deact_heap_.front().ticks() < timestamp.timecode.ticks()) {
            std::pop_heap(deact_heap_.begin(), deact_heap_.end(), cmp);
            Timecode pending_deact = deact_heap_.back();
            deact_heap_.pop_back();
            if (!holds_tick(pending_deacts_, pending_deact.ticks()))
                continue;  // stale entry, already handled or extended past
            set_head_time(pending_deact);
            handle_deact(pending_deact, std::nullopt);
        }

        set_head_time(timestamp.timecode);

        store_soloscore(sg.solo);

        if (MultSqueeze::applies(timestamp.chord, sg.combo_before))
            store_multsqueeze(MultSqueeze(timestamp.chord, sg.combo_before));

        store_notes_points(sg.notes);
        store_comboscore(sg.combo);
        store_spscore(sg.sp);
        store_accentscore(sg.accent);
        store_ghostscore(sg.ghost);

        store_new_backend(timestamp, sg.sp, sg.sqout_sp);

        if (timestamp.ends_sp_phrase()) {
            // Deacts within the squeeze window keep a non-extended copy (SqOut).
            // The one statement of "this end can give this phrase back": each
            // extension from such an end says so (SpExtension::sqout_node).
            std::vector<Timecode> sqout_deacts;
            std::set<int64_t> sqout_ticks;
            for (const Timecode& pending : pending_deacts_)
                if (within_squeeze_window(
                        offset_from_sp_end(timestamp.timecode.ms(), pending.ms()))) {
                    sqout_deacts.push_back(pending);
                    sqout_ticks.insert(pending.ticks());
                }

            // Timecodes this SP phrase can extend: pending deacts plus very
            // recently handled deacts (SqIn). Deduped by ticks via std::map.
            std::map<int64_t, Timecode> extendable;
            for (const Timecode& pending : pending_deacts_)
                extendable.emplace(pending.ticks(), pending);
            for (ScoreGraphEdge* e : recent_deact_edges_)
                extendable.emplace(e->dest->timecode.ticks(), e->dest->timecode);

            std::vector<Timecode> extendable_list;
            extendable_list.reserve(extendable.size());
            for (const auto& kv : extendable) extendable_list.push_back(kv.second);

            std::vector<DeactExtension> ext =
                extend_deacts(extendable_list, timestamp.timecode);

            std::map<int64_t, SpExtension> ext_map;
            new_pending_.clear();
            for (const DeactExtension& de : ext) {
                // A pending end is never behind the head, so only a recently
                // handled SP end (a squeeze-in's) can move to here or before.
                // That end is no node to add now: add_deact_edge already added
                // it. This phrase sits in that SP end's window (the end is
                // recent), so it is one of the end's squeeze choices, and
                // add_deact_edge adds the node for every late one. A path
                // still holding that end has already ended on it
                // (Engine::deactivation_type).
                if (sqin_end_by_phrase(de.to.ticks(), timestamp.timecode.ticks())) continue;
                ext_map[de.from.ticks()] = SpExtension{de.to.ticks(), de.clamped,
                                                       sqout_ticks.count(de.from.ticks()) == 1};
                put_tick(new_pending_, de.to);
            }
            for (const Timecode& t : sqout_deacts)
                put_tick(new_pending_, t);

            pending_deacts_.swap(new_pending_);
            deact_heap_.clear();
            for (const Timecode& pending : pending_deacts_)
                deact_heap_.push_back(pending);
            std::make_heap(deact_heap_.begin(), deact_heap_.end(), cmp);

            proto_base_edge_->sp_times.push_back({timestamp.timecode, {}});
            proto_sp_edge_->sp_times.push_back({timestamp.timecode, std::move(ext_map)});
        }

        if (timestamp.has_activation()) {
            advance_tracks(timestamp.timecode, timestamp.chord);
            ScoreGraphEdge* act_edge = add_act_edge(sg.sp, *timestamp.activation_length);
            if (passed_fill_pays_plain) act_edge->fill_note_loss = sg.fill_note_loss;

            for (const auto& kv : act_edge->activation_initial_end_times) {
                const Timecode& end_time = kv.second;
                if (!holds_tick(pending_deacts_, end_time.ticks())) {
                    put_tick(pending_deacts_, end_time);
                    deact_heap_.push_back(end_time);
                    std::push_heap(deact_heap_.begin(), deact_heap_.end(), cmp);
                }
            }
        }

        if (holds_tick(pending_deacts_, timestamp.timecode.ticks()))
            handle_deact(timestamp.timecode, timestamp.chord);
    }

    const SongTimestamp& last = song_.sequence.back();
    advance_tracks(last.timecode, last.chord);

    // An edge still near the head took every row to the end of the chart.
    for (ScoreGraphEdge* e : recent_deact_edges_)
        e->backend_end = static_cast<int32_t>(all_backends_.size());
    tail_backends_.assign(all_backends_.begin() + static_cast<std::ptrdiff_t>(recent_lo_),
                          all_backends_.end());

    // The same-pad pay reads the same rows the edges were summed from.
    if (sqin_end_by_phrase_seen_) same_pad_inputs_ = SamePadInputs{chord_times(song_), table.rows};
}

void ScoreGraph::store_soloscore(int64_t points) {
    proto_base_edge_->soloscore += points;
    proto_sp_edge_->soloscore += points;
}
void ScoreGraph::store_notes_points(int64_t points) {
    proto_base_edge_->notes_points += points;
    proto_sp_edge_->notes_points += points;
}
void ScoreGraph::store_comboscore(int64_t points) {
    proto_base_edge_->comboscore += points;
    proto_sp_edge_->comboscore += points;
}
void ScoreGraph::store_spscore(int64_t points) {
    proto_sp_edge_->spscore += points;
}
void ScoreGraph::store_accentscore(int64_t points) {
    proto_base_edge_->accentscore += points;
    proto_sp_edge_->accentscore += points;
}
void ScoreGraph::store_ghostscore(int64_t points) {
    proto_base_edge_->ghostscore += points;
    proto_sp_edge_->ghostscore += points;
}
void ScoreGraph::store_multsqueeze(const MultSqueeze& msq) {
    multsqueezes_.push_back(msq);
}

void ScoreGraph::store_new_backend(const SongTimestamp& ts, int sp_points,
                                   int sqout_sp_points) {
    // The row is filled where it sits in the list, so it is never built
    // elsewhere and copied in.
    // Every deactivation edge still inside its window takes this row by its
    // range staying open (set_head_time closes it); nothing is copied. Which
    // phrase chord an edge squeezes out is decided once, in add_deact_edge
    // (core/sqout_chord.h), not here.
    BackendSqueeze& backend = all_backends_.emplace_back();
    backend.timecode = ts.timecode;
    backend.chord = ts.chord;
    backend.sp_points = sp_points;
    backend.sqout_sp_points = sqout_sp_points;
}

std::vector<BackendSqueeze> ScoreGraph::edge_backends(const ScoreGraphEdge& e) const {
    std::vector<BackendSqueeze> out;
    out.reserve(static_cast<size_t>(e.backend_end - e.backend_begin));
    for (int32_t i = e.backend_begin; i < e.backend_end; ++i) {
        out.push_back(all_backends_[static_cast<size_t>(i)]);
        out.back().set_offset(edge_row_offset(e, out.back()));
    }
    return out;
}

int max_sp_bars(std::optional<int> sp_meter_cap, int sp_phrase_count) {
    if (!sp_meter_cap.has_value()) return sp_phrase_count;
    return std::min(*sp_meter_cap, sp_phrase_count);
}

int ScoreGraph::max_sp_bars() const {
    return hydra::max_sp_bars(sp_meter_cap_, sp_phrase_count_);
}

std::vector<ScoreGraph::DeactExtension> ScoreGraph::extend_deacts(
    const std::vector<Timecode>& deact_tcs, const Timecode& sp_timecode) {
    std::vector<DeactExtension> out;
    out.reserve(deact_tcs.size());

    if (!sp_meter_cap_.has_value()) {
        for (const Timecode& tc : deact_tcs)
            out.push_back({tc, plusmeasure(tc, sp_bars_to_measures(1)), false});
        return out;
    }

    Timecode ceiling = plusmeasure(sp_timecode, sp_bars_to_measures(*sp_meter_cap_));
    for (const Timecode& tc : deact_tcs) {
        Timecode ext = plusmeasure(tc, sp_bars_to_measures(1));
        // min(ext, ceiling): ceiling only when it is strictly earlier. When
        // it wins, the meter was full to the cap on this phrase, and from
        // here on the SP end is measured from this collecting note (a tie
        // leaves the previous anchor in charge, like the engine's own min).
        const bool clamped = ceiling.ticks() < ext.ticks();
        out.push_back({tc, clamped ? ceiling : ext, clamped});
    }
    return out;
}

bool ScoreGraph::is_recent_to_head(const Timecode& tc) const {
    // The distance is symmetric, so this one check serves both an edge's
    // end (is the SP end still near the head?) and a note (is the note
    // still near the head?). tc is never after the head here.
    return within_squeeze_window(offset_from_sp_end(tc.ms(), head_time_.ms()));
}

void ScoreGraph::set_head_time(const Timecode& tc) {
    head_time_ = tc;

    // An edge leaving the window stops taking rows here.
    const int32_t now = static_cast<int32_t>(all_backends_.size());
    recent_deact_edges_.erase(
        std::remove_if(recent_deact_edges_.begin(), recent_deact_edges_.end(),
                       [this, now](ScoreGraphEdge* edge) {
                           if (is_recent_to_head(edge->dest->timecode)) return false;
                           edge->backend_end = now;
                           return true;
                       }),
        recent_deact_edges_.end());

    // The head only moves forward, so rows leave the window oldest first and
    // the rows left are always a suffix.
    while (recent_lo_ < all_backends_.size() &&
           !is_recent_to_head(all_backends_[recent_lo_].timecode))
        ++recent_lo_;
}

void ScoreGraph::handle_deact(const Timecode& deact_tc,
                              const std::optional<Chord>& chord) {
    if (!holds_tick(pending_deacts_, deact_tc.ticks()))
        return;
    advance_tracks(deact_tc, chord);
    add_deact_edge();
    erase_tick(pending_deacts_, deact_tc.ticks());
}

void ScoreGraph::advance_tracks(const Timecode& tc,
                                const std::optional<Chord>& chord) {
    if (base_track_head_->timecode.ticks() >= tc.ticks()) return;

    proto_base_edge_->dest = new_node(tc, false);
    proto_sp_edge_->dest = new_node(tc, true);
    proto_base_edge_->dest->chord = chord;
    proto_sp_edge_->dest->chord = chord;

    base_track_head_->adv_edge = proto_base_edge_;
    sp_track_head_->adv_edge = proto_sp_edge_;

    proto_base_edge_ = new_edge();
    proto_sp_edge_ = new_edge();

    base_track_head_ = base_track_head_->adv_edge->dest;
    sp_track_head_ = sp_track_head_->adv_edge->dest;
}

ScoreGraphEdge* ScoreGraph::add_act_edge(int frontend_sp_points, int64_t fill_length_ticks) {
    ScoreGraphEdge* act_edge = new_edge();
    act_edge->dest = sp_track_head_;

    act_edge->frontend_sp_points = frontend_sp_points;

    act_edge->activation_fill_deadline_ms = activation_fill_deadline_ms(
        song_.timing(), act_edge->dest->timecode.ticks(), fill_length_ticks,
        rule_);

    for (int sp = kSpActivationBars; sp <= max_sp_bars(); ++sp) {
        act_edge->activation_initial_end_times[sp] =
            plusmeasure(act_edge->dest->timecode, sp_bars_to_measures(sp));
    }

    // A banked phrase some later SP end could still hold in its window
    // (core/sqout_chord.h). Almost always none: 500 ms has to span an SP bar.
    act_edge->banked_phrase_ordinal =
        core::banked_phrase_in_reach(song_, previous_phrases_, act_edge->dest->timecode.ticks(),
                                     plusmeasure(act_edge->dest->timecode, sp_bars_to_measures(1)))
            .ordinal;

    base_track_head_->branch_edge_ = act_edge;
    return act_edge;
}

void ScoreGraph::add_deact_edge() {
    ScoreGraphEdge* deact_edge = new_edge();
    deact_edge->dest = base_track_head_;
    const Timecode& end = deact_edge->dest->timecode;

    // The rows still in the window open this edge's range; it stays open
    // until set_head_time or the end of build closes it.
    deact_edge->backend_begin = static_cast<int32_t>(recent_lo_);
    deact_edge->backend_end = -1;

    // The phrase chords this SP end can squeeze, in chart order
    // (core/sqout_chord.h). The engine offers a path at most one of them
    // (core::offered_phrase, D36). Where a late squeeze-in moves this end is
    // extend_deacts' answer, the same one the chord's own advance edge
    // carries, cap included (finding 37); a chord after the end can never
    // reach the ceiling (it sits 2 x cap measures past a note later than the
    // end). An early chord's moved end is on the path's own step already.
    const std::vector<const SongTimestamp*> window = core::squeeze_window_phrases(song_, end);
    for (const SongTimestamp* c : window) {
        SqueezeChoice choice;
        choice.chord = c->timecode;
        choice.timing = offset_from_sp_end(c->timecode.ms(), end.ms());
        choice.late = core::after_sp_end(c->timecode.ticks(), end.ticks());
        deact_edge->squeeze_choices.push_back(choice);
        if (!choice.late) continue;
        const DeactExtension moved = extend_deacts({end}, c->timecode).front();
        deact_edge->squeeze_choices.back().sqin_time = moved.to;
        // A late SqIn's end can come before its own phrase: add its node
        // now, while it is still ahead (sqin_end_by_phrase). Any late
        // chord in the window can be the one offered.
        const bool by_phrase = sqin_end_by_phrase(moved.to.ticks(), c->timecode.ticks());
        sqin_end_by_phrase_seen_ = sqin_end_by_phrase_seen_ || by_phrase;
        if (by_phrase && !holds_tick(pending_deacts_, moved.to.ticks())) {
            put_tick(pending_deacts_, moved.to);
            deact_heap_.push_back(moved.to);
            std::push_heap(deact_heap_.begin(), deact_heap_.end(), TickGreater{});
        }
    }

    recent_deact_edges_.push_back(deact_edge);
    sp_track_head_->branch_edge_ = deact_edge;
}

const ScoreGraphNode* ScoreGraph::sp_track_start() const {
    for (const ScoreGraphNode* b = start_; b; b = b->adv_edge ? b->adv_edge->dest : nullptr)
        if (b->branch_edge_) return b->branch_edge_->dest;
    return nullptr;
}

std::vector<const ScoreGraphEdge*> ScoreGraph::deact_edges() const {
    std::vector<const ScoreGraphEdge*> edges;
    for (const ScoreGraphNode* sp = sp_track_start(); sp;
         sp = sp->adv_edge ? sp->adv_edge->dest : nullptr)
        if (sp->branch_edge_) edges.push_back(sp->branch_edge_);
    return edges;
}

const ScoreGraphEdge* ScoreGraph::deact_edge_at(int64_t end_tick) const {
    for (const ScoreGraphEdge* e : deact_edges())
        if (e->dest->timecode.ticks() == end_tick) return e;
    return nullptr;
}

}  // namespace hydra
