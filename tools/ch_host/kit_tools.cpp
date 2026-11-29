// The kit tools of ch_host.exe: ch_kit_setup and ch_kit_teardown, and the
// stop hook that tears the kit down when ch_stop runs (Safety rule S8 on
// docs/agents/clone-hero-mcp.md). Port of the setup half of
// tools/ch_mcp/kit_tools.py's KitTools.
//
// The kit agent itself is held by kit_session.cpp; this file starts it,
// checks its setup reply and takes it away. Every kit fact (the element
// table, the bindings, the definition, the map, the required id, the tags,
// the player and the devices) is read by name from kit_facts.json.

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "game_files.h"
#include "json.hpp"
#include "kit_session.h"
#include "play_message.h"
#include "run_state.h"
#include "session.h"
#include "tools.h"
#include "waits.h"

namespace ch_host::kit {

using json = nlohmann::json;

namespace {

// Rewired's ControllerElementType numbers (IN-84 on
// docs/clone-hero/07-internals.md): Axis 0, Button 1.
constexpr int kElementTypeAxis = 0;
constexpr int kElementTypeButton = 1;

// The order the fault lines print the x64 general registers in, as
// kit_tools.py FAULT_REGISTERS. Any other register follows, by name.
const std::vector<std::string> kFaultRegisters = {"rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp", "r8",
                                                  "r9",  "r10", "r11", "r12", "r13", "r14", "r15", "rip"};

// Python's str() of a JSON value, so the lines read as kit_tools.py wrote
// them: None, True and False for the three literals, a string as is.
std::string py_text(const json& v) {
    if (v.is_null()) return "None";
    if (v.is_boolean()) return v.get<bool>() ? "True" : "False";
    if (v.is_string()) return v.get<std::string>();
    return v.dump();
}

json get(const json& object, const std::string& key) {
    if (object.is_object() && object.contains(key)) return object.at(key);
    return nullptr;
}

std::string flag_text(const json& v) {
    if (v.is_boolean()) return v.get<bool>() ? "on" : "off";
    return py_text(v);
}

bool truthy(const json& v) {
    if (v.is_null()) return false;
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) return v.get<double>() != 0;
    if (v.is_string() || v.is_array() || v.is_object()) return !v.empty();
    return false;
}

std::string capitalize(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : sep) + p;
    return out;
}

std::string type_text(const json& element_type) {
    if (element_type.is_number_integer()) {
        const int t = element_type.get<int>();
        if (t == kElementTypeAxis) return std::to_string(t) + " (axis)";
        if (t == kElementTypeButton) return std::to_string(t) + " (button)";
    }
    return py_text(element_type);
}

// Python's sorted(values, key=str), as text.
std::vector<std::string> sorted_texts(const std::vector<json>& values) {
    std::vector<std::string> out;
    for (const json& v : values) out.push_back(py_text(v));
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::string device_label(const std::string& device) { return capitalize(device) + ".enabled"; }

std::vector<std::string> devices(const json& facts) {
    return kit_fact(facts, "KIT_DEVICES").get<std::vector<std::string>>();
}

int required_id(const json& facts) { return kit_fact(facts, "KIT_REQUIRED_ID").get<int>(); }

std::string new_launch_note(const json& facts) {
    const std::string id = std::to_string(required_id(facts));
    return "only a new launch of the game puts the kit back on id " + id +
           ": a teardown does not reset the game's id counter, so a setup after one gets a higher id "
           "(docs/clone-hero/07-internals.md, IN-81); ch_stop, then ch_start";
}

std::string already_set_up(const json& facts) {
    return "the kit is already set up. ch_kit_teardown takes it away, but a setup after that in the same launch "
           "is refused, because the kit would not be on id " +
           std::to_string(required_id(facts)) + "; start the game again (ch_stop, then ch_start) to set it up again";
}

std::optional<std::string> type_problem(const std::string& label, const std::vector<json>& found,
                                        const json& facts) {
    const std::vector<std::string> texts = [&] {
        std::vector<json> sorted = found;
        std::sort(sorted.begin(), sorted.end(), [](const json& a, const json& b) { return py_text(a) < py_text(b); });
        sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
        std::vector<std::string> t;
        for (const json& v : sorted) t.push_back(type_text(v));
        return t;
    }();
    bool all_axis = !found.empty();
    bool any_button = false;
    for (const json& v : found) {
        if (!(v.is_number_integer() && v.get<int>() == kElementTypeAxis)) all_axis = false;
        if (v.is_number_integer() && v.get<int>() == kElementTypeButton) any_button = true;
    }
    if (all_axis) return std::nullopt;
    if (any_button) {
        return label + ": the map binds it as a button (element type " + join(texts, ", ") +
               "), but the kit is built from definition " + kit_fact(facts, "KIT_DEFINITION_ID").dump() + " (" +
               kit_fact(facts, "KIT_DEFINITION_NAME").get<std::string>() +
               "), whose elements are all axes, so a button binding is another definition's map";
    }
    return label + ": expected element type " + type_text(kElementTypeAxis) + ", the map gives " +
           (texts.empty() ? "none" : join(texts, ", "));
}

}  // namespace

