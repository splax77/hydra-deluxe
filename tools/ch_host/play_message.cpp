#include "play_message.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <utility>

#include "core/winstr.h"
#include "run_state.h"
#include "waits.h"

namespace ch_host {

namespace {

using nlohmann::json;

const char* const kRemake = "make the file again with hydra_replay schedule";
const char* const kSkipFill = "skip_fill";
const char* const kDynamicGhost = "ghost";  // the gem dynamic hydra_replay writes for a ghost

// One object of a schedule file, read by key. A missing key is refused,
// naming the file, the object and the key, and is never read with a default
// (D318 item 2).
class Fields {
public:
    Fields(const json& raw, const std::string& path, std::string where)
        : raw_(raw), path_(path), where_(std::move(where)) {
        if (!raw_.is_object())
            throw PlayRefused(path_ + ": " + where_ + " is not an object; " + kRemake);
    }
    const json& operator[](const char* key) const {
        if (!raw_.contains(key))
            throw PlayRefused(path_ + ": " + where_ + " has no `" + key + "`; " + kRemake);
        return raw_[key];
    }
    const json& raw() const { return raw_; }

private:
    const json& raw_;
    const std::string& path_;
    std::string where_;
};

std::string g_text(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

std::string pad_key(std::uint32_t pad) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%x", pad);
    return buf;
}

std::uint64_t hex_value(const json& v, std::string_view name) {
    if (!v.is_string()) throw PlayRefused(std::string("kit_facts.json: ") + std::string(name) + " is not a hex text");
    return std::stoull(v.get<std::string>(), nullptr, 16);
}

int whole(const json& v, const std::string& what) {
    if (!v.is_number_integer()) throw PlayRefused(what + " is not a whole number");
    return v.get<int>();
}

// The press's time for firing order: its judge time, or with no aim its
// band's front edge, the first time the schedule lets it be judged.
double plan_ms(const PlanPress& p) {
    const json at = at_ms(p);
    return at.is_null() ? p.band["from_ms"].get<double>() : at.get<double>();
}

// The payloads of a kit log, in order: each line's `payload` of type `send`.
template <class Visit>
bool each_payload(const std::string& kit_log, Visit visit) {
    std::ifstream in(hydra::os_path(kit_log));
    if (!in) throw PlayRefused("could not read the kit log " + kit_log);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const json row = json::parse(line, nullptr, false);
        if (row.is_discarded() || row.value("type", std::string()) != "send" || !row.contains("payload")) continue;
        if (visit(row["payload"])) return true;
    }
    return false;
}

}  // namespace

std::string kit_facts_path() {
    return hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), "kit_facts.json");
}

json read_json(const std::string& path) {
    try {
        return json::parse(hydra::read_file_text(path));
    } catch (const std::exception& e) {
        throw PlayRefused("could not read " + path + ": " + e.what());
    }
}

const json& kit_fact(const json& facts, std::string_view name) {
    const std::string key(name);
    if (!facts.contains("facts") || !facts["facts"].contains(key) || !facts["facts"][key].contains("value"))
        throw PlayRefused("kit_facts.json holds no " + key + ", and no fact goes in the message without a "
                          "record beside it; nothing started");
    return facts["facts"][key]["value"];
}

// ---- the kit agent's read-back -----------------------------------------------

namespace {

// Whether a setup reply's `maps` list holds at least one map with a
// `bindings` list: the shape kit.ts's setup answers with.
bool has_mapped_bindings(const json& reply) {
    if (!reply.contains("maps") || !reply["maps"].is_array()) return false;
    for (const json& m : reply["maps"])
        if (m.is_object() && m.contains("bindings") && m["bindings"].is_array()) return true;
    return false;
}

}  // namespace

std::vector<Binding> setup_bindings(const json& setup_reply) {
    // Only an enabled map's bindings fire in the game, so only they count, as
    // kit_tools.py's binding_problems counts them.
    std::vector<Binding> out;
    if (setup_reply.contains("maps") && setup_reply["maps"].is_array())
        for (const json& m : setup_reply["maps"]) {
            if (!m.is_object() || m.value("enabled", json()) != json(true)) continue;
            if (!m.contains("bindings") || !m["bindings"].is_array()) continue;
            for (const json& b : m["bindings"])
                out.push_back({whole(b.value("element_id", json()), "a binding's element_id"),
                               whole(b.value("action_id", json()), "a binding's action_id")});
        }
    if (out.empty())
        throw PlayRefused("the kit agent's setup reply holds no enabled map with bindings; run ch_kit_setup again");
    return out;
}

