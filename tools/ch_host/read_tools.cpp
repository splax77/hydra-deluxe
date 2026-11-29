// ch_attach, ch_detach, ch_state and ch_snapshot, ported from
// tools/ch_mcp/frida_tools.py (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py), and the shared state read_tools.h gives the
// other tool files.
//
// ch_attach reads the game's version from its version.json, the build number
// through ch_facts (the one home of that rule), and refuses a build with no
// facts table, as the Python's build_facts did. Every cap is read by name
// from run_limits.json.

#include "read_tools.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#include "facts.h"
#include "game_memory.h"
#include "core/winstr.h"
#include "play_message.h"
#include "run_state.h"
#include "session.h"
#include "text.h"
#include "tools.h"

namespace ch_host {

using nlohmann::json;

namespace {

// The block of a state read agent/menu.ts sends; ch_menu prints it, so the
// field lines leave it out (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) MENU_BLOCK).
constexpr const char* kMenuBlock = "menu";
// The compiled state agent, in the agent folder (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) STATE_AGENT_FILE).
constexpr const char* kStateAgentFile = "state.js";
// The game's own version file, under the game folder (build_facts.py's (removed; git show b205e16ed:tools/ch_mcp/build_facts.py) _VERSION_REL).
constexpr const char* kVersionRel = "Clone Hero_Data/version.json";
// The bit of the engine's flags word that SC-16 in docs/clone-hero/06-scoring.md
// asks about (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) DYNAMICS_STOP_BIT).
constexpr std::uint32_t kDynamicsStopBit = 0x10;
// The dynamic word play_message's pad_axis takes for a ghost (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) DYNAMIC_GHOST).
constexpr const char* kDynamicGhost = "ghost";

// The word state_words gives a song whose clock is moving.
const char* const kPlaying = "playing";

std::mutex state_lock;
std::unique_ptr<LiveSession> agent;
bool not_running = false;              // what the last attach found
std::optional<AttachFacts> facts;
int log_count = 0;
std::vector<std::string> said;         // lines the live agent said outside a reply

std::string join_lines(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;
    return text;
}

// `lines`, then anything the live agent said meanwhile (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) _reply).
std::string reply_text(std::vector<std::string> lines) {
    lines.insert(lines.end(), said.begin(), said.end());
    said.clear();
    return join_lines(lines);
}

std::string cap_note(const SessionError& e, const Cap& c) {
    return e.reason() == EndReason::cap ? " (" + c.name + ")" : "";
}

std::string hex(std::uint64_t value) {
    std::ostringstream text;
    text << "0x" << std::hex << value;
    return text.str();
}

bool alive_locked() { return agent && agent->alive(); }

// The game's version as its version.json writes it (build_facts.current_build).
std::string current_version() {
    const std::filesystem::path game_dir = std::filesystem::u8path(run_state::kGameExe).parent_path();
    const std::string path = (game_dir / std::filesystem::u8path(kVersionRel)).u8string();
    json data;
    try {
        std::ifstream in(hydra::os_path(path), std::ios::binary);
        if (!in) throw std::runtime_error("the file could not be opened");
        data = json::parse(in);
    } catch (const std::exception& e) {
        throw std::runtime_error("cannot read the game's version from " + path + ": " + e.what());
    }
    if (!data.is_object() || !data.contains("version")) {
        throw std::runtime_error("cannot read the game's version from " + path + ": it has no version key");
    }
    if (!data["version"].is_string()) {
        throw std::runtime_error(path + " holds a version that is not text: " + data["version"].dump());
    }
    return data["version"].get<std::string>();
}

// One state read, or nullopt with the reason in `lines` (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) _read).
std::optional<json> read_locked(std::vector<std::string>& lines) {
    if (!alive_locked()) {
        std::string why;
        if (agent) {
            why = " (" + agent->gone_reason().value_or("gone") + ")";
        } else if (not_running) {
            why = " (found by the last ch_attach)";
        }
        lines.push_back("state: " + state_words(nullptr, !not_running) + why + "; " + kNotAttached);
        return std::nullopt;
    }
    const Cap c = cap("READ_CAP_S");
    try {
        return agent->read(c);
    } catch (const ReadFailed& e) {
        lines.push_back(std::string("read failed: ") + e.what() + cap_note(e, c));
        if (!agent->alive()) lines.push_back("state: " + state_words(nullptr, true));
        return std::nullopt;
    }
}

// The engine's flags word and dynamics threshold as lines, then the ghost
// value pad_axis gives for that threshold (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) engine_lines).
std::vector<std::string> engine_lines(std::uint32_t flags, std::uint32_t threshold, std::uint64_t threshold_offset) {
    std::vector<std::string> lines = {
        "flags word: " + hex(flags) + " (OFF_FLAGS)",
        "bit " + hex(kDynamicsStopBit) + ": " + ((flags & kDynamicsStopBit) ? "set" : "clear"),
        "dynamics threshold: " + std::to_string(threshold) + " (OFF_DYN_THRESHOLD, +" + hex(threshold_offset) + ")"};
    try {
        const double axis = pad_axis(read_json(kit_facts_path()), kDynamicGhost, static_cast<int>(threshold));
        lines.push_back("ghost axis value: " + ch_facts::py_float_repr(axis) + " (play_message's pad_axis)");
    } catch (const std::exception& e) {
        lines.push_back(std::string("ghost axis value: none is possible (") + e.what() + ")");
    }
    return lines;
}

// engine_lines from a fresh read of the engine, or one line saying why there
// was none (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) _engine_read_lines). The search waits for a
// moving clock, so a song that is not playing is never searched.
std::vector<std::string> engine_read_lines(const json& snapshot) {
    const std::string word = state_words(&snapshot, true);
    if (word != kPlaying) {
        return {"engine fields: not read (state: " + word + "; the engine search needs a playing song)"};
    }
    try {
        const std::optional<AttachFacts> f = attach_facts();
        if (!f) throw GameMemoryError("no build read yet; call ch_attach first");
        GameMemory memory(run_state::kProcessName, FieldOffsets::load(f->facts_table, f->build));
        memory.use_engine(find_engine_fresh(cap("ENGINE_SEARCH_CAP_S")));
        return engine_lines(memory.sp_read().flags, memory.dyn_threshold(), memory.offsets().at("OFF_DYN_THRESHOLD"));
    } catch (const std::exception& e) {
        return {std::string("engine fields: not read: ") + e.what()};
    }
}

}  // namespace

std::string state_agent_path() { return (std::filesystem::u8path(CH_AGENT_DIR) / kStateAgentFile).u8string(); }

std::string attach() {
    std::lock_guard<std::mutex> g(state_lock);
    std::vector<std::string> lines;
    if (alive_locked()) return "already attached; call ch_detach first to attach again";
    AttachFacts found;
    try {
        found.version = current_version();
        found.build = ch_facts::build_number(found.version);
        found.facts_table = facts_table_for(found.build);
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\nnothing attached";
    }
    facts = found;  // a new attach may be a new game process, so no engine carries over
    lines.push_back("build: " + found.version + " (facts: " + found.facts_table + ")");
    const std::string agent_path = state_agent_path();
    const std::optional<run_state::Clock::time_point> launched = run_state::launched_at();
    if (!launched) {
        const std::vector<std::string> backup = run_state::ensure_backup();
        lines.insert(lines.end(), backup.begin(), backup.end());
    } else {
        const Cap delay = cap("ATTACH_DELAY_S");
        const auto since = std::chrono::duration<double>(run_state::Clock::now() - *launched).count();
        const double remaining = delay.seconds - since;
        if (remaining > 0) {
            std::ostringstream line;
            line.setf(std::ios::fixed);
            line.precision(1);
            line << "waited " << remaining << " s, so the attach comes " << delay.seconds
                 << " s after the launch (ATTACH_DELAY_S)";
            lines.push_back(line.str());
            // Nothing ends this wait early: it is the rest of ATTACH_DELAY_S.
            wait_capped(Cap{delay.name, remaining}, [] { return false; });
        }
    }
    const std::optional<std::string> folder = run_state::session_dir();
    if (!folder) {
        lines.push_back("refused: no run is open, so there is no session folder for the state log; "
                        "start the game with ch_start");
        return reply_text(lines);
    }
    // A session the game dropped: detach closes its log file.
    if (agent) {
        agent->detach();
        agent.reset();
    }
    ++log_count;
    LiveSessionOptions o;
    o.agent_path = agent_path;
    o.log_path = (std::filesystem::u8path(*folder) / ("state-" + std::to_string(log_count) + ".jsonl")).u8string();
    if (auto pid = run_state::pid()) {
        o.target.pid = static_cast<std::uint32_t>(*pid);
    } else {
        o.target.process_name = run_state::kProcessName;
    }
    o.log_writer_cap = cap("LOG_WRITER_CAP_S");
    o.out = [](const std::string& line) { said.push_back(line); };
    auto session = std::make_unique<LiveSession>(o);
    const Cap attach_cap = cap("ATTACH_CAP_S");
    const auto started = run_state::Clock::now();
    json first;
    try {
        first = session->start(attach_cap);
    } catch (const AttachFailed& e) {
        not_running = e.reason() == EndReason::not_running;
        lines.push_back(std::string(e.what()) + cap_note(e, attach_cap));
        return reply_text(lines);
    }
    not_running = false;
    agent = std::move(session);
    std::ostringstream took;
    took.setf(std::ios::fixed);
    took.precision(1);
    took << std::chrono::duration<double>(run_state::Clock::now() - started).count();
    lines.push_back("attached in " + took.str() + " s; log: " + o.log_path);
    lines.push_back("state: " + state_words(&first, true));
    const std::vector<std::string> fields = field_lines(first);
    lines.insert(lines.end(), fields.begin(), fields.end());
    return reply_text(lines);
}

namespace {

std::string detach() {
    std::lock_guard<std::mutex> g(state_lock);
    if (!agent) return "nothing attached";
    const std::string line = agent->detach();
    agent.reset();
    return reply_text({line});
}

std::string state() {
    std::lock_guard<std::mutex> g(state_lock);
    std::vector<std::string> lines;
    const std::optional<json> snapshot = read_locked(lines);
    if (!snapshot) return reply_text(lines);
    lines.insert(lines.begin(), "state: " + state_words(&*snapshot, true));
    const std::vector<std::string> fields = field_lines(*snapshot);
    lines.insert(lines.end(), fields.begin(), fields.end());
    return reply_text(lines);
}

// One fresh read of GameManager's fields, then the engine lines. The engine
// search runs outside the lock, because it can take its whole cap. The
// Python's score lines (the play session's last press) are not here: the
// host's play session exposes no snapshot of its last press yet.
std::string snapshot() {
    std::vector<std::string> lines;
    std::optional<json> read;
    {
        std::lock_guard<std::mutex> g(state_lock);
        read = read_locked(lines);
        if (!read) return reply_text(lines);
        const std::vector<std::string> fields = field_lines(*read);
        lines.insert(lines.end(), fields.begin(), fields.end());
        auto song_time = read->find("songTime");
        if (song_time != read->end() && song_time->is_number()) {
            std::ostringstream ms;
            ms.setf(std::ios::fixed);
            ms.precision(1);
            ms << song_time->get<double>() * 1000.0;
            lines.push_back("songTime in ms: " + ms.str() + " (GameManager's clock)");
        }
    }
    const std::vector<std::string> engine = engine_read_lines(*read);
    lines.insert(lines.end(), engine.begin(), engine.end());
    std::lock_guard<std::mutex> g(state_lock);
    return reply_text(lines);
}

// run_state's stop hook: detach the state agent.
std::vector<std::string> stop_hook() {
    std::lock_guard<std::mutex> g(state_lock);
    std::vector<std::string> lines;
    if (agent) {
        lines.push_back("frida: " + agent->detach());
        agent.reset();
    }
    lines.insert(lines.end(), said.begin(), said.end());
    said.clear();
    return lines;
}

const json kNoArgs = {{"type", "object"}, {"properties", json::object()}};

const ToolFile kFile("read_tools", [](Registry& r) {
    run_state::add_stop_hook("read_tools", stop_hook);
    r.add_tool({"ch_attach",
                "Check the game's build has a facts table, take the backup for a game the host did not start, "
                "wait out ATTACH_DELAY_S after a launch, then attach the state agent and show its first read.",
                kNoArgs, nullptr, [](const json&) { return mcp::ToolResult::ok(attach()); }});
    r.add_tool({"ch_detach", "Detach the state agent. A trace keeps its own session; ch_trace_stop ends it.",
                kNoArgs, nullptr, [](const json&) { return mcp::ToolResult::ok(detach()); }});
    r.add_tool({"ch_state", "One fresh read: the state word, then the fields it was read from.", kNoArgs, nullptr,
                [](const json&) { return mcp::ToolResult::ok(state()); }});
    r.add_tool({"ch_snapshot",
                "One fresh read of GameManager's fields, the song clock in ms, then the engine's flags word and "
                "dynamics threshold, read raw after the capped engine search (only while a song plays).",
                kNoArgs, nullptr, [](const json&) { return mcp::ToolResult::ok(snapshot()); }});
    r.add_open_items([] {
        std::lock_guard<std::mutex> g(state_lock);
        if (alive_locked()) return std::vector<std::string>{"the state agent is attached (ch_detach)"};
        return std::vector<std::string>{};
    });
});

}  // namespace

std::string state_words(const json* snapshot, bool running) {
    if (!running) return "not running";
    if (snapshot == nullptr) return "not attached";
    auto flag = [&](const char* key) {
        auto it = snapshot->find(key);
        return it != snapshot->end() && it->is_boolean() && it->get<bool>();
    };
    if (!flag("found")) return "menu (no live GameManager)";
    if (!flag("songLoaded")) return "loading";
    if (flag("isSongOver")) return "song over";
    if (flag("isPaused")) return "paused";
    if (flag("isSongPlaying")) return kPlaying;
    return "loaded, not started";
}

std::string value_text(const json& value) {
    if (value.is_string()) return value.get<std::string>();
    if (value.is_array()) {
        std::string out = "[";
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (i) out += ", ";
            out += value[i].is_string() ? value[i].dump(-1, ' ', false) : value_text(value[i]);
        }
        return out + "]";
    }
    if (value.is_object()) {
        std::string out = "{";
        bool first = true;
        for (auto it = value.begin(); it != value.end(); ++it) {
            if (!first) out += ", ";
            first = false;
            const json& item = it.value();
            out += json(it.key()).dump(-1, ' ', false) + ": " +
                   (item.is_string() ? item.dump(-1, ' ', false) : value_text(item));
        }
        return out + "}";
    }
    // json.dumps writes a float as its repr; nlohmann's dump can write more
    // digits than that.
    if (value.is_number_float()) return ch_facts::py_float_repr(value.get<double>());
    return value.dump(-1, ' ', false);
}