// ---- the messages ----------------------------------------------------------------

std::vector<std::string> placeholder_tags(const json& facts) {
    const std::string tag = kit_fact(facts, "KIT_PLACEHOLDER_TAG").get<std::string>();
    std::vector<std::string> tags;
    for (int i = 0; i < required_id(facts); ++i) tags.push_back(tag + std::to_string(i));
    return tags;
}

json setup_message(const json& facts, const std::string& player) {
    return {{"type", "setup"},
            {"tag", kit_fact(facts, "KIT_TAG")},
            {"definition_id", kit_fact(facts, "KIT_DEFINITION_ID")},
            {"player", player},
            {"category_id", kit_fact(facts, "KIT_MAP_CATEGORY_ID")},
            {"layout_id", kit_fact(facts, "KIT_MAP_LAYOUT_ID")},
            {"placeholder_tags", placeholder_tags(facts)}};
}

json teardown_message(const json& facts) {
    return {{"type", "teardown"}, {"tag", kit_fact(facts, "KIT_TAG")}, {"placeholder_tags", placeholder_tags(facts)}};
}

// ---- the setup reply's checks ----------------------------------------------------

std::optional<std::string> devices_problem(const json& reply, const json& facts) {
    std::vector<std::string> on;
    for (const std::string& d : devices(facts)) {
        const json now = get(reply, d + "_now");
        if (!(now.is_boolean() && !now.get<bool>()))
            on.push_back("Rewired's " + d + " (" + device_label(d) + ") reads " + flag_text(now));
    }
    if (on.empty()) return std::nullopt;
    return "refused: " + join(on, " and ") + " after setup, not off, so the user's own input would still reach the game";
}

std::string placeholder_ids(const json& reply) {
    std::vector<std::string> ids;
    const json ps = get(reply, "placeholders");
    if (ps.is_array())
        for (const json& p : ps) ids.push_back(py_text(get(p, "id")));
    return ids.empty() ? "none" : join(ids, ", ");
}

std::optional<std::string> kit_id_problem(const json& reply, const json& facts) {
    const json kit_id = get(get(reply, "kit"), "id");
    if (kit_id.is_number_integer() && kit_id.get<int>() == required_id(facts)) return std::nullopt;
    return "refused: the kit is controller " + py_text(kit_id) + ", not KIT_REQUIRED_ID " +
           std::to_string(required_id(facts)) + "; placeholder ids: " + placeholder_ids(reply) + "\n" +
           new_launch_note(facts);
}

std::vector<std::string> map_problems(const json& maps, const json& facts) {
    const json category = kit_fact(facts, "KIT_MAP_CATEGORY_ID");
    const json layout = kit_fact(facts, "KIT_MAP_LAYOUT_ID");
    const std::string want =
        "expected one enabled map at category " + category.dump() + ", layout " + layout.dump();
    if (!maps.is_array() || maps.empty()) return {want + "; the setup reply holds no map for the kit"};
    std::size_t hits = 0;
    for (const json& m : maps)
        if (get(m, "enabled") == json(true) && get(m, "category_id") == category && get(m, "layout_id") == layout)
            ++hits;
    if (hits == 1) return {};
    std::vector<std::string> lines = {want + "; the setup reply holds " + std::to_string(hits) +
                                      " such maps among " + std::to_string(maps.size()) + ":"};
    for (const json& m : maps)
        lines.push_back("  map: category " + py_text(get(m, "category_id")) + ", layout " +
                        py_text(get(m, "layout_id")) + ", " + (truthy(get(m, "enabled")) ? "enabled" : "disabled"));
    return lines;
}

