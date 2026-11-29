// The read tools' parts that need no game: the state words and field lines on
// real state reads kept from live runs, the build's facts table found by
// build number, and the engine search's facts read from that table. Nothing
// here attaches to Clone Hero or starts it.

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "doctest.h"
#include "facts.h"
#include "game_memory.h"
#include "json.hpp"
#include "read_tools.h"
#include "table.h"
#include "trace_tools.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

// Every payload a kept state log holds, in order: the agent's replies, as the
// log writer wrote them, one JSON line each.
std::vector<json> payloads(const std::string& path) {
    std::ifstream in(hydra::os_path(fs::u8path(path)), std::ios::binary);
    REQUIRE_MESSAGE(in, path);
    std::vector<json> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const json message = json::parse(line);
        if (message.contains("payload")) out.push_back(message["payload"]);
    }
    return out;
}

std::string kept_r1(const char* name) { return std::string(CH_KEPT_RUN) + "/" + name; }

}  // namespace

TEST_CASE("row R1's state read, paused before the song, reads paused, and its field lines leave the menu out") {
    const std::vector<json> reads = payloads(kept_r1("state-1.jsonl"));
    REQUIRE(!reads.empty());
    const json& first = reads.front();
    CHECK(ch_host::state_words(&first, true) == "paused");
    const std::vector<std::string> lines = ch_host::field_lines(first);
    CHECK(!lines.empty());
    for (const std::string& line : lines) CHECK_MESSAGE(line.rfind("menu:", 0) != 0, line);
    CHECK(std::find(lines.begin(), lines.end(), "songTime: -1") != lines.end());
    CHECK(std::find(lines.begin(), lines.end(), "isPaused: true") != lines.end());
}

TEST_CASE("the state words for no game and no attach come before any read") {
    CHECK(ch_host::state_words(nullptr, false) == "not running");
    CHECK(ch_host::state_words(nullptr, true) == "not attached");
}

TEST_CASE("every kept state read under testdata/ch_runs gets one of the state words") {
    const std::vector<std::string> words = {"menu (no live GameManager)", "loading", "song over", "paused",
                                            "playing", "loaded, not started"};
    int seen = 0;
    for (const auto& entry : fs::recursive_directory_iterator(hydra::os_path(fs::u8path(CH_RUNS_DIR)))) {
        const std::string name = entry.path().filename().u8string();
        if (name.rfind("state-", 0) != 0 || entry.path().extension() != ".jsonl") continue;
        for (const json& read : payloads(entry.path().u8string())) {
            if (!read.contains("found")) continue;  // an error reply, not a read
            const std::string word = ch_host::state_words(&read, true);
            CHECK_MESSAGE(std::find(words.begin(), words.end(), word) != words.end(), word);
            ++seen;
        }
    }
    CHECK(seen > 0);
}

TEST_CASE("the installed build's facts table is found by the build number of the version it names") {
    const std::string table = std::string(CH_FACTS_DIR) + "/facts-6142.tsv";
    const std::string version = ch_facts::read_table(table).version;
    REQUIRE(!version.empty());
    const std::string build = ch_facts::build_number(version);
    CHECK(build == "6142");
    CHECK(fs::equivalent(hydra::os_path(fs::u8path(ch_host::facts_table_for(build))), hydra::os_path(fs::u8path(table))));
}

TEST_CASE("a build with no facts table is refused, naming the build") {
    try {
        ch_host::facts_table_for("1");
        FAIL("a build with no table was accepted");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("unknown build 1") != std::string::npos);
    }
}

TEST_CASE("before any attach there are no facts and a state read says nothing is attached") {
    CHECK(!ch_host::state_attached());
    CHECK(!ch_host::attach_facts().has_value());
    try {
        ch_host::state_read(ch_host::Cap{"READ_CAP_S", 5});
        FAIL("a read with nothing attached came back");
    } catch (const ch_host::StateUnread& e) {
        CHECK(std::string(e.what()).find("not attached; call ch_attach first") != std::string::npos);
    }
}

TEST_CASE("the engine search's window fields sit side by side in build 6142's facts table") {
    const ch_host::FieldOffsets offsets =
        ch_host::FieldOffsets::load(std::string(CH_FACTS_DIR) + "/facts-6142.tsv", "6142");
    CHECK(offsets.at("OFF_FRONT_WINDOW") - offsets.at("OFF_BACK_WINDOW") == sizeof(double));
    CHECK_NOTHROW(offsets.at("OFF_TOTAL_WINDOW"));
    CHECK_NOTHROW(offsets.at("OFF_SONG_CLOCK"));
}

