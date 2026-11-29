// The method watch. See method_watch.h; the Python it replaces is
// tools/ch_mcp/method_watch.py (removed; git show b205e16ed:tools/ch_mcp/method_watch.py).

#include "method_watch.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>

#include "agent_stamp.h"
#include "core/winstr.h"
#include "read_tools.h"
#include "run_state.h"
#include "session.h"
#include "text.h"
#include "tools.h"
#include "trace_tools.h"
#include "waits.h"

namespace ch_host::method_watch {

using nlohmann::json;

namespace {

// The hook kinds the candidate file may give a class; its "hook_kinds" says
// what each means, and menuhooks.ts acts on them.
const char* const kHookAll = "all";
const char* const kHookListed = "listed";
const char* const kHookByName = "by_name";

bool is_hook_kind(const json& v) {
    return v.is_string() && (v == kHookAll || v == kHookListed || v == kHookByName);
}

// An RVA as the candidate file writes it, a hex string like "0x8D090".
std::int64_t parse_rva(const json& text) {
    const std::string t = text.is_string() ? text.get<std::string>() : std::string();
    if (t.size() < 3 || t[0] != '0' || (t[1] != 'x' && t[1] != 'X'))
        throw CandidatesError("an RVA must be a hex string like 0x8D090, not " + text.dump());
    try {
        size_t used = 0;
        const long long v = std::stoll(t.substr(2), &used, 16);
        if (used != t.size() - 2) throw std::invalid_argument("trailing text");
        return v;
    } catch (const std::exception&) {
        throw CandidatesError("an RVA must be a hex string like 0x8D090, not " + text.dump());
    }
}

// One way to print an RVA, whether it came from the file or the agent.
std::string rva_text(const json& rva) {
    const std::int64_t v = rva.is_string() ? parse_rva(rva) : rva.get<std::int64_t>();
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(v));
    return buf;
}

std::string str_or_empty(const json& entry, const char* key) {
    const auto it = entry.find(key);
    return (it != entry.end() && it->is_string()) ? it->get<std::string>() : std::string();
}

// The class's namespace and name, as an image looks it up.
std::string full_name(const json& entry) {
    const std::string ns = str_or_empty(entry, "namespace");
    const std::string name = entry.at("class").get<std::string>();
    return ns.empty() ? name : ns + "." + name;
}

const ch_facts::Class& facts_class(const std::vector<ch_facts::Class>& classes, const json& entry) {
    const std::string name = entry.at("class").get<std::string>();
    const std::string ns = str_or_empty(entry, "namespace");
    const ch_facts::Class* found = nullptr;
    int count = 0;
    for (const ch_facts::Class& c : classes) {
        if (c.name == name && c.ns == ns) {
            found = &c;
            ++count;
        }
    }
    if (count != 1)
        throw CandidatesError(full_name(entry) + " matched " + std::to_string(count) + " classes in the dump's facts");
    return *found;
}

// The addresses an entry's class leaves unhooked: for an "all" class, each
// of its own addresses in `shared`. A listed or by_name class names its
// methods, so none of them is skipped.
std::vector<std::int64_t> skip_rvas(const std::vector<ch_facts::Class>& classes, const json& entry,
                                    const std::set<std::int64_t>& shared) {
    if (entry.at("hook") != kHookAll) return {};
    std::set<std::int64_t> own;
    for (const ch_facts::Method& m : facts_class(classes, entry).methods)
        if (m.rva && shared.count(*m.rva)) own.insert(*m.rva);
    return {own.begin(), own.end()};
}

// A value as Python's json.dumps(ensure_ascii=False) writes it: ", " and
// ": " between items, text kept as UTF-8.
std::string args_text(const json& value) {
    if (value.is_array()) {
        std::string out = "[";
        for (size_t i = 0; i < value.size(); ++i) out += (i ? ", " : "") + args_text(value[i]);
        return out + "]";
    }
    if (value.is_object()) {
        std::string out = "{";
        bool first = true;
        for (auto it = value.begin(); it != value.end(); ++it) {
            out += (first ? "" : ", ") + json(it.key()).dump() + ": " + args_text(it.value());
            first = false;
        }
        return out + "}";
    }
    if (value.is_number_float()) return ch_facts::py_float_repr(value.get<double>());
    return value.dump();
}

std::string call_label(const json& call) {
    std::string names;
    for (const json& n : call.value("names", json::array()))
        names += (names.empty() ? "" : " / ") + (n.is_string() ? n.get<std::string>() : n.dump());
    const json cls = call.value("class", json());
    return (cls.is_string() ? cls.get<std::string>() : std::string("None")) + " " + names + " (" +
           rva_text(call.at("rva")) + ")";
}

bool is_scene_load(const json& call, const std::set<std::string>& scene_classes) {
    const auto it = call.find("class");
    return it != call.end() && it->is_string() && scene_classes.count(it->get<std::string>());
}

std::string g_text(double v) {
    std::ostringstream s;
    s << v;
    return s.str();
}

}  // namespace