std::vector<std::string> binding_problems(const json& maps, const json& facts) {
    if (!maps.is_array() || maps.empty()) return {"the setup reply holds no map for the kit"};
    // Element id (as text, the way kit_facts.json keys KIT_BINDINGS) to the
    // actions and element types the enabled maps give it.
    std::map<std::string, std::vector<json>> got;
    std::map<std::string, std::vector<json>> types;
    for (const json& m : maps) {
        if (!truthy(get(m, "enabled"))) continue;
        const json bs = get(m, "bindings");
        if (!bs.is_array()) continue;
        for (const json& b : bs) {
            const std::string id = py_text(get(b, "element_id"));
            got[id].push_back(get(b, "action_id"));
            types[id].push_back(get(b, "element_type"));
        }
    }
    std::map<std::string, std::string> names;
    std::set<std::string> checked;
    for (const auto& [_, e] : kit_fact(facts, "KIT_ELEMENTS").items()) {
        names[e.at("id").dump()] = e.at("name").get<std::string>();
        checked.insert(e.at("id").dump());  // every element is type-checked (kit_tools.py KIT_TYPE_CHECKED)
    }
    std::vector<std::string> problems;
    // KIT_BINDINGS in the Python's own order: by element id as a number.
    std::vector<std::pair<int, json>> expected;
    for (const auto& [key, value] : kit_fact(facts, "KIT_BINDINGS").items()) expected.push_back({std::stoi(key), value});
    std::sort(expected.begin(), expected.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [element_id, want] : expected) {
        const std::string id = std::to_string(element_id);
        std::vector<json> actions;
        if (auto it = got.find(id); it != got.end()) {
            actions = it->second;
            got.erase(it);
        }
        const std::string label = (names.count(id) ? names[id] : std::string("?")) + " (element " + id + ")";
        const json action_id = want.at(0);
        const std::vector<std::string> found = sorted_texts(actions);
        if (!(found.size() == 1 && found[0] == action_id.dump())) {
            problems.push_back(label + ": expected action " + action_id.dump() + " (" + want.at(1).get<std::string>() +
                               "), the map gives " + (found.empty() ? "none" : join(found, ", ")));
        } else if (checked.count(id)) {
            if (auto p = type_problem(label, types[id], facts)) problems.push_back(*p);
        }
    }
    for (const auto& [id, actions] : got)
        problems.push_back("element " + id + ": not in KIT_BINDINGS, the map gives " + join(sorted_texts(actions), ", "));
    return problems;
}

std::vector<std::string> setup_lines(const json& reply, const json& facts) {
    std::vector<std::string> lines = {"ignoreInputWhenAppNotInFocus: was " + flag_text(get(reply, "switch_was")) +
                                      ", now " + flag_text(get(reply, "switch_now"))};
    for (const std::string& d : devices(facts))
        lines.push_back(device_label(d) + ": was " + flag_text(get(reply, d + "_was")) + ", now " +
                        flag_text(get(reply, d + "_now")));
    std::map<std::string, json> now;
    const json players_now = get(reply, "players_now");
    if (players_now.is_array())
        for (const json& p : players_now) now[py_text(get(p, "id"))] = p;
    const json players_was = get(reply, "players_was");
    if (players_was.is_array()) {
        for (const json& p : players_was) {
            const json n = now.count(py_text(get(p, "id"))) ? now[py_text(get(p, "id"))] : json::object();
            lines.push_back("player " + py_text(get(p, "id")) + " " + py_text(get(p, "name")) + ": keyboard was " +
                            flag_text(get(p, "has_keyboard")) + ", now " + flag_text(get(n, "has_keyboard")) +
                            "; mouse was " + flag_text(get(p, "has_mouse")) + ", now " + flag_text(get(n, "has_mouse")));
        }
    }
    lines.push_back("placeholders: controllers " + placeholder_ids(reply) + " (" +
                    py_text(get(reply, "placeholders_created")) + " created)");
    const json kit = get(reply, "kit");
    lines.push_back("kit: controller " + py_text(get(kit, "id")) + ", definition " +
                    kit_fact(facts, "KIT_DEFINITION_ID").dump() + " (" +
                    kit_fact(facts, "KIT_DEFINITION_NAME").get<std::string>() + "), tag " + py_text(get(kit, "tag")) +
                    ", " + (truthy(get(kit, "created")) ? "created" : "found already made") + ", on " +
                    py_text(get(kit, "player")));
    const json first = get(reply, "first_setup");
    if (!first.is_null() && !truthy(first))
        lines.push_back("an earlier setup in this agent recorded the flags above; teardown puts those back");
    const json maps = get(reply, "maps");
    if (maps.is_array()) {
        for (const json& m : maps) {
            const json bs = get(m, "bindings");
            const std::size_t count = bs.is_array() ? bs.size() : 0;
            lines.push_back("map: category " + py_text(get(m, "category_id")) + ", layout " +
                            py_text(get(m, "layout_id")) + ", " +
                            (truthy(get(m, "enabled")) ? "enabled" : "disabled") + ", " + std::to_string(count) +
                            " bindings");
            if (bs.is_array())
                for (const json& b : bs)
                    lines.push_back("  " + py_text(get(b, "element_name")) + " (element " +
                                    py_text(get(b, "element_id")) + ") -> " + py_text(get(b, "action_name")) +
                                    " (action " + py_text(get(b, "action_id")) + ")");
        }
    }
    return lines;
}