TEST_CASE("FieldOffsets holds each field row the one table reader reads for the build, at that row's offset") {
    const std::string path = std::string(CH_FACTS_DIR) + "/facts-6142.tsv";
    const ch_facts::FactsTable table = ch_facts::read_table(path);
    const ch_host::FieldOffsets offsets = ch_host::FieldOffsets::load(path, "6142");
    std::size_t fields = 0;
    for (const ch_facts::TableRow& row : table.rows) {
        if (row.build != "6142" || row.kind != "field" || row.cited.empty()) continue;
        INFO(row.cited);
        CHECK(offsets.at(row.cited) == std::stoull(row.offset, nullptr, 16));
        ++fields;
    }
    CHECK(fields > 0);
}

TEST_CASE("a facts table whose column line is not the one ch_facts writes is refused by both of its users") {
    // The real 6142 table with its column line's last two names swapped.
    const std::string real = std::string(CH_FACTS_DIR) + "/facts-6142.tsv";
    std::ifstream in(hydra::os_path(fs::u8path(real)), std::ios::binary);
    REQUIRE(in);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string columns = "\trva\toffset\tcited";
    const auto at = text.find(columns);
    REQUIRE(at != std::string::npos);
    text.replace(at, columns.size(), "\trva\tcited\toffset");
    const fs::path bad = fs::temp_directory_path() / "hydra_ch_host_test_bad_columns.tsv";
    {
        std::ofstream out(hydra::os_path(bad), std::ios::binary);
        out << text;
    }
    CHECK_THROWS_AS(ch_host::FieldOffsets::load(bad.u8string(), "6142"), ch_host::GameMemoryError);
    try {
        ch_host::trace::cited_method(bad.u8string(), "6142", "RVA_DRUMS_ENGINE_CTOR");
        FAIL("a table with the wrong column line was read");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("column line") != std::string::npos);
    }
    fs::remove(hydra::os_path(bad));
}

TEST_CASE("the clock object walk's fields are in build 6142's facts table") {
    // sp_read walks to the clock object by these names (TM-47 on
    // docs/clone-hero/03-timing.md); a missing one would refuse every read.
    const ch_host::FieldOffsets offsets =
        ch_host::FieldOffsets::load(std::string(CH_FACTS_DIR) + "/facts-6142.tsv", "6142");
    for (const char* name : {"OFF_ENGINE_LISTENER", "OFF_ROUND_START", "BasePlayer.gameManager", "GameManager.sync",
                             "#707+0x18", "#707+0x20", "#707+0x38"}) {
        INFO(name);
        CHECK_NOTHROW(offsets.at(name));
    }
    CHECK(offsets.build() == "6142");
}

namespace {

// The doubles kept from build 6142's GameAssembly.dll .rdata, by RVA: each
// line of the kept file is an RVA and the 8 bytes there, as hex in memory
// order.
std::map<std::uint64_t, double> kept_rdata() {
    const std::string path = std::string(CH_RUNS_DIR) + "/gameassembly-6142-rdata/window-constants.txt";
    std::ifstream in(hydra::os_path(fs::u8path(path)), std::ios::binary);
    REQUIRE_MESSAGE(in, path);
    std::map<std::uint64_t, double> out;
    std::string rva, hex;
    while (in >> rva >> hex) {
        REQUIRE(hex.size() == 2 * sizeof(double));
        unsigned char bytes[sizeof(double)];
        for (std::size_t i = 0; i < sizeof(double); ++i)
            bytes[i] = static_cast<unsigned char>(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
        double v = 0;
        std::memcpy(&v, bytes, sizeof(v));
        out[std::stoull(rva, nullptr, 16)] = v;
    }
    return out;
}

}  // namespace

TEST_CASE("the engine search's window constants for build 6142 point at the back and front constants") {
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, double> rdata = kept_rdata();
    for (std::uint64_t rva : {rvas.normal_back, rvas.normal_front, rvas.precision_back, rvas.precision_front}) {
        INFO("rva " << rva);
        REQUIRE(rdata.count(rva) == 1);
    }
    // TM-18 on docs/clone-hero/03-timing.md: each mode's back window is wider
    // than its front, and the normal pair is wider than the precision pair.
    CHECK(rdata.at(rvas.normal_back) > rdata.at(rvas.normal_front));
    CHECK(rdata.at(rvas.precision_back) > rdata.at(rvas.precision_front));
    CHECK(rdata.at(rvas.normal_back) > rdata.at(rvas.precision_back));
    CHECK(rdata.at(rvas.normal_front) > rdata.at(rvas.precision_front));
}

TEST_CASE("the engine search refuses a build kit_facts.json has no window constants for") {
    // Build 4045 has a facts table but no window constants in kit_facts.json.
    REQUIRE(hydra::file_exists_utf8(std::string(CH_FACTS_DIR) + "/facts-4045.tsv"));
    try {
        ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "4045");
        FAIL("build 4045's window constants came back");
    } catch (const ch_host::GameMemoryError& e) {
        CHECK(std::string(e.what()).find("no ENGINE_WINDOW_CONSTANTS entry for build 4045") != std::string::npos);
    }
}

