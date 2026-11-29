// The Star Power watch's rows and questions (tools/ch_host/sp_watch.h), on
// real watch files: the whole watch of the kept run of row R1 of the CH1 plan
// (Hail The Sun at 5000%, under hydra-data), and the head of the LS-R1 watch
// under testdata/ch_runs, written before the game's half field was read. No
// input is made up except the clock reads StoppedCheck is fed. ch_sp_compare's
// case calls the real worker, ch_host.exe, which runs the real hydra_replay.

// ch_test_child.h brings windows.h and the shared limit().
#include "ch_test_child.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "doctest.h"
#include "run_limits.h"
#include "json.hpp"
#include "sp_watch.h"
#include "waits.h"

namespace fs = std::filesystem;
using namespace ch_host;
using ch_test::limit;
using nlohmann::json;

namespace {

// The kept run of row R1.
const std::string kWatchR1 = std::string(CH_KEPT_RUN) + "/sp_watch-1.csv";
// A watch with no sp_half_u64 column.
const std::string kWatchNoHalf = std::string(CH_RUNS_DIR) + "/ls-r1-run1/sp_watch-1-head.csv";

std::vector<sp::WatchRow> rows_r1() {
    REQUIRE_MESSAGE(hydra::file_exists_utf8(kWatchR1), "the kept run R1's watch is not on this machine: " << kWatchR1);
    return sp::load_watch_rows(kWatchR1);
}

// The text of one tools/call of `tool` with `arguments` on the real worker,
// ch_host.exe, served on stdio as ch_mcp starts it. Its input closes after the
// call, and the worker answers every call it took before it exits.
std::string worker_call(const std::string& tool, const json& arguments) {
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE in_read = nullptr, in_write = nullptr, out_read = nullptr, out_write = nullptr;
    REQUIRE(CreatePipe(&in_read, &in_write, &sa, 0));
    REQUIRE(CreatePipe(&out_read, &out_write, &sa, 0));
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    HANDLE err = nullptr;
    const HANDLE self = GetCurrentProcess();
    DuplicateHandle(self, GetStdHandle(STD_ERROR_HANDLE), self, &err, 0, TRUE, DUPLICATE_SAME_ACCESS);
    hydra::app::ChildStdio stdio{in_read, out_write, err};
    const HANDLE process = static_cast<HANDLE>(
        hydra::app::start_child_process(hydra::win32_path(std::string(CH_HOST_EXE)), {}, &stdio));
    CloseHandle(in_read);
    CloseHandle(out_write);
    if (err) CloseHandle(err);

    auto output = std::make_shared<std::string>();
    std::thread reader([out_read, output] {
        char chunk[65536];
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(out_read, chunk, static_cast<DWORD>(sizeof chunk), &got, nullptr) || got == 0) break;
            output->append(chunk, got);
        }
        CloseHandle(out_read);
    });
    const std::vector<json> requests = {
        json{{"jsonrpc", "2.0"},
             {"id", 1},
             {"method", "initialize"},
             {"params",
              {{"protocolVersion", "2025-06-18"},
               {"capabilities", json::object()},
               {"clientInfo", {{"name", "test_sp_tools"}, {"version", "1"}}}}}},
        json{{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}},
        json{{"jsonrpc", "2.0"},
             {"id", 2},
             {"method", "tools/call"},
             {"params", {{"name", tool}, {"arguments", arguments}}}},
    };
    for (const json& message : requests) {
        const std::string line = message.dump() + "\n";
        DWORD wrote = 0;
        CHECK(WriteFile(in_write, line.data(), static_cast<DWORD>(line.size()), &wrote, nullptr));
    }
    CloseHandle(in_write);

    // The call runs hydra_replay under REPLAY_CAP_S; the worker's exit after
    // it gets FRONT_EXIT_CAP_S, as the front gives it.
    const Cap replay = limit("REPLAY_CAP_S");
    const Cap exit_cap = limit("FRONT_EXIT_CAP_S");
    const Cap cap{replay.name + " + " + exit_cap.name, replay.seconds + exit_cap.seconds};
    const Cap poll = limit("FRONT_POLL_S");
    const auto exited = [process] { return WaitForSingleObject(process, 0) == WAIT_OBJECT_0; };
    const WaitResult r = wait_capped(cap, exited, nullptr, &poll);
    if (r.capped()) TerminateProcess(process, 1);
    reader.join();
    CloseHandle(process);
    REQUIRE_MESSAGE(!r.capped(), r.cap_line());

    std::size_t start = 0;
    for (std::size_t end = output->find('\n'); end != std::string::npos; end = output->find('\n', start)) {
        std::string line = output->substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const json reply = json::parse(line);
        if (reply.contains("id") && reply["id"] == 2) return reply.at("result").at("content").at(0).at("text").get<std::string>();
    }
    FAIL("ch_host gave no tools/call result: " << *output);
    return {};
}

}  // namespace

