// Analysis orchestration: one run at the chosen SP cap. Discovery and the
// batch thread pool live in app/analysis; this is only what produces a
// record for one chart.

#ifndef HYDRA_SEARCH_PATHER_H
#define HYDRA_SEARCH_PATHER_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/model.h"
#include "core/replay.h"
#include "core/rules.h"
#include "core/song.h"
#include "search/engine.h"
#include "search/graph.h"

namespace hydra {

// The depth the search and the app start from: how many scores (or points)
// below the best a path may sit and still be kept. app::Settings reads it too.
constexpr int kDefaultDepthValue = 4;

// Everything the search needs to know about one run. Mirrors the user's
// settings, but holds only what reaches the search (the chart-mode flags
// are parse-time and live on app::AnalysisSettings).
struct SearchSettings {
    DepthMode depth_mode = DepthMode::Scores;
    int depth_value = kDefaultDepthValue;
    std::optional<double> ms_filter;
    // The user's "Safe paths" option (EngineOptions::safe_paths). The main
    // search and best_finish read it; the all-0 pass and search_target never
    // do.
    bool safe_paths = false;
    // The SP meter ceiling in bars (4 = Clone Hero's rule).
    int sp_cap = kCloneHeroSpCap;
    // Which game version's fill deadline the search scores by. The same flag,
    // under the same name, as Settings::legacy_fills and
    // store::Lens::legacy_fills (docs/adr/0010); fill_rule_for in
    // search/graph.h reads it as a FillDeadlineRule.
    bool legacy_fills = false;
    // The early-fill window, in ms, on both sides of a fill's deadline (the
    // early-fill rule in core/model.h). search_graph puts it on the graph,
    // which carries it to every engine run.
    double early_fill_window_ms = kDefaultEarlyFillWindowMs;
    // The user's rule choices (hydra_rules.ini). Defaults are today's rules.
    core::Rules rules = core::default_rules();
};

// A points band wide enough to keep every path: a real chart scores a few
// million at most. The band is compared as `score + depth_value < best` in
// int64 arithmetic, so it cannot overflow. search_target uses it, and so do
// the tests that ask the engine to keep everything (audit R7.29).
constexpr int kKeepEveryPathBand = 1'000'000'000;

// How tall to build the search graph: the SP cap, but never more levels than
// the song has phrases to bank, and never fewer than one.
int graph_build_cap(int sp_cap, int sp_phrase_count);

// The best all-0 path over an already-built graph: the highest-scoring path
// that is all-0 (Path::is_allzero) and inside the 0 ms limit allzero_options
// sets, with its tied variations as variants. Empty when the chart offers no
// such path. This is a second, constrained search because the main search
// keeps paths by score band and drops the all-0 path when it scores below the
// band. It has no activation branching, so it is far cheaper than the main
// search.
std::vector<Path> search_allzero(const ScoreGraph& graph,
                                 const std::function<void(float)>& on_progress = {});

// The engine options search_allzero runs with: no skips and a hard 0 ms
// limit that ignores the user's Path limit, every other knob at
// EngineOptions' default (score depth 0: the top score and its ties).
EngineOptions allzero_options();

// Whether the record's best path is already the chart's best all-0 path: it
// passes the test search_allzero's paths pass (Path::is_allzero, inside the
// limit allzero_options sets). analyze_chart then skips the all-0 pass and
// leaves allzero_paths empty. False for a record with no paths.
bool best_path_is_allzero(const HydraRecord& record);

// The chart's best all-0 path first, then the rest the all-0 pass kept, in
// HydraRecord::all_allzero_paths order. When best_path_is_allzero, the best
// path alone: its own variants belong to the main search and are listed in
// all_paths(). Empty when the chart has no all-0 path. The one reader of
// that answer; the Paths tab asks it.
std::vector<const Path*> best_allzero_paths(const HydraRecord& record);

// One activation a target names. With only `act_tick` it pins the
// activation alone: every squeeze variant of the window comes back. With
// `deact_tick` too it pins the whole window: the engine keeps only the path
// whose deactivation node is that node (Activation::deact_tick,
// EngineOptions::target_deact_ticks), so every squeeze choice is answered
// and the search walks the graph once.
struct PinnedWindow {
    int64_t act_tick = 0;
    std::optional<int64_t> deact_tick;
    // Whether the pin says how the window ended. When set, the returned
    // window's squeezed-out chord (Activation::sqout_tick) must be on
    // `squeezed_out`, and none when that is empty (a plain end). The engine
    // picks the chord itself; this only checks its answer afterwards.
    bool check_sqout = false;
    std::optional<int64_t> squeezed_out;
};

// Replay windows as full pins. A window says how it ended when it came off a
// record or names its squeeze-out (ReplayWindow::from_record, ::sqout_tick,
// or a typed ::sqout_offset_ms, matched to its chord by resolve_window_sqout,
// which throws when it refuses); a typed window with none of them leaves the
// squeeze-out to the engine.
std::vector<PinnedWindow> pinned_windows(const Song& song,
                                         const std::vector<ReplayWindow>& windows);

// A stored path as a full pin: its windows (windows_for_path) as above.
// Throws std::invalid_argument when an activation yields no window (a
// hand-built one, with no SP-end history).
std::vector<PinnedWindow> pinned_windows(const Path& path);

// An activation tick list as activation-only pins: sorted, each tick once.
// hydra_replay target --ticks reads it.
std::vector<PinnedWindow> activation_pins(std::vector<int64_t> ticks);

// What a target search found. When `paths` is empty, `realized_prefix`
// counts the leading windows some path does realize, `failed_tick` is the
// activation tick of the first window none does, and `failed_reason` says
// which part of that window broke: "activation" (the engine cannot activate
// there), "window_end" (it activates, but its Star Power cannot end on the
// pinned node), "sqout" (it ends there, on a different squeeze-out) or, from
// best_finish with Safe paths on only, "short" (search_target realizes it,
// but it reads short, so Safe paths refuses it). When paths come back,
// `realized_prefix` is the window count.
struct TargetResult {
    std::vector<Path> paths;
    // One entry per path, as keep_target_paths fills its `promoted`.
    std::vector<bool> promoted;
    size_t realized_prefix = 0;
    std::optional<int64_t> failed_tick;
    std::string failed_reason;
};

// Sorts `windows` by act tick and refuses a list a target cannot pin
// (std::invalid_argument, the texts search_target below names). The one place
// that says what a window list must look like: search_target, best_finish and
// the Path Builder's ladder (app/path_costs.h) all call it.
void sort_and_check_windows(std::vector<PinnedWindow>& windows);

// search_target for windows, any of them pinned in full. The windows are
// taken in act_tick order, and the pinned ones must come first: a window with
// a deact_tick never follows one without. No two may share an act tick, a
// squeeze-out check needs a deact_tick, and no deact_tick may come before its
// act_tick (std::invalid_argument for each). The graph is built once. When no
// path realizes the windows, the failing one is found by a binary search over
// the prefix length on that graph (realizing k + 1 windows realizes the first
// k), then named by at most two more runs.
//
// It is the engine's own pricing of one specific path: activate at exactly
// the windows' act ticks (node ticks of the activation fills) and at no
// other fill. Every squeeze variant of that path comes back, best score
// first, with deact_tick / sp_meter / skips / sqinouts stamped by the engine
// exactly as a normal search would stamp them. Every returned path, tied
// variants included, has exactly the named activations; the rest are
// dropped (keep_target_paths, decision D45 and its addendum). `paths` is
// empty when no path realizes the set (an activation under
// kSpActivationBars, a fill it cannot spawn in time, a tick that is not a
// fill node). The graph is built at graph_build_cap, as the main search
// builds it. settings.depth_* and ms_filter are ignored: the search keeps
// everything and applies no timing filter, because the caller asked for
// this path, not the best one.
TargetResult search_target(const Song& song, const SearchSettings& settings,
                           std::vector<PinnedWindow> windows);

// The same on a graph already built (search_graph below), for a caller that
// runs many searches on one chart. The settings only shape the graph, so none
// are taken.
TargetResult search_target(const ScoreGraph& graph, std::vector<PinnedWindow> windows);

// Whether `path`, handed back to search_target as a full pin, comes back
// alone and the same. The search already keeps only paths with the pinned
// activations and ends (keep_target_paths); this checks the rest: one path,
// no tied variant, the same path string and total, and each window's SP
// meter and skips. "" when it does, else what differed. hydra_replay
// selfcheck and the corpus test both ask it.
std::string full_pin_mismatch(const Song& song, const SearchSettings& settings,
                              const Path& path);

// search_target's filter over the engine's paths (D45 and its addendum):
// keeps only the paths, tied variants included, whose activations are
// exactly the windows' act ticks (ascending, no repeats) and whose pinned
// windows ended as pinned (PinnedWindow). A kept path's tied variant that
// missed one is dropped; its own qualifying variants are rebuilt standalone
// and stay tied under the kept path, sharing nothing with it. When a root is
// dropped, its qualifying variants are rebuilt standalone: the first leads
// and the rest are its tied variants, in the engine's order. `promoted`,
// when given, gets one entry per returned path: true when that path is such
// a rebuilt variant. The search folded it, so it is not an unfolded root.
// keep_prefix_paths below shares its matcher.
std::vector<Path> keep_target_paths(std::vector<Path> paths,
                                    const std::vector<PinnedWindow>& windows,
                                    std::vector<bool>* promoted = nullptr);

// keep_target_paths for a search that runs free after its pins
// (EngineOptions::free_after): the same filter, rescue and `promoted`, but a
// path's activations need only start with the windows' act ticks, so it may
// activate again after the last window. A path that activates before or
// between the windows is still dropped.
std::vector<Path> keep_prefix_paths(std::vector<Path> paths,
                                    const std::vector<PinnedWindow>& windows,
                                    std::vector<bool>* promoted = nullptr);

// The one graph a set of settings searches: analyze_chart, both target
// searches and best_finish build it here, so a target search runs on the
// graph the main search ran on (decision D45). graph_build_cap says how tall
// it is. A caller that runs many searches on one chart builds it once.
ScoreGraph search_graph(const Song& song, const SearchSettings& settings);

// The options a best-finish run uses: the main search's depth, soft Path
// limit and Safe paths (the ones analyze_chart reads), following `windows`
// (their act ticks, and the ends of those pinned in full) and running free after the last one
// (EngineOptions::free_after). The one place that says so; best_finish runs
// them, and a test of the engine's free_after reads them here too.
EngineOptions best_finish_options(const SearchSettings& settings,
                                  const std::vector<PinnedWindow>& windows);

// The best path that starts with `windows` (keep_prefix_paths) and runs free
// after the last one (EngineOptions::free_after), searched with
// best_finish_options. The Path limit does not judge a pinned window
// (EngineOptions::target_act_ticks), so a pinned window that needs tighter
// timing than the limit is still priced. Safe paths judges every activation,
// pinned or not, so with it on a pinned window that reads short is refused.
// The result never outscores the main search's best: that is the optimal
// path whatever the limit says (the best safe path with Safe paths on), and a
// pinned search only chooses among paths the free one could, so pinning more
// windows never raises the total. The windows are checked and sorted as
// search_target checks them, with the same exceptions. With no window it
// returns the main search's paths (analyze_chart's). When nothing comes back,
// realized_prefix, failed_tick and failed_reason are search_target's answer
// for the same windows on the same graph, unless Safe paths refuses an
// earlier window that search_target realizes: then that window is the failed
// one, and failed_reason is "short". paths.front() is the best finish.
TargetResult best_finish(const ScoreGraph& graph, const SearchSettings& settings,
                         std::vector<PinnedWindow> windows);

// The same, on the graph search_graph builds for `song`.
TargetResult best_finish(const Song& song, const SearchSettings& settings,
                         std::vector<PinnedWindow> windows);

// Full analysis for one chart: one pass at settings.sp_cap bars (4 is Clone
// Hero's rule; any other number is a what-if). Throws std::logic_error when
// the song has no notes, because that is a caller bug: callers check first
// with require_notes (parse/song.h), which throws the sentence the user sees.
HydraRecord analyze_chart(const Song& song, const SearchSettings& settings,
                          const std::function<void(float)>& on_progress = {});

}  // namespace hydra

#endif  // HYDRA_SEARCH_PATHER_H