std::vector<std::string> field_lines(const json& snapshot) {
    std::vector<std::string> lines;
    if (!snapshot.is_object()) return lines;
    for (auto it = snapshot.begin(); it != snapshot.end(); ++it) {
        if (it.key() == kMenuBlock) continue;
        lines.push_back(it.key() + ": " + value_text(it.value()));
    }
    return lines;
}

bool state_attached() {
    std::lock_guard<std::mutex> g(state_lock);
    return alive_locked();
}

std::optional<AttachFacts> attach_facts() {
    std::lock_guard<std::mutex> g(state_lock);
    return facts;
}

std::string facts_table_for(const std::string& build) {
    const std::string path = (std::filesystem::u8path(CH_FACTS_DIR) / ("facts-" + build + ".tsv")).u8string();
    std::error_code ec;
    if (!std::filesystem::is_regular_file(hydra::os_path(std::filesystem::u8path(path)), ec)) {
        throw std::runtime_error("unknown build " + build + ": no facts for it at " + path +
                                 "; run ch_facts dump and ch_facts facts");
    }
    return path;
}

json state_read(const Cap& cap) {
    std::lock_guard<std::mutex> g(state_lock);
    if (!alive_locked()) {
        std::vector<std::string> lines;
        read_locked(lines);
        throw StateUnread(reply_text(lines));
    }
    try {
        return agent->read(cap);
    } catch (const ReadFailed& e) {
        std::vector<std::string> lines = {std::string("read failed: ") + e.what() + cap_note(e, cap)};
        if (!agent->alive()) lines.push_back("state: " + state_words(nullptr, true));
        throw StateUnread(reply_text(lines));
    }
}

std::uint64_t find_engine_once(const Cap& search_cap) {
    const std::optional<AttachFacts> f = attach_facts();
    if (f && f->engine) return *f->engine;
    return find_engine_fresh(search_cap);
}

std::uint64_t find_engine_fresh(const Cap& search_cap, bool normal_only) {
    const std::optional<AttachFacts> f = attach_facts();
    if (!f) throw GameMemoryError("no build read yet; call ch_attach first");
    GameMemory memory(run_state::kProcessName, FieldOffsets::load(f->facts_table, f->build));
    const std::uint64_t engine = memory.find_engine(
        search_cap, normal_only ? GameMemory::Patterns::normal_only : GameMemory::Patterns::all);
    std::lock_guard<std::mutex> g(state_lock);
    if (facts && facts->version == f->version) facts->engine = engine;
    return engine;
}

}  // namespace ch_host
