// Tests of the host's tool files (task H2 of the CH1 plan), on kept files
// of real runs under testdata/ch_runs and on the real data files the agents
// read. No case stands in for the game or for Frida.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "doctest.h"
#include "json.hpp"
#include "session.h"

using nlohmann::json;

// The functions under test. Each tool file defines these at namespace scope
// with no header of its own yet.
namespace ch_host::trace {
std::vector<std::string> summarize_clock(const RunResult& result);
}
namespace ch_host::menu {
using ExpectTest = std::function<bool(const json& state, const std::string& target)>;
const ExpectTest* expect_test(const std::string& word);
std::optional<std::string> online_refusal(const json& state);
std::optional<std::string> player_screen_refusal(const json& menu_fields, const json& state,
                                                 const std::string& instrument, const std::string& difficulty);
std::pair<std::string, std::string> player_target(const json& menu_fields, const std::string& player);
json load_steps(const std::string& path, const std::vector<std::string>& kit_names);  // throws StepsInvalid, a std::runtime_error
}  // namespace ch_host::menu

namespace {

std::filesystem::path ch_runs() { return std::filesystem::u8path(CH_RUNS_DIR); }
std::filesystem::path ch_mcp_data() { return std::filesystem::u8path(CH_MCP_DATA_DIR); }

// The messages in testdata/ch_runs/<run>/<name>, one JSON line each, as the
// agent's log kept them.
std::vector<json> recorded(const std::string& run, const std::string& name) {
    std::ifstream in(hydra::os_path(ch_runs() / run / name), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot open testdata/ch_runs/", run, "/", name);
    std::vector<json> messages;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) messages.push_back(json::parse(line));
    }
    return messages;
}

std::vector<json> payloads_of(const std::vector<json>& messages) {
    std::vector<json> payloads;
    for (const json& m : messages) payloads.push_back(m.at("payload"));
    return payloads;
}

json read_json(const std::filesystem::path& path) {
    std::ifstream in(hydra::os_path(path), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot open ", path.u8string());
    return json::parse(in);
}

bool starts_with(const std::string& text, const std::string& prefix) { return text.rfind(prefix, 0) == 0; }

// The kept state agent logs that hold a menu block: every state-*.jsonl
// under testdata/ch_runs.
std::vector<std::filesystem::path> kept_state_logs() {
    std::vector<std::filesystem::path> logs;
    for (const auto& run : std::filesystem::directory_iterator(hydra::os_path(ch_runs()))) {
        if (!run.is_directory()) continue;
        for (const auto& file : std::filesystem::directory_iterator(hydra::os_path(run.path()))) {
            const std::string name = file.path().filename().u8string();
            if (starts_with(name, "state-") && file.path().extension() == ".jsonl") logs.push_back(file.path());
        }
    }
    return logs;
}

std::vector<json> state_reads(const std::filesystem::path& log) {
    return payloads_of(recorded(log.parent_path().filename().u8string(), log.filename().u8string()));
}

}  // namespace

// ---- SummaryTest ---------------------------------------------------------------

TEST_CASE("the clock summary of a song that ends, on the kept samples of run 2026-10-28-l2") {
    // Seven real clock samples around the end of a song, the last three after
    // isSongOver turned true.
    const std::vector<json> payloads = payloads_of(recorded("2026-10-28-l2", "clock-song-over.jsonl"));
    REQUIRE(payloads.size() >= 2);
    REQUIRE_FALSE(payloads.front().at("isSongOver").get<bool>());
    REQUIRE(payloads.back().at("isSongOver").get<bool>());

    ch_host::RunResult result;
    result.reason = ch_host::EndReason::cap;
    result.payloads = payloads;
    const auto lines = ch_host::trace::summarize_clock(result);

    int back = 0;
    for (std::size_t i = 1; i < payloads.size(); ++i) {
        if (payloads[i].at("songTime").get<double>() < payloads[i - 1].at("songTime").get<double>()) ++back;
    }
    REQUIRE(lines.size() == 5);
    CHECK(lines[0] == "ended: " + ch_host::end_reason_text(ch_host::EndReason::cap));
    CHECK(lines[1] == "samples: " + std::to_string(payloads.size()));
    CHECK(lines[2] == "songTime: first " + payloads.front().at("songTime").dump() + ", last " +
                          payloads.back().at("songTime").dump());
    CHECK(lines[3] == "songTime went backwards: " + std::to_string(back) + " times");
    CHECK(lines[4] == "isSongOver went true: yes");
}