json load_candidates(const std::string& path) {
    std::string text;
    try {
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        throw CandidatesError("cannot read " + path + ": " + e.what());
    }
    const json data = json::parse(text, nullptr, false);
    if (data.is_discarded()) throw CandidatesError("cannot read " + path + ": it is not valid JSON");
    const json classes = data.is_object() ? data.value("classes", json()) : json();
    if (!classes.is_array() || classes.empty()) throw CandidatesError(path + " holds no classes list");
    for (const json& c : classes) {
        const std::string name = c.is_object() ? str_or_empty(c, "class") : std::string();
        if (name.empty()) throw CandidatesError(path + ": a class entry has no class name");
        const json hook = c.value("hook", json());
        if (!is_hook_kind(hook))
            throw CandidatesError(path + ": " + name + " has hook " + hook.dump() + ", not one of " + kHookAll +
                                  ", " + kHookListed + ", " + kHookByName);
        if (c.contains("assembly") && (!c["assembly"].is_string() || c["assembly"].get<std::string>().empty()))
            throw CandidatesError(path + ": " + name + " has assembly " + c["assembly"].dump() +
                                  ", not an assembly name");
        const json methods = c.value("methods", json::array());
        for (const json& m : methods) parse_rva(m.is_object() ? m.value("rva", json()) : json());
        if (hook == kHookListed && methods.empty())
            throw CandidatesError(path + ": " + name + " is listed but lists no methods");
        if (hook == kHookByName && c.value("names", json::array()).empty())
            throw CandidatesError(path + ": " + name + " is by_name but names no methods");
    }
    return data;
}

std::set<std::int64_t> shared_rvas(const std::vector<ch_facts::Class>& classes) {
    std::map<std::int64_t, std::set<std::int64_t>> owners;
    for (const ch_facts::Class& c : classes) {
        for (const ch_facts::Method& m : c.methods) {
            if (m.rva && *m.rva != -1) owners[*m.rva].insert(c.typedef_index);  // -1: no code
        }
    }
    std::set<std::int64_t> shared;
    for (const auto& [rva, held] : owners)
        if (held.size() > 1) shared.insert(rva);
    return shared;
}

json watch_settings(const json& candidates, const std::vector<ch_facts::Class>& classes,
                    const std::optional<std::vector<std::string>>& only) {
    std::vector<json> entries(candidates.at("classes").begin(), candidates.at("classes").end());
    if (only) {
        std::vector<std::string> known;
        for (const json& e : entries) known.push_back(e.at("class").get<std::string>());
        std::string unknown;
        for (const std::string& n : *only)
            if (std::find(known.begin(), known.end(), n) == known.end()) unknown += (unknown.empty() ? "" : ", ") + n;
        if (!unknown.empty()) {
            std::string all;
            for (const std::string& k : known) all += (all.empty() ? "" : ", ") + k;
            throw CandidatesError("not in start_candidates.json: " + unknown + "; the classes are " + all);
        }
        std::vector<json> kept;
        for (const json& e : entries)
            if (std::find(only->begin(), only->end(), e.at("class").get<std::string>()) != only->end())
                kept.push_back(e);
        entries = std::move(kept);
    }
    const std::set<std::int64_t> shared = shared_rvas(classes);
    json out = json::array();
    for (const json& e : entries) {
        const std::string hook = e.at("hook").get<std::string>();
        json rvas = json::array();
        if (hook == kHookListed)
            for (const json& m : e.value("methods", json::array())) rvas.push_back(parse_rva(m.at("rva")));
        json names = json::array();
        if (hook == kHookByName)
            for (const json& n : e.value("names", json::array())) names.push_back(n.at("name"));
        out.push_back({{"label", e.at("class")},
                       {"full_name", full_name(e)},
                       {"assembly", e.value("assembly", json())},
                       {"hook", hook},
                       {"rvas", rvas},
                       {"names", names},
                       {"skip_rvas", skip_rvas(classes, e, shared)}});
    }
    return out;
}