json setup_reply_in_kit_log(const std::string& kit_log) {
    json found;
    if (!each_payload(kit_log, [&](const json& p) {
            if (!has_mapped_bindings(p)) return false;
            found = p;
            return true;
        }))
        throw PlayRefused(kit_log + " holds no setup reply with bindings, so no pad has a kit element");
    return found;
}

std::string pad_path_in_kit_log(const std::string& kit_log) {
    std::string found;
    if (!each_payload(kit_log, [&](const json& p) {
            if (p.value("playing", false) != true || !p.contains("pad_path") || !p["pad_path"].is_string())
                return false;
            found = p["pad_path"].get<std::string>();
            return true;
        }))
        throw PlayRefused(kit_log + " holds no play reply naming its pad path");
    return found;
}

// ---- refusals ----------------------------------------------------------------

std::optional<std::string> path_refusal(const json& schedule, const std::string& schedule_path, int path_index) {
    const json* source = schedule.contains("path_source") && schedule["path_source"].is_object()
                             ? &schedule["path_source"]
                             : nullptr;
    if (!source || !source->contains("index") || !(*source)["index"].is_number_integer())
        return "refused: " + schedule_path +
               " has no path_source index, so the path it plays is unknown; make it again with "
               "hydra_replay schedule; nothing started";
    const int index = (*source)["index"].get<int>();
    if (index == path_index) return std::nullopt;
    const std::string file = source->contains("file") && (*source)["file"].is_string()
                                 ? (*source)["file"].get<std::string>()
                                 : std::string("an unnamed file");
    return "refused: " + schedule_path + " was made from path " + std::to_string(index + 1) + " of " + file +
           " (path_index " + std::to_string(index) + "), but this run asked for path " +
           std::to_string(path_index + 1) + " (path_index " + std::to_string(path_index) + "); nothing started";
}

std::optional<std::string> speed_refusal(const json& schedule, const std::string& schedule_path, int game_speed) {
    if (!schedule.contains("speed_percent") || !schedule["speed_percent"].is_number_integer())
        return "refused: " + schedule_path +
               " records no whole song speed, so the speed it was made at is unknown; make it again with "
               "hydra_replay schedule; nothing started";
    const int made = schedule["speed_percent"].get<int>();
    if (made == game_speed) return std::nullopt;
    return "refused: " + schedule_path + " was made at song speed " + std::to_string(made) +
           "%, but the game is at " + std::to_string(game_speed) + "%; make the schedule at " +
           std::to_string(game_speed) + "% or start the game at " + std::to_string(made) + "%; nothing started";
}

// ---- the presses -------------------------------------------------------------