// What ch_kit_setup decides from one setup reply: its lines, and whether the
// kit is ready. A setup that is not ready is torn down at once (S8).
struct SetupVerdict {
    std::vector<std::string> lines;
    bool ready = false;
};

SetupVerdict check_setup(const json& reply, const json& facts) {
    SetupVerdict v;
    v.lines = setup_lines(reply, facts);
    if (auto p = devices_problem(reply, facts)) {
        v.lines.push_back(*p);
        return v;
    }
    if (auto p = kit_id_problem(reply, facts)) {
        v.lines.push_back(*p);
        return v;
    }
    const json maps = get(reply, "maps");
    if (auto wrong = map_problems(maps, facts); !wrong.empty()) {
        v.lines.push_back("refused: the kit's map is not the one at category " +
                          kit_fact(facts, "KIT_MAP_CATEGORY_ID").dump() + ", layout " +
                          kit_fact(facts, "KIT_MAP_LAYOUT_ID").dump() + ":");
        for (const std::string& p : wrong) v.lines.push_back("  " + p);
        return v;
    }
    if (auto problems = binding_problems(maps, facts); !problems.empty()) {
        v.lines.push_back("refused: the kit's bindings differ from KIT_BINDINGS:");
        for (const std::string& p : problems) v.lines.push_back("  " + p);
        return v;
    }
    v.ready = true;
    v.lines.push_back("bindings: all " + std::to_string(kit_fact(facts, "KIT_BINDINGS").size()) +
                      " match KIT_BINDINGS");
    return v;
}

// The message ch_kit_setup sends next after `reply`: the teardown when the
// setup is refused, none when the kit is ready.
std::optional<json> next_after_setup(const json& reply, const json& facts) {
    if (check_setup(reply, facts).ready) return std::nullopt;
    return teardown_message(facts);
}

std::vector<std::string> teardown_reply_lines(const json& reply) {
    std::vector<std::string> lines;
    const json checks = get(reply, "checks");
    if (checks.is_array()) {
        for (const json& c : checks) {
            if (truthy(get(c, "ok")))
                lines.push_back("kit teardown: " + py_text(get(c, "what")) + ": ok (" + py_text(get(c, "detail")) + ")");
            else
                lines.push_back("kit teardown failed on " + py_text(get(c, "what")) + ": " + py_text(get(c, "detail")));
        }
    }
    lines.push_back(truthy(get(reply, "all_ok")) ? "kit teardown: all checks ok"
                                                 : "kit teardown: NOT all checks ok; see the lines above");
    return lines;
}