TEST_CASE("each activation the rows show starts on a set flag after a clear one and ends on the next clear one") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const std::vector<sp::Activation> acts = sp::find_activations(rows);
    REQUIRE_FALSE(acts.empty());
    for (std::size_t n = 0; n < acts.size(); ++n) {
        const sp::Activation& a = acts[n];
        CHECK(a.number == static_cast<int>(n) + 1);
        CHECK(sp::is_active(rows[a.flip_row]));
        if (a.flip_row > 0) CHECK_FALSE(sp::is_active(rows[a.flip_row - 1]));
        const std::size_t end = a.drop_row ? *a.drop_row : rows.size();
        for (std::size_t i = a.flip_row; i < end; ++i) CHECK(sp::is_active(rows[i]));
        if (a.drop_row) CHECK_FALSE(sp::is_active(rows[*a.drop_row]));
    }
    // Every set flag belongs to one activation.
    std::size_t covered = 0, set = 0;
    for (const sp::Activation& a : acts) covered += (a.drop_row ? *a.drop_row : rows.size()) - a.flip_row;
    for (const sp::WatchRow& r : rows) set += sp::is_active(r) ? 1 : 0;
    CHECK(covered == set);
}

TEST_CASE("the first ready row is the game's half against its own meter, with the flag clear") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const auto ready = sp::first_ready(rows);
    REQUIRE(ready.has_value());
    const sp::WatchRow& r = rows[*ready];
    REQUIRE(r.half.has_value());
    CHECK(*r.half <= r.amount);
    CHECK_FALSE(sp::is_active(r));
    for (std::size_t i = 0; i < *ready; ++i) CHECK_FALSE((sp::game_ready(rows[i]) && !sp::is_active(rows[i])));
    bool says_ready = false;
    for (const std::string& line : sp::sp_lines(r)) {
        if (line == "ready: yes, the amount is at or over the game's half") says_ready = true;
    }
    CHECK(says_ready);
}

TEST_CASE("a window's activations are the ones whose flip lies inside it") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const std::vector<sp::Activation> all = sp::find_activations(rows);
    REQUIRE_FALSE(all.empty());
    const double flip_ms = rows[all.front().flip_row].clock_s * 1000.0;
    const std::vector<sp::Activation> inside = sp::flips_between(rows, flip_ms, flip_ms);
    REQUIRE(inside.size() == 1);
    CHECK(inside.front().flip_row == all.front().flip_row);
    const std::vector<std::string> lines = sp::between_lines(rows, flip_ms, flip_ms);
    REQUIRE_FALSE(lines.empty());
    CHECK(lines.front() == "activations inside: 1");
}

TEST_CASE("every rise is a step up of the amount between two rows") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const std::vector<sp::Rise> rises = sp::phrase_rises(rows);
    REQUIRE_FALSE(rises.empty());
    for (const sp::Rise& r : rises) CHECK(r.after > r.before);
}

TEST_CASE("a gap counts only when it is longer than the threshold") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const sp::GapSummary none = sp::gap_summary(rows, 1e12, std::nullopt);
    CHECK(none.count == 0);
    const sp::GapSummary some = sp::gap_summary(rows, 0, std::nullopt);
    REQUIRE(some.count > 0);
    CHECK(some.longest_ms > 0);
    CHECK(some.from_ms <= some.to_ms);
    // With a song end before every row, no gap is inside the song.
    CHECK(sp::gap_summary(rows, 0, -1000000).count == 0);
    CHECK(sp::gap_line(rows, 0, std::nullopt).find("(song length not known: every row counted)") != std::string::npos);
}

TEST_CASE("the host's watch writes the header the Python's watch wrote") {
    REQUIRE_MESSAGE(hydra::file_exists_utf8(kWatchR1), "the kept run R1's watch is not on this machine: " << kWatchR1);
    std::ifstream in(hydra::os_path(fs::u8path(kWatchR1)), std::ios::binary);
    REQUIRE(in);
    std::string kept;
    REQUIRE(std::getline(in, kept));
    if (!kept.empty() && kept.back() == '\r') kept.pop_back();
    CHECK(sp::watch_header() == kept);
}