std::vector<PlanPress> press_plan(const json& schedule, const std::string& path) {
    const Fields doc(schedule, path, "the file");
    const json& chords = doc["chords"];
    if (!chords.is_array() || chords.empty()) throw PlayRefused(path + " has no chords to play");
    if (doc["song_length_ms"].is_null())
        throw PlayRefused(path + ": song_length_ms is null, so the file names no song end; make the file again "
                                 "with a hydra_replay that writes one");

    std::vector<std::string> infeasible;
    const json& acts = doc["activations"];
    for (std::size_t k = 0; k < acts.size(); ++k) {
        const Fields act(acts[k], path, "entry " + std::to_string(k) + " of `activations`");
        const int shown = whole(act["index"], path + ": an activation's index") + 1;
        for (const char* key : {"chord", "sp_ready_ms", "clamp_tick"}) (void)act[key];
        const json& squeezes = act["squeezes"];
        for (std::size_t q = 0; q < squeezes.size(); ++q) {
            const Fields sq(squeezes[q], path, "squeeze " + std::to_string(q) + " of activation " + std::to_string(shown));
            if (sq["feasible"].get<bool>()) continue;
            const json& safe = sq["safe_ms"];
            infeasible.push_back("chord " + sq["chord"].dump() + " (activation " + std::to_string(shown) + ", " +
                                 sq["kind"].get<std::string>() + ", safe sum " +
                                 (safe.is_null() ? std::string("not known") : g_text(safe.get<double>()) + " ms") + ")");
        }
    }
    if (!infeasible.empty()) {
        std::string text = path + " holds a squeeze the game cannot make at " + doc["speed_percent"].dump() + "% speed: ";
        for (std::size_t i = 0; i < infeasible.size(); ++i) text += (i ? "; " : "") + infeasible[i];
        throw PlayRefused(text);
    }

    // Each chord's place, by its index, and its gems.
    std::map<int, std::size_t> place_of;
    for (std::size_t k = 0; k < chords.size(); ++k) {
        const Fields row(chords[k], path, "entry " + std::to_string(k) + " of `chords`");
        const int index = whole(row["index"], path + ": a chord's index");
        for (const char* key : {"ms", "declined", "tick", "ends_sp"}) (void)row[key];
        if (row["gems"].empty())
            throw PlayRefused(path + ": chord " + std::to_string(index) + " has no gems, so no press can play it; " +
                              kRemake);
        place_of[index] = k;
    }

    // The presses grouped by chord, in chord order, each chord's in file order.
    std::vector<std::vector<PlanPress>> by_chord(chords.size());
    const json& presses = doc["presses"];
    for (std::size_t k = 0; k < presses.size(); ++k) {
        const std::string where = "entry " + std::to_string(k) + " of `presses`";
        const Fields e(presses[k], path, where);
        const int chord = whole(e["chord"], path + ": " + where + "'s chord");
        const auto at = place_of.find(chord);
        if (at == place_of.end())
            throw PlayRefused(path + ": " + where + " names chord " + std::to_string(chord) +
                              ", which `chords` does not hold");
        const json& row = chords[at->second];
        const json& gems = row["gems"];
        const json& picked = e["gems"];
        for (const json& g : picked)
            if (!g.is_number_integer() || g.get<long long>() < 0 || g.get<long long>() >= static_cast<long long>(gems.size()))
                throw PlayRefused(path + ": " + where + " names gems " + picked.dump() + " of chord " +
                                  std::to_string(chord) + ", which holds " + std::to_string(gems.size()));
        PlanPress p;
        p.file_place = k;
        p.chord = chord;
        p.chord_ms = row["ms"];
        p.aim_ms = e["aim_ms"];
        const Fields band(e["band"], path, "the `band` of " + where);
        for (const char* key : {"from_ms", "to_ms", "from_strict"}) (void)band[key];
        p.band = band.raw();
        p.window_from_ms = e["window_from_ms"];
        p.window_to_ms = e["window_to_ms"];
        p.group = whole(e["group"], path + ": " + where + "'s group");
        p.follows = e["follows"];
        for (const char* key : {"timed_from_end", "room_ms"}) (void)e[key];
        p.rule = e["rule"].get<std::string>();
        if (p.rule == kSkipFill) {
            if (!picked.empty())
                throw PlayRefused(path + ": " + where + " is a " + kSkipFill + " press of chord " +
                                  std::to_string(chord) + " that names gems " + picked.dump() +
                                  "; it presses its own pad and no gem");
            p.pads.push_back(e["pad"].get<std::uint32_t>());
        } else {
            for (const json& g : picked) {
                const Fields gem(gems[g.get<std::size_t>()], path,
                                 "gem " + g.dump() + " of chord " + std::to_string(chord));
                p.pads.push_back(gem["pad"].get<std::uint32_t>());
                p.dynamics.push_back(gem["dynamic"].get<std::string>());
            }
        }
        by_chord[at->second].push_back(std::move(p));
    }

    std::vector<PlanPress> plan;
    for (auto& list : by_chord)
        for (PlanPress& p : list) plan.push_back(std::move(p));
    std::stable_sort(plan.begin(), plan.end(),
                     [](const PlanPress& a, const PlanPress& b) { return plan_ms(a) < plan_ms(b); });
    for (std::size_t k = 0; k < plan.size(); ++k) plan[k].seq = static_cast<int>(k);

    // A later group goes with the message whose head is its chord's and which
    // holds the group it follows; its after_seq is that head's seq.
    struct Message {
        std::size_t head;
        std::vector<std::size_t> later;
    };
    std::vector<Message> messages;
    std::vector<std::size_t> later;
    for (std::size_t k = 0; k < plan.size(); ++k) {
        if (plan[k].follows.is_null()) messages.push_back({k, {}});
        else later.push_back(k);
    }
    std::stable_sort(later.begin(), later.end(), [&](std::size_t a, std::size_t b) {
        return std::make_pair(plan[a].chord, plan[a].group) < std::make_pair(plan[b].chord, plan[b].group);
    });
    for (std::size_t k : later) {
        const int follows = whole(plan[k].follows, path + ": a press's follows");
        Message* home = nullptr;
        for (Message& m : messages) {
            if (plan[m.head].chord != plan[k].chord) continue;
            bool holds = plan[m.head].group == follows;
            for (std::size_t q : m.later) holds = holds || plan[q].group == follows;
            if (holds) {
                home = &m;
                break;
            }
        }
        if (!home)
            throw PlayRefused(path + ": chord " + std::to_string(plan[k].chord) + "'s order group " +
                              std::to_string(plan[k].group) + " follows group " + std::to_string(follows) +
                              ", which no press of it holds; " + kRemake);
        home->later.push_back(k);
        plan[k].after_seq = plan[home->head].seq;
    }
    return plan;
}