std::set<std::string> scene_load_classes(const json& candidates) {
    std::set<std::string> out;
    for (const json& e : candidates.at("classes"))
        if (e.value("scene_load", false)) out.insert(e.at("class").get<std::string>());
    return out;
}

std::vector<std::string> start_lines(const json& summary) {
    std::vector<std::string> lines;
    if (summary.contains("error"))
        lines.push_back("nothing hooked: " + value_text(summary["error"]));
    else
        lines.push_back("hooked: " + value_text(summary.value("hooked", json(0))) + " code addresses");
    for (const json& c : summary.value("classes", json::array()))
        lines.push_back("  " + value_text(c.at("class")) + ": " + value_text(c.at("hooked")));
    for (const char* key : {"missing", "no_code", "not_hooked"}) {
        const std::string head = std::string(key) == "missing" ? "not found" : std::string(key) == "no_code" ? "no code" : "not hooked";
        for (const json& l : summary.value(key, json::array())) lines.push_back(head + ": " + value_text(l));
    }
    for (const json& s : summary.value("skipped", json::array())) {
        std::string names;
        for (const json& n : s.value("names", json::array())) names += (names.empty() ? "" : " / ") + value_text(n);
        lines.push_back("skipped (code shared with other classes): " + value_text(s.at("class")) + " " + names + " " +
                        rva_text(s.at("rva")));
    }
    return lines;
}

std::vector<std::string> call_lines(const std::vector<json>& calls) {
    if (calls.empty()) return {"calls: none"};
    const double first = calls.front().value("t_ms", 0.0);
    std::vector<std::string> lines{"calls: " + std::to_string(calls.size())};
    for (size_t i = 0; i < calls.size(); ++i) {
        const json& call = calls[i];
        char ms[64];
        std::snprintf(ms, sizeof ms, "%.0f", call.value("t_ms", 0.0) - first);
        lines.push_back("  " + std::to_string(i + 1) + ". " + call_label(call) + " args " +
                        args_text(call.value("args", json::array())) + "; songTime " +
                        args_text(call.value("songTime", json())) + "; +" + ms + " ms");
    }
    return lines;
}

std::vector<std::string> scene_load_lines(const std::vector<json>& calls, const std::set<std::string>& scene_classes) {
    std::vector<size_t> loads;
    for (size_t i = 0; i < calls.size(); ++i)
        if (is_scene_load(calls[i], scene_classes)) loads.push_back(i);
    if (loads.empty()) return {"scene loads: none seen"};
    std::vector<std::string> lines{"scene loads:"};
    for (const size_t i : loads) {
        const json& call = calls[i];
        const json args = call.value("args", json::array());
        const std::string scene = args.empty() ? "no argument" : args_text(args[0]);
        std::string prior = "no other call before it";
        for (size_t j = i; j-- > 0;) {
            if (is_scene_load(calls[j], scene_classes)) continue;
            prior = "last before it: call " + std::to_string(j + 1) + ", " + call_label(calls[j]) + ", args " +
                    args_text(calls[j].value("args", json::array()));
            break;
        }
        lines.push_back("  call " + std::to_string(i + 1) + ": " + call_label(call) + " scene " + scene + "; " + prior);
    }
    return lines;
}

// ---- the tools ------------------------------------------------------------------------