TEST_CASE("the watch's CSV reads back as the rows it wrote") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const fs::path dir = fs::temp_directory_path() / "ch_host_sp_tools";
    fs::create_directories(hydra::os_path(dir));
    const std::string path = hydra::wide_to_utf8((dir / "round_trip.csv").wstring());
    {
        std::FILE* f = hydra::fopen_utf8(path, L"wb");
        REQUIRE(f != nullptr);
        std::fputs((sp::watch_header() + "\n").c_str(), f);
        for (const sp::WatchRow& r : rows) std::fputs((sp::csv_line(r) + "\n").c_str(), f);
        std::fclose(f);
    }
    const std::vector<sp::WatchRow> back = sp::load_watch_rows(path);
    REQUIRE(back.size() == rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK(sp::same_fields(back[i], rows[i]));
        CHECK(back[i].wall_s == rows[i].wall_s);
    }
}

TEST_CASE("a watch file with no half column loads, and no row of it is ready") {
    const std::vector<sp::WatchRow> rows = sp::load_watch_rows(kWatchNoHalf);
    REQUIRE_FALSE(rows.empty());
    for (const sp::WatchRow& r : rows) {
        CHECK_FALSE(r.half.has_value());
        CHECK_FALSE(sp::game_ready(r));
    }
    CHECK_FALSE(sp::first_ready(rows).has_value());
}

TEST_CASE("the clock check waits for the first move, then ends on a stall or a jump back") {
    const double stall = read_cap(CH_RUN_LIMITS_JSON, "STALL_S").seconds;
    const double jump = read_cap(CH_RUN_LIMITS_JSON, "JUMP_BACK_S").seconds;
    // A held song: the clock stands still for longer than the stall before
    // its release, and that does not end the watch.
    sp::StoppedCheck held(-2.0, 0.0, stall, jump);
    CHECK_FALSE(held.check(-2.0, stall * 2).has_value());
    CHECK_FALSE(held.check(-1.9, stall * 2 + 0.1).has_value());
    const auto frozen = held.check(-1.9, stall * 3 + 0.2);
    REQUIRE(frozen.has_value());
    CHECK(frozen->rfind("clock frozen at", 0) == 0);

    sp::StoppedCheck back(10.0, 0.0, stall, jump);
    CHECK_FALSE(back.check(10.0 - jump, 0.1).has_value());  // exactly the jump-back bound is not past it
    const auto jumped = back.check(10.0 - 2 * jump - 0.5, 0.2);
    REQUIRE(jumped.has_value());
    CHECK(jumped->rfind("clock jumped back", 0) == 0);
}

// ---- the lines the tools print ------------------------------------------------

namespace {

// A clock in seconds as "%.1f ms", worked out here so the test does not call
// the code it checks.
std::string ms_of_clock(double clock_s) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.1f ms", clock_s * 1000.0);
    return buf;
}

}  // namespace

TEST_CASE("an activation's line names its flip clock, the multipliers around it, its end time and when the flag cleared") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const std::vector<sp::Activation> acts = sp::find_activations(rows);
    REQUIRE_FALSE(acts.empty());
    for (const sp::Activation& a : {acts.front(), acts.back()}) {
        const sp::WatchRow& flip = rows[a.flip_row];
        const std::string before =
            a.flip_row > 0 ? std::to_string(rows[a.flip_row - 1].multiplier) + " before" : "no row before";
        const std::string cleared =
            a.drop_row ? "cleared at " + ms_of_clock(rows[*a.drop_row].clock_s) : "still set at the last row";
        CHECK(sp::activation_line(rows, a) ==
              "  activation " + std::to_string(a.number) + " at " + ms_of_clock(flip.clock_s) + ": multiplier " +
                  before + ", " + std::to_string(flip.multiplier) + " on the flip row; end time at the flip " +
                  ms_of_clock(flip.end_s) + "; flag " + cleared);
    }
}

