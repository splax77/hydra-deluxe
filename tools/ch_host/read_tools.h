// The one place other tool files reach what ch_attach set up: the attached
// state agent, the game build it read, that build's facts table and the
// engine address once the capped engine search found it.
//
// read_tools.cpp owns ch_attach, ch_detach, ch_state and ch_snapshot, ported
// from tools/ch_mcp/frida_tools.py (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py); menu_tools.cpp owns ch_menu and
// ch_open_song, and reads the state agent through state_read() below. The
// Star Power tools read the build and the engine through attach_facts() and
// find_engine_once().
//
// The state is one per host process and every function here locks it, so
// any tool thread may call them. The caps are the caller's, read by name from
// run_limits.json.

#pragma once

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"
#include "waits.h"

namespace ch_host {

// No fresh read came back: nothing is attached, the session dropped, the cap
// passed or the agent sent an error. The text is the tool's whole reply for
// it, the way the Python's StateUnread carried it.
class StateUnread : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// What one ch_attach read about the game, kept until the next attach.
struct AttachFacts {
    std::string version;      // the game's version string, from its version.json
    std::string build;        // the build number of that version (ch_facts' build_number)
    std::string facts_table;  // docs/clone-hero/code/facts-<build>.tsv, the path read
    std::optional<std::uint64_t> engine;  // the live engine object, once found
};

// ch_attach whole, its reply as the tool gives it. ch_run_chart's attach part
// calls it and then asks state_attached() whether it attached.
std::string attach();

// The built state agent ch_attach loads, for a run's builds record.
std::string state_agent_path();

// The words every tool that needs ch_attach first replies with when nothing
// is attached.
inline constexpr const char* kNotAttached = "not attached; call ch_attach first";

// Whether the state agent is attached and its session is alive.
bool state_attached();

// The facts the last ch_attach read, or nullopt before any attach read them.
std::optional<AttachFacts> attach_facts();

// The facts table for `build`: docs/clone-hero/code/facts-<build>.tsv under
// the repo root. Throws std::runtime_error naming the path when it is not on
// disk, because then no facts describe the build.
std::string facts_table_for(const std::string& build);

// One fresh read from the state agent, as the raw JSON state.ts sent (menu
// block included). Throws StateUnread with the reply text when none came back.
nlohmann::json state_read(const Cap& cap);

// The live engine's address: the one attach_facts() holds, or the capped
// engine search (GameMemory::find_engine) run once and kept. Throws
// GameMemoryError (game_memory.h) when the search finds none within `cap` or
// no ch_attach read a build. A song restart makes a new engine object, so a
// caller that may span a restart uses find_engine_fresh.
std::uint64_t find_engine_once(const Cap& cap);

// The capped engine search run now, its address kept for find_engine_once.
// ch_snapshot searches this way every time, as the Python did. `normal_only`
// searches the normal-mode window pattern alone, as the Python's plays did
// (play_chart.find_normal_engine); otherwise every pattern is searched
// (sp_watch.find_engine_live). Either way the build-drift check runs first
// (GameMemory::find_engine).
std::uint64_t find_engine_fresh(const Cap& cap, bool normal_only = false);

// The one word (or short phrase) for the game's state, from a state.ts reply
// (`snapshot`, or null when nothing is attached); `running` is false when the
// last attach found no game process. The agent never names a state: this is
// the one home of these words (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) state_words).
std::string state_words(const nlohmann::json* snapshot, bool running);

// A value as the read tools print it: a text as it is, anything else as
// Python's json.dumps(value, ensure_ascii=False) wrote it, so a reply reads
// as the Python tool's did (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) _value_text).
std::string value_text(const nlohmann::json& value);

// Every GameManager field a state read holds, in its order, as `name: value`.
// The menu block is left out: ch_menu prints it.
std::vector<std::string> field_lines(const nlohmann::json& snapshot);

}  // namespace ch_host