namespace {

constexpr const char* kAgentFile = "menuhooks.js";

// One watch: its run, where its calls go, and what its first summary said.
struct Watch {
    std::unique_ptr<trace::TraceRun> run;
    std::string calls_path;
    double cap_s = 0;
    std::set<std::string> scene_classes;
    struct Shared {
        std::mutex mutex;
        std::FILE* log = nullptr;
        std::optional<json> summary;
        Waker summary_seen;
        ~Shared() {
            if (log != nullptr) std::fclose(log);
        }
    };
    std::shared_ptr<Shared> shared;
};

std::mutex g_lock;  // the tools' lock: one call at a time, as the Python's
std::unique_ptr<Watch> g_watch;
int g_count = 0;

bool running(const Watch& w) { return !w.run->ended(); }

std::vector<json> calls_of(const Watch& w) { return w.run->calls(); }

std::string ended_line(const Watch& w) {
    if (!w.run->ended()) return "ended: not yet; the watch is still running";
    if (const std::optional<std::string> failed = w.run->failure()) return "ended: failed; error: " + *failed;
    const RunResult r = *w.run->result();
    std::string line = "ended: " + end_reason_text(r.reason);
    if (r.reason == EndReason::cap) line += " (the watch's cap of " + g_text(w.cap_s) + " s)";
    if (r.error) line += "; error: " + *r.error;
    return line;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += (out.empty() ? "" : "\n") + l;
    return out;
}

std::optional<json> summary_of(const Watch& w) {
    std::lock_guard g(w.shared->mutex);
    return w.shared->summary;
}

std::vector<std::string> stop_lines(Watch& w) {
    std::vector<std::string> lines;
    const Cap read = cap("READ_CAP_S");
    if (!w.run->ended() && !w.run->stop(read))
        lines.push_back("the watch thread was still running after " + g_text(read.seconds) +
                        " s (READ_CAP_S); it ends with the server");
    else
        lines.push_back(ended_line(w));
    if (const std::optional<json> s = summary_of(w)) {
        for (std::string& l : start_lines(*s)) lines.push_back(std::move(l));
    }
    const std::vector<json> calls = calls_of(w);
    for (std::string& l : scene_load_lines(calls, w.scene_classes)) lines.push_back(std::move(l));
    lines.push_back("calls log: " + w.calls_path);
    for (std::string& l : w.run->lines()) lines.push_back(std::move(l));
    for (std::string& l : call_lines(calls)) lines.push_back(std::move(l));
    return lines;
}

std::string watch_start(const json& args) {
    std::lock_guard lock(g_lock);
    if (g_watch && running(*g_watch)) return "a method watch is already running; call ch_method_watch_stop first";
    const std::optional<AttachFacts> facts = attach_facts();
    if (!state_attached() || !facts) return "not attached; call ch_attach first; no method watch started";
    const Cap default_cap = cap("METHOD_WATCH_CAP_S");
    double cap_s = default_cap.seconds;
    if (args.contains("cap_s") && !args["cap_s"].is_null()) {
        if (!args["cap_s"].is_number()) return "cap_s must be a number of seconds";
        cap_s = args["cap_s"].get<double>();
    }
    if (cap_s <= 0) return "cap_s must be more than 0 seconds, not " + g_text(cap_s);
    std::optional<std::vector<std::string>> only;
    if (args.contains("classes") && !args["classes"].is_null()) {
        if (!args["classes"].is_array()) return "classes must be a list of class names";
        only = std::vector<std::string>{};
        for (const json& n : args["classes"]) {
            if (!n.is_string()) return "classes must be a list of class names";
            only->push_back(n.get<std::string>());
        }
    }
    json candidates;
    json settings;
    try {
        candidates = load_candidates(CH_START_CANDIDATES_JSON);
        const ch_facts::Loaded loaded = ch_facts::load_classes(ch_facts::facts_file(facts->version), facts->version);
        settings = watch_settings(candidates, loaded.classes, only);
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\nno method watch started";
    }
    const std::string agent_path = (std::filesystem::u8path(CH_AGENT_DIR) / kAgentFile).u8string();
    if (const std::optional<std::string> refusal = check_agent(agent_path)) return *refusal;
    const std::optional<std::string> folder = run_state::session_dir();
    if (!folder) return "refused: no run is open, so there is no session folder for the watch's logs; "
                        "start the game with ch_start";
    std::vector<std::string> lines;
    // The hooks are the first touch of the game, so the backup comes after
    // every refusal above and just before them.
    try {
        for (std::string& l : run_state::ensure_backup()) lines.push_back(std::move(l));
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\nno method watch started";
    }
    ++g_count;
    auto w = std::make_unique<Watch>();
    w->calls_path = hydra::join_folder(*folder, "method_watch-" + std::to_string(g_count) + ".jsonl");
    const std::string agent_log = hydra::join_folder(*folder, "method_watch-" + std::to_string(g_count) + "-agent.jsonl");
    w->cap_s = cap_s;
    w->scene_classes = scene_load_classes(candidates);
    w->shared = std::make_shared<Watch::Shared>();
    w->shared->log = hydra::fopen_utf8(w->calls_path, L"wb");
    if (w->shared->log == nullptr) return "cannot write " + w->calls_path + "\nno method watch started";

    trace::TraceRun::Options o;
    o.agent_path = agent_path;
    if (auto pid = run_state::pid()) o.target.pid = static_cast<std::uint32_t>(*pid);
    else o.target.process_name = run_state::kProcessName;
    o.cap = Cap{"cap_s", cap_s};
    o.log_path = agent_log;
    o.settings = {{"classes", settings}};
    const std::shared_ptr<Watch::Shared> shared = w->shared;
    o.observe = [shared](const json& payload) {
        if (!payload.is_object()) return;
        std::lock_guard g(shared->mutex);
        if (payload.contains("call")) {
            if (shared->log != nullptr) {
                const std::string line = payload.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
                std::fputs(line.c_str(), shared->log);
                std::fflush(shared->log);
            }
        } else if ((payload.contains("hooked") || payload.contains("error")) && !shared->summary) {
            shared->summary = payload;
            shared->summary_seen.wake();
        }
    };
    o.also_wake = std::shared_ptr<Waker>(shared, &shared->summary_seen);
    w->run = std::make_unique<trace::TraceRun>(std::move(o));
    w->run->start();
    Watch& watch = *w;
    g_watch = std::move(w);

    std::string labels;
    for (const json& s : settings) labels += (labels.empty() ? "" : ", ") + s.at("label").get<std::string>();
    lines.push_back("method watch started on " + std::to_string(settings.size()) + " classes: " + labels);
    lines.push_back("calls log: " + watch.calls_path);
    lines.push_back("agent log: " + agent_log);
    lines.push_back("cap: " + g_text(cap_s) + " s of wall clock");
    // An error summary ends the run, so the reply waits for the end too and
    // can say how it ended.
    const Cap attach = cap("ATTACH_CAP_S");
    wait_capped(attach,
                [&] {
                    const std::optional<json> s = summary_of(watch);
                    return watch.run->ended() || (s && s->contains("hooked"));
                },
                &watch.shared->summary_seen);
    if (const std::optional<json> s = summary_of(watch)) {
        for (std::string& l : start_lines(*s)) lines.push_back(std::move(l));
    } else if (!watch.run->ended()) {
        lines.push_back("no hook summary within " + g_text(attach.seconds) +
                        " s (ATTACH_CAP_S); the watch keeps running and ch_method_watch_stop ends it");
    }
    if (watch.run->ended()) {
        lines.push_back(ended_line(watch));
        for (std::string& l : watch.run->lines()) lines.push_back(std::move(l));
    }
    return joined(lines);
}

std::string watch_stop() {
    std::lock_guard lock(g_lock);
    if (!g_watch) return "no method watch has run; call ch_method_watch_start";
    std::vector<std::string> lines = stop_lines(*g_watch);
    if (g_watch->run->ended()) {
        std::lock_guard g(g_watch->shared->mutex);
        if (g_watch->shared->log != nullptr) {
            std::fclose(g_watch->shared->log);
            g_watch->shared->log = nullptr;
        }
    }
    return joined(lines);
}

json schema(json properties) { return {{"type", "object"}, {"properties", std::move(properties)}}; }

const ch_host::ToolFile kFile("method_watch", [](ch_host::Registry& r) {
    r.add_tool({"ch_method_watch_start",
                "Hook every method tools/ch_mcp/start_candidates.json names (or only those of `classes`) for at most "
                "cap_s seconds (METHOD_WATCH_CAP_S by default), and say what was hooked and what could not be "
                "found. Needs ch_attach first.",
                schema({{"classes", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                        {"cap_s", {{"type", "number"}}}}),
                nullptr, [](const json& args) { return mcp::ToolResult::ok(watch_start(args)); }});
    r.add_tool({"ch_method_watch_stop",
                "End the method watch, waiting at most READ_CAP_S for it to detach, then name the call before each "
                "scene load and list every call in order. The call list goes last, so a cut reply keeps the scene "
                "loads.",
                schema(json::object()), nullptr, [](const json&) { return mcp::ToolResult::ok(watch_stop()); }});
    r.add_open_items([] {
        std::lock_guard lock(g_lock);
        std::vector<std::string> lines;
        if (g_watch && running(*g_watch)) lines.push_back("method watch: running");
        return lines;
    });
    // ch_stop ends a running watch before it closes the game.
    run_state::add_stop_hook("method watch", [] {
        std::lock_guard lock(g_lock);
        if (!g_watch || !running(*g_watch)) return std::vector<std::string>{};
        const Cap read = cap("READ_CAP_S");
        if (g_watch->run->stop(read))
            return std::vector<std::string>{"method watch: " + ended_line(*g_watch) + ", " +
                                            std::to_string(calls_of(*g_watch).size()) + " calls"};
        return std::vector<std::string>{"method watch: still running after " + g_text(read.seconds) +
                                        " s (READ_CAP_S); it ends with the server"};
    });
});

}  // namespace

}  // namespace ch_host::method_watch
