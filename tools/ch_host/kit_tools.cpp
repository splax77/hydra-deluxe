// The kit tools of ch_host.exe: ch_kit_setup, ch_kit_press, ch_kit_status,
// ch_kit_watch, ch_kit_frame_probe and ch_kit_teardown, and the stop hook
// that tears the kit down when ch_stop runs (Safety rule S8 on
// docs/agents/clone-hero-mcp.md). Port of tools/ch_mcp/kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)'s
// KitTools; kit_tools.h declares what the tests call.
//
// The kit agent itself is held by kit_session.cpp; this file starts it,
// checks its setup reply, sends it the tools' requests and takes it away.
// Every kit fact (the element table, the bindings, the definition, the map,
// the required id, the tags, the player and the devices) is read by name from
// kit_facts.json, and every number from run_limits.json.

#include "kit_tools.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "game_files.h"
#include "json.hpp"
#include "kit_session.h"
#include "run_limits.h"
#include "play_message.h"
#include "play_tools.h"
#include "read_tools.h"
#include "report.h"
#include "run_state.h"
#include "session.h"
#include "text.h"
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
// kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) FAULT_REGISTERS. Any other register follows, by name.
const std::vector<std::string> kFaultRegisters = {"rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp", "r8",
                                                  "r9",  "r10", "r11", "r12", "r13", "r14", "r15", "rip"};

