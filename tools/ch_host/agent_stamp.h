// The build stamp of a compiled Frida agent, and the refusal of a stale or
// missing agent before any attach. The agent build scripts in
// tools/ch_mcp/agent/package.json write the stamp through `ch_host
// write-stamp` (main.cpp), which calls write_stamp.
//
// Why: a built agent (`tools/ch_mcp/agent/<name>.js`) is untracked and built
// by hand, so a run could load a `.js` older than the `.ts` it came from and
// nothing would say so (D318 item 1, "Refuse stale"). The stamp beside the
// agent holds the hash of the `.js`, of each local source the bundle's own
// source map names, and of each build input file. A loader calls
// check_agent and refuses the agent when it returns a line.
//
// Which files the stamp covers is sources_of: the compiler's own list, read
// from the bundle's source map, never a second copy of the import rules.

#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

namespace ch_host {

// A bundle or stamp this file cannot read; the message says which file and
// what is wrong.
class StampError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The stamp file beside a built agent: `kit.js` -> `kit.stamp.json`.
std::string stamp_path(const std::string& js_path);

// The npm command that builds `js_path`: the script in the package.json
// beside it whose `frida-compile -o` names that file. Throws StampError.
std::string build_command(const std::string& js_path);

// The script asset of a built agent: the code Frida runs. Throws StampError.
std::string bundle_module(const std::string& js_path);

// The local sources the bundle's source map names, as written there
// (relative to the agent folder), node_modules left out. Throws StampError.
std::vector<std::string> sources_of(const std::string& js_path);

// The stamp for a just-built agent. Throws StampError.
nlohmann::json make_stamp(const std::string& js_path);

// Writes the stamp beside `js_path` and returns its path. Throws StampError.
std::string write_stamp(const std::string& js_path);

// The stamp beside `js_path`, as written. Throws StampError.
nlohmann::json read_stamp(const std::string& js_path);

// nullopt when the built agent matches its sources; otherwise the refusal
// line, naming the file and the command that rebuilds it.
std::optional<std::string> check_agent(const std::string& js_path);

// One hash for a whole stamp, for the run's record.
std::string stamp_digest(const nlohmann::json& stamp);

// The run's record of what it ran: one entry per loaded agent (its stamp and
// that stamp's digest, or why it has none, and whether it is fresh) and the
// schedule's `hydra_replay_build`, or a line saying the schedule has none.
nlohmann::json builds_record(const std::vector<std::string>& agent_paths,
                             const nlohmann::json& schedule);

}  // namespace ch_host
