// The read tools' parts that need no game: the state words and field lines on
// real state reads kept from live runs, the build's facts table found by
// build number, and the engine search's facts read from that table. Nothing
// here attaches to Clone Hero or starts it.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "doctest.h"
#include "facts.h"
#include "game_memory.h"
#include "json.hpp"
#include "play_message.h"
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

// The 8 bytes at each RVA kept from build 6142's GameAssembly.dll .rdata:
// each line of the kept file is an RVA and the bytes there, as hex in memory
// order.
std::map<std::uint64_t, std::string> kept_rdata_bytes() {
    const std::string path = std::string(CH_RUNS_DIR) + "/gameassembly-6142-rdata/window-constants.txt";
    std::ifstream in(hydra::os_path(fs::u8path(path)), std::ios::binary);
    REQUIRE_MESSAGE(in, path);
    std::map<std::uint64_t, std::string> out;
    std::string rva, hex;
    while (in >> rva >> hex) {
        REQUIRE_MESSAGE(hex.size() == 16, "each kept line holds an RVA, then 8 bytes as 16 hex digits");
        std::string bytes(sizeof(double), '\0');
        for (std::size_t i = 0; i < sizeof(double); ++i)
            bytes[i] = static_cast<char>(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
        out[std::stoull(rva, nullptr, 16)] = bytes;
    }
    return out;
}

// The same kept constants as doubles, by RVA.
std::map<std::uint64_t, double> kept_rdata() {
    std::map<std::uint64_t, double> out;
    for (const auto& [rva, bytes] : kept_rdata_bytes()) {
        double v = 0;
        std::memcpy(&v, bytes.data(), sizeof(v));
        out[rva] = v;
    }
    return out;
}

// Build 6142's window fields and its three search patterns, made by
// scan_pattern from the kept constants: normal mode, then the precision pair
// in both orders, as GameMemory::all_patterns makes them from the game.
struct KeptPatterns {
    std::uint64_t back_at = 0;
    std::uint64_t front_at = 0;
    std::string back, front;  // the normal-mode constants' bytes
    std::string normal, precision, precision_swapped;
};

KeptPatterns kept_patterns() {
    const ch_host::FieldOffsets offsets =
        ch_host::FieldOffsets::load(std::string(CH_FACTS_DIR) + "/facts-6142.tsv", "6142");
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, std::string> rdata = kept_rdata_bytes();
    KeptPatterns k;
    k.back_at = offsets.at("OFF_BACK_WINDOW");
    k.front_at = offsets.at("OFF_FRONT_WINDOW");
    k.back = rdata.at(rvas.normal_back);
    k.front = rdata.at(rvas.normal_front);
    const std::string& p1 = rdata.at(rvas.precision_back);
    const std::string& p2 = rdata.at(rvas.precision_front);
    k.normal = ch_host::scan_pattern(k.back, k.front, k.back_at, k.front_at);
    k.precision = ch_host::scan_pattern(p1, p2, k.back_at, k.front_at);
    k.precision_swapped = ch_host::scan_pattern(p2, p1, k.back_at, k.front_at);
    return k;
}

// A region of `size` zero bytes with the normal-mode window constants written
// into an engine-shaped object at each of `objects` (offsets into the
// region), at the object's back and front window fields.
std::string region_with_engines(std::size_t size, const std::vector<std::size_t>& objects, const KeptPatterns& k) {
    std::string region(size, '\0');
    for (std::size_t at : objects) {
        region.replace(at + k.back_at, k.back.size(), k.back);
        region.replace(at + k.front_at, k.front.size(), k.front);
    }
    return region;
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

TEST_CASE("each search pattern of build 6142 is its back window's bytes, then its front's, as an engine holds them") {
    const KeptPatterns k = kept_patterns();
    const std::string object = region_with_engines(k.front_at + k.front.size(), {0}, k);
    // The normal pattern is the object's bytes from its back window on.
    CHECK(k.normal == object.substr(k.back_at));
    // The three patterns differ, so a scan for one never finds another's
    // objects.
    CHECK(k.normal != k.precision);
    CHECK(k.normal != k.precision_swapped);
    CHECK(k.precision != k.precision_swapped);
}

TEST_CASE("the search refuses a layout with a gap between the back and front windows, before any scan") {
    const KeptPatterns k = kept_patterns();
    try {
        ch_host::scan_pattern(k.back, k.front, k.back_at, k.back_at + 2 * k.back.size());
        FAIL("a layout with a gap came back as a pattern");
    } catch (const ch_host::GameMemoryError& e) {
        CHECK(std::string(e.what()).find("cannot search this layout") != std::string::npos);
    }
    // The front window before the back is refused too.
    CHECK_THROWS_AS(ch_host::scan_pattern(k.back, k.front, k.front_at, k.back_at), ch_host::GameMemoryError);
}

TEST_CASE("a region's normal-mode engines are found at their starts, in order, and no precision pattern finds them") {
    const KeptPatterns k = kept_patterns();
    const std::uint64_t base = 0x7ff600000000;  // any region start: each hit is base plus its object's offset
    // The last object's front window ends at the region's last byte.
    const std::size_t last = 0x400 - (k.front_at + k.front.size());
    const std::vector<std::size_t> objects = {0x40, 0x200, last};
    const std::string region = region_with_engines(0x400, objects, k);
    const std::vector<std::uint64_t> hits = ch_host::pattern_hits(base, region, k.normal, k.back_at);
    CHECK(hits == std::vector<std::uint64_t>{base + 0x40, base + 0x200, base + last});
    CHECK(ch_host::pattern_hits(base, region, k.precision, k.back_at).empty());
    CHECK(ch_host::pattern_hits(base, region, k.precision_swapped, k.back_at).empty());
}

TEST_CASE("an object holding the normal windows in the wrong order, or only one of them, is not an engine") {
    const KeptPatterns k = kept_patterns();
    const std::uint64_t base = 0x10000;
    std::string swapped(0x100, '\0');
    swapped.replace(0x40 + k.back_at, k.front.size(), k.front);
    swapped.replace(0x40 + k.front_at, k.back.size(), k.back);
    CHECK(ch_host::pattern_hits(base, swapped, k.normal, k.back_at).empty());
    std::string back_only(0x100, '\0');
    back_only.replace(0x40 + k.back_at, k.back.size(), k.back);
    CHECK(ch_host::pattern_hits(base, back_only, k.normal, k.back_at).empty());
}

// ---- the build-drift check --------------------------------------------------------

TEST_CASE("build 6142's kept .rdata bytes hold each window constant's expected value at its RVA") {
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const ch_host::WindowConstantExpects expect = ch_host::window_constant_expects(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, double> rdata = kept_rdata();
    CHECK(expect.tolerance_s > 0);
    const std::pair<std::uint64_t, double> pairs[] = {{rvas.normal_back, expect.normal_back_s},
                                                      {rvas.normal_front, expect.normal_front_s},
                                                      {rvas.precision_back, expect.precision_back_s},
                                                      {rvas.precision_front, expect.precision_front_s}};
    for (const auto& [rva, expect_s] : pairs) {
        INFO("rva " << rva);
        REQUIRE(rdata.count(rva) == 1);
        CHECK(std::abs(rdata.at(rva) - expect_s) <= expect.tolerance_s);
    }
}

TEST_CASE("the build-drift check passes build 6142's kept normal-mode constants") {
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const ch_host::WindowConstantExpects expect = ch_host::window_constant_expects(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, double> rdata = kept_rdata();
    CHECK_NOTHROW(ch_host::check_normal_constants(rdata.at(rvas.normal_back), rdata.at(rvas.normal_front), expect));
}

TEST_CASE("the build-drift check refuses constants read from moved addresses, naming each side that is off") {
    // A Clone Hero update that moved the constants makes the old RVAs read
    // other bytes; the kept precision pair is one such read.
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const ch_host::WindowConstantExpects expect = ch_host::window_constant_expects(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, double> rdata = kept_rdata();
    const double back = rdata.at(rvas.normal_back);
    const double front = rdata.at(rvas.normal_front);
    try {
        ch_host::check_normal_constants(rdata.at(rvas.precision_back), rdata.at(rvas.precision_front), expect);
        FAIL("the precision pair passed as the normal pair");
    } catch (const ch_host::BuildMismatchError& e) {
        const std::string text = e.what();
        CHECK(text.find("Clone Hero updated") != std::string::npos);
        CHECK(text.find("back window read") != std::string::npos);
        CHECK(text.find("front window read") != std::string::npos);
    }
    // Only the front off: only the front is named.
    try {
        ch_host::check_normal_constants(back, rdata.at(rvas.precision_front), expect);
        FAIL("a wrong front window passed");
    } catch (const ch_host::BuildMismatchError& e) {
        const std::string text = e.what();
        CHECK(text.find("back window read") == std::string::npos);
        CHECK(text.find("front window read") != std::string::npos);
    }
    // The swapped normal pair is refused too.
    CHECK_THROWS_AS(ch_host::check_normal_constants(front, back, expect), ch_host::BuildMismatchError);
}

TEST_CASE("the build-drift check takes a read within its tolerance and refuses one beyond it") {
    const ch_host::WindowConstantRvas rvas = ch_host::window_constant_rvas(CH_KIT_FACTS_JSON, "6142");
    const ch_host::WindowConstantExpects expect = ch_host::window_constant_expects(CH_KIT_FACTS_JSON, "6142");
    const std::map<std::uint64_t, double> rdata = kept_rdata();
    const double back = rdata.at(rvas.normal_back);
    const double front = rdata.at(rvas.normal_front);
    CHECK_NOTHROW(ch_host::check_normal_constants(back + expect.tolerance_s * 0.9, front - expect.tolerance_s * 0.9,
                                                  expect));
    CHECK_THROWS_AS(ch_host::check_normal_constants(back + expect.tolerance_s * 2, front, expect),
                    ch_host::BuildMismatchError);
    CHECK_THROWS_AS(ch_host::check_normal_constants(back, front - expect.tolerance_s * 2, expect),
                    ch_host::BuildMismatchError);
}

TEST_CASE("a build-drift refusal is a GameMemoryError, so every engine search's caller reports it") {
    // The searches' callers catch GameMemoryError (read_tools, play_tools,
    // sp_watch); a refusal outside it would end the tool instead.
    const ch_host::WindowConstantExpects expect = ch_host::window_constant_expects(CH_KIT_FACTS_JSON, "6142");
    CHECK_THROWS_AS(ch_host::check_normal_constants(0, 0, expect), ch_host::GameMemoryError);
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
    const std::vector<std::string> expected = {
        "PlayerSelectionMenu: 0 live, 0 destroyed; active: []",
        "MainMenu: 0 live, 0 destroyed; active: []; onlineMenuActive: []",
        "selected song: none",
        "GlobalVariables currentSongFolder: " + menu.at("globals").at("currentSongFolder").get<std::string>(),
        "GlobalVariables gameMode: 0",
        "GlobalVariables playerCount: 1"};
    for (const std::string& line : expected) CHECK_MESSAGE(std::count(lines.begin(), lines.end(), line) == 1, line);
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
    // The whole reply: refused before any step ran, so no step read the game
    // and no "stopped at" or "last read" line follows.
    CHECK(reply == "refused: player 'Drums' is not <Instrument>,<Difficulty>; nothing pressed");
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

TEST_CASE("kit_facts.json's engine offsets for the kit agent equal the facts table's, so the two homes cannot drift") {
    // play_message.cpp sends these two offsets to the kit agent from
    // kit_facts.json; GameMemory reads the same fields from the facts table.
    const json facts = ch_host::read_json(CH_KIT_FACTS_JSON);
    const ch_host::FieldOffsets offsets =
        ch_host::FieldOffsets::load(std::string(CH_FACTS_DIR) + "/facts-6142.tsv", "6142");
    for (const char* name : {"OFF_SONG_CLOCK", "OFF_SCORE"}) {
        INFO(name);
        const std::string text = facts.at("facts").at(name).at("value").get<std::string>();
        CHECK(std::stoull(text, nullptr, 0) == offsets.at(name));
    }
}