// Python's str() of a JSON value, so the lines read as kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) wrote
// them: None, True and False for the three literals, a string as is.
std::string py_text(const json& v) {
    if (v.is_null()) return "None";
    if (v.is_boolean()) return v.get<bool>() ? "True" : "False";
    if (v.is_string()) return v.get<std::string>();
    if (v.is_number_float()) return ch_facts::py_float_repr(v.get<double>());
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
        checked.insert(e.at("id").dump());  // every element is type-checked (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) KIT_TYPE_CHECKED)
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

// ---- ch_kit_press -----------------------------------------------------------------

namespace {

// The prefix a menu step names a kit item with (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) KIT_PREFIX;
// menu_steps.json's kit: items).
const std::string kKitPrefix = "kit:";

// The columns a press reply must hold for the press log
// (tools/ch_probe/experiments/overlay_logs.py (removed; git show b205e16ed:tools/ch_probe/experiments/overlay_logs.py) KIT_PRESS_COLUMNS).
const std::vector<std::string> kPressColumns = {"down_frame", "up_frame", "down_ms", "up_ms"};

bool is_number(const json& v) { return v.is_number(); }  // nlohmann keeps true and false apart from numbers

// A number as Python's str() writes it: a whole value with no decimals.
std::string num_text(double v) {
    // Whole and inside long long's range, so the cast below keeps it exactly.
    const double most = static_cast<double>(std::numeric_limits<long long>::max());
    if (std::isfinite(v) && v == std::floor(v) && std::fabs(v) < most) return std::to_string(static_cast<long long>(v));
    return ch_facts::py_float_repr(v);
}

std::string fixed(double v, int places) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", places, v);
    return buf;
}

// Python's format(v, "g").
std::string g_text(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

std::string lower_trim(std::string s) {
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::string trim_text(std::string s) {
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    return s;
}

// A comma list as text, or a list, as its entries (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
// items.split(",") or list(items)).
std::vector<json> entries_of(const json& v) {
    std::vector<json> out;
    if (v.is_string()) {
        const std::string text = v.get<std::string>();
        std::size_t at = 0;
        while (true) {
            const std::size_t comma = text.find(',', at);
            out.push_back(text.substr(at, comma == std::string::npos ? std::string::npos : comma - at));
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
    } else if (v.is_array()) {
        for (const json& e : v) out.push_back(e);
    } else {
        out.push_back(v);
    }
    return out;
}

const json& element_of(const json& facts, const std::string& name) { return kit_fact(facts, "KIT_ELEMENTS").at(name); }

}  // namespace

std::vector<std::string> item_names(const json& facts) {
    std::vector<std::string> names;
    for (const auto& [name, _] : kit_fact(facts, "KIT_ELEMENTS").items()) names.push_back(name);
    return names;
}

std::vector<std::string> parse_items(const json& items, const json& facts) {
    const json& elements = kit_fact(facts, "KIT_ELEMENTS");
    std::vector<std::string> names;
    for (const json& item : entries_of(items)) {
        const std::string given = item.is_string() ? item.get<std::string>() : item.dump();
        std::string name = lower_trim(given);
        if (name.rfind(kKitPrefix, 0) == 0) name = trim_text(name.substr(kKitPrefix.size()));
        if (name.empty()) continue;
        if (!elements.contains(name))
            throw KitRefused("unknown kit item \"" + trim_text(given) + "\"; kit items: " + join(item_names(facts), ", "));
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }
    if (names.empty()) throw KitRefused("no kit items given; kit items: " + join(item_names(facts), ", "));
    return names;
}

std::vector<std::string> parse_actions(const json& read) {
    std::vector<std::string> names;
    if (read.is_null()) return names;
    for (const json& item : entries_of(read)) {
        if (!item.is_string()) throw KitRefused("read takes game action names, not " + item.dump());
        const std::string name = trim_text(item.get<std::string>());
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }
    return names;
}

json press_message(const std::vector<std::string>& names, const json& facts, int hold_frames, bool rewrite,
                   bool on_main, const std::vector<std::string>& read, std::optional<double> value,
                   double press_cap_s) {
    // A plain gem's axis: play_message.h's pad_axis owns the strengths.
    const double plain = pad_axis(facts, "none", std::nullopt);
    json elements = json::array();
    for (const std::string& n : names) {
        const json& e = element_of(facts, n);
        const json strength = get(e, "strength");
        const double v = strength.is_number() ? strength.get<double>() : value.value_or(plain);
        elements.push_back({{"id", e.at("id")}, {"value", v}});
    }
    json message = {{"type", "press"},   {"elements", elements}, {"hold_frames", hold_frames},
                    {"cap_s", press_cap_s}, {"rewrite", rewrite},   {"on_main", on_main}};
    if (!read.empty()) message["read"] = read;
    return message;
}

std::optional<std::string> reply_gap(const json& reply, int groups) {
    if (!reply.is_object()) return "is not an object but " + reply.dump();
    if (groups > 1) {
        const json parts = get(reply, "groups");
        if (!parts.is_array())
            return "has no `groups` list, though the press sent " + std::to_string(groups) + " groups";
        if (parts.size() != static_cast<std::size_t>(groups))
            return "has " + std::to_string(parts.size()) + " `groups` entries for the " + std::to_string(groups) +
                   " groups the press sent";
        for (std::size_t k = 0; k < parts.size(); ++k) {
            std::vector<std::string> missing;
            for (const std::string& c : kPressColumns)
                if (!parts[k].is_object() || !parts[k].contains(c)) missing.push_back(c);
            if (!missing.empty()) return "has no " + join(missing, ", ") + " in `groups` entry " + std::to_string(k);
        }
    }
    std::vector<std::string> missing;
    for (const std::string& c : kPressColumns)
        if (!reply.contains(c)) missing.push_back(c);
    if (!missing.empty()) return "has no " + join(missing, ", ");
    return std::nullopt;
}

std::vector<std::string> seen_lines(const json& reply) {
    if (!reply.is_object() || !reply.contains("seen")) return {};
    std::vector<std::string> read;
    const json r = get(reply, "read");
    if (r.is_array())
        for (const json& a : r) read.push_back(py_text(a));
    std::vector<std::string> lines = {"read back on the kit's player: " + join(read, ", ")};
    const json seen = get(reply, "seen");
    if (seen.is_array())
        for (const json& s : seen)
            lines.push_back("  frame " + py_text(get(s, "frame")) + ": " + py_text(get(s, "action")) + " " +
                            flag_text(get(s, "value")));
    if (!truthy(seen)) lines.push_back("  no reads came back");
    return lines;
}

std::vector<std::string> press_lines(const std::vector<std::string>& names, const json& facts, int hold_frames,
                                     const json& reply, bool show_flags, std::optional<double> value) {
    std::vector<std::string> ids;
    for (const std::string& n : names) ids.push_back(element_of(facts, n).at("id").dump());
    const json down = get(reply, "down_frame");
    const json up = get(reply, "up_frame");
    const std::string frames = down.is_number_integer() && up.is_number_integer()
                                   ? std::to_string(up.get<long long>() - down.get<long long>())
                                   : "?";
    const json down_ms = get(reply, "down_ms");
    const json up_ms = get(reply, "up_ms");
    const std::string held = is_number(down_ms) && is_number(up_ms)
                                 ? g_text(up_ms.get<double>() - down_ms.get<double>()) + " ms"
                                 : "? ms";
    std::vector<std::string> lines = {"pressed " + join(names, ", ") + " (elements " + join(ids, ", ") + ") for " +
                                      std::to_string(hold_frames) + " frames: down at frame " + py_text(down) +
                                      ", up at frame " + py_text(up) + " (" + frames + " frames apart, " + held +
                                      " by the agent's clock)"};
    if (show_flags)
        lines.push_back("rewrite " + flag_text(get(reply, "rewrite")) + ", main thread " +
                        flag_text(get(reply, "on_main")) + " (as the agent ran it)");
    if (value) lines.push_back("pads and kick pressed at value " + ch_facts::py_float_repr(*value));
    const auto seen = seen_lines(reply);
    lines.insert(lines.end(), seen.begin(), seen.end());
    return lines;
}

// ---- ch_kit_watch and ch_kit_status -----------------------------------------------

json watch_message(double seconds, double press_cap_s) {
    return {{"type", "watch"}, {"seconds", seconds}, {"cap_s", seconds + press_cap_s}};
}

std::vector<std::string> watch_lines(const json& reply) {
    std::vector<std::string> readers;
    const json r = get(reply, "readers");
    if (r.is_array())
        for (const json& x : r) readers.push_back(py_text(x));
    const json ticks = get(reply, "ticks");
    std::vector<std::string> lines = {"watched " + py_text(get(reply, "seconds")) + " s: " + py_text(ticks) +
                                      " ticks, frames " + py_text(get(reply, "first_frame")) + " to " +
                                      py_text(get(reply, "last_frame")) + ", readers: " + join(readers, ", ")};
    const json count = get(reply, "true_count");
    const json reads = get(reply, "reads");
    const bool no_reads = !truthy(reads);
    if (count.is_number() && count.get<double>() == 0 && no_reads) {
        if (readers.empty() || !ticks.is_number_integer() || ticks.get<long long>() < 1)
            lines.push_back("FAILED: the watch sampled nothing, so it proves nothing");
        else
            lines.push_back("no key reached a player");
        return lines;
    }
    const std::size_t n = reads.is_array() ? reads.size() : 0;
    lines.push_back("FAILED: a key reached a player: " + py_text(count) + " true reads; the first " +
                    std::to_string(n) + " that turned true:");
    if (reads.is_array())
        for (const json& x : reads)
            lines.push_back("  at " + py_text(get(x, "ms")) + " ms, frame " + py_text(get(x, "frame")) + ": " +
                            py_text(get(x, "who")) + " GetAnyButton true");
    return lines;
}

std::vector<std::string> status_lines(const json& first, const json& second, double seconds, const json& facts) {
    std::vector<std::string> lines = {"frame: " + py_text(get(second, "frame"))};
    const json f0 = get(first, "frame");
    const json f1 = get(second, "frame");
    if (f0.is_number_integer() && f1.is_number_integer() && seconds > 0) {
        const long long d = f1.get<long long>() - f0.get<long long>();
        lines.push_back("frame rate: " + fixed(static_cast<double>(d) / seconds, 1) + " frames a second (" +
                        std::to_string(d) + " frames in " + fixed(seconds, 2) + " s)");
    } else {
        lines.push_back("frame rate: not known (no two frame counts)");
    }
    lines.push_back("game focused: " + flag_text(get(second, "focused")));
    lines.push_back("ignoreInputWhenAppNotInFocus: " + flag_text(get(second, "switch_now")));
    for (const std::string& d : devices(facts)) lines.push_back(device_label(d) + ": " + flag_text(get(second, d + "_now")));
    if (truthy(get(second, "kit_exists")))
        lines.push_back("kit: controller " + py_text(get(second, "kit_id")) + ", tag " + py_text(get(second, "kit_tag")));
    else
        lines.push_back("kit: none tagged " + py_text(get(second, "kit_tag")));
    const json players = get(second, "players");
    if (players.is_array())
        for (const json& p : players)
            lines.push_back("player " + py_text(get(p, "id")) + " " + py_text(get(p, "name")) + ": keyboard " +
                            flag_text(get(p, "has_keyboard")) + ", mouse " + flag_text(get(p, "has_mouse")));
    return lines;
}

// ---- ch_kit_frame_probe -----------------------------------------------------------

namespace {

// The pad the frame probe presses once (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) FRAME_PROBE_ITEM,
// design point 2's probe, task IG2).
const std::string kFrameProbeItem = "green";
// The file the probe's whole reply is saved to in the session folder, with a
// number that makes it new (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) FRAME_PROBE_FILE_PREFIX).
const std::string kFrameProbeFilePrefix = "frame_probe-";
// The probe's three marks in a frame: each kind's word, the reply list that
// holds its rows, and its name in the report (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
// FRAME_PROBE_MARKS). The first two words are where a press can be written;
// kit.ts's frameProbe holds the same words.
struct MarkKind {
    std::string kind;
    std::string key;
    std::string label;
};
const std::vector<MarkKind> kMarks = {{"update", "frames", "GameManager.Update"},
                                      {"input_event", "events", "the input event"},
                                      {"engine", "engine", "the engine update"}};
const std::string kMarkEngine = "engine";
const std::string kMarkInputEvent = "input_event";

std::string mark_label(const std::string& kind) {
    for (const MarkKind& m : kMarks)
        if (m.kind == kind) return m.label;
    return kind;
}

std::string order_text(const std::vector<std::string>& order) {
    std::vector<std::string> labels;
    for (const std::string& k : order) labels.push_back(mark_label(k));
    return join(labels, ", then ");
}

struct Mark {
    double seq = 0;
    double frame = 0;
    std::string kind;
    json row;
};

std::vector<Mark> probe_marks(const json& reply) {
    std::vector<Mark> marks;
    for (const MarkKind& m : kMarks) {
        const json rows = get(reply, m.key);
        if (!rows.is_array()) continue;
        for (const json& row : rows)
            if (row.is_object() && is_number(get(row, "seq")) && is_number(get(row, "frame")))
                marks.push_back({row.at("seq").get<double>(), row.at("frame").get<double>(), m.kind, row});
    }
    return marks;
}

std::optional<std::size_t> index_of(const json& names, const std::string& action) {
    if (!names.is_array()) return std::nullopt;
    for (std::size_t i = 0; i < names.size(); ++i)
        if (names[i] == json(action)) return i;
    return std::nullopt;
}

bool read_true(const json& row, std::size_t at) {
    const json read = get(row, "read");
    return read.is_array() && read.size() > at && read[at] == json(true);
}

void mark_lines(const json& reply, const std::string& write_at, const json& down, const std::string& action,
                std::vector<std::string>& lines, std::vector<std::string>& failed) {
    // Where the press was written: only at the mark write_at names.
    const json said = get(reply, "write_at");
    std::vector<std::string> writers;
    for (const MarkKind& m : kMarks) {
        const json rows = get(reply, m.key);
        bool wrote = false;
        if (rows.is_array())
            for (const json& row : rows)
                if (row.is_object() && !get(row, "wrote").is_null()) wrote = true;
        if (wrote) writers.push_back(m.kind);
    }
    std::vector<std::string> made_labels;
    for (const std::string& w : writers) made_labels.push_back(mark_label(w));
    const std::string made = made_labels.empty() ? "no mark" : join(made_labels, ", ");
    const auto& ats = frame_probe_write_ats();
    if (std::find(ats.begin(), ats.end(), write_at) != ats.end())
        lines.push_back("press written at: asked for " + mark_label(write_at) + "; made at " + made);
    else
        lines.push_back("press written at: asked for '" + write_at + "'; made at " + made);
    if (said != json(write_at))
        failed.push_back("write place (the reply says write_at " + said.dump() + ", the probe asked for '" + write_at +
                         "')");
    else if (writers != std::vector<std::string>{write_at})
        failed.push_back("write place (made at " + made + ", not only at " + mark_label(write_at) + ")");

    // The order of the marks in each frame, from their running numbers.
    const std::vector<Mark> marks = probe_marks(reply);
    std::map<double, int> seq_count;
    for (const Mark& m : marks) ++seq_count[m.seq];
    std::vector<double> twice;
    for (const auto& [s, n] : seq_count)
        if (n > 1) twice.push_back(s);
    std::vector<Mark> by_seq = marks;
    std::stable_sort(by_seq.begin(), by_seq.end(), [](const Mark& a, const Mark& b) { return a.seq < b.seq; });
    // The running number counts up through the run, so by it the frames never
    // go back; a mark that does has a wrong frame or a wrong number.
    std::vector<double> backwards;
    for (std::size_t i = 1; i < by_seq.size(); ++i)
        if (by_seq[i].frame < by_seq[i - 1].frame) backwards.push_back(by_seq[i].seq);
    std::map<double, std::vector<Mark>> by_frame;
    for (const Mark& m : marks) by_frame[m.frame].push_back(m);
    std::vector<std::pair<double, std::string>> lacking;
    for (const auto& [f, ms] : by_frame) {
        for (const MarkKind& k : kMarks) {
            if (std::none_of(ms.begin(), ms.end(), [&](const Mark& m) { return m.kind == k.kind; })) {
                lacking.push_back({f, k.kind});
                break;
            }
        }
    }
    std::vector<std::pair<std::vector<std::string>, std::vector<double>>> orders;  // in first-seen order
    for (const auto& [f, ms] : by_frame) {
        std::vector<Mark> sorted = ms;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Mark& a, const Mark& b) { return a.seq < b.seq; });
        std::vector<std::string> order;
        for (const Mark& m : sorted) order.push_back(m.kind);
        auto it = std::find_if(orders.begin(), orders.end(), [&](const auto& o) { return o.first == order; });
        if (it == orders.end())
            orders.push_back({order, {f}});
        else
            it->second.push_back(f);
    }
    const std::size_t frame_count = by_frame.size();
    if (by_frame.empty()) {
        lines.push_back("mark order: not stated, the reply holds no marks");
        failed.push_back("mark order (no marks)");
    } else if (!twice.empty()) {
        lines.push_back("mark order: not stated, " + std::to_string(twice.size()) +
                        " running numbers are held by more than one mark (first: " + num_text(twice[0]) + ")");
        failed.push_back("mark order (" + std::to_string(twice.size()) + " running numbers held twice)");
    } else if (!backwards.empty()) {
        lines.push_back("mark order: not stated, " + std::to_string(backwards.size()) +
                        " marks sit on an earlier frame than the mark before them by running number (first: "
                        "running number " +
                        num_text(backwards[0]) + ")");
        failed.push_back("mark order (" + std::to_string(backwards.size()) + " marks out of frame order)");
    } else if (!lacking.empty()) {
        lines.push_back("mark order: not stated, " + std::to_string(lacking.size()) + " of " +
                        std::to_string(frame_count) + " frames lack a mark (first: frame " +
                        num_text(lacking[0].first) + " has no mark at " + mark_label(lacking[0].second) + ")");
        failed.push_back("mark order (" + std::to_string(lacking.size()) + " of " + std::to_string(frame_count) +
                         " frames lack a mark)");
    } else if (orders.size() == 1) {
        lines.push_back("mark order on all " + std::to_string(frame_count) + " frames: " + order_text(orders[0].first));
    } else {
        // Most frames first; Python's sort is stable, so ties keep first-seen order.
        auto ranked = orders;
        std::stable_sort(ranked.begin(), ranked.end(),
                         [](const auto& a, const auto& b) { return a.second.size() > b.second.size(); });
        std::vector<std::string> parts;
        for (const auto& [order, fs] : ranked)
            parts.push_back(order_text(order) + " on " + std::to_string(fs.size()) + " frames (first: frame " +
                            num_text(fs[0]) + ")");
        lines.push_back("mark order: " + std::to_string(orders.size()) + " different orders over " +
                        std::to_string(frame_count) + " frames: " + join(parts, "; "));
        failed.push_back("mark order (" + std::to_string(orders.size()) +
                         " different orders, not one on every frame)");
    }

    // How many engine marks each frame held, and from how many engines.
    std::vector<Mark> engine_rows;
    for (const Mark& m : marks)
        if (m.kind == kMarkEngine) engine_rows.push_back(m);
    std::map<long long, std::vector<double>> counts;
    for (const auto& [f, ms] : by_frame)
        counts[std::count_if(ms.begin(), ms.end(), [](const Mark& m) { return m.kind == kMarkEngine; })].push_back(f);
    std::set<std::string> engines;
    for (const Mark& m : engine_rows) engines.insert(get(m.row, "engine").dump());
    if (!by_frame.empty()) {
        std::vector<std::string> parts;
        for (const auto& [n, fs] : counts)
            parts.push_back(std::to_string(n) + " on " + std::to_string(fs.size()) + " frames" +
                            (counts.size() == 1 ? std::string() : " (first: frame " + num_text(fs[0]) + ")"));
        lines.push_back("engine marks per frame: " + join(parts, ", ") + "; from " + std::to_string(engines.size()) +
                        " engines");
    }

    // The frame the pad first read pressed at the engine mark.
    std::optional<double> pressed_frame;
    const auto at = index_of(get(reply, "read"), action);
    if (is_number(down) && at) {
        std::vector<Mark> sorted = engine_rows;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Mark& a, const Mark& b) { return a.seq < b.seq; });
        for (const Mark& m : sorted)
            if (m.frame >= down.get<double>() && read_true(m.row, *at)) {
                pressed_frame = m.frame;
                break;
            }
    }
    if (!is_number(down)) {
        lines.push_back(action + " at the engine mark: no press was written");
    } else if (!pressed_frame) {
        lines.push_back(action + " at the engine mark: never read pressed");
        failed.push_back("engine read-back (" + action + " never read pressed at the engine mark)");
    } else {
        lines.push_back(action + " at the engine mark: first read pressed on frame " + num_text(*pressed_frame) +
                        " (frames after the down frame: " + num_text(*pressed_frame - down.get<double>()) + ")");
    }

    // Whether the time handed to the engine equalled the songTime read at the
    // frame's first input event: if so, the judging clock was known when the
    // event fired.
    std::map<double, bool> known;
    for (const auto& [f, ms] : by_frame) {
        std::vector<Mark> events;
        std::vector<json> times;
        for (const Mark& m : ms) {
            if (m.kind == kMarkInputEvent) events.push_back(m);
            if (m.kind == kMarkEngine) times.push_back(get(m.row, "time_s"));
        }
        std::stable_sort(events.begin(), events.end(), [](const Mark& a, const Mark& b) { return a.seq < b.seq; });
        if (events.empty() || times.empty() || !is_number(get(events[0].row, "song_time_s"))) continue;
        const double song = events[0].row.at("song_time_s").get<double>();
        known[f] = std::all_of(times.begin(), times.end(),
                               [&](const json& t) { return is_number(t) && t.get<double>() == song; });
    }
    if (!known.empty()) {
        const auto yes = std::count_if(known.begin(), known.end(), [](const auto& k) { return k.second; });
        std::string line = "engine time equal to the songTime read at the input event: on " + std::to_string(yes) +
                           " of " + std::to_string(known.size()) + " frames";
        if (pressed_frame && known.count(*pressed_frame))
            line += "; on frame " + num_text(*pressed_frame) + ", where " + action +
                    " first read pressed: " + (known[*pressed_frame] ? "yes" : "no");
        lines.push_back(line);
    } else {
        lines.push_back("engine time equal to the songTime read at the input event: no frame holds both");
    }

    // The threads the marks ran on, for information.
    std::map<std::string, std::vector<std::string>> threads;
    std::set<std::string> every;
    for (const MarkKind& k : kMarks) {
        std::set<std::string> ts;
        for (const Mark& m : marks)
            if (m.kind == k.kind) ts.insert(py_text(get(m.row, "thread")));
        threads[k.kind] = std::vector<std::string>(ts.begin(), ts.end());
        every.insert(ts.begin(), ts.end());
    }
    if (every.size() == 1) {
        lines.push_back("threads: every mark ran on thread " + *every.begin());
    } else {
        std::vector<std::string> parts;
        for (const MarkKind& k : kMarks)
            parts.push_back(k.label + " on " + (threads[k.kind].empty() ? std::string("none") : join(threads[k.kind], ", ")));
        lines.push_back("threads: " + join(parts, "; "));
    }
}