json at_ms(const PlanPress& p) {
    if (p.aim_ms.is_null()) return nullptr;
    return p.chord_ms.get<double>() + p.aim_ms.get<double>();
}

json entry_fields(const PlanPress& p) {
    json e{{"seq", p.seq},
           {"index", p.chord},
           {"at_ms", at_ms(p)},
           {"after_seq", p.after_seq ? json(*p.after_seq) : json(nullptr)}};
    if (!p.band.is_null()) e["band"] = p.band;
    if (!p.window_from_ms.is_null()) {
        e["window_from_ms"] = p.window_from_ms;
        e["window_to_ms"] = p.window_to_ms;
    }
    return e;
}

bool holds_ghost(const std::vector<PlanPress>& plan) {
    for (const PlanPress& press : plan)
        for (const std::string& d : press.dynamics)
            if (d == kDynamicGhost) return true;
    return false;
}

double pad_axis(const json& facts, const std::string& dynamic, std::optional<int> threshold) {
    const int top = kit_fact(facts, "TOP_VELOCITY").get<int>();
    int velocity = 0;
    if (dynamic == "accent") {
        velocity = top;
    } else if (dynamic == "none") {
        velocity = kit_fact(facts, "PLAIN_VELOCITY").get<int>();
    } else if (dynamic == kDynamicGhost) {
        const int below = kit_fact(facts, "GHOST_VELOCITY_BELOW_THRESHOLD").get<int>();
        if (!threshold)
            throw PlayRefused("no ghost press is possible: the engine's dynamics threshold (OFF_DYN_THRESHOLD) "
                              "was not read from the game; nothing started");
        velocity = *threshold - below;
        if (velocity < 0 || velocity > top)
            throw PlayRefused("no ghost press is possible: the engine's dynamics threshold (OFF_DYN_THRESHOLD) "
                              "reads " + std::to_string(*threshold) + ", which gives no velocity from 0 to " +
                              std::to_string(top) + "; start the song, read the field again, and report the "
                              "number if it stays outside that range");
    } else {
        throw PlayRefused("unknown gem dynamic \"" + dynamic + "\"; make the score file again with hydra_replay score");
    }
    return 0.5 + static_cast<double>(velocity) / (2.0 * top);
}

int pad_element(const json& facts, const std::vector<Binding>& bindings, std::uint32_t pad) {
    const json& actions = kit_fact(facts, "PAD_ACTIONS");
    const std::string key = pad_key(pad);
    if (!actions.contains(key)) throw PlayRefused("pad " + key + " has no game action in kit_facts.json PAD_ACTIONS");
    const int action = actions[key].get<int>();
    std::optional<int> element;
    for (const Binding& b : bindings) {
        if (b.action_id != action) continue;
        if (element)
            throw PlayRefused("the kit agent's setup reply binds action " + std::to_string(action) + " (pad " + key +
                              ") to two elements; run ch_kit_setup again");
        element = b.element_id;
    }
    if (!element)
        throw PlayRefused("the kit agent's setup reply binds no element to action " + std::to_string(action) +
                          " (pad " + key + "); run ch_kit_setup again");
    return *element;
}