TEST_CASE("ch_sp's lines hold the game's own fields of one kept row, and its ready line follows the half") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    // A row with the meter below the game's half and one at or over it.
    const sp::WatchRow* below = nullptr;
    const sp::WatchRow* over = nullptr;
    for (const sp::WatchRow& r : rows) {
        if (r.max == 0 || !r.half) continue;
        if (!below && r.amount < *r.half) below = &r;
        if (!over && r.amount >= *r.half) over = &r;
    }
    REQUIRE(below != nullptr);
    REQUIRE(over != nullptr);
    for (const sp::WatchRow* r : {below, over}) {
        const std::vector<std::string> lines = sp::sp_lines(*r);
        REQUIRE(lines.size() == 10);
        CHECK(lines[0] == "engine clock: " + ms_of_clock(r->clock_s));
        CHECK(lines[1] == "amount: " + std::to_string(r->amount) + " (sp_amount_u64)");
        CHECK(lines[2] == "max: " + std::to_string(r->max) + " (sp_max_u64)");
        CHECK(lines[3] == "game's half: " + std::to_string(*r->half) + " (sp_half_u64)");
        CHECK(lines[5] == (r->amount >= *r->half ? "ready: yes, the amount is at or over the game's half"
                                                 : "ready: no, the amount is below the game's half"));
        CHECK(lines[6] == "active flag: " + std::to_string(r->active) + (r->active != 0 ? " (on)" : " (off)"));
        CHECK(lines[8] == "multiplier: " + std::to_string(r->multiplier));
        CHECK(lines[9] == "overflow flag: " + std::to_string(r->overflow));
    }
}

TEST_CASE("the status lines count the activations and rises from since_ms on") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const std::vector<sp::Activation> acts = sp::find_activations(rows);
    REQUIRE(acts.size() >= 2);
    const double since = rows[acts[1].flip_row].clock_s * 1000.0;
    std::size_t want_acts = 0;
    for (const sp::Activation& a : acts) want_acts += rows[a.flip_row].clock_s * 1000.0 >= since ? 1 : 0;
    std::size_t want_rises = 0;
    for (std::size_t i = 1; i < rows.size(); ++i)
        want_rises += (rows[i].amount > rows[i - 1].amount && rows[i].clock_s * 1000.0 >= since) ? 1 : 0;
    const std::vector<std::string> lines = sp::since_lines(rows, since);
    REQUIRE(lines.size() == 2 + want_acts + want_rises);
    CHECK(lines[0].rfind("activations from ", 0) == 0);
    CHECK(lines[0].size() > 0);
    CHECK(lines[0].substr(lines[0].rfind(": ")) == ": " + std::to_string(want_acts));
    CHECK(lines[1 + want_acts].substr(lines[1 + want_acts].rfind(": ")) == ": " + std::to_string(want_rises));
    // Each rise line shows its size as after minus before.
    for (const sp::Rise& r : sp::phrase_rises(rows)) {
        if (r.ms < since) continue;
        const std::string size = "+" + std::to_string(r.after - r.before) + " (" + std::to_string(r.before) + " -> " +
                                 std::to_string(r.after) + ")";
        bool found = false;
        for (const std::string& l : lines) found = found || l.find(size) != std::string::npos;
        CHECK(found);
    }
}

TEST_CASE("the gap summary counts exactly the row pairs whose wall time differs by more than SP_GAP_MS") {
    const std::vector<sp::WatchRow> rows = rows_r1();
    const double gap_ms = ch_machine::RunLimits::load(CH_RUN_LIMITS_JSON).number("SP_GAP_MS");
    int want = 0;
    double longest = 0;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const double gap = (rows[i].wall_s - rows[i - 1].wall_s) * 1000.0;
        if (gap > gap_ms) {
            ++want;
            longest = std::max(longest, gap);
        }
    }
    const sp::GapSummary s = sp::gap_summary(rows, gap_ms, std::nullopt);
    CHECK(s.count == want);
    if (want > 0) CHECK(s.longest_ms == doctest::Approx(longest));
}

// ch_sp_compare on the real worker, which runs the real hydra_replay
// ch-sp-compare beside it. A score file that is not there is a refusal
// (exit 2), and the reply is one "compare failed" line naming the file, as
// sp_tools.ch_sp_compare's was, never the exit code.
TEST_CASE("ch_sp_compare answers a file hydra_replay cannot read with one compare failed line naming it") {
    const std::string dir = ch_test::case_folder("sp_compare_refusal");
    const std::string missing = hydra::join_folder(dir, "no_such_score.json");
    REQUIRE_FALSE(hydra::file_exists_utf8(missing));
    const std::string reply = worker_call(
        "ch_sp_compare", json{{"watch_csv", kWatchNoHalf}, {"score_json", missing}, {"schedule_json", missing}});
    INFO("reply: " << reply);
    CHECK(reply.rfind("compare failed: ", 0) == 0);
    CHECK(reply.find(missing) != std::string::npos);
    CHECK(reply.find('\n') == std::string::npos);
    CHECK(reply.find("exited") == std::string::npos);
    // The reason is hydra_replay's, without its own "not compared" lead-in.
    CHECK(reply.find("not compared") == std::string::npos);
}
