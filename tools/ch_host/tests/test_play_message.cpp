// play_message (tools/ch_host/play_message.h): the kit agent's play message
// carries the schedule file's values, and refuses a schedule no run can play.
//
// Inputs: the kept run of row R1 of the CH1 plan (one whole run of Hail The
// Sun at 5000%, under hydra-data), and schedules `hydra_replay schedule`
// writes from a corpus chart under testdata/input. No input is made up.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "doctest.h"
#include "json.hpp"
#include "menu_tools.h"
#include "play_message.h"
#include "play_tools.h"
#include "trace_tools.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

// The kept run of row R1.
const std::string kRunR1 = "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2";

// The schedule the kept run played, as it was. A case that holds the schedule
// against anything the run wrote (its kit log, its press log) reads this one,
// because the run's presses came from it.
const char* const kR1PlayedSchedule = "schedule.json";

// The kept run's schedule made again by a later hydra_replay schedule, so it
// holds each activation's `number`, each squeeze's `words` and the file's
// `squeeze_in_kind`. Its press timings are that later build's, not the run's,
// so only a case that reads those fields and nothing the run wrote reads it.
const char* const kR1RemadeSchedule = "schedule-v2.json";

std::string r1(const char* name) { return kRunR1 + "/" + name; }

fs::path scratch(const char* name) {
    const fs::path dir = fs::temp_directory_path() / "ch_host_play_message" / name;
    fs::create_directories(hydra::os_path(dir));
    return dir;
}