TEST_CASE("the clock summary of a run whose only message is an agent error, on kept run 2026-10-31-ls-d1a-run2") {
    // A real agent error reply, the run's only message. It carries no
    // songTime, so the run has no samples.
    const std::vector<json> payloads = payloads_of(recorded("2026-10-31-ls-d1a-run2", "kit-1.jsonl"));
    REQUIRE(payloads.size() == 1);
    REQUIRE_FALSE(payloads[0].contains("songTime"));
    REQUIRE(ch_host::ends_run(payloads[0]) == ch_host::EndReason::agent_error);

    ch_host::RunResult result;
    result.reason = ch_host::EndReason::agent_error;
    result.payloads = payloads;
    result.error = payloads[0].at("error").get<std::string>();
    const auto lines = ch_host::trace::summarize_clock(result);

    REQUIRE(lines.size() == 6);
    CHECK(lines[0] == "ended: " + ch_host::end_reason_text(ch_host::EndReason::agent_error));
    CHECK(lines[1] == "samples: 0");
    CHECK(lines[2] == "songTime: no samples");
    CHECK(lines[3] == "songTime went backwards: 0 times");
    CHECK(lines[4] == "isSongOver went true: no");
    CHECK(lines[5] == "error: " + payloads[0].at("error").get<std::string>());
}

// ---- The Online check (S10) ----------------------------------------------------

TEST_CASE("the Online check passes every kept menu read the game made with Online closed") {
    const auto logs = kept_state_logs();
    REQUIRE_FALSE(logs.empty());
    int reads = 0;
    for (const auto& log : logs) {
        for (const json& state : state_reads(log)) {
            if (!state.contains("menu")) continue;
            ++reads;
            INFO("read in ", log.u8string());
            const auto refusal = ch_host::menu::online_refusal(state);
            CHECK_MESSAGE(!refusal, refusal.value_or(""));
        }
    }
    CHECK(reads > 0);
}

// ---- The player screen check ---------------------------------------------------

TEST_CASE("the player screen check refuses a kept read whose PlayerSelectionMenu fields are empty") {
    const json fields = read_json(ch_mcp_data() / "menu_fields.json");
    const std::vector<json> reads = state_reads(ch_runs() / "ls-g2-run1" / "state-2.jsonl");
    REQUIRE(reads.size() == 1);
    const json& instrument = reads[0].at("menu").at("classes").at("PlayerSelectionMenu").at("fields").at("instrument");
    REQUIRE(instrument.is_array());
    REQUIRE(instrument.empty());

    const auto [want_instrument, want_difficulty] = ch_host::menu::player_target(fields, "Drums,Expert");
    const auto refusal =
        ch_host::menu::player_screen_refusal(fields, reads[0], want_instrument, want_difficulty);
    REQUIRE(refusal);
    CHECK(*refusal == "PlayerSelectionMenu's instrument read is [], so the read cannot show the instrument is Drums");
}

TEST_CASE("player_target refuses a word menu_fields.json does not hold") {
    const json fields = read_json(ch_mcp_data() / "menu_fields.json");
    CHECK_THROWS_AS(ch_host::menu::player_target(fields, "Drums"), std::invalid_argument);
    CHECK_THROWS_AS(ch_host::menu::player_target(fields, "Drums,Impossible"), std::invalid_argument);
}

// ---- The expect words on kept reads --------------------------------------------

TEST_CASE("the expect words read a kept in-song read as the game left it") {
    // ls-g2-run1's read was made in a song: GameManager found, the song
    // loaded, and no menu class live.
    const std::vector<json> reads = state_reads(ch_runs() / "ls-g2-run1" / "state-2.jsonl");
    REQUIRE(reads.size() == 1);
    const json& state = reads[0];
    REQUIRE(state.at("found").get<bool>());
    REQUIRE(state.at("songLoaded").get<bool>());
    REQUIRE(state.at("menu").at("classes").at("SongSelect").at("live").get<int>() == 0);

    using ch_host::menu::expect_test;
    REQUIRE(expect_test("song_loaded"));
    CHECK((*expect_test("song_loaded"))(state, ""));
    CHECK((*expect_test("game_manager_live"))(state, ""));
    CHECK_FALSE((*expect_test("song_select_live"))(state, ""));
    CHECK_FALSE((*expect_test("song_select_active"))(state, ""));
    CHECK_FALSE((*expect_test("selected_folder_is_target"))(state, "C:\\Clone Hero\\songs"));
    CHECK(expect_test("no_such_word") == nullptr);
}