namespace ch_host::menu {
std::vector<std::string> menu_lines(const json& menu_fields, const json* menu);
std::string menu_fields_path();
std::string open_song(const std::string& song_folder, const std::string& player);
}  // namespace ch_host::menu

namespace {

json menu_fields() {
    std::ifstream in(hydra::os_path(fs::u8path(ch_host::menu::menu_fields_path())), std::ios::binary);
    REQUIRE(in);
    return json::parse(in);
}

}  // namespace

TEST_CASE("row R1's menu block prints each class's counts, no selected song and GlobalVariables' fields") {
    const std::vector<json> reads = payloads(kept_r1("state-1.jsonl"));
    REQUIRE(!reads.empty());
    const json& menu = reads.front().at("menu");
    const std::vector<std::string> lines = ch_host::menu::menu_lines(menu_fields(), &menu);
    auto has = [&](const std::string& line) { return std::find(lines.begin(), lines.end(), line) != lines.end(); };
    CHECK(has("PlayerSelectionMenu: 0 live, 0 destroyed; active: []"));
    CHECK(has("MainMenu: 0 live, 0 destroyed; active: []; onlineMenuActive: []"));
    CHECK(has("selected song: none"));
    CHECK(has("GlobalVariables currentSongFolder: " + menu.at("globals").at("currentSongFolder").get<std::string>()));
    CHECK(has("GlobalVariables gameMode: 0"));
    CHECK(has("GlobalVariables playerCount: 1"));
    // A class with no live object prints no instance lines.
    for (const std::string& line : lines) CHECK_MESSAGE(line.find("[0]") == std::string::npos, line);
}

TEST_CASE("a read with no menu block says so") {
    CHECK(ch_host::menu::menu_lines(menu_fields(), nullptr) ==
          std::vector<std::string>{"menu: not read (the agent sent no menu block)"});
}

// ---- ch_open_song -----------------------------------------------------------------

TEST_CASE("ch_open_song refuses a player that is not <Instrument>,<Difficulty> before it reads or presses") {
    // One word with no comma is not two words.
    const std::string reply = ch_host::menu::open_song("C:/no such song", "Drums");
    CHECK(reply.rfind("refused: ", 0) == 0);
    CHECK(reply.find("is not <Instrument>,<Difficulty>; nothing pressed") != std::string::npos);
    // Refused before any step ran: no step read the game.
    CHECK(reply.find("stopped at") == std::string::npos);
    CHECK(reply.find("last read") == std::string::npos);
}

TEST_CASE("ch_open_song with nothing attached stops at the real step file's first step, having pressed nothing") {
    // The real menu_steps.json, beside menu_fields.json.
    std::ifstream in(hydra::os_path(fs::u8path(ch_host::menu::menu_fields_path()).parent_path() / "menu_steps.json"),
                     std::ios::binary);
    REQUIRE(in);
    const json steps = json::parse(in).at("steps");
    REQUIRE(!steps.empty());
    const std::string first = "step 1 (" + steps.front().at("name").get<std::string>() + ")";
    // The test process attaches to no game, so the step's first read fails
    // the way state_read says when nothing is attached.
    REQUIRE(!ch_host::state_attached());
    const std::string reply = ch_host::menu::open_song("C:/no such song", "Drums,Expert");
    INFO(reply);
    CHECK(reply.find("stopped at " + first + ": no read came back: ") != std::string::npos);
    CHECK(reply.find("not attached; call ch_attach first") != std::string::npos);
    CHECK(reply.find("kit items pressed so far: none") != std::string::npos);
    CHECK(reply.find("last read: none") != std::string::npos);
}