std::string first_line(const std::string& path) {
    std::ifstream in(hydra::os_path(path), std::ios::binary);
    std::string line;
    std::getline(in, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

// hydra_replay run as a real process; REQUIREs it exits 0.
void replay(const std::vector<std::string>& args) {
    const hydra::app::ProgramOutput r = hydra::app::run_program(hydra::win32_path(std::string(HYDRA_REPLAY_EXE)),
                                                                hydra::wide_arguments(args), true);
    INFO("hydra_replay " << args[0] << " printed: " << r.out);
    REQUIRE(r.exit_code == 0);
}

// A schedule hydra_replay writes for a corpus chart, with `extra` flags on
// both the dump and the schedule.
std::string corpus_schedule(const char* name, const std::vector<std::string>& extra) {
    const fs::path dir = scratch(name);
    const std::string chart = std::string(HYDRA_TESTDATA_DIR) + "/input/test_path_reduction/test0.chart";
    const std::string dump = (dir / "dump.json").u8string();
    const std::string schedule = (dir / "schedule.json").u8string();
    std::vector<std::string> d = {"dump", "--chart", chart, "--ms", "off", "--out", dump};
    std::vector<std::string> s = {"schedule", "--chart", chart, "--ms", "off", "--path", dump, "--out", schedule};
    d.insert(d.end(), extra.begin(), extra.end());
    s.insert(s.end(), extra.begin(), extra.end());
    replay(d);
    replay(s);
    return schedule;
}

// Every press of the plan carries its file entry's band, window, aim, order
// link and activation link, and every file entry is in the plan once.
void check_carried(const json& doc, const std::vector<ch_host::PlanPress>& plan) {
    const json& presses = doc["presses"];
    REQUIRE(plan.size() == presses.size());
    std::map<int, const json*> chord_of;
    for (const json& c : doc["chords"]) chord_of[c["index"].get<int>()] = &c;
    std::map<int, int> act_chord_of;
    for (const json& a : doc["activations"]) act_chord_of[a["index"].get<int>()] = a["chord"].get<int>();
    std::set<std::size_t> places;
    for (std::size_t k = 0; k < plan.size(); ++k) {
        const ch_host::PlanPress& p = plan[k];
        const json& file = presses[p.file_place];
        INFO("seq " << p.seq << ", file entry " << p.file_place);
        CHECK(places.insert(p.file_place).second);
        CHECK(p.seq == static_cast<int>(k));
        const json e = ch_host::entry_fields(p);
        CHECK(e["index"] == file["chord"]);
        CHECK(e["band"] == file["band"]);
        CHECK(e["window_from_ms"] == file["window_from_ms"]);
        CHECK(e["window_to_ms"] == file["window_to_ms"]);
        // The aim: judged at its chord's time plus the file's aim_ms (D339
        // item 5), or no aim when the file gives none.
        if (file["aim_ms"].is_null()) {
            CHECK(e["at_ms"].is_null());
        } else {
            CHECK(e["at_ms"].get<double>() ==
                  (*chord_of.at(file["chord"].get<int>()))["ms"].get<double>() + file["aim_ms"].get<double>());
        }
        // The order link: a head press follows nothing; a later group goes
        // after a head press of its own chord.
        if (file["follows"].is_null()) {
            CHECK(e["after_seq"].is_null());
        } else {
            REQUIRE(e["after_seq"].is_number_integer());
            const ch_host::PlanPress& head = plan.at(e["after_seq"].get<std::size_t>());
            CHECK(head.chord == p.chord);
            CHECK(presses[head.file_place]["follows"].is_null());
        }
        // The activation link: one seq for each activation the file's
        // after_activations names, in its order, each the entry of that
        // activation's chord that follows no group of it, and nothing else.
        const json& acts = file["after_activations"];
        REQUIRE(e["after_act_seqs"].is_array());
        REQUIRE(e["after_act_seqs"].size() == acts.size());
        for (std::size_t a = 0; a < acts.size(); ++a) {
            INFO("activation " << acts[a].dump());
            const int act_chord = act_chord_of.at(acts[a].get<int>());
            const ch_host::PlanPress& head = plan.at(e["after_act_seqs"][a].get<std::size_t>());
            CHECK(head.chord == act_chord);
            CHECK_FALSE(head.after_seq.has_value());
            CHECK(presses[head.file_place]["follows"].is_null());
        }
    }
}

// How many presses of `doc` name an activation in their after_activations.
std::size_t presses_after_an_activation(const json& doc) {
    std::size_t n = 0;
    for (const json& e : doc["presses"]) n += e["after_activations"].empty() ? 0 : 1;
    return n;
}

}  // namespace

TEST_CASE("play_message carries the schedule's band, aim, window and order: the kept run R1") {
    const std::string path = r1(kR1PlayedSchedule);
    const json doc = ch_host::read_json(path);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(doc, path);
    check_carried(doc, plan);

    // The live run numbered the same presses the same way: its play reply
    // counts the entries, and each press it sent names its seq and chord.
    std::size_t entries = 0;
    std::size_t sent = 0;
    std::ifstream in(hydra::os_path(r1("kit-1.jsonl")));
    std::string line;
    while (std::getline(in, line)) {
        const json row = json::parse(line, nullptr, false);
        if (row.is_discarded() || !row.contains("payload")) continue;
        const json& p = row["payload"];
        if (p.value("playing", false) == true) entries = p["entries"].get<std::size_t>();
        if (p.value("type", std::string()) != "play_events") continue;
        for (const json& ev : p["events"]) {
            if (ev.value("kind", std::string()) != "sent") continue;
            ++sent;
            const ch_host::PlanPress& mine = plan.at(ev["seq"].get<std::size_t>());
            CHECK(mine.chord == ev["index"].get<int>());
        }
    }
    CHECK(entries == plan.size());
    CHECK(sent > 0);
}

TEST_CASE("the kept run R1 holds ghost gems, so its play reads the dynamics threshold; without them none is read") {
    const std::string path = r1(kR1PlayedSchedule);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(ch_host::read_json(path), path);
    CHECK(ch_host::holds_ghost(plan));

    // The same run's presses with every press that holds a ghost gem left out.
    std::vector<ch_host::PlanPress> no_ghost;
    for (const ch_host::PlanPress& p : plan)
        if (std::find(p.dynamics.begin(), p.dynamics.end(), "ghost") == p.dynamics.end()) no_ghost.push_back(p);
    REQUIRE(!no_ghost.empty());
    REQUIRE(no_ghost.size() < plan.size());
    CHECK_FALSE(ch_host::holds_ghost(no_ghost));
}

TEST_CASE("play_message carries the schedule's band, aim, window and order: a corpus chart") {
    const std::string path = corpus_schedule("carried", {});
    const json doc = ch_host::read_json(path);
    check_carried(doc, ch_host::press_plan(doc, path));
}

// The chord an activation pays inside Star Power goes down after the
// activating gem (tools/replay_schedule.h owns which presses name it), and
// the message names that gem's entry. check_carried holds each link to its
// head entry; this case makes sure the chart has links to hold.
TEST_CASE("play_message names each press's activating entries: a corpus chart") {
    const std::string path = corpus_schedule("after_activations", {});
    const json doc = ch_host::read_json(path);
    REQUIRE(presses_after_an_activation(doc) > 0);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(doc, path);
    check_carried(doc, plan);
}

TEST_CASE("a schedule whose presses do not name their activations is refused, with the remake words") {
    const std::string path = corpus_schedule("no_after_activations", {});
    SUBCASE("a press row with no after_activations") {
        json doc = ch_host::read_json(path);
        REQUIRE(doc["presses"][0].contains("after_activations"));
        doc["presses"][0].erase("after_activations");
        try {
            (void)ch_host::press_plan(doc, path);
            FAIL("press_plan read a press with no after_activations");
        } catch (const ch_host::PlayRefused& e) {
            const std::string what = e.what();
            INFO(what);
            CHECK(what.find(path) != std::string::npos);
            CHECK(what.find("`after_activations`") != std::string::npos);
            CHECK(what.find("make the file again with hydra_replay schedule") != std::string::npos);
        }
    }
    SUBCASE("a press row that names an activation the file does not hold") {
        json doc = ch_host::read_json(path);
        int unheld = 0;
        for (const json& a : doc["activations"]) unheld = std::max(unheld, a["index"].get<int>() + 1);
        REQUIRE(doc["presses"][0].contains("after_activations"));
        doc["presses"][0]["after_activations"] = json::array({unheld});
        try {
            (void)ch_host::press_plan(doc, path);
            FAIL("press_plan read a press that names an activation the file does not hold");
        } catch (const ch_host::PlayRefused& e) {
            const std::string what = e.what();
            INFO(what);
            CHECK(what.find(path) != std::string::npos);
            CHECK(what.find("activation " + std::to_string(unheld) + ", which `activations` does not hold") !=
                  std::string::npos);
            CHECK(what.find("make the file again with hydra_replay schedule") != std::string::npos);
        }
    }
}

// The schedule `hydra_replay schedule` wrote for the probe chart Trippin SP
// Spike, kept beside these tests: its activation at tick 34944 needs the early
// hit, so its ready chord's presses carry rule early_fill
// (tools/replay_schedule.h owns when and where).
static std::string early_fill_schedule() {
    return hydra::join_folder(
        hydra::join_folder(hydra::join_folder(hydra::parent_folder(CH_RUN_LIMITS_JSON), "tests"), "data"),
        "early_fill_schedule.json");
}

TEST_CASE("play_message carries an early_fill press as the file writes it: its aim and band, and its rule") {
    const std::string path = early_fill_schedule();
    REQUIRE_MESSAGE(fs::exists(hydra::os_path(path)), "missing kept schedule " << path);
    const json doc = ch_host::read_json(path);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(doc, path);
    // Every press of the file is in the plan once, with its band, window,
    // aim and order link: an early_fill press is neither dropped nor re-timed.
    check_carried(doc, plan);

    std::map<int, double> chord_ms;
    for (const json& c : doc["chords"]) chord_ms[c["index"].get<int>()] = c["ms"].get<double>();
    std::size_t early = 0;
    for (const ch_host::PlanPress& p : plan) {
        const json& file = doc["presses"][p.file_place];
        if (file["rule"].get<std::string>() != "early_fill") continue;
        ++early;
        INFO("file entry " << p.file_place << ", chord " << p.chord);
        CHECK(p.rule == "early_fill");
        const json e = ch_host::entry_fields(p);
        REQUIRE(!file["aim_ms"].is_null());
        CHECK(e["at_ms"].get<double>() == chord_ms.at(file["chord"].get<int>()) + file["aim_ms"].get<double>());
        CHECK(e["band"] == file["band"]);
    }
    CHECK(early > 0);
}

TEST_CASE("every kit fact and run limit names its source") {
    const json facts = ch_host::read_json(CH_KIT_FACTS_JSON);
    REQUIRE(!facts["facts"].empty());
    for (const auto& [name, entry] : facts["facts"].items()) {
        INFO("kit_facts.json " << name);
        CHECK(!entry.value("source", std::string()).empty());
    }
    const json limits = ch_host::read_json(CH_RUN_LIMITS_JSON);
    for (const auto& [name, entry] : limits["limits"].items()) {
        INFO("run_limits.json " << name);
        CHECK(!entry.value("source", std::string()).empty());
    }
}

TEST_CASE("each pad of the kept run R1 is one kit element of the bindings the game read back") {
    const json facts = ch_host::read_json(CH_KIT_FACTS_JSON);
    const std::vector<ch_host::Binding> bindings =
        ch_host::setup_bindings(ch_host::setup_reply_in_kit_log(r1("kit-1.jsonl")));
    const std::string path = r1(kR1PlayedSchedule);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(ch_host::read_json(path), path);
    std::map<std::uint32_t, int> element_of;
    for (const ch_host::PlanPress& p : plan)
        for (std::uint32_t pad : p.pads) element_of[pad] = ch_host::pad_element(facts, bindings, pad);
    // Two pads never share an element, or one press would lift the other.
    std::set<int> elements;
    for (const auto& [pad, element] : element_of) {
        INFO("pad " << pad);
        CHECK(elements.insert(element).second);
    }
    CHECK(element_of.size() > 1);
}

TEST_CASE("a schedule no run can play is refused before anything starts, in the file's words") {
    SUBCASE("made from another path than the run asks for") {
        const std::string path = corpus_schedule("other_path", {});
        const json doc = ch_host::read_json(path);
        const int made = doc["path_source"]["index"].get<int>();
        CHECK_FALSE(ch_host::path_refusal(doc, path, made).has_value());
        const auto refused = ch_host::path_refusal(doc, path, made + 1);
        REQUIRE(refused.has_value());
        CHECK(refused->find("path_index " + std::to_string(made) + ")") != std::string::npos);
        CHECK(refused->find(doc["path_source"]["file"].get<std::string>()) != std::string::npos);
    }
    SUBCASE("with no path_source") {
        const std::string path = corpus_schedule("no_source", {});
        json doc = ch_host::read_json(path);
        REQUIRE(doc.contains("path_source"));
        doc.erase("path_source");
        const auto refused = ch_host::path_refusal(doc, path, 0);
        REQUIRE(refused.has_value());
        CHECK(refused->find("no path_source") != std::string::npos);
    }
    SUBCASE("made at another speed than the game's") {
        const std::string path = corpus_schedule("other_speed", {"--speed", "200"});
        const json doc = ch_host::read_json(path);
        const int made = doc["speed_percent"].get<int>();
        CHECK_FALSE(ch_host::speed_refusal(doc, path, made).has_value());
        const auto refused = ch_host::speed_refusal(doc, path, made == 100 ? 200 : 100);
        REQUIRE(refused.has_value());
        CHECK(refused->find("song speed " + std::to_string(made) + "%") != std::string::npos);
    }
}

// The miss and hit trace logs' columns are trace_tools.h's, checked against
// the same kept run in test_trace_tools.cpp.
TEST_CASE("the logs a play writes have the kept run R1's columns") {
    const fs::path dir = scratch("logs");
    const struct {
        const char* kept;
        const std::vector<std::string>& columns;
    } logs[] = {
        {"press-1.csv", ch_host::press_log_columns()},
        {"frame_clock-1.csv", ch_host::frame_clock_columns()},
    };
    for (const auto& log : logs) {
        INFO(log.kept);
        const std::string written = (dir / log.kept).u8string();
        ch_host::write_csv_header(written, log.columns);
        const std::string kept = first_line(r1(log.kept));
        REQUIRE(!kept.empty());
        CHECK(first_line(written) == kept);
    }
}

// ---- ch_run_chart's pieces (play_tools.h), on the kept run R1 ----------------

// The first `send` payload of the kept kit log that `want` takes.
json kept_reply(const std::function<bool(const json&)>& want) {
    std::ifstream in(hydra::os_path(r1("kit-1.jsonl")), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        if (line.find("\"send\"") == std::string::npos) continue;
        const json entry = json::parse(line, nullptr, false);
        if (entry.is_discarded() || entry.value("type", "") != "send" || !entry.contains("payload")) continue;
        if (want(entry["payload"])) return entry["payload"];
    }
    FAIL("the kept kit log holds no such reply");
    return json();
}

json miss_block() {
    std::ifstream in(hydra::os_path(std::string(CH_MCP_DATA_DIR) + "/miss_trace.json"), std::ios::binary);
    return json::parse(in);
}

std::size_t data_rows(const std::string& path) {
    std::ifstream in(hydra::os_path(path), std::ios::binary);
    std::string line;
    std::size_t n = 0;
    std::getline(in, line);  // the header
    while (std::getline(in, line))
        if (!line.empty() && line != "\r") ++n;
    return n;
}

TEST_CASE("the kept run R1's schedule names its song folder: the folder its chart file is in") {
    const json schedule = ch_host::read_json(r1(kR1PlayedSchedule));
    const std::string folder = ch_host::schedule_chart_folder(schedule, r1(kR1PlayedSchedule));
    const fs::path chart = fs::u8path(schedule["chart"].get<std::string>());
    CHECK(fs::equivalent(hydra::os_path(fs::u8path(folder) / chart.filename()), hydra::os_path(chart)));
    CHECK(ch_host::menu::same_folder(folder, folder + "/"));
    json relative = schedule;
    relative["chart"] = chart.filename().u8string();
    CHECK_THROWS_AS(ch_host::schedule_chart_folder(relative, "schedule.json"), ch_host::PlayRefused);
    relative.erase("chart");
    CHECK_THROWS_AS(ch_host::schedule_chart_folder(relative, "schedule.json"), ch_host::PlayRefused);
}

TEST_CASE("the kept run R1's trace start replies are hooked; other columns are refused") {
    const json miss = kept_reply([](const json& p) { return p.contains("hooked") && p["hooked"].is_string(); });
    const ch_host::TraceStarted m = ch_host::miss_trace_started(miss);
    CHECK(m.hooked);
    CHECK(m.text.find(miss["hooked"].get<std::string>()) != std::string::npos);
    const json hit = kept_reply([](const json& p) { return p.contains("hooked") && p["hooked"].is_object(); });
    const ch_host::TraceStarted h = ch_host::hit_trace_started(hit);
    CHECK(h.hooked);
    for (const auto& [kind, where] : hit["hooked"].items()) CHECK(h.text.find(where.get<std::string>()) != std::string::npos);
    // Each reply's columns are the other trace's, so each check refuses them.
    CHECK_FALSE(ch_host::miss_trace_started(hit).hooked);
    CHECK_FALSE(ch_host::hit_trace_started(miss).hooked);
}

TEST_CASE("the hit trace's start message carries miss_trace.json's note block and the run's addresses") {
    const json block = miss_block();
    const json msg = ch_host::hit_trace_start_message(json::object(), block, 0x1000, 0x1100);
    for (const auto& [key, value] : msg["note"].items()) CHECK(block.at(key) == value);
    CHECK(msg["engine_addr"] == 0x1000);
    CHECK(msg["clock_addr"] == 0x1100);
    const json miss = ch_host::miss_trace_start_message(block, 0x1000, 0x1100);
    CHECK(miss["block"] == block);
}

TEST_CASE("the kept run R1's miss and hit trace stop replies write one CSV row per call") {
    const fs::path dir = scratch("traces");
    const json miss = kept_reply([](const json& p) { return p.contains("stopped") && p.contains("rows"); });
    const std::string misses = (dir / "misses.csv").u8string();
    fs::remove(hydra::os_path(misses));
    const std::string miss_said = ch_host::miss_trace_end(miss, miss_block(), misses);
    INFO(miss_said);
    REQUIRE(fs::exists(hydra::os_path(misses)));
    CHECK(data_rows(misses) == miss["rows"].size());
    CHECK(first_line(misses) == first_line(r1("misses-1.csv")));
    // The line names every outcome word with its count among the rows, a
    // count of 0 too, as the Python's miss trace line did.
    const std::vector<std::vector<std::string>> rows = ch_host::trace::miss_csv_rows(miss, miss_block());
    const auto& columns = ch_host::trace::miss_csv_columns();
    const auto outcome_at =
        static_cast<std::size_t>(std::find(columns.begin(), columns.end(), "outcome") - columns.begin());
    REQUIRE(outcome_at < columns.size());
    bool some_zero = false;
    for (const std::string& word : ch_host::trace::miss_outcomes()) {
        const auto n = std::count_if(rows.begin(), rows.end(), [&](const auto& r) { return r.at(outcome_at) == word; });
        some_zero = some_zero || n == 0;
        CHECK(miss_said.find(std::to_string(n) + " " + word) != std::string::npos);
    }
    INFO("R1's rows leave at least one outcome at 0, so the check above covers a zero count");
    CHECK(some_zero);

    const json hit = kept_reply([](const json& p) { return p.contains("stopped") && p.contains("kinds"); });
    const std::string hits = (dir / "hits.csv").u8string();
    fs::remove(hydra::os_path(hits));
    const std::string hit_said = ch_host::hit_trace_end(hit, hits);
    INFO(hit_said);
    REQUIRE(fs::exists(hydra::os_path(hits)));
    std::size_t calls = 0;
    for (const auto& [kind, kind_block] : hit["kinds"].items()) calls += kind_block["rows"].size();
    CHECK(data_rows(hits) == calls);

    // A reply with no trace in writes no file.
    const std::string none = (dir / "none.csv").u8string();
    fs::remove(hydra::os_path(none));
    json gone = miss;
    gone["stopped"] = false;
    const std::string gone_said = ch_host::miss_trace_end(gone, miss_block(), none);
    INFO(gone_said);
    CHECK_FALSE(fs::exists(hydra::os_path(none)));
}

// The plan lines are read from the kept run R1's remade schedule as written,
// because they name each squeeze by its `words`. Each expectation below is
// that file's own value, put in the words
// game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) chords_to_play printed it in.
TEST_CASE("the plan lines of the kept run R1 name its declined chords, squeezes and anchors from the file") {
    const std::string path = r1(kR1RemadeSchedule);
    const json doc = ch_host::read_json(path);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(doc, path);
    const std::vector<std::string> lines = ch_host::plan_lines(doc, plan, path);
    REQUIRE(lines.size() >= 2);

    // One declined item per chord the file marks declined, each with the
    // gems its kept_gems still sends.
    const std::string& declined = lines[0];
    REQUIRE(declined.rfind("declined: chords ", 0) == 0);
    std::size_t declined_rows = 0;
    for (const json& row : doc["chords"]) {
        if (!row["declined"].get<bool>()) continue;
        ++declined_rows;
        std::string words;
        for (const json& k : row["kept_gems"])
            words += (words.empty() ? "" : ", ") + ch_host::pad_words(row["gems"][k.get<std::size_t>()]);
        const std::string item = row["index"].dump() + " (" + (words.empty() ? "nothing sent" : words) + ")";
        INFO("declined chord " << row["index"].dump());
        CHECK(declined.find(item) != std::string::npos);
    }
    CHECK(declined_rows > 0);

    // The squeeze line, then one anchor line per timed squeeze, in
    // activation order.
    REQUIRE(lines[1].rfind("squeezes: ", 0) == 0);
    std::vector<json> timed;
    for (const json& act : doc["activations"])
        for (const json& q : act["squeezes"]) {
            if (q["needs_no_timing"].get<bool>()) {
                CHECK(lines[1].find("chord " + q["chord"].dump() + " " + q["words"].get<std::string>() +
                                    " (needs no timing)") !=
                      std::string::npos);
            } else {
                timed.push_back(q);
            }
        }
    REQUIRE(!timed.empty());
    REQUIRE(lines.size() >= 2 + timed.size());
    for (std::size_t k = 0; k < timed.size(); ++k) {
        INFO("anchor line " << k);
        CHECK(lines[2 + k].rfind("chord " + timed[k]["anchor_chord"].dump() + " pressed ", 0) == 0);
        CHECK(lines[2 + k].find(" at chord " + timed[k]["chord"].dump() + " (end planned ") != std::string::npos);
    }
    // The first timed squeeze, word for word: chord 974 leads the squeeze-out
    // at chord 1041 with an anchor_aim_ms of -0.0, which is not below 0, so
    // the Python printed it late. It is named in the file's `words`.
    CHECK(lines[2] == "chord 974 pressed 0.0 ms late for the " + timed[0]["words"].get<std::string>() +
                          " at chord 1041 (end planned 4,393.8 ms, ratio 0.4955 "
          "early, 0.8702 late, anchor room 48.1 ms, squeeze room 64.4 ms)");

    // An order line exactly when a chord outside the timed squeeze-outs has
    // two presses or more.
    std::set<int> timed_outs;
    for (const json& q : timed)
        if (q["kind"] != doc["squeeze_in_kind"]) timed_outs.insert(q["chord"].get<int>());
    std::map<int, int> presses_of;
    for (const json& e : doc["presses"]) ++presses_of[e["chord"].get<int>()];
    bool split = false;
    for (const auto& [chord, n] : presses_of) split = split || (n >= 2 && !timed_outs.count(chord));
    const bool has_order = lines.back().rfind("order: chords ", 0) == 0;
    CHECK(has_order == split);
    CHECK(lines.size() == 2 + timed.size() + (has_order ? 1 : 0));
}

TEST_CASE("a schedule missing a key the plan lines read is refused as unreadable, naming the file") {
    // The remade file, so the plan lines find every squeeze's `words` and
    // reach the key this case erases.
    const std::string path = r1(kR1RemadeSchedule);
    json doc = ch_host::read_json(path);
    const std::vector<ch_host::PlanPress> plan = ch_host::press_plan(doc, path);
    bool erased = false;
    for (json& act : doc["activations"])
        for (json& q : act["squeezes"])
            if (!erased && !q["needs_no_timing"].get<bool>()) {
                q.erase("anchor_aim_ms");
                erased = true;
            }
    REQUIRE(erased);
    try {
        (void)ch_host::plan_lines(doc, plan, path);
        FAIL("plan_lines read a squeeze with no anchor_aim_ms");
    } catch (const ch_host::PlayRefused& e) {
        const std::string what = e.what();
        INFO(what);
        CHECK(what.find(path) != std::string::npos);
        CHECK(what.find("anchor_aim_ms") != std::string::npos);
    }
}

// The refusal for a squeeze the game cannot make names it by the file's
// `words`, the same text the plan lines print, and never by its `kind`.
TEST_CASE("the refusal for a squeeze the game cannot make names it by the file's words") {
    const std::string path = r1(kR1RemadeSchedule);
    json doc = ch_host::read_json(path);
    json* first = nullptr;
    for (json& act : doc["activations"])
        for (json& q : act["squeezes"])
            if (!first) first = &q;
    REQUIRE(first != nullptr);
    json& q = *first;
    q["feasible"] = false;
    const std::string words = q["words"].get<std::string>();
    const std::string kind = q["kind"].get<std::string>();
    REQUIRE(words != kind);

    SUBCASE("the refusal holds the file's words") {
        try {
            (void)ch_host::press_plan(doc, path);
            FAIL("press_plan played a squeeze marked as one the game cannot make");
        } catch (const ch_host::PlayRefused& e) {
            const std::string what = e.what();
            INFO(what);
            CHECK(what.find(path + " holds a squeeze the game cannot make at ") == 0);
            CHECK(what.find(", " + words + ", safe sum ") != std::string::npos);
            CHECK(what.find(", " + kind + ", safe sum ") == std::string::npos);
        }
    }
    SUBCASE("a file with no words is refused as one to make again") {
        q.erase("words");
        try {
            (void)ch_host::press_plan(doc, path);
            FAIL("press_plan read a squeeze with no words");
        } catch (const ch_host::PlayRefused& e) {
            const std::string what = e.what();
            INFO(what);
            CHECK(what.find(path) != std::string::npos);
            CHECK(what.find("`words`") != std::string::npos);
            CHECK(what.find("make the file again with hydra_replay schedule") != std::string::npos);
        }
    }
}

TEST_CASE("the kept run R1's gems are named by their pad words") {
    const json doc = ch_host::read_json(r1(kR1PlayedSchedule));
    // Chord 0 of R1 is one green cymbal.
    CHECK(ch_host::pad_words(doc["chords"][0]["gems"][0]) == "green cymbal");
    std::set<std::string> words;
    for (const json& row : doc["chords"])
        for (const json& gem : row["gems"]) words.insert(ch_host::pad_words(gem));
    for (const std::string& w : words)
        CHECK(std::set<std::string>{"kick", "red", "yellow tom", "blue tom", "green tom", "yellow cymbal",
                                    "blue cymbal", "green cymbal"}
                  .count(w) == 1);
}