// ---- The step file (S10) -------------------------------------------------------

TEST_CASE("the step loader refuses the real menu_steps.json with one item changed to a key name") {
    json steps = read_json(ch_mcp_data() / "menu_steps.json");
    REQUIRE(steps.at("steps").size() > 0);
    REQUIRE(steps["steps"][0].at("items").size() > 0);
    steps["steps"][0]["items"][0] = "enter";

    const std::filesystem::path copy = std::filesystem::temp_directory_path() / "ch_host_tests_menu_steps.json";
    {
        std::ofstream out(hydra::os_path(copy), std::ios::binary);
        out << steps.dump(2);
    }
    std::string refusal;
    try {
        ch_host::menu::load_steps(copy.u8string(), {});
    } catch (const std::runtime_error& e) {
        refusal = e.what();
    }
    std::filesystem::remove(hydra::os_path(copy));
    CHECK(refusal.find("lists an item that cannot be pressed: 'enter' is not a kit: item") != std::string::npos);
}

// ---- The kit (S8, S10) -----------------------------------------------------------

namespace ch_host::kit {
struct SetupVerdict {
    std::vector<std::string> lines;
    bool ready = false;
};
SetupVerdict check_setup(const json& reply, const json& facts);
std::optional<json> next_after_setup(const json& reply, const json& facts);
json teardown_message(const json& facts);
}  // namespace ch_host::kit

namespace {

json kit_facts() {
    return read_json(std::filesystem::u8path(CH_RUN_LIMITS_JSON).parent_path() / "kit_facts.json");
}

// The kit's item names: the keys of KIT_ELEMENTS in kit_facts.json.
std::vector<std::string> kit_names(const json& facts) {
    std::vector<std::string> names;
    for (const auto& [name, _] : facts.at("facts").at("KIT_ELEMENTS").at("value").items()) names.push_back(name);
    return names;
}

// The setup reply of a kept kit log: its second message, the reply to the
// setup request, with the id the request gave taken off.
json setup_reply_of(const std::string& run, const std::string& name) {
    const std::vector<json> messages = recorded(run, name);
    REQUIRE(messages.size() >= 2);
    json reply = messages[1].at("payload");
    REQUIRE(reply.contains("maps"));
    reply.erase("id");
    return reply;
}

}  // namespace

TEST_CASE("a kept setup reply whose bindings match is ready, and nothing is sent after it") {
    // Row R1's run (psb2-ls2): the kit on definition 1, every binding as KIT_BINDINGS.
    const json facts = kit_facts();
    const json reply = setup_reply_of("psb2-ls2", "kit-1-setup.jsonl");
    const ch_host::kit::SetupVerdict v = ch_host::kit::check_setup(reply, facts);
    CHECK(v.ready);
    REQUIRE_FALSE(v.lines.empty());
    CHECK(starts_with(v.lines.back(), "bindings: all "));
    CHECK_FALSE(ch_host::kit::next_after_setup(reply, facts).has_value());
}

TEST_CASE("a setup whose read-back differs is torn down: the teardown is the next message sent (S8)") {
    // Row R1's setup reply with the bindings the kit read back in run ls-e-run1,
    // where the kit was built from another definition (its kick a button).
    const json facts = kit_facts();
    json reply = setup_reply_of("psb2-ls2", "kit-1-setup.jsonl");
    reply["maps"] = setup_reply_of("ls-e-run1", "kit-1-setup.jsonl").at("maps");
    const ch_host::kit::SetupVerdict v = ch_host::kit::check_setup(reply, facts);
    CHECK_FALSE(v.ready);
    CHECK(std::find(v.lines.begin(), v.lines.end(), "refused: the kit's bindings differ from KIT_BINDINGS:") !=
          v.lines.end());
    const std::optional<json> next = ch_host::kit::next_after_setup(reply, facts);
    REQUIRE(next.has_value());
    CHECK(next->at("type") == "teardown");
    CHECK(*next == ch_host::kit::teardown_message(facts));
}

TEST_CASE("the step loader takes the real menu_steps.json, and every item in it is a kit item (S10)") {
    const json facts = kit_facts();
    const json steps = ch_host::menu::load_steps((ch_mcp_data() / "menu_steps.json").u8string(), kit_names(facts));
    REQUIRE(steps.at("steps").size() > 0);
    for (const json& step : steps.at("steps")) {
        for (const json& item : step.at("items")) {
            CHECK(starts_with(item.get<std::string>(), "kit:"));
        }
    }
}