json play_entries(const std::vector<PlanPress>& plan, const json& facts, const std::vector<Binding>& bindings,
                  std::optional<int> threshold) {
    json entries = json::array();
    for (const PlanPress& p : plan) {
        json e = entry_fields(p);
        json elements = json::array();
        std::set<int> used;
        for (std::size_t g = 0; g < p.pads.size(); ++g) {
            const int id = pad_element(facts, bindings, p.pads[g]);
            if (!used.insert(id).second)
                throw PlayRefused("kit element " + std::to_string(id) + " is twice in chord " + std::to_string(p.chord) +
                                  "'s press; each gem needs its own element");
            const std::string dynamic = p.dynamics.empty() ? std::string("none") : p.dynamics[g];
            elements.push_back({{"id", id}, {"value", pad_axis(facts, dynamic, threshold)}});
        }
        e["elements"] = std::move(elements);
        entries.push_back(std::move(e));
    }
    return entries;
}

// ---- the whole message -------------------------------------------------------

PlayLimits read_play_limits(const std::string& run_limits, const json& schedule) {
    std::vector<std::string> missing;
    auto seconds = [&](const char* name) {
        try {
            return read_cap(run_limits, name).seconds;
        } catch (const std::runtime_error&) {
            missing.push_back(name);
            return 0.0;
        }
    };
    PlayLimits l;
    l.score_delay_ms = seconds("SCORE_READ_DELAY_S") * 1000.0;
    l.start_lead_ms = seconds("START_LEAD_S") * 1000.0;
    l.stall_ms = seconds("STALL_S") * 1000.0;
    l.jump_back_ms = seconds("JUMP_BACK_S") * 1000.0;
    if (!missing.empty()) {
        std::string names;
        for (const std::string& n : missing) names += (names.empty() ? "" : ", ") + n;
        throw PlayRefused(run_limits + " holds no " + names +
                          ", and no number goes in the message without a record beside it; nothing started");
    }
    if (!schedule.contains("song_length_ms") || !schedule["song_length_ms"].is_number())
        throw PlayRefused("the schedule names no song end, so the run has no cap; nothing started");
    try {
        l.cap_ms = run_state::cap_for_end(schedule["song_length_ms"].get<double>(), run_limits) * 1000.0;
    } catch (const std::runtime_error& e) {
        throw PlayRefused(std::string(e.what()) + "; no number goes in the message without a record beside it; "
                          "nothing started");
    }
    return l;
}

json play_message(const json& entries, const json& facts, const std::vector<Binding>& bindings,
                  std::optional<std::uint64_t> engine_addr, const PlayLimits& limits) {
    std::vector<Binding> sorted = bindings;
    std::sort(sorted.begin(), sorted.end(), [](const Binding& a, const Binding& b) { return a.element_id < b.element_id; });
    json actions = json::array();
    for (const Binding& b : sorted) actions.push_back({{"element_id", b.element_id}, {"action_id", b.action_id}});
    const json& kick_actions = kit_fact(facts, "KICK_ACTIONS");
    json kicks = json::array();
    for (const Binding& b : sorted)
        for (const json& a : kick_actions)
            if (a.get<int>() == b.action_id) kicks.push_back(b.element_id);
    const std::uint64_t clock = engine_addr ? *engine_addr + hex_value(kit_fact(facts, "OFF_SONG_CLOCK"), "OFF_SONG_CLOCK") : 0;
    const std::uint64_t score = engine_addr ? *engine_addr + hex_value(kit_fact(facts, "OFF_SCORE"), "OFF_SCORE") : 0;
    return json{{"type", "play"},
                {"entries", entries},
                {"slot53", kit_fact(facts, "SLOT53")},
                {"actions", actions},
                {"kick_elements", kicks},
                {"clock_addr", clock},
                {"score_addr", score},
                {"score_delay_ms", limits.score_delay_ms},
                {"start_lead_ms", limits.start_lead_ms},
                {"cap_ms", limits.cap_ms},
                {"stall_ms", limits.stall_ms},
                {"jump_back_ms", limits.jump_back_ms}};
}

// ---- the logs ----------------------------------------------------------------

