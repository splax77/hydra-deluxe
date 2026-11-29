// play_message (tools/ch_host/play_message.h): the kit agent's play message
// carries the schedule file's values, and refuses a schedule no run can play.
//
// Inputs: the kept run of row R1 of the CH1 plan (one whole run of Hail The
// Sun at 5000%, under hydra-data), and schedules `hydra_replay schedule`
// writes from a corpus chart under testdata/input. No input is made up.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "doctest.h"
#include "json.hpp"
#include "play_message.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

// The kept run of row R1.
const std::string kRunR1 = "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2";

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
    std::vector<std::wstring> wide;
    for (const std::string& a : args) wide.push_back(hydra::utf8_to_wide(a));
    const hydra::app::ProgramOutput r =
        hydra::app::run_program(hydra::win32_path(std::string(HYDRA_REPLAY_EXE)), wide, true);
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

// Every press of the plan carries its file entry's band, window, aim and
// order link, and every file entry is in the plan once.
void check_carried(const json& doc, const std::vector<ch_host::PlanPress>& plan) {
    const json& presses = doc["presses"];
    REQUIRE(plan.size() == presses.size());
    std::map<int, const json*> chord_of;
    for (const json& c : doc["chords"]) chord_of[c["index"].get<int>()] = &c;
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
    }
}

}  // namespace

TEST_CASE("play_message carries the schedule's band, aim, window and order: the kept run R1") {
    const std::string path = r1("schedule.json");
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
    const std::string path = r1("schedule.json");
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
    const std::string path = r1("schedule.json");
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

TEST_CASE("the logs a play writes have the kept run R1's columns") {
    const fs::path dir = scratch("logs");
    const struct {
        const char* kept;
        const std::vector<std::string>& columns;
    } logs[] = {
        {"press-1.csv", ch_host::press_log_columns()},
        {"frame_clock-1.csv", ch_host::frame_clock_columns()},
        {"misses-1.csv", ch_host::miss_log_columns()},
        {"hits-1.csv", ch_host::hit_log_columns()},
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
