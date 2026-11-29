// The method watch, ported from tools/ch_mcp/method_watch.py (removed; git show b205e16ed:tools/ch_mcp/method_watch.py): hook the menu
// and song-start methods tools/ch_mcp/start_candidates.json names, log every
// call, and show which call came just before each scene load.
//
// Who owns what: start_candidates.json owns which classes and methods are
// watched; menuhooks.ts finds them on the live classes and reads each call's
// arguments; this file turns the candidate file into the agent's settings and
// the calls into reply lines. It also owns which code addresses an "all"
// class leaves unhooked (shared_rvas), because it has the dump's facts for
// every class and the live agent sees only the classes it watches. The build
// is the attach's (read_tools.h's attach_facts), so the watch refuses until
// something is attached.
//
// The tools ch_method_watch_start and ch_method_watch_stop are registered in
// method_watch.cpp; the run goes through trace_tools.h's TraceRun, whose
// RunStop ends it early.

#pragma once

#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "facts.h"
#include "json.hpp"

namespace ch_host::method_watch {

// The candidate file is missing, unreadable or not the shape this file and
// menuhooks.ts read. The message is the line to show.
class CandidatesError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The candidate file, checked for that shape. Throws CandidatesError naming
// what is wrong.
nlohmann::json load_candidates(const std::string& path);

// The code addresses that methods of more than one class run at, by the
// classes' TypeDefIndex. The compiler folds identical bodies into one, so a
// hook on such an address fires for every class that shares it and buries the
// watched class's own calls. A method with no body or no address counts for
// none.
std::set<std::int64_t> shared_rvas(const std::vector<ch_facts::Class>& classes);

// The class list menuhooks.ts gets in its start message: every class in the
// candidate file, or only those `only` names, each with the addresses it
// skips. Throws CandidatesError on a name the file does not hold, or an "all"
// class the facts do not hold exactly once.
nlohmann::json watch_settings(const nlohmann::json& candidates, const std::vector<ch_facts::Class>& classes,
                              const std::optional<std::vector<std::string>>& only);

// The classes the candidate file marks as scene loaders.
std::set<std::string> scene_load_classes(const nlohmann::json& candidates);

// The agent's hook summary as reply lines.
std::vector<std::string> start_lines(const nlohmann::json& summary);
// Every call in order, with its wall time since the first call.
std::vector<std::string> call_lines(const std::vector<nlohmann::json>& calls);
// For each scene-load call, its scene argument and the last call before it
// that was not itself a scene load (one load can call another).
std::vector<std::string> scene_load_lines(const std::vector<nlohmann::json>& calls,
                                          const std::set<std::string>& scene_classes);

}  // namespace ch_host::method_watch