std::vector<std::string> fault_lines(const std::optional<json>& reply) {
    if (!reply || !reply->is_object()) return {};
    const json fault = get(*reply, "fault");
    if (!fault.is_object()) return {};
    const std::string where = !get(fault, "module").is_null()
                                  ? py_text(get(fault, "module")) + "+0x" + py_text(get(fault, "offset")) + " (0x" +
                                        py_text(get(fault, "address")) + ")"
                                  : "0x" + py_text(get(fault, "address")) + " (in no module)";
    const std::string access = !get(fault, "operation").is_null()
                                   ? py_text(get(fault, "operation")) + " of 0x" + py_text(get(fault, "memory_address"))
                                   : "no memory access recorded";
    std::vector<std::string> lines = {"fault: " + py_text(get(fault, "type")) + " at " + where + ", " + access};
    const json regs = get(fault, "registers").is_object() ? get(fault, "registers") : json::object();
    std::vector<std::string> names;
    for (const std::string& n : kFaultRegisters)
        if (regs.contains(n)) names.push_back(n);
    std::vector<std::string> rest;
    for (const auto& [n, _] : regs.items())
        if (std::find(kFaultRegisters.begin(), kFaultRegisters.end(), n) == kFaultRegisters.end()) rest.push_back(n);
    std::sort(rest.begin(), rest.end());
    names.insert(names.end(), rest.begin(), rest.end());
    std::vector<std::string> pairs;
    for (const std::string& n : names) pairs.push_back(n + "=0x" + py_text(regs.at(n)));
    lines.push_back("registers: " + (pairs.empty() ? std::string("none sent") : join(pairs, " ")));
    const json stack = get(fault, "stack");
    if (stack.is_array() && !stack.empty()) {
        lines.push_back("stack:");
        for (const json& s : stack) lines.push_back("  " + py_text(s));
    }
    return lines;
}

