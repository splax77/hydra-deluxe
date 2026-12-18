// The test door to a graph's constructor. search_graph is the one builder in
// source, and it builds from a SearchSettings. A test that builds a graph at
// a cap, fill rule, rule set or early-fill window of its own builds it here.
#ifndef HYDRA_TESTS_DOORS_SCORE_GRAPH_DOOR_H
#define HYDRA_TESTS_DOORS_SCORE_GRAPH_DOOR_H

#include <utility>

#include "core/song.h"
#include "search/graph.h"

namespace hydra {

// The one friend of ScoreGraph outside search/pather.cpp.
struct ScoreGraphTestDoor {
    // Builds the graph the constructor builds from these arguments. They go
    // to the constructor unchanged, so its parameter list and defaults are
    // the only ones.
    template <typename... Args>
    static ScoreGraph build(const Song& song, Args&&... args) {
        return ScoreGraph(song, std::forward<Args>(args)...);
    }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_SCORE_GRAPH_DOOR_H