const std::vector<std::string>& press_log_columns() {
    static const std::vector<std::string> c = {
        "index", "chart_ms", "clock_ms_at_press", "score_before", "score_after", "send", "down_frame", "up_frame",
        "down_ms", "up_ms", "wall_s_at_read", "wall_s_at_reply", "scored_between", "end_read_ms", "probe", "retimed",
        "wait_read_max_ms", "wait_oversleep_max_ms", "press_took_ms", "reply_check_took_ms", "end_read_took_ms",
        "score_read_took_ms", "prev_handoff_took_ms", "frame_gap_ms", "agent_note", "step_ms", "predicted_judge_ms",
        "judged_ms"};
    return c;
}

const std::vector<std::string>& frame_clock_columns() {
    static const std::vector<std::string> c = {"frame", "clock_ms"};
    return c;
}

const std::vector<std::string>& miss_log_columns() {
    static const std::vector<std::string> c = {"note_time_ms", "pad",          "pad_word",    "flags",
                                               "cymbal",       "outcome",      "state_at_entry", "state_after",
                                               "engine_clock_ms", "frame"};
    return c;
}

const std::vector<std::string>& hit_log_columns() {
    static const std::vector<std::string> c = {"kind",  "note_time_s", "pad",  "flags",         "state_at_entry",
                                               "engine_pads", "engine_clock_s", "frame", "pads", "streak_before",
                                               "meter"};
    return c;
}

void write_csv_header(const std::string& path, const std::vector<std::string>& columns) {
    std::ofstream out(hydra::os_path(path), std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("could not write " + path);
    for (std::size_t k = 0; k < columns.size(); ++k) out << (k ? "," : "") << columns[k];
    out << "\r\n";
    if (!out) throw std::runtime_error("could not write " + path);
}

// ---- the play-message command ------------------------------------------------

namespace {

std::optional<std::string> arg_of(const std::vector<std::string>& args, const char* flag) {
    for (std::size_t k = 0; k + 1 < args.size(); ++k)
        if (args[k] == flag) return args[k + 1];
    return std::nullopt;
}

}  // namespace

std::string refusal_line(const std::string& text) {
    const std::string mark = "refused: ";
    return text.compare(0, mark.size(), mark) == 0 ? text : mark + text;
}

json kept_run_message(const std::vector<std::string>& args, KeptStrengths strengths) {
    const auto schedule_path = arg_of(args, "--schedule");
    const auto kit_log = arg_of(args, "--kit-log");
    const auto path_index = arg_of(args, "--path-index");
    const auto speed = arg_of(args, "--speed");
    if (!schedule_path || !kit_log || !path_index || !speed)
        throw PlayRefused("give --schedule <json>, --kit-log <jsonl>, --path-index N (from 0, as the file counts) "
                          "and --speed N (the game's song speed in percent)");
    const json schedule = read_json(*schedule_path);
    if (auto r = path_refusal(schedule, *schedule_path, std::stoi(*path_index))) throw PlayRefused(*r);
    if (auto r = speed_refusal(schedule, *schedule_path, std::stoi(*speed))) throw PlayRefused(*r);
    std::vector<PlanPress> plan = press_plan(schedule, *schedule_path);
    // A press with no dynamics is pressed plain (play_entries).
    if (strengths == KeptStrengths::plain)
        for (PlanPress& p : plan) p.dynamics.clear();
    const json facts = read_json(kit_facts_path());
    const std::vector<Binding> bindings = setup_bindings(setup_reply_in_kit_log(*kit_log));
    const json entries = play_entries(plan, facts, bindings, std::nullopt);
    json message = play_message(entries, facts, bindings, std::nullopt, read_play_limits(run_limits_path(), schedule));
    message["pad_path"] = pad_path_in_kit_log(*kit_log);
    return message;
}

int play_message_command(const std::vector<std::string>& args) {
    try {
        const auto out = arg_of(args, "--out");
        if (!out) throw PlayRefused("give --out <json>, where the message is written");
        const json message = kept_run_message(args);
        std::ofstream f(hydra::os_path(*out), std::ios::binary | std::ios::trunc);
        f << message.dump();
        if (!f) throw PlayRefused("could not write " + *out);
        std::printf("play message: %zu entries written to %s\n", message["entries"].size(), out->c_str());
        return 0;
    } catch (const std::exception& e) {
        std::printf("%s\n", refusal_line(e.what()).c_str());
        return 2;
    }
}

}  // namespace ch_host
