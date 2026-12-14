#include "search/pather.h"

#include <algorithm>
#include <stdexcept>

#include "search/engine.h"
#include "search/graph.h"

namespace hydra {

namespace {

// The options the main search runs with: the user's depth, Path limit (soft)
// and Safe paths. read and best_finish_options both start from here.
EngineOptions main_search_options(const SearchSettings& settings) {
    EngineOptions options;
    options.depth_mode = settings.depth_mode;
    options.depth_value = settings.depth_value;
    options.ms_filter = settings.ms_filter;
    options.safe_paths = settings.safe_paths;
    return options;
}

HydraRecord read(const ScoreGraph& graph, const SearchSettings& settings,
                 const std::function<void(float)>& on_progress) {
    HydraRecord record;
    record.ms_limit = settings.ms_filter;
    record.safe_paths = settings.safe_paths;
    record.multsqueezes = graph.multsqueezes();
    record.paths = run_search(graph, main_search_options(settings), on_progress);
    return record;
}

// The share of the progress bar the main search owns. The all-0 pass has no
// activation branching, so it finishes in a small fraction of the time; it gets
// the tail so the bar still moves while it runs and Cancel still has a tick to
// unwind from.
constexpr float kMainProgressShare = 0.9f;

std::function<void(float)> scaled_progress(const std::function<void(float)>& cb,
                                           float lo, float hi) {
    if (!cb) return {};
    return [cb, lo, hi](float f) { cb(lo + f * (hi - lo)); };
}

// Run the all-0 pass over an already-built graph and hang the result on the
// record.
void attach_allzero(const ScoreGraph& graph, HydraRecord& record,
                    const std::function<void(float)>& on_progress) {
    // Nothing to add when the optimal path already answers the question
    // (best_path_is_allzero): it is already at the top of the list, and
    // best_allzero_paths returns it.
    if (best_path_is_allzero(record)) return;
    try {
        record.allzero_paths = search_allzero(graph, on_progress);
    } catch (const std::exception&) {
        // A broken search state is worth losing the section over, not the whole
        // analysis. Cancel unwinds through AnalysisCancelled, which does not
        // derive from std::exception, so it still propagates.
        record.allzero_paths.clear();
    }
}

}  // namespace

EngineOptions allzero_options() {
    EngineOptions options;  // score depth 0: only the top score, plus its ties
    options.no_skips = true;
    // The 0 ms limit is the point of the section (D85): every squeeze and
    // required early fill on the path is 0 ms or easier. It is a requirement,
    // and it ignores the user's Path limit.
    options.ms_filter = 0.0;
    options.hard_ms_filter = true;
    return options;
}

std::vector<Path> search_allzero(const ScoreGraph& graph,
                                 const std::function<void(float)>& on_progress) {
    // depth_value 0 keeps only the top score; its tied peers still merge into
    // variants (up to Rules::max_tied_paths), which is where the E / + / - variations
    // of one all-0 path come from. The 0 ms limit (allzero_options) is applied
    // hard. A soft filter only prefers paths inside the limit and still
    // reports an over-limit one while nothing outscores it, which in a
    // no-skips search (a tiny candidate set, usually one path per group)
    // would put a path needing hundreds of ms in the section.
    std::vector<Path> paths;
    try {
        paths = run_search(graph, allzero_options(), on_progress);
    } catch (const std::runtime_error&) {
        // The hard limit can empty the frontier: this chart offers no all-0
        // path inside 0 ms. run() reports that the same way it reports a
        // broken state, so both end here as "no all-0 path". Cancel unwinds
        // through its own non-std::exception type and still propagates.
        return {};
    }

    // Only all-0 paths stay (Path::is_allzero). That also drops the single
    // path with no activations the search returns when a chart refuses every
    // activation opportunity (the early fill can never be summoned in time).
    paths.erase(std::remove_if(paths.begin(), paths.end(),
                               [](const Path& p) { return !p.is_allzero(); }),
                paths.end());
    return paths;
}

bool best_path_is_allzero(const HydraRecord& record) {
    // The same test search_allzero's paths pass: Path::is_allzero, inside the
    // limit allzero_options sets.
    if (record.paths.empty()) return false;
    const Path& best = record.best_path();
    return best.is_allzero() && best.within_ms_limit(*allzero_options().ms_filter);
}

std::vector<const Path*> best_allzero_paths(const HydraRecord& record) {
    if (best_path_is_allzero(record)) return {&record.best_path()};
    return record.all_allzero_paths();
}

namespace {

template <class Keep>
void keep_qualifying_variants(Path& p, const Keep& keep);

// keep_target_paths' rescue for a dropped path (D45 addendum): its tied
// variants, and theirs under a dropped variant, that pass `keep`, appended
// to `out` in the search's order. Each comes out standalone: a variant
// stores only the activations before its fold and reads the rest from its
// parent (variant_tail), so its whole walk is copied into its own list and
// the link to the parent cleared. Its own tied variants stay with it, kept
// by the same rule; their tails index its walk, which is unchanged.
template <class Keep>
void rescue_variants(Path& dropped, const Keep& keep, std::vector<Path>& out) {
    for (Path& v : dropped.variants) {
        if (!keep(v)) {
            rescue_variants(v, keep, out);
            continue;
        }
        v.activations = v.all_activations();
        v.variant_tail.clear();
        v.var_point.reset();
        keep_qualifying_variants(v, keep);
        out.push_back(std::move(v));
    }
}

// Appends rescued (standalone) paths to `into`, the list that holds
// `parent`'s tied variants, in order, each sharing nothing with `parent`: a
// variant shares its parent's walk from var_point on, and pointing past
// `parent`'s walk shares nothing, so each keeps its whole walk as its own.
// The one place a rescued path is marked "shares nothing".
void adopt_unshared(const Path& parent, std::vector<Path> rescued, std::vector<Path>& into) {
    const int past_walk = static_cast<int>(parent.walk_activations().size());
    for (Path& r : rescued) {
        r.var_point = past_walk;
        into.push_back(std::move(r));
    }
}

// Under a kept path, only the tied variants that pass `keep` stay (D45
// addendum). A kept variant stays as folded, its own variants kept by the
// same rule. A dropped variant's passing variants are rescued and stay
// under `p`, in the search's order, sharing nothing with it.
template <class Keep>
void keep_qualifying_variants(Path& p, const Keep& keep) {
    std::vector<Path> stay;
    for (Path& v : p.variants) {
        if (keep(v)) {
            keep_qualifying_variants(v, keep);
            stay.push_back(std::move(v));
            continue;
        }
        std::vector<Path> rescued;
        rescue_variants(v, keep, rescued);
        adopt_unshared(p, std::move(rescued), stay);
    }
    p.variants = std::move(stay);
}

// keep_target_paths' filter for any test a path must pass: every returned
// path, tied variants included, passes `keep` (D45 and its addendum).
template <class Keep>
std::vector<Path> keep_paths_where(std::vector<Path> paths, const Keep& keep,
                                   std::vector<bool>* promoted) {
    std::vector<Path> kept;
    if (promoted) promoted->clear();
    for (Path& p : paths) {
        if (keep(p)) {
            keep_qualifying_variants(p, keep);
            p.recount_tied_paths();
            kept.push_back(std::move(p));
            if (promoted) promoted->push_back(false);
            continue;
        }
        // A dropped root's qualifying variants become a result of their own:
        // the first leads, the rest are its tied variants, in the search's
        // order, each sharing nothing with the lead (as above).
        std::vector<Path> rescued;
        rescue_variants(p, keep, rescued);
        if (rescued.empty()) continue;
        Path lead = std::move(rescued.front());
        rescued.erase(rescued.begin());
        adopt_unshared(lead, std::move(rescued), lead.variants);
        lead.recount_tied_paths();
        kept.push_back(std::move(lead));
        if (promoted) promoted->push_back(true);
    }
    return kept;
}

// Whether `p`'s activations start with exactly `ticks`, in order: its first
// ticks.size() activations are those, and with `exact` it has no others.
bool took_pinned(const Path& p, const std::vector<int64_t>& ticks, bool exact) {
    const ActivationWalk acts = p.walk_activations();
    if (exact ? acts.size() != ticks.size() : acts.size() < ticks.size()) return false;
    for (size_t i = 0; i < ticks.size(); ++i)
        if (acts[i].timecode.ticks() != ticks[i]) return false;
    return true;
}

// Whether the pinned windows of `p` ended as pinned: on their deactivation
// node, and, when the pin says how, on its squeeze-out or plainly. The
// path's own windows are read once, through pinned_windows.
bool ended_as_pinned(const Path& p, const std::vector<PinnedWindow>& windows) {
    if (windows.empty() || !windows.front().deact_tick) return true;
    std::vector<PinnedWindow> got;
    try {
        got = pinned_windows(p);
    } catch (const std::invalid_argument&) {
        return false;  // a window with no end to compare
    }
    for (size_t i = 0; i < windows.size() && windows[i].deact_tick; ++i) {
        if (i >= got.size() || got[i].deact_tick != windows[i].deact_tick) return false;
        if (windows[i].check_sqout && got[i].squeezed_out != windows[i].squeezed_out)
            return false;
    }
    return true;
}

// The one matcher keep_target_paths and keep_prefix_paths share: `p` took
// the windows' activations (all of its activations with `exact`, its first
// ones without) and ended the pinned windows as pinned.
std::vector<Path> keep_pinned_paths(std::vector<Path> paths,
                                    const std::vector<PinnedWindow>& windows, bool exact,
                                    std::vector<bool>* promoted) {
    // A tick the search never met as an activation opportunity -- not a fill
    // node at all, or one the path was already under Star Power for -- does
    // not empty the frontier: that path just quietly comes back with fewer
    // activations than asked for.
    std::vector<int64_t> ticks;
    for (const PinnedWindow& w : windows) ticks.push_back(w.act_tick);
    return keep_paths_where(
        std::move(paths),
        [&](const Path& p) { return took_pinned(p, ticks, exact) && ended_as_pinned(p, windows); },
        promoted);
}

}  // namespace

std::vector<Path> keep_target_paths(std::vector<Path> paths,
                                    const std::vector<PinnedWindow>& windows,
                                    std::vector<bool>* promoted) {
    return keep_pinned_paths(std::move(paths), windows, true, promoted);
}

std::vector<Path> keep_prefix_paths(std::vector<Path> paths,
                                    const std::vector<PinnedWindow>& windows,
                                    std::vector<bool>* promoted) {
    return keep_pinned_paths(std::move(paths), windows, false, promoted);
}

ScoreGraph search_graph(const Song& song, const SearchSettings& settings) {
    return ScoreGraph(song,
                      std::optional<int>(graph_build_cap(settings.sp_cap, song.sp_phrase_count())),
                      fill_rule_for(settings.legacy_fills), settings.rules,
                      settings.early_fill_window_ms);
}

namespace {

// Pins `windows` on `options`: their act ticks as the activations the search
// must take, and the ends of the windows pinned in full. Both target runs and
// best_finish_options pin windows here.
void pin_windows(EngineOptions& options, const std::vector<PinnedWindow>& windows) {
    std::vector<int64_t> ticks;
    options.target_deact_ticks.clear();
    for (const PinnedWindow& w : windows) {
        ticks.push_back(w.act_tick);
        if (w.deact_tick) options.target_deact_ticks.push_back(*w.deact_tick);
    }
    options.target_act_ticks = ticks;
}

// The one target run both search_target entry points make, over a graph
// already built: activate at exactly the windows' act ticks (sorted, pinned
// ones first, as search_target over windows checks), each pinned window
// ending on its deactivation node. keep_target_paths then keeps what it
// keeps; none left means the windows are not realizable.
std::vector<Path> run_target(const ScoreGraph& graph, const std::vector<PinnedWindow>& windows,
                             std::vector<bool>* promoted) {
    EngineOptions options;
    pin_windows(options, windows);

    // The caller named the path, so nothing may prune it: the widest possible
    // points band keeps every survivor, and no timing filter is applied.
    std::vector<Path> paths;
    try {
        options.depth_mode = DepthMode::Points;
        options.depth_value = kKeepEveryPathBand;
        paths = run_search(graph, options);
    } catch (const std::runtime_error&) {
        // The frontier emptied: these windows are not realizable on this
        // chart. That is the normal failure for a targeted search, not a bug.
        if (promoted) promoted->clear();
        return {};
    }
    return keep_target_paths(std::move(paths), windows, promoted);
}

// The first `k` windows.
std::vector<PinnedWindow> prefix_of(const std::vector<PinnedWindow>& windows, size_t k) {
    return std::vector<PinnedWindow>(windows.begin(), windows.begin() + (std::ptrdiff_t)k);
}

// The longest prefix length `realizes(k)` accepts, below `refused`, a length
// it is known to refuse. Some path realizes no window at all (decline every
// fill), and realizing the first k + 1 windows realizes the first k (decline
// the last one), so the accepted lengths run from 0 up to some k and a binary
// search finds that k. Window k is then the first one no path realizes.
template <class Realizes>
size_t longest_realized_prefix(size_t refused, const Realizes& realizes) {
    size_t realized = 0;
    while (refused - realized > 1) {
        const size_t mid = realized + (refused - realized) / 2;
        if (realizes(mid)) realized = mid;
        else refused = mid;
    }
    return realized;
}

}  // namespace

// Every target search orders and checks its windows here (see pather.h).
void sort_and_check_windows(std::vector<PinnedWindow>& windows) {
    std::sort(windows.begin(), windows.end(),
              [](const PinnedWindow& a, const PinnedWindow& b) { return a.act_tick < b.act_tick; });
    for (size_t i = 0; i < windows.size(); ++i) {
        const PinnedWindow& w = windows[i];
        const std::string at = "target window at tick " + std::to_string(w.act_tick);
        if (i > 0 && windows[i - 1].act_tick == w.act_tick)
            throw std::invalid_argument(at + " is named twice");
        if (i > 0 && w.deact_tick && !windows[i - 1].deact_tick)
            throw std::invalid_argument(at + " pins its end after a window that does not");
        if (w.check_sqout && !w.deact_tick)
            throw std::invalid_argument(at + " checks its squeeze-out but pins no end");
        if (w.deact_tick && *w.deact_tick < w.act_tick)
            throw std::invalid_argument(at + " ends before it activates");
    }
}

namespace {

// search_target over windows already checked, on a graph already built.
// best_finish reads its failure from here, so a window that cannot happen
// is named one way.
TargetResult target_on_graph(const ScoreGraph& graph, const std::vector<PinnedWindow>& windows) {
    TargetResult out;
    out.paths = run_target(graph, windows, &out.promoted);
    out.realized_prefix = windows.size();
    if (!out.paths.empty() || windows.empty()) return out;

    // The whole list failed: find the first window no path realizes.
    const size_t realized = longest_realized_prefix(windows.size(), [&](size_t k) {
        return !run_target(graph, prefix_of(windows, k), nullptr).empty();
    });
    out.realized_prefix = realized;
    const PinnedWindow& broke = windows[realized];
    out.failed_tick = broke.act_tick;

    // Which part of it broke: the activation itself (pinned alone), else the
    // end, else the squeeze-out (the end pinned, how it ended not checked).
    std::vector<PinnedWindow> probe = prefix_of(windows, realized + 1);
    probe.back().deact_tick.reset();
    probe.back().check_sqout = false;
    if (!broke.deact_tick || run_target(graph, probe, nullptr).empty()) {
        out.failed_reason = "activation";
        return out;
    }
    if (!broke.check_sqout) {
        out.failed_reason = "window_end";
        return out;
    }
    probe.back().deact_tick = broke.deact_tick;
    out.failed_reason = run_target(graph, probe, nullptr).empty() ? "window_end" : "sqout";
    return out;
}

}  // namespace

EngineOptions best_finish_options(const SearchSettings& settings,
                                  const std::vector<PinnedWindow>& windows) {
    EngineOptions options = main_search_options(settings);
    pin_windows(options, windows);
    options.free_after = true;
    return options;
}

std::vector<PinnedWindow> activation_pins(std::vector<int64_t> ticks) {
    std::sort(ticks.begin(), ticks.end());
    ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
    std::vector<PinnedWindow> out;
    for (const int64_t t : ticks) out.push_back(PinnedWindow{t});
    return out;
}

TargetResult search_target(const Song& song, const SearchSettings& settings,
                           std::vector<PinnedWindow> windows) {
    return search_target(search_graph(song, settings), std::move(windows));
}

TargetResult search_target(const ScoreGraph& graph, std::vector<PinnedWindow> windows) {
    sort_and_check_windows(windows);
    return target_on_graph(graph, windows);
}

namespace {

// best_finish's search over windows already checked; empty when they cannot
// happen.
std::vector<Path> finish_paths(const ScoreGraph& graph, const SearchSettings& settings,
                               const std::vector<PinnedWindow>& windows,
                               std::vector<bool>* promoted) {
    try {
        return keep_prefix_paths(run_search(graph, best_finish_options(settings, windows)),
                                 windows, promoted);
    } catch (const std::runtime_error&) {
        // With nothing pinned this is the main search, where an empty
        // frontier is a broken state, so it propagates as it does from
        // analyze_chart. With pins it means the windows cannot happen, which
        // is the normal failure, named by best_finish.
        if (windows.empty()) throw;
        if (promoted) promoted->clear();
        return {};
    }
}

}  // namespace

TargetResult best_finish(const ScoreGraph& graph, const SearchSettings& settings,
                         std::vector<PinnedWindow> windows) {
    sort_and_check_windows(windows);
    TargetResult out;
    out.paths = finish_paths(graph, settings, windows, &out.promoted);
    out.realized_prefix = windows.size();
    if (!out.paths.empty()) return out;

    // Why the windows cannot happen is search_target's answer, on this graph.
    const TargetResult target = target_on_graph(graph, windows);
    out.realized_prefix = target.realized_prefix;
    out.failed_tick = target.failed_tick;
    out.failed_reason = target.failed_reason;
    if (!settings.safe_paths) return out;

    // search_target judges no window, and Safe paths judges every one, so
    // best_finish can refuse a window search_target realizes. The first
    // window best_finish refuses comes no later than search_target's (or is
    // the last one, when search_target realizes them all). When it comes
    // earlier, Safe paths refused it: it reads short.
    const size_t refused = std::min(target.realized_prefix + 1, windows.size());
    const size_t realized = longest_realized_prefix(refused, [&](size_t k) {
        return !finish_paths(graph, settings, prefix_of(windows, k), nullptr).empty();
    });
    if (realized < target.realized_prefix) {
        out.realized_prefix = realized;
        out.failed_tick = windows[realized].act_tick;
        out.failed_reason = "short";
    }
    return out;
}

TargetResult best_finish(const Song& song, const SearchSettings& settings,
                         std::vector<PinnedWindow> windows) {
    return best_finish(search_graph(song, settings), settings, std::move(windows));
}

namespace {

// One replay window as a full pin, its squeeze-out on `squeezed_out`.
PinnedWindow full_pin(const ReplayWindow& w, std::optional<int64_t> squeezed_out) {
    PinnedWindow p;
    p.act_tick = w.act_tick;
    p.deact_tick = w.deact_tick;
    p.check_sqout = w.from_record || squeezed_out.has_value();
    p.squeezed_out = squeezed_out;
    return p;
}

}  // namespace

std::vector<PinnedWindow> pinned_windows(const Song& song,
                                         const std::vector<ReplayWindow>& windows) {
    std::vector<PinnedWindow> out;
    for (ReplayWindow w : windows) {
        resolve_window_sqout(song, w);
        out.push_back(full_pin(w, w.sqout_tick));
    }
    return out;
}

std::vector<PinnedWindow> pinned_windows(const Path& path) {
    const std::vector<ReplayWindow> windows = windows_for_path(path);
    const size_t acts = path.walk_activations().size();
    if (windows.size() != acts)
        throw std::invalid_argument("only " + std::to_string(windows.size()) + " of " +
                                    std::to_string(acts) +
                                    " activations have a deactivation node to pin");
    // A stored window names its squeeze-out by its chord (windows_for_path).
    std::vector<PinnedWindow> out;
    for (const ReplayWindow& w : windows) out.push_back(full_pin(w, w.sqout_tick));
    return out;
}

std::string full_pin_mismatch(const Song& song, const SearchSettings& settings,
                              const Path& path) {
    const std::vector<PinnedWindow> pins = pinned_windows(path);
    const TargetResult t = search_target(song, settings, pins);
    if (t.paths.empty())
        return "no path came back: the window at tick " +
               std::to_string(t.failed_tick.value_or(-1)) + " broke (" + t.failed_reason + ")";
    if (t.paths.size() != 1) return std::to_string(t.paths.size()) + " paths came back, not one";
    const Path& got = t.paths.front();
    if (!got.variants.empty())
        return "it came back with " + std::to_string(got.variants.size()) + " tied variant(s)";

    std::string diffs;
    const auto differ = [&diffs](const std::string& what, const std::string& got_s,
                                 const std::string& want_s) {
        diffs += (diffs.empty() ? "" : ", ") + what + " " + got_s + " vs " + want_s;
    };
    if (got.pathstring() != path.pathstring())
        differ("path", "'" + got.pathstring() + "'", "'" + path.pathstring() + "'");
    if (got.totalscore() != path.totalscore())
        differ("total", std::to_string(got.totalscore()), std::to_string(path.totalscore()));
    // The activations and ends already match: keep_target_paths kept only such
    // paths.
    const ActivationWalk mine = path.walk_activations();
    const ActivationWalk theirs = got.walk_activations();
    for (size_t i = 0; i < mine.size() && i < theirs.size(); ++i) {
        const std::string at = "window " + std::to_string(pins[i].act_tick) + " ";
        if (theirs[i].sp_meter() != mine[i].sp_meter())
            differ(at + "SP meter", std::to_string(theirs[i].sp_meter()),
                   std::to_string(mine[i].sp_meter()));
        if (theirs[i].skips() != mine[i].skips())
            differ(at + "skips", std::to_string(theirs[i].skips()),
                   std::to_string(mine[i].skips()));
    }
    return diffs;
}

int graph_build_cap(int sp_cap, int sp_phrase_count) {
    return std::max(max_sp_bars(sp_cap, sp_phrase_count), 1);
}

HydraRecord analyze_chart(const Song& song, const SearchSettings& settings,
                          const std::function<void(float)>& on_progress) {
    // Callers check for notes first (require_notes in parse/song.h), because only
    // they know the difficulty and drum mode the user's sentence names. Reaching
    // here with an empty song is a caller bug, not a chart problem.
    if (song.is_empty())
        throw std::logic_error("analyze_chart was given a song with no notes; "
                               "check it with require_notes first");

    // One pass at the chosen ceiling, Clone Hero's 4 bars included. The graph
    // is only built as tall as the song has phrases to bank -- no run can
    // exceed that -- so a huge cap on a short song stays cheap, and a 4-bar
    // graph built lower stores the same bytes (test "a 4-bar graph built at
    // the song's phrase count stores the same paths").
    const ScoreGraph graph = search_graph(song, settings);
    const bool split = static_cast<bool>(on_progress);
    HydraRecord record =
        read(graph, settings,
             split ? scaled_progress(on_progress, 0.0f, kMainProgressShare) : on_progress);
    // The record reports the cap the user chose, not the height it was built at.
    record.sp_cap = settings.sp_cap;
    // The all-0 pass reuses the same graph instead of paying for a second build.
    attach_allzero(graph, record,
                   split ? scaled_progress(on_progress, kMainProgressShare, 1.0f) : on_progress);
    record.rules_fingerprint = settings.rules.fingerprint();
    record.legacy_fills = settings.legacy_fills;
    record.early_fill_window_ms = settings.early_fill_window_ms;
    // The speed the chart's times were read at, from the song itself: the
    // search settings carry no speed, and the song is what was searched.
    record.speed_percent = song.speed_percent();
    // The game the song was read under, from the song itself, as the speed is.
    record.game_rules = song.game_rules;
    return record;
}

}  // namespace hydra
