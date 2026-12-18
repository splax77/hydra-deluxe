// Path search over a ScoreGraph: a breadth-first sweep along the two tracks,
// grouping and reducing tied paths each iteration, emitting finished paths
// best-score-first with their variants prepared.

#ifndef HYDRA_SEARCH_ENGINE_H
#define HYDRA_SEARCH_ENGINE_H

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "core/model.h"
#include "search/graph.h"

namespace hydra {

// How the search decides which losing paths to keep: Scores keeps the top
// depth_value + 1 distinct scores, Points everything within depth_value points.
enum class DepthMode { Scores, Points };

// One window a target search pins (search/pather.h).
struct PinnedWindow;

// Everything one run_search call can be asked to do, in one value, so no two
// flags can be swapped at a call site. The defaults are a plain best-path
// search: score depth 0, no timing limit, no constraints.
struct EngineOptions {
    EngineOptions() = default;
    // A search at the given depth, everything else at its default.
    EngineOptions(DepthMode mode, int value) : depth_mode(mode), depth_value(value) {}

    // Which losing paths to keep (see DepthMode) and how many.
    DepthMode depth_mode = DepthMode::Scores;
    int depth_value = 0;
    // The ms limit; nullopt is off.
    std::optional<double> ms_filter;
    // Only paths whose activations all fit the all-0 rule
    // (allzero_activation, core/model.h): the "all-0" path a player hits by
    // activating at every first opportunity, an early fill they may never see
    // aside (E1). It removes almost all activation branching, so such a
    // search is far cheaper.
    bool no_skips = false;
    // Whether ms_filter is a requirement (the private field below says what
    // that means). The all-0 pass (allzero_options) is its one writer.
    bool hard_ms_filter() const { return hard_ms_filter_; }
    // The user's "Safe paths" option: drop outright every path that holds a
    // squeeze or early fill whose Dynamic Hit Window row reads short, the top
    // path too. It judges every activation, a pinned one too
    // (target_act_ticks), so a pinned window that reads short empties the
    // frontier. Which rows show and when one reads short are
    // core/note_window.h's (squeeze_window_ends, early_fill_row). It is its
    // own switch: it reads neither ms_filter nor hard_ms_filter, and they do
    // not read it. Off, the search does no part of this work.
    bool safe_paths = false;
    // The activation ticks the search is pinned to (the private field below
    // says what they do); pin_windows is their one writer.
    const std::optional<std::vector<int64_t>>& target_act_ticks() const {
        return target_act_ticks_;
    }
    // With target_act_ticks: follow the pins only up to the last pinned
    // activation, and let every later fill branch as a plain search does, so
    // the search finds the best path that starts with the pinned windows.
    // With no tick pinned the search is the plain one. The engine's fill rule
    // (Engine::run) is where this is read.
    bool free_after = false;
    // With target_act_ticks: the deactivation node (Activation::deact_tick)
    // each of the first target_deact_ticks.size() windows must end on, in the
    // same order; later windows are pinned by activation only. It answers
    // every squeeze choice in a pinned window, so that window keeps one path
    // (search_target over PinnedWindow, search/pather.h).
    std::vector<int64_t> target_deact_ticks;

private:
    // Make ms_filter a requirement. By default an over-limit path still
    // survives while nothing outscores it, so the best path can need more
    // timing than the limit allows; with this set it is dropped outright.
    bool hard_ms_filter_ = false;
    // When set, the node ticks the search must activate at, ascending, and
    // nowhere else. It replaces no_skips's rule for the same branch point, so
    // the search returns exactly one path (the caller's) with all its squeeze
    // variants, priced the engine's own way. An unrealizable set (an
    // activation with SP under kSpActivationBars, a fill the engine cannot
    // spawn in time, a tick that is not a fill node) empties the frontier,
    // which surfaces as the usual std::runtime_error. A pinned activation is
    // never judged by ms_filter: the caller chose it, so the limit judges
    // only the activations the search chooses itself. safe_paths judges it.
    std::optional<std::vector<int64_t>> target_act_ticks_;

    // The one writer of each private field (both in search/pather.cpp), and
    // the door tests use (tests/doors/engine_options_door.h).
    friend EngineOptions allzero_options();
    friend void pin_windows(EngineOptions& options, const std::vector<PinnedWindow>& windows);
    friend struct EngineOptionsTestDoor;
};

// Pins `windows` on `options`: their act ticks as the activations the search
// must take, and the ends of the windows pinned in full. Defined in
// search/pather.cpp; every caller that pins windows on a search goes here.
void pin_windows(EngineOptions& options, const std::vector<PinnedWindow>& windows);

// Run the BFS over the graph and return finished, best-score-first,
// variant-prepared Paths.
// Throws std::runtime_error if the search reaches a broken state.
// on_progress, if set, receives a monotonic 0..1 fraction as the BFS frontier
// sweeps the chart, so the UI can show a real progress bar.
std::vector<Path> run_search(const ScoreGraph& graph, const EngineOptions& options,
                             const std::function<void(float)>& on_progress = {});

}  // namespace hydra

#endif  // HYDRA_SEARCH_ENGINE_H