std::optional<double> first_pressed(const std::vector<json>& rows, double down,
                                    const std::function<bool(const json&)>& pressed) {
    for (const json& row : rows) {
        const json frame = get(row, "frame");
        if (is_number(frame) && frame.get<double>() >= down && pressed(row)) return frame.get<double>();
    }
    return std::nullopt;
}

}  // namespace

std::string frame_probe_action(const json& facts) {
    const std::string id = element_of(facts, kFrameProbeItem).at("id").dump();
    return kit_fact(facts, "KIT_BINDINGS").at(id).at(1).get<std::string>();
}

const std::vector<std::string>& frame_probe_write_ats() {
    static const std::vector<std::string> ats = {kMarks[0].kind, kMarks[1].kind};
    return ats;
}

json frame_probe_message(double seconds, unsigned long long clock_addr, const std::string& write_at,
                         const json& facts, int hold_frames, double press_cap_s) {
    const json press = press_message({kFrameProbeItem}, facts, hold_frames, false, false, {}, std::nullopt, press_cap_s);
    return {{"type", "frame_probe"},
            {"seconds", seconds},
            {"clock_addr", clock_addr},
            {"elements", press.at("elements")},
            {"read", json::array({frame_probe_action(facts)})},
            {"write_at", write_at},
            {"hold_frames", hold_frames},
            {"cap_s", seconds + press_cap_s}};
}

