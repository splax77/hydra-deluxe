#include "core/replay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "core/backend_value.h"
#include "core/note_window.h"  // chord_times, the same-pad pay's chord list
#include "core/pad_order.h"    // same_pad
#include "core/scoring.h"
#include "core/sqout_chord.h"
#include "core/squeeze_rating.h"
#include "core/timing.h"  // format_measure, the screen's position text
#include "core/model.h"  // kSqueezeWindowMs, the engine's squeeze horizon

namespace hydra {

namespace {

struct Window {
    int64_t act_tick = 0;
    int64_t deact_tick = 0;
    double deact_ms = 0.0;
    std::optional<int64_t> sqout_tick;
    // The caller's ReplayWindow::sqin_ticks for this window, read in place.
    const std::vector<int64_t>* source_sqins = nullptr;
    // What the same-pad order forces this window to pay (forced_sp_points),
    // and the last such chord's tick, which keeps the window open past D.
    std::vector<ForcedSpRow> forced;
    std::optional<int64_t> last_forced_tick;
};

// Every phrase chord strictly within kSqueezeWindowMs of deactivation node D,
// in chart order: the list the graph puts on D's edge
// (core::squeeze_window_phrases). The engine squeezes out only the ones
// core::sqout_chords names. A typed offset is matched to the chord
// nearest it, which is the replay's own question.
std::vector<const SongTimestamp*> sqout_candidates(const Song& song,
                                                   int64_t deact_tick) {
    return core::squeeze_window_phrases(song, song.timing().timecode(deact_tick));
}

}  // namespace

ReplayResult replay_path(const Song& song, std::vector<ReplayWindow> windows,
                         const core::Rules& rules, const ReplayOptions& options,
                         const std::vector<int64_t>& passed_fill_ticks, FillDeadlineRule fill_rule) {
    const SongTiming& timing = song.timing();

    // The passed-over fills whose activation note pays plain under
    // `fill_rule`: none when the one reading says it keeps its mark.
    std::vector<int64_t> unpaid_fills;
    if (passed_fill_note_pays_plain(fill_rule)) unpaid_fills = passed_fill_ticks;
    std::sort(unpaid_fills.begin(), unpaid_fills.end());
    unpaid_fills.erase(std::unique(unpaid_fills.begin(), unpaid_fills.end()), unpaid_fills.end());
    size_t unpaid_matched = 0;

    std::vector<Window> wins;
    wins.reserve(windows.size());
    for (const ReplayWindow& w : windows) {
        Window win;
        win.act_tick = w.act_tick;
        win.deact_tick = w.deact_tick;
        win.deact_ms = timing.timecode(w.deact_tick).ms();
        if (sqout_needs_resolving(w))
            throw std::invalid_argument(
                "window " + std::to_string(w.act_tick) + ":" +
                std::to_string(w.deact_tick) +
                " has a SqOut offset but no SqOut chord; resolve it with "
                "resolve_window_sqout first");
        win.sqout_tick = w.sqout_tick;
        win.source_sqins = &w.sqin_ticks;
        wins.push_back(win);
    }
    // Windows that share an activation tick are put in a fixed order too, so
    // ReplayChord::paid_by, which names each window by its two ticks, is the
    // same whatever order the caller listed them in. Windows that share both
    // ticks write the same ReplayPayment, so their order among themselves
    // never shows.
    std::sort(wins.begin(), wins.end(), [](const Window& a, const Window& b) {
        if (a.act_tick != b.act_tick) return a.act_tick < b.act_tick;
        return a.deact_tick < b.deact_tick;
    });

    ReplayResult out;
    out.chords.reserve(song.sequence.size());

    // Every chord's path-free points, the same table ScoreGraph::build sums.
    const ChordScoreDetail detail =
        options.scores_only ? ChordScoreDetail::ChordsOnly : ChordScoreDetail::WithNotes;
    const ChordScoreTable table = chord_score_table(song, rules.sqout_rule, detail);

    // The notes each window's squeeze-ins force inside, from the one owner
    // the search asks too (forced_sp_points). The chord list is built only
    // when some squeezed-in chord sits after its window's end.
    std::optional<ChordTimes> chord_list;
    for (Window& win : wins) {
        const std::vector<int64_t>& sqins = *win.source_sqins;
        const bool any_after = std::any_of(sqins.begin(), sqins.end(), [&](int64_t t) {
            return core::after_sp_end(t, win.deact_tick);
        });
        if (!any_after) continue;
        if (!chord_list) chord_list = chord_times(song);
        win.forced = forced_sp_points(*chord_list, table.rows, sqins, win.deact_tick,
                                      win.sqout_tick, rules.sqout_rule);
        if (!win.forced.empty()) win.last_forced_tick = win.forced.back().tick;
    }

    ReplayScore cum;
    // Each solo's running bonus comes from solo_figures, the one walk over a
    // solo's chords, which the Preview's solo box reads too.
    const std::vector<SoloFigures> solos = solo_figures(song);
    int64_t solo_pending = 0;
    size_t next_solo = 0;  // the first solo section not yet passed

    const size_t n = song.sequence.size();

    // The windows that can still pay a chord, as indexes into `wins`.
    //
    // A window joins when the walk reaches its activation chord. `wins` is
    // sorted by act_tick and the chords come in tick order, so `next_win`
    // walks `wins` once and a window, once in, stays past its activation.
    //
    // A window leaves for good when the chord is past its deactivation node
    // and the window does not pay it. Every reason a window pays a chord
    // nothing there holds for every later chord too, so it can never pay a
    // later one:
    //   - sqout_position(...) == After means the chord's tick is past the
    //     squeezed-out chord's tick, and ticks only grow.
    //   - Past the deactivation node the offset only grows, since ms never
    //     falls as ticks grow (positive tempos), and
    //     core::counted_without_squeeze is true up to a threshold and false
    //     above it, so once false it stays false.
    //   - The chord is the squeezed-out chord and its sqout_sp_points are 0 (a
    //     one-note chord under the first-note rule). Every later chord is
    //     past it, so sqout_position(...) == After from then on.
    // The one exception is a chord the same-pad order forces the window to
    // pay (Window::forced): it is paid past the offset's threshold, so the
    // window stays open until its last such chord.
    // So the sum below visits every window that pays the chord, and the order
    // it visits them in does not change an int sum.
    std::vector<size_t> open;
    size_t next_win = 0;

    for (size_t i = 0; i < n; ++i) {
        const SongTimestamp& ts = song.sequence[i];
        const ChordScoreRow& sg = table.rows[i];

        ReplayChord row;
        row.index = static_cast<int>(i);
        row.tick = ts.timecode.ticks();
        row.ms = ts.timecode.ms();
        row.measures_decimal = ts.timecode.measures_decimal();
        if (!options.scores_only) {
            row.position = format_measure(ts.timecode);
            row.chord_code = ts.chord.code();
        }
        row.is_fill = ts.has_activation();
        row.is_solo = ts.flag_solo;
        row.is_sp_phrase_end = ts.flag_sp;
        row.combo_before = sg.combo_before;
        row.multiplier = sg.multiplier;
        row.multiplier_after = sg.multiplier_after;
        row.sp_value = sg.sp;
        row.sqout_sp_value = sg.sqout_sp;

        // A fill the path passed over, priced plain: the chord loses its
        // row's fill_note_loss.
        const bool unpaid_fill =
            row.is_fill && std::binary_search(unpaid_fills.begin(), unpaid_fills.end(), row.tick);
        if (unpaid_fill) ++unpaid_matched;
        const LineShares loss = unpaid_fill ? sg.fill_note_loss : LineShares{};

        if (!options.scores_only) {
            // The table priced these same notes in this same order, so the
            // counts always agree; a mismatch is a bug, said out loud.
            const Chord::NoteList ordering = ts.chord.note_list(true);
            if (sg.note_end - sg.note_begin != ordering.size())
                throw std::logic_error("replay: the chord at tick " + std::to_string(row.tick) +
                                       " has a different note count in the chord-score table");
            row.notes.reserve(ordering.size());
            for (size_t k = 0; k < ordering.size(); ++k) {
                const CategoryScores& own = table.notes[sg.note_begin + k];
                ReplayNote note;
                note.color = ordering[k].colortype;
                note.cymbal = ordering[k].is_cymbal();
                note.sp_points = own.sp;
                note.multiplier = own.multiplier;
                // The activation note of a fill priced plain earned no bonus,
                // so it agrees with the row's points. A chord holds one note
                // per pad, so the pad names the note.
                const bool paid_plain =
                    unpaid_fill && same_pad(ordering[k], ts.chord.activation_note());
                note.dynamics_bonus = paid_plain ? 0 : own.dynamics_bonus;
                note.dynamic = ordering[k].dynamictype;
                row.notes.push_back(note);
            }
        }

        while (next_win < wins.size() && row.tick >= wins[next_win].act_tick)
            open.push_back(next_win++);

        // How many activations pay this chord's doubling, asked of the shared
        // rule core::paid_by_sp (decision D2). Normally 0 or 1;
        // summed rather than flagged because the engine sums too (a chord in
        // one activation's leeway that is also the next activation's frontend
        // is paid by both).
        int64_t sp_points = 0;
        int sp_paid = 0;
        size_t kept = 0;
        for (size_t k = 0; k < open.size(); ++k) {
            const Window& w = wins[open[k]];
            // The row's offset from the deactivation node, as the graph
            // measures it. A chord on or before the deactivation node is
            // inside the window whatever its ms says; time rises with tick
            // (parse refuses timing that does not, D6), so its offset is never
            // above 0. Whether the chord is after the deactivation node is
            // asked of core::after_sp_end, the rule the graph uses. Where the
            // doubling stops on a squeeze-out is the squeezed chord, through
            // sqout_position below.
            const bool past_deact = core::after_sp_end(row.tick, w.deact_tick);
            const double offset = offset_from_sp_end(row.ms, w.deact_ms);
            const core::SqOutPosition pos =
                core::sqout_position(row.tick, w.sqout_tick);
            const int forced_sp = forced_on(w.forced, row.tick);
            const bool paid = core::paid_by_sp(offset, sg.sp, sg.sqout_sp, pos,
                                               rules.backend_leeway_ms, forced_sp);
            if (paid) {
                ++sp_paid;
                sp_points += core::backend_row_value(offset, sg.sp, sg.sqout_sp, pos,
                                                     rules.backend_leeway_ms, forced_sp);
                row.paid_by.push_back(ReplayPayment{w.act_tick, w.deact_tick, offset});
            }
            // Erase-remove in place: keep the window unless it is past its
            // deactivation node and paid nothing here (see `open` above), and
            // no chord it is forced to pay is still ahead.
            const bool forced_ahead = w.last_forced_tick && row.tick < *w.last_forced_tick;
            if (paid || !past_deact || forced_ahead) open[kept++] = open[k];
        }
        open.resize(kept);
        row.in_sp = sp_paid > 0;
        row.multiplier_shown = shown_multiplier(row.multiplier_after, row.in_sp);

        row.points.notes = sg.notes - loss.notes;
        row.points.combo = sg.combo - loss.combo;
        row.points.sp = sp_points;
        row.points.solo = sg.solo;
        row.points.accent = sg.accent - loss.accent;
        row.points.ghost = sg.ghost - loss.ghost;
        row.points.base_unpaid = loss.in_base();

        row.combo_after = sg.combo_after;

        cum.add(row.points);
        row.cum = cum;

        // The game pays a solo's bonus on the section's last chord
        // (Song::solo_sections says where each one ends).
        while (next_solo < song.solo_sections.size() && song.solo_sections[next_solo].last < i)
            ++next_solo;
        if (ts.flag_solo) {
            if (next_solo >= song.solo_sections.size() || song.solo_sections[next_solo].first > i)
                throw std::logic_error("replay: the solo chord at tick " +
                                       std::to_string(row.tick) +
                                       " is in no solo section");
            const SoloSection& section = song.solo_sections[next_solo];
            solo_pending = section.last == i
                               ? 0
                               : solos[next_solo].steps[i - section.first].bonus_so_far;
        }
        row.cum_onscreen_total = cum.total() - solo_pending;

        out.chords.push_back(std::move(row));
    }

    // A listed tick that named no fill chord would price the path as if it
    // had paid that fill's note: refuse rather than report a wrong total.
    if (unpaid_matched != unpaid_fills.size())
        throw std::invalid_argument(
            "replay: a passed-over fill tick names no fill chord in this chart");

    out.final = cum;
    // What each window priced its chords with, carried out as it was used.
    out.windows.reserve(wins.size());
    for (const Window& w : wins)
        out.windows.push_back(
            ReplayWindowPrice{w.act_tick, w.deact_tick, w.deact_ms, w.sqout_tick, w.forced});
    return out;
}


ReplayScore score_of(const Path& path) {
    ReplayScore s;
    s.notes = path.notes_points;
    s.combo = path.score_combo;
    s.sp = path.score_sp;
    s.solo = path.score_solo;
    s.accent = path.score_accents;
    s.ghost = path.score_ghosts;
    s.base_unpaid = path.base_unpaid;
    return s;
}

std::vector<int64_t> passed_fill_ticks(const Path& path) {
    std::vector<int64_t> out;
    for (const Activation& act : path.walk_activations())
        out.insert(out.end(), act.skipped_fill_ticks.begin(), act.skipped_fill_ticks.end());
    out.insert(out.end(), path.trailing_skipped_fill_ticks.begin(),
               path.trailing_skipped_fill_ticks.end());
    return out;
}

std::vector<int64_t> sqin_phrase_ticks(const Activation& act) {
    std::vector<int64_t> out;
    for (const SpEndStep& s : act.sp_end_steps)
        if (is_sqin_kind(s.kind)) out.push_back(s.tick);
    return out;
}

// The deact node comes off the record, so the chart is not consulted.
std::vector<ReplayWindow> windows_for_path(const Path& path) {
    std::vector<ReplayWindow> out;
    for (const Activation& act : path.walk_activations()) {
        const std::optional<int64_t> deact = act.deact_tick();
        if (!deact) continue;

        ReplayWindow w;
        w.act_tick = act.timecode.ticks();
        w.deact_tick = *deact;
        // The squeeze-out's one stored form: its row's tick and offset.
        if (const BackendSqueeze* row = act.sqout_row()) {
            w.sqout_tick = row->timecode.ticks();
            w.sqout_offset_ms = row->offset_ms;
        }
        w.sqin_ticks = sqin_phrase_ticks(act);
        w.from_record = true;
        out.push_back(w);
    }
    return out;
}

PathReplay replay_stored_path(const Song& song, const Path& path,
                              const core::Rules& rules,
                              const ReplayOptions& options, FillDeadlineRule fill_rule) {
    PathReplay out;
    out.windows = windows_for_path(path);
    out.result =
        replay_path(song, out.windows, rules, options, passed_fill_ticks(path), fill_rule);
    out.stored = score_of(path);
    out.activations = path.walk_activations().size();
    return out;
}

SqOutNote resolve_sqout_note(const Song& song, const ReplayWindow& w) {
    const std::string where = "window " + std::to_string(w.act_tick) + ":" +
                              std::to_string(w.deact_tick);
    if (!w.sqout_offset_ms)
        throw std::runtime_error(where + " has no SqOut offset to resolve");
    const double d_ms = song.timing().timecode(w.deact_tick).ms();

    // How far a candidate's offset from the deactivation node sits from the
    // typed one.
    const auto miss = [&](const SongTimestamp* ts) {
        return std::fabs(offset_from_sp_end(ts->timecode.ms(), d_ms) -
                         *w.sqout_offset_ms);
    };
    const std::vector<const SongTimestamp*> cands =
        sqout_candidates(song, w.deact_tick);
    const SongTimestamp* best = nullptr;
    for (const SongTimestamp* ts : cands)
        if (!best || miss(ts) < miss(best)) best = ts;

    char buf[512];
    if (!best) {
        std::snprintf(buf, sizeof(buf),
                      "%s has a SqOut offset of %.2f ms but no Star Power "
                      "phrase chord within %.0f ms of its deact node",
                      where.c_str(), *w.sqout_offset_ms, kSqueezeWindowMs);
        throw std::runtime_error(buf);
    }
    // D83: an offset exactly as close to two or more chords names none of
    // them, so it is refused rather than priced on a guess.
    std::vector<const SongTimestamp*> tied;
    for (const SongTimestamp* ts : cands)
        if (miss(ts) == miss(best)) tied.push_back(ts);
    // The one way the refusals below name a chord in a list.
    const auto chord_text = [&](const SongTimestamp* ts) {
        char one[96];
        std::snprintf(one, sizeof(one), "tick %lld (%.2f ms)", (long long)ts->timecode.ticks(),
                      offset_from_sp_end(ts->timecode.ms(), d_ms));
        return std::string(one);
    };
    if (tied.size() > 1) {
        std::string named;
        for (size_t i = 0; i < tied.size(); ++i) {
            if (i > 0) named += i + 1 == tied.size() ? " and " : ", ";
            named += chord_text(tied[i]);
        }
        std::snprintf(buf, sizeof(buf),
                      "%s: the SqOut offset %.2f ms is equally close to the phrase chords at ",
                      where.c_str(), *w.sqout_offset_ms);
        throw std::runtime_error(std::string(buf) + named +
                                 ". Type an offset nearer the one you mean. Not priced.");
    }
    const SqOutNote typed{best->timecode.ticks(),
                          offset_from_sp_end(best->timecode.ms(), d_ms)};

    // The engine squeezes out only the chords core::sqout_chords names for
    // this window. Anything else is a squeeze-out the search can never produce:
    // refuse, never price it.
    const Timecode deact_tc = song.timing().timecode(w.deact_tick);
    const bool typed_squeezed_in =
        std::find(w.sqin_ticks.begin(), w.sqin_ticks.end(), typed.tick) != w.sqin_ticks.end();
    if (!core::activation_can_squeeze(w.act_tick, typed.tick)) {
        std::snprintf(buf, sizeof(buf),
                      "%s: the SqOut offset %.2f ms lands on the phrase chord at "
                      "tick %lld, at or before the activation at tick %lld. That "
                      "phrase was banked before Star Power started, so this "
                      "window cannot squeeze it out. Not priced.",
                      where.c_str(), *w.sqout_offset_ms, (long long)typed.tick,
                      (long long)w.act_tick);
        throw std::runtime_error(buf);
    }
    if (typed_squeezed_in) {
        // D34: a phrase is squeezed in only once, so never out after that.
        std::snprintf(buf, sizeof(buf),
                      "%s: the SqOut offset %.2f ms lands on the phrase chord at "
                      "tick %lld, which this window already squeezed in. A "
                      "phrase is squeezed in only once. Not priced.",
                      where.c_str(), *w.sqout_offset_ms, (long long)typed.tick);
        throw std::runtime_error(buf);
    }
    // D36: a window squeezes out only its newest phrase at or before the
    // deactivation node, or the first phrase after it. A typed window has no history, so
    // either is accepted (core::sqout_chords).
    const std::vector<const SongTimestamp*> offered =
        core::sqout_chords(song, deact_tc, w.act_tick, w.sqin_ticks, false);
    if (std::find(offered.begin(), offered.end(), best) == offered.end()) {
        std::string can;
        for (const SongTimestamp* c : offered) {
            if (!can.empty()) can += " or ";
            can += chord_text(c);
        }
        std::snprintf(
            buf, sizeof(buf),
            "%s: the SqOut offset %.2f ms lands on the phrase chord at tick "
            "%lld (%.2f ms from the deact node), which the engine never squeezes "
            "out. A window squeezes out only its newest phrase chord at or "
            "before the deact node or the first one after it%s%s. Not priced.",
            where.c_str(), *w.sqout_offset_ms, (long long)typed.tick, typed.offset_ms,
            can.empty() ? "; here neither is left" : ": here ", can.c_str());
        throw std::runtime_error(buf);
    }
    return typed;
}

bool sqout_needs_resolving(const ReplayWindow& w) {
    return w.sqout_offset_ms && !w.sqout_tick;
}

std::optional<SqOutNote> resolve_window_sqout(const Song& song, ReplayWindow& w) {
    if (!sqout_needs_resolving(w)) return std::nullopt;
    const SqOutNote n = resolve_sqout_note(song, w);
    w.sqout_tick = n.tick;
    return n;
}

std::vector<std::string> ambiguous_window_warnings(
    const Song& song, const ReplayResult& result,
    const std::vector<ReplayWindow>& windows, const core::Rules& rules,
    const std::vector<int64_t>& passed_fill_ticks, FillDeadlineRule fill_rule) {
    const SongTiming& timing = song.timing();
    std::vector<std::string> out;

    for (const ReplayWindow& w : windows) {
        // A squeeze-out offset or chord settles the question.
        if (w.sqout_offset_ms || w.sqout_tick) continue;

        // The chords the engine could squeeze out at this D, for this window
        // (core::sqout_chords, D36): for a stored window that ended plainly,
        // only a late one; for a typed one, up to two.
        for (const SongTimestamp* engine :
             core::sqout_chords(song, timing.timecode(w.deact_tick), w.act_tick, w.sqin_ticks,
                                w.from_record)) {
        const int64_t tick = engine->timecode.ticks();

        // Only a chord the window paid can make the score too high: one at or
        // before D, or inside the leeway after it.
        const ReplayChord* chord = nullptr;
        for (const ReplayChord& c : result.chords)
            if (c.tick == tick) chord = &c;
        if (!chord || !chord->in_sp) continue;

        const double deact_ms = timing.timecode(w.deact_tick).ms();
        std::string where = "on the Star Power phrase note at tick " +
                            std::to_string(tick);
        char gap[32];
        if (core::after_sp_end(tick, w.deact_tick)) {
            std::snprintf(gap, sizeof(gap), "%.2f",
                          std::fabs(offset_from_sp_end(chord->ms, deact_ms)));
            where = "just before the Star Power phrase note at tick " +
                    std::to_string(tick) + " (" + gap + " ms later)";
        } else if (tick != w.deact_tick) {
            std::snprintf(gap, sizeof(gap), "%.2f",
                          std::fabs(offset_from_sp_end(chord->ms, deact_ms)));
            where = "just after the Star Power phrase note at tick " +
                    std::to_string(tick) + " (" + gap + " ms earlier)";
        }

        // What the squeeze-out would take off the total. It is more than the
        // chord's own sqout_reduction whenever a chord follows it inside the
        // window, because Star Power ends before the squeezed-out chord and
        // every later chord loses its doubling too. So ask replay_path, the
        // owner of that rule: replay the same windows with this one squeezed
        // out on this chord, under the same rules, and take the difference.
        std::vector<ReplayWindow> squeezed = windows;
        squeezed[static_cast<size_t>(&w - windows.data())].sqout_tick = tick;
        ReplayOptions scores_only;
        scores_only.scores_only = true;
        const int64_t cost =
            result.final.total() -
            replay_path(song, squeezed, rules, scores_only, passed_fill_ticks, fill_rule)
                .final.total();
        out.push_back("window " + std::to_string(w.act_tick) + ":" +
                      std::to_string(w.deact_tick) + " ends " + where +
                      " with no squeeze-out offset; if the player squeezed it "
                      "out, this score is " + std::to_string(cost) +
                      " points high (the same windows replayed with that "
                      "squeeze-out, under sqout_rule)");
        }
    }
    return out;
}

}  // namespace hydra