namespace {

std::mutex tools_lock;  // the kit tools run one at a time, as under the Python server's lock
int log_count = 0;
std::vector<std::string> said;  // lines the live agent said outside a reply

std::string cap_note(const SessionError& e, const Cap& c) {
    return e.reason() == EndReason::cap ? " (" + c.name + ")" : "";
}

std::string reply_text(std::vector<std::string> lines) {
    lines.insert(lines.end(), said.begin(), said.end());
    said.clear();
    return join(lines, "\n");
}

// The Documents folder the game keeps settings.ini in. No owner exists in the
// host yet (searched tools/ch_host and tools/ch_machine for the Documents
// folder); this is the Python's game_files.DOCUMENTS_DIR rule.
std::string documents_dir() {
    const char* home = std::getenv("USERPROFILE");
    return (std::filesystem::u8path(home ? home : "") / "Documents" / "Clone Hero").u8string();
}

std::vector<std::string> teardown_and_detach(const json& facts) {
    std::vector<std::string> lines;
    std::unique_ptr<LiveSession> agent = kit_owner::release();
    if (!agent) return lines;
    const Cap c = cap("KIT_SETUP_CAP_S");
    try {
        lines = teardown_reply_lines(agent->request(teardown_message(facts), c));
    } catch (const SessionError& e) {
        lines.push_back(std::string("kit teardown failed on the request: ") + e.what() + cap_note(e, c));
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
    }
    lines.push_back("kit agent: " + agent->detach());
    return lines;
}

std::string setup(const std::string& player) {
    const json facts = read_json(kit_facts_path());
    if (kit_ready()) return already_set_up(facts);
    const std::string settings = (std::filesystem::u8path(documents_dir()) / game_files::kSettings).u8string();
    const std::string key = game_files::kPauseOnFocusLost;
    const std::string want = game_files::kPauseOnFocusLostRunValue;
    std::string value;
    try {
        value = game_files::get_game_setting(settings, key);
    } catch (const std::exception& e) {
        return "refused: could not read " + key + " in " + game_files::kSettings + " (" + e.what() +
               "); start the game with ch_start, which sets it to " + want;
    }
    auto trim = [](std::string s) {
        s.erase(0, s.find_first_not_of(" \t\r\n"));
        s.erase(s.find_last_not_of(" \t\r\n") + 1);
        return s;
    };
    if (trim(value) != want)
        return std::string("refused: ") + game_files::kSettings + " reads " + key + " = " + trim(value) + ", not " +
               want + "; start the game with ch_start, which sets it for the run";
    std::vector<std::string> lines = run_state::ensure_backup();
    const std::optional<std::string> folder = run_state::session_dir();
    if (!folder) {
        lines.push_back("refused: no run is open, so there is no session folder for the kit log; start the game with ch_start");
        return reply_text(lines);
    }
    if (kit_owner::held()) {
        // A session the game dropped: detach closes its log file.
        if (auto old = kit_owner::release()) old->detach();
    }
    ++log_count;
    LiveSessionOptions o;
    o.agent_path = (std::filesystem::u8path(CH_AGENT_DIR) / "kit.js").u8string();
    o.log_path = (std::filesystem::u8path(*folder) / ("kit-" + std::to_string(log_count) + ".jsonl")).u8string();
    if (auto pid = run_state::pid()) o.target.pid = static_cast<std::uint32_t>(*pid);
    o.log_writer_cap = cap("LOG_WRITER_CAP_S");
    o.out = [](const std::string& line) { said.push_back(line); };
    auto agent = std::make_unique<LiveSession>(o);
    const Cap attach = cap("ATTACH_CAP_S");
    try {
        agent->start(attach);
    } catch (const AttachFailed& e) {
        lines.push_back(std::string("kit agent: ") + e.what() + cap_note(e, attach));
        return reply_text(lines);
    }
    kit_owner::hold(std::move(agent));
    lines.push_back("kit agent attached; log: " + o.log_path);
    const Cap setup_cap = cap("KIT_SETUP_CAP_S");
    json reply;
    try {
        reply = kit_owner::owner_request(setup_message(facts, player), setup_cap);
    } catch (const SessionError& e) {
        lines.push_back(std::string("setup failed: ") + e.what() + cap_note(e, setup_cap));
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
        const auto t = teardown_and_detach(facts);
        lines.insert(lines.end(), t.begin(), t.end());
        return reply_text(lines);
    }
    SetupVerdict v = check_setup(reply, facts);
    lines.insert(lines.end(), v.lines.begin(), v.lines.end());
    if (!v.ready) {
        const auto t = teardown_and_detach(facts);
        lines.insert(lines.end(), t.begin(), t.end());
        return reply_text(lines);
    }
    kit_owner::mark_ready(reply);
    return reply_text(lines);
}

const ch_host::ToolFile kFile("kit_tools", [](ch_host::Registry& r) {
    r.add_tool({"ch_kit_setup",
                "Build the virtual drum kit inside the game: check that settings.ini holds the run's "
                "pause_on_focus_lost value (ch_start sets it), take the backup, attach the kit agent, switch "
                "Rewired's keyboard and mouse off for the run so the user's own input reaches no player, build "
                "the kit from the game's MIDI Drums definition, hand it to its player with the game's own drum "
                "map, and check the bindings it reads back against KIT_BINDINGS in kit_facts.json. A setup that "
                "fails any check is torn down again. `player` names the Rewired player; none means KIT_PLAYER.",
                {{"type", "object"}, {"properties", {{"player", {{"type", "string"}}}}}},
                nullptr,
                [](const json& args) {
                    std::lock_guard<std::mutex> g(tools_lock);
                    const json facts = read_json(kit_facts_path());
                    const std::string kit_player = kit_fact(facts, "KIT_PLAYER").get<std::string>();
                    if (args.contains("player") && args["player"].is_string()) {
                        const std::string player = args["player"].get<std::string>();
                        return mcp::ToolResult::ok("kit player: \"" + player + "\" as given (KIT_PLAYER is " +
                                                   kit_player + ")\n" + setup(player));
                    }
                    return mcp::ToolResult::ok(setup(kit_player));
                }});
    r.add_tool({"ch_kit_teardown",
                "Clear the kit's elements, remove the kit, destroy it and every placeholder, give every player "
                "back the keyboard and mouse flags setup recorded, put the Rewired devices and the switch back, "
                "print each check, and detach the kit agent.",
                {{"type", "object"}, {"properties", json::object()}},
                nullptr,
                [](const json&) {
                    std::lock_guard<std::mutex> g(tools_lock);
                    if (!kit_owner::held()) return mcp::ToolResult::ok("no kit agent attached; nothing to tear down");
                    return mcp::ToolResult::ok(reply_text(teardown_and_detach(read_json(kit_facts_path()))));
                }});
    r.add_open_items([] { return kit_owner::open_lines(); });
    // ch_stop tears the kit down before it closes the game (S8).
    run_state::add_stop_hook("kit", [] {
        std::lock_guard<std::mutex> g(tools_lock);
        std::vector<std::string> lines;
        if (kit_owner::held()) lines = teardown_and_detach(read_json(kit_facts_path()));
        lines.insert(lines.end(), said.begin(), said.end());
        said.clear();
        return lines;
    });
});

}  // namespace

}  // namespace ch_host::kit