std::string save_frame_probe(const json& reply, const std::string& folder) {
    int n = 1;
    auto path_of = [&](int k) { return hydra::join_folder(folder, kFrameProbeFilePrefix + std::to_string(k) + ".json"); };
    while (hydra::file_exists_utf8(path_of(n))) ++n;
    const std::string path = path_of(n);
    std::FILE* f = hydra::fopen_utf8(path, L"wb");
    if (f == nullptr) return "rows not saved: cannot create " + path;
    const std::string text = reply.dump();
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    const bool closed = std::fclose(f) == 0;
    if (!ok || !closed) return "rows not saved: writing " + path + " failed";
    return "rows saved to " + path;
}

std::vector<std::string> frame_probe_lines(const json& reply, unsigned long long clock_addr,
                                           const std::string& saved_line, const std::string& write_at,
                                           const json& facts) {
    char addr[32];
    std::snprintf(addr, sizeof addr, "%#llx", clock_addr);
    std::vector<std::string> lines = {std::string("frame probe on the engine clock at ") + addr};
    std::vector<std::string> failed;
    std::vector<json> rows;
    const json all = get(reply, "frames");
    if (all.is_array())
        for (const json& r : all)
            if (r.is_object()) rows.push_back(r);
    std::vector<json> frames;
    for (const json& r : rows) frames.push_back(get(r, "frame"));
    const bool all_numbers = std::all_of(frames.begin(), frames.end(), [](const json& f) { return is_number(f); });
    if (!rows.empty() && all_numbers)
        lines.push_back("rows: " + std::to_string(rows.size()) + ", frames " + py_text(frames.front()) + " to " +
                        py_text(frames.back()) + "; " + saved_line);
    else
        lines.push_back("rows: " + std::to_string(rows.size()) + "; " + saved_line);

    // The hook ran on every frame: each row's frame is one above the last.
    std::vector<std::pair<json, json>> breaks;
    for (std::size_t i = 1; i < frames.size(); ++i) {
        const json& a = frames[i - 1];
        const json& b = frames[i];
        if (!(is_number(a) && is_number(b) && b.get<double>() - a.get<double>() == 1)) breaks.push_back({a, b});
    }
    const std::size_t steps = frames.empty() ? 0 : frames.size() - 1;
    if (rows.size() < 2) {
        lines.push_back("frame steps: none to check in " + std::to_string(rows.size()) + " rows");
        failed.push_back("too few rows to check the frame steps");
    } else if (!breaks.empty()) {
        const std::string where =
            breaks.size() == 1
                ? "frame " + py_text(breaks[0].first) + " to " + py_text(breaks[0].second)
                : "first frame " + py_text(breaks[0].first) + " to " + py_text(breaks[0].second) + ", last frame " +
                      py_text(breaks.back().first) + " to " + py_text(breaks.back().second);
        lines.push_back("frame steps: " + std::to_string(breaks.size()) + " of " + std::to_string(steps) +
                        " did not rise by exactly 1 (" + where + ")");
        failed.push_back("frame steps (" + std::to_string(breaks.size()) + " of " + std::to_string(steps) +
                         " did not rise by exactly 1)");
    } else {
        lines.push_back("frame steps: all " + std::to_string(steps) + " rose by exactly 1");
    }

    // The frame rate over the rows' wall span, for information only.
    if (rows.size() >= 2 && is_number(frames.front()) && is_number(frames.back()) &&
        is_number(get(rows.front(), "wall_ms")) && is_number(get(rows.back(), "wall_ms")) &&
        get(rows.back(), "wall_ms").get<double>() > get(rows.front(), "wall_ms").get<double>()) {
        const double advanced = frames.back().get<double>() - frames.front().get<double>();
        const double span_ms = get(rows.back(), "wall_ms").get<double>() - get(rows.front(), "wall_ms").get<double>();
        lines.push_back("frame rate: " + fixed(advanced / (span_ms / 1000.0), 1) + " frames a second (" +
                        num_text(advanced) + " frames in " + num_text(span_ms) +
                        " ms of wall time); not part of the pass line");
    } else {
        lines.push_back("frame rate: not measurable; not part of the pass line");
    }

    // The one press: the frame it went down on and the first frame each read
    // saw it pressed.
    const json down = get(reply, "down_frame");
    const std::string action = frame_probe_action(facts);
    if (!is_number(down)) {
        lines.push_back("press: never written (down_frame " + py_text(down) + ", up_frame " +
                        py_text(get(reply, "up_frame")) + ")");
        failed.push_back("read-back (the press was never written)");
    } else {
        lines.push_back("press: down on frame " + py_text(down) + ", up on frame " + py_text(get(reply, "up_frame")));
        const double d = down.get<double>();
        std::optional<double> own;
        if (const auto at = index_of(get(reply, "read"), action))
            own = first_pressed(rows, d, [&](const json& row) { return read_true(row, *at); });
        const std::optional<double> any =
            first_pressed(rows, d, [](const json& row) { return get(row, "any_button") == json(true); });
        const std::vector<std::pair<std::string, std::optional<double>>> both = {{action + " read-back", own},
                                                                                 {"any_button", any}};
        for (const auto& [label, frame] : both) {
            if (!frame)
                lines.push_back(label + ": never read pressed");
            else
                lines.push_back(label + ": first read pressed on frame " + num_text(*frame) +
                                " (frames after the down frame: " + num_text(*frame - d) + ")");
        }
        if (!own) failed.push_back("read-back (" + action + " never read pressed)");
    }

    // The engine clock against songTime, on each frame that holds both.
    std::vector<double> gaps;
    for (const json& r : rows)
        if (is_number(get(r, "engine_clock_s")) && is_number(get(r, "song_time_s")))
            gaps.push_back((r.at("engine_clock_s").get<double>() - r.at("song_time_s").get<double>()) * 1000.0);
    if (!gaps.empty()) {
        std::vector<double> sorted = gaps;
        std::sort(sorted.begin(), sorted.end());
        const std::size_t mid = sorted.size() / 2;
        const double median = sorted.size() % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2;
        lines.push_back("engine clock minus songTime over " + std::to_string(gaps.size()) + " frames: smallest " +
                        fixed(sorted.front(), 3) + " ms, median " + fixed(median, 3) + " ms, largest " +
                        fixed(sorted.back(), 3) + " ms");
    } else {
        lines.push_back("engine clock minus songTime: no frame holds both");
    }

    // hook_out covers all three marks' hooks, each named in hooks_out.
    const json hook_out = get(reply, "hook_out");
    const json each = get(reply, "hooks_out").is_object() ? get(reply, "hooks_out") : json::object();
    auto state = [&](const std::string& kind) {
        const json v = get(each, kind);
        return v == json(true) ? "out" : (v == json(false) ? "still in" : "not reported");
    };
    std::vector<std::string> parts;
    std::vector<std::string> left;
    for (const MarkKind& m : kMarks) {
        parts.push_back(m.label + " " + state(m.kind));
        if (get(each, m.kind) != json(true)) left.push_back(m.label + " " + state(m.kind));
    }
    lines.push_back("hook_out: " + py_text(hook_out) + " (" + join(parts, ", ") + ")");
    if (hook_out != json(true) || !left.empty())
        failed.push_back("hook (not out after the probe: " +
                         (left.empty() ? std::string("hook_out is not true") : join(left, ", ")) + ")");
    const json unhook_error = get(reply, "unhook_error");
    if (!unhook_error.is_null()) {
        lines.push_back("taking the hooks out failed: " + py_text(unhook_error));
        failed.push_back("unhook (" + py_text(unhook_error) + ")");
    }
    const json failure = get(reply, "failure");
    lines.push_back("failure: " + (failure.is_null() ? std::string("none") : py_text(failure)));
    if (!failure.is_null()) failed.push_back("fault (" + py_text(failure) + ")");
    lines.push_back("managers: " + py_text(get(reply, "managers")) + "; probe wall time: " +
                    py_text(get(reply, "wall_ms")) + " ms");

    mark_lines(reply, write_at, down, action, lines, failed);

    if (!failed.empty())
        lines.push_back("FAIL against the frame probe's pass line: " + join(failed, "; "));
    else
        lines.push_back("PASS against the frame probe's pass line: every frame stepped by 1, every frame held its "
                        "marks in one order, the press was written only at " +
                        mark_label(write_at) + " and read back as pressed, no fault, and every hook is out");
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
    // The Python refused a setup before ch_attach, ahead of every other check.
    if (!state_attached()) return kNotAttached;
    if (kit_ready()) return already_set_up(facts);
    // The game's Documents folder: ch_machine::game_documents_dir owns it.
    const std::string settings =
        (std::filesystem::u8path(ch_machine::game_documents_dir()) / game_files::kSettings).u8string();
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
    o.agent_path = kit_agent_path();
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

// ch_kit_setup's reply for `player`; none means KIT_PLAYER. The caller holds
// tools_lock.
std::string setup_text(const std::optional<std::string>& player) {
    const json facts = read_json(kit_facts_path());
    const std::string kit_player = kit_fact(facts, "KIT_PLAYER").get<std::string>();
    if (player)
        return "kit player: \"" + *player + "\" as given (KIT_PLAYER is " + kit_player + ")\n" + setup(*player);
    return setup(kit_player);
}

// A whole number and a flag from run_limits.json, by name; each throws
// naming the entry when it is missing, has no source, or is not that kind.
// A flag is held as 0 (off) or 1 (on), because every run_limits.json entry
// that is not a list reads as a number (test_ch_machine.cpp checks it).
int limit_whole(const std::string& name) {
    return static_cast<int>(ch_machine::RunLimits::load(run_limits_path()).whole(name));
}

bool limit_flag(const std::string& name) {
    const long long v = ch_machine::RunLimits::load(run_limits_path()).whole(name);
    if (v != 0 && v != 1) throw std::runtime_error(run_limits_path() + ": entry \"" + name + "\" is not 0 or 1");
    return v == 1;
}

// The refusal for `seconds` that is not a number above 0 or is above `most`.
std::optional<std::string> seconds_refusal(const json& seconds, const Cap& most) {
    if (!seconds.is_number() || !std::isfinite(seconds.get<double>()) || !(seconds.get<double>() > 0))
        return "seconds is a number above 0, not " + seconds.dump();
    if (seconds.get<double>() > most.seconds)
        return "seconds is at most " + g_text(most.seconds) + " (" + most.name + "), not " + seconds.dump();
    return std::nullopt;
}

PressResult refused(std::string text) { return PressResult{false, std::move(text)}; }

PressResult press(const json& args) {
    const json facts = read_json(kit_facts_path());
    std::vector<std::string> names;
    std::vector<std::string> actions;
    try {
        names = parse_items(get(args, "items"), facts);
        actions = parse_actions(get(args, "read"));
    } catch (const KitRefused& e) {
        return refused(e.what());
    }
    const json hold_arg = get(args, "hold_frames");
    const int hold = hold_arg.is_null() ? limit_whole("KIT_HOLD_FRAMES") : 0;
    if (!hold_arg.is_null() && (!hold_arg.is_number_integer() || hold_arg.get<long long>() < 1))
        return refused("hold_frames is a whole number of 1 or more, not " + hold_arg.dump());
    const int hold_frames = hold_arg.is_null() ? hold : static_cast<int>(hold_arg.get<long long>());
    for (const char* what : {"rewrite", "on_main"}) {
        const json flag = get(args, what);
        if (!flag.is_null() && !flag.is_boolean())
            return refused(std::string(what) + " is true, false or left out, not " + flag.dump());
    }
    const json value_arg = get(args, "value");
    if (!value_arg.is_null() &&
        (!value_arg.is_number() || value_arg.get<double>() < 0 || value_arg.get<double>() > 1))
        return refused("value is a number from 0 to 1 or left out, not " + value_arg.dump());
    if (!kit_ready()) return refused("the kit is not set up; call ch_kit_setup first");
    if (play_running()) return refused(kPlayRunning);
    const json rewrite = get(args, "rewrite");
    const json on_main = get(args, "on_main");
    const std::optional<double> value =
        value_arg.is_null() ? std::nullopt : std::optional<double>(value_arg.get<double>());
    const Cap c = cap("KIT_PRESS_CAP_S");
    const json message =
        press_message(names, facts, hold_frames, rewrite.is_null() ? limit_flag("KIT_REWRITE") : rewrite.get<bool>(),
                      on_main.is_null() ? limit_flag("KIT_PRESS_ON_MAIN") : on_main.get<bool>(), actions, value,
                      c.seconds);
    json reply;
    try {
        reply = kit_request(message, c);
    } catch (const KitNotReady& e) {
        return refused(e.what());
    } catch (const SessionError& e) {
        std::vector<std::string> lines = {std::string("press failed: ") + e.what() + cap_note(e, c)};
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
        return refused(reply_text(lines));
    }
    if (const auto gap = reply_gap(reply, 1))
        return refused(reply_text({"press failed: the kit's reply to the press " + *gap}));
    return PressResult{true, reply_text(press_lines(names, facts, hold_frames, reply,
                                                    !rewrite.is_null() || !on_main.is_null(), value))};
}

std::string watch(const json& args) {
    const json seconds = get(args, "seconds");
    if (auto refusal = seconds_refusal(seconds, cap("KIT_WATCH_MAX_S"))) return *refusal;
    if (!kit_ready()) return "the kit is not set up; call ch_kit_setup first";
    // The kit's own presses read true, so a watch during a play says nothing.
    if (play_running()) return kPlayRunning;
    const Cap press_cap = cap("KIT_PRESS_CAP_S");
    const double s = seconds.get<double>();
    const Cap c{"seconds plus KIT_PRESS_CAP_S", s + press_cap.seconds};
    json reply;
    try {
        reply = kit_request(watch_message(s, press_cap.seconds), c);
    } catch (const KitNotReady& e) {
        return e.what();
    } catch (const SessionError& e) {
        std::vector<std::string> lines = {std::string("watch failed: ") + e.what() + cap_note(e, c)};
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
        return reply_text(lines);
    }
    return reply_text(watch_lines(reply));
}

std::string status() {
    const json facts = read_json(kit_facts_path());
    std::vector<std::string> lines;
    // The last line is the foreground watch's count, whatever the kit says.
    auto with_foreground = [&lines] {
        const std::optional<std::string> fg = run_state::foreground_line();
        lines.push_back(fg ? *fg : "foreground: no watch (the server did not start the game)");
        return reply_text(lines);
    };
    if (!kit_owner::held()) {
        lines.push_back("kit agent: not attached; call ch_kit_setup");
        return with_foreground();
    }
    // A held agent the game or a detach dropped says why, as the Python's did.
    if (const std::optional<std::string> gone = kit_owner::held_gone_reason()) {
        lines.push_back("kit agent: not attached (" + *gone + "); call ch_kit_setup");
        return with_foreground();
    }
    const json message = {{"type", "status"}, {"tag", kit_fact(facts, "KIT_TAG")}};
    const Cap status_cap = cap("READ_CAP_S");
    const Cap window = cap("KIT_RATE_WINDOW_S");
    try {
        const json first = kit_owner::owner_request(message, status_cap);
        const auto t0 = std::chrono::steady_clock::now();
        // The rate window is a wait with nothing to wait for: it runs to its cap.
        wait_capped(window, [] { return false; });
        const json second = kit_owner::owner_request(message, status_cap);
        const auto t1 = std::chrono::steady_clock::now();
        const auto more = status_lines(first, second, std::chrono::duration<double>(t1 - t0).count(), facts);
        lines.insert(lines.end(), more.begin(), more.end());
    } catch (const KitNotReady&) {
        lines.push_back("kit agent: not attached; call ch_kit_setup");
    } catch (const SessionError& e) {
        lines.push_back(std::string("status failed: ") + e.what() + cap_note(e, status_cap));
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
    }
    return with_foreground();
}

// The playing song's engine clock address: the engine the run's capped
// search finds (read_tools.h's find_engine_fresh, ENGINE_SEARCH_CAP_S) plus
// OFF_SONG_CLOCK from kit_facts.json, the same sum the play message carries
// (play_message.cpp). Throws GameMemoryError when the search finds none.
unsigned long long find_clock_addr(const json& facts) {
    const json& offset = kit_fact(facts, "OFF_SONG_CLOCK");
    if (!offset.is_string()) throw std::runtime_error("kit_facts.json: OFF_SONG_CLOCK is not a hex text");
    return find_engine_fresh(cap("ENGINE_SEARCH_CAP_S")) + std::stoull(offset.get<std::string>(), nullptr, 16);
}

std::string frame_probe(const json& args) {
    const json facts = read_json(kit_facts_path());
    const json seconds = get(args, "seconds").is_null() ? json(cap("FRAME_PROBE_SECONDS").seconds) : get(args, "seconds");
    if (auto refusal = seconds_refusal(seconds, cap("FRAME_PROBE_SECONDS"))) return *refusal;
    const json write_at = get(args, "write_at");
    const auto& ats = frame_probe_write_ats();
    if (!write_at.is_string() || std::find(ats.begin(), ats.end(), write_at.get<std::string>()) == ats.end()) {
        std::vector<std::string> words;
        for (const std::string& w : ats) words.push_back("'" + w + "'");
        return "write_at is required, " + join(words, " or ") + " (where the probe writes its press), not " +
               (write_at.is_null() ? std::string("None") : write_at.dump());
    }
    if (!kit_ready()) return "the kit is not set up; call ch_kit_setup first";
    if (play_running()) return kPlayRunning;
    unsigned long long clock_addr = 0;
    try {
        clock_addr = find_clock_addr(facts);
    } catch (const std::exception& e) {
        return std::string("frame probe: no engine found: ") + e.what();
    }
    const Cap press_cap = cap("KIT_PRESS_CAP_S");
    const double s = seconds.get<double>();
    const json message = frame_probe_message(s, clock_addr, write_at.get<std::string>(), facts,
                                             limit_whole("KIT_HOLD_FRAMES"), press_cap.seconds);
    const Cap c{"seconds plus KIT_PRESS_CAP_S", s + press_cap.seconds};
    json reply;
    try {
        reply = kit_request(message, c);
    } catch (const KitNotReady& e) {
        return e.what();
    } catch (const SessionError& e) {
        std::vector<std::string> lines = {std::string("frame probe failed: ") + e.what() + cap_note(e, c)};
        const auto f = fault_lines(e.reply());
        lines.insert(lines.end(), f.begin(), f.end());
        return reply_text(lines);
    }
    const std::optional<std::string> folder = run_state::session_dir();
    const std::string saved = folder ? save_frame_probe(reply, *folder) : "rows not saved: no run is open, so there is no session folder";
    return reply_text(frame_probe_lines(reply, clock_addr, saved, write_at.get<std::string>(), facts));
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
                    const std::optional<std::string> player =
                        args.contains("player") && args["player"].is_string()
                            ? std::optional<std::string>(args["player"].get<std::string>())
                            : std::nullopt;
                    return mcp::ToolResult::ok(setup_text(player));
                }});
    r.add_tool({"ch_kit_teardown",
                "Clear the kit's elements, remove the kit, destroy it and every placeholder, give every player "
                "back the keyboard and mouse flags setup recorded, put the Rewired devices and the switch back, "
                "print each check, and detach the kit agent.",
                {{"type", "object"}, {"properties", json::object()}},
                nullptr,
                [](const json&) { return mcp::ToolResult::ok(teardown()); }});
    const json text_or_list = json::object(
        {{"anyOf", json::array({json{{"type", "string"}}, json{{"type", "array"}, {"items", json{{"type", "string"}}}}})}});
    r.add_tool({"ch_kit_press",
                "Press one chord of kit items, such as \"green,kick\" or \"start\", and print the frames it went "
                "down and came up on. `items` names KIT_ELEMENTS entries of kit_facts.json, with or without the "
                "kit: prefix. `hold_frames` is how many game frames the press holds (KIT_HOLD_FRAMES when left "
                "out); `rewrite` and `on_main` set the press's rewrite and thread (KIT_REWRITE and "
                "KIT_PRESS_ON_MAIN when left out). `read` names game actions, such as \"Green\", that the agent "
                "reads back on the kit's player during the hold. `value` is the axis value of the pads and the "
                "kick, from 0 to 1; left out, they press as plain gems. Start and Select always press at their "
                "strength.",
                {{"type", "object"},
                 {"properties",
                  {{"items", text_or_list},
                   {"hold_frames", {{"type", "integer"}}},
                   {"rewrite", {{"type", "boolean"}}},
                   {"on_main", {{"type", "boolean"}}},
                   {"read", text_or_list},
                   {"value", {{"type", "number"}}}}},
                 {"required", json::array({"items"})}},
                nullptr,
                [](const json& args) { return mcp::ToolResult::ok(press_items(args).text); }});
    r.add_tool({"ch_kit_status",
                "The kit agent's status: the frame count, the frame rate over KIT_RATE_WINDOW_S, whether the game "
                "has focus, the switch, each KIT_DEVICES device, the kit, and each player's keyboard and mouse "
                "flags.",
                {{"type", "object"}, {"properties", json::object()}},
                nullptr,
                [](const json&) {
                    std::lock_guard<std::mutex> g(tools_lock);
                    return mcp::ToolResult::ok(status());
                }});
    r.add_tool({"ch_kit_watch",
                "For `seconds`, have the kit agent read GetAnyButton on every Rewired player and on its "
                "controllers, and print whether any read came true: a true read means a key or button reached a "
                "player. A `seconds` above KIT_WATCH_MAX_S is refused.",
                {{"type", "object"}, {"properties", {{"seconds", {{"type", "number"}}}}}, {"required", json::array({"seconds"})}},
                nullptr,
                [](const json& args) {
                    std::lock_guard<std::mutex> g(tools_lock);
                    return mcp::ToolResult::ok(watch(args));
                }});
    r.add_tool({"ch_kit_frame_probe",
                "The frame probe: find the playing song's engine, then have the kit agent log three marks in each "
                "frame for `seconds`, press the probe's pad once from the mark `write_at` names and read it back, "
                "save the reply to the session folder and print the report against the probe's pass line. "
                "`seconds` and `write_at` are required; `write_at` is \"update\" or \"input_event\". A `seconds` "
                "above FRAME_PROBE_SECONDS is refused.",
                {{"type", "object"},
                 {"properties", {{"seconds", {{"type", "number"}}}, {"write_at", {{"type", "string"}}}}},
                 {"required", json::array({"seconds", "write_at"})}},
                nullptr,
                [](const json& args) {
                    std::lock_guard<std::mutex> g(tools_lock);
                    return mcp::ToolResult::ok(frame_probe(args));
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

const char* const kPlayRunning = "a play session is running; call ch_play_stop first";

PressResult press_items(const json& args) {
    std::lock_guard<std::mutex> g(tools_lock);
    return press(args);
}

std::string kit_agent_path() { return (std::filesystem::u8path(CH_AGENT_DIR) / "kit.js").u8string(); }

RunSetup setup_for_run(const std::optional<std::string>& player) {
    std::lock_guard<std::mutex> g(tools_lock);
    const bool was_ready = kit_ready();
    RunSetup out;
    out.text = setup_text(player);
    out.built = !was_ready && kit_ready();
    return out;
}

std::string teardown() {
    std::lock_guard<std::mutex> g(tools_lock);
    if (play_running()) return kPlayRunning;
    if (!kit_owner::held()) return "no kit agent attached; nothing to tear down";
    return reply_text(teardown_and_detach(read_json(kit_facts_path())));
}

}  // namespace ch_host::kit
