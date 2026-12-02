// The kit agent's press scheduler (tools/ch_mcp/agent/press_schedule.ts) on a
// kept run, and the launch agent's patch order on its kept replies.
//
// The scheduler cases run `ch_host dry-run` (tools/ch_host/dry_run.cpp), which
// builds the run's play message with play_message and steps press_schedule.ts
// under Node once per row of the run's frame clock log. Each check reads the
// scheduler's own answers from the dry run's tally and its input file, and
// tests the read each press went down on against the band with the one owner,
// before_band_front and inside_band in src/core/squeeze_split.h.
//
// The run is row R1 of the CH1 plan: one whole run of Hail The Sun -
// Discography (2025) at 5000%, kept under hydra-data on this machine and not
// in the repo. ch_host is built on demand, with the Frida devkit, and no
// ordinary build of hydra_tests builds it. So these cases carry doctest's skip
// mark, as tests/test_ch_compare.cpp's R1 cases do: the main session builds
// ch_host and runs them by name with --no-skip. A missing file, a missing
// ch_host or a missing Node fails such a case; it never skips on its own.
//
// The launch case reads testdata/ch_runs/ls-d0-run1 and needs no build of the
// host, so it runs in every build.

#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/launch_program.h"
#include "core/squeeze_split.h"
#include "core/winstr.h"
#include "source_tree.h"
#include "temp_util.h"
#include "testdata_dirs.h"

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

const std::string kRunR1 = "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2/";

// The kept run's schedule made again by a later hydra_replay schedule, so it
// holds each activation's `number`, which the dry run's named lines read.
// schedule.json beside it is the file the run played, and stays as it was.
const char* const kRemadeSchedule = "schedule-v2.json";

json read_json_file(const std::string& path) {
    REQUIRE_MESSAGE(fs::exists(fs::u8path(path)), "missing file " << path);
    return json::parse(hydra::read_file_text(path));
}

// The dry run's tally (dry_run.cpp's driver writes it) and the play message
// it stepped, from its input file.
struct DryRun {
    json tally;
    json play;
};

// `ch_host dry-run` on a kept run: its schedule, its kit log (the setup
// reply's bindings and the play reply's pad path) and its frame clock log.
// The path index and the speed are the schedule's own, so the run is the one
// the schedule was made for. REQUIREs the dry run's exit to agree with the
// gems its report names, by the exit rule of dry_run_command in
// tools/ch_host/dry_run.cpp. Its refusal, or any other exit, fails the case.
DryRun dry_run(const std::string& run, const char* out_name) {
    const std::string schedule = run + kRemadeSchedule;
    const std::string kit_log = run + "kit-1.jsonl";
    const std::string frames = run + "frame_clock-1.csv";
    for (const std::string& f : {schedule, kit_log, frames})
        REQUIRE_MESSAGE(fs::exists(fs::u8path(f)), "missing kept-run file " << f);
    REQUIRE_MESSAGE(fs::exists(fs::u8path(CH_HOST_EXE)), "ch_host is not built: " << CH_HOST_EXE);
    const json doc = read_json_file(schedule);
    REQUIRE(doc["path_source"]["index"].is_number_integer());
    REQUIRE(doc["speed_percent"].is_number_integer());
    const fs::path out = fs::u8path(testtemp::temp_dir(std::string("ch_scheduler_") + out_name));
    const std::vector<std::string> args = {"dry-run",
                                           "--schedule", schedule,
                                           "--kit-log", kit_log,
                                           "--path-index", std::to_string(doc["path_source"]["index"].get<int>()),
                                           "--speed", std::to_string(doc["speed_percent"].get<int>()),
                                           "--frames", frames,
                                           "--out", out.u8string()};
    const hydra::app::ProgramOutput r =
        hydra::app::run_program(fs::u8path(CH_HOST_EXE).wstring(), hydra::wide_arguments(args), true);
    // A missing Node is dry_run.cpp's refusal, printed here, and fails the case.
    INFO("ch_host dry-run printed: " << r.out);
    REQUIRE((r.exit_code == 0 || r.exit_code == 1));
    // Each list's report ends with a "<list>: <n> gems named" line.
    int lists = 0;
    bool any_named = false;
    const std::regex count_line(R"(: (\d+) gems named\r?$)");
    std::istringstream lines(r.out);
    for (std::string line; std::getline(lines, line);) {
        std::smatch m;
        if (!std::regex_search(line, m, count_line)) continue;
        ++lists;
        any_named = any_named || std::stoi(m[1].str()) > 0;
    }
    REQUIRE(lists > 0);
    REQUIRE(r.exit_code == (any_named ? 1 : 0));
    DryRun d;
    d.tally = read_json_file((out / "dry_run.json").u8string());
    REQUIRE_FALSE(d.tally.contains("error"));
    d.play = read_json_file((out / "dry_run_input.json").u8string())["play"];
    return d;
}

// R1's dry run, made once for the cases that read it: one dry run steps every
// row of the run's frame clock log.
const DryRun& r1_dry_run() {
    static const DryRun d = dry_run(kRunR1, "r1");
    return d;
}

std::optional<hydra::Band> band_of(const json& b) {
    if (b.is_null()) return std::nullopt;
    hydra::Band out;
    out.from_ms = b["from_ms"].get<double>();
    out.to_ms = b["to_ms"].get<double>();
    out.from_strict = b["from_strict"].get<bool>();
    return out;
}

std::optional<double> ms_of(const json& v) {
    if (v.is_null()) return std::nullopt;
    return v.get<double>();
}

// One press the dry run sent, as its tally names it.
struct Press {
    int seq = 0;
    int index = 0;  // its chord
    std::optional<double> at_ms;
    double judged_ms = 0.0;  // the clock of the read it went down on
    std::optional<double> read_before_ms;
    std::optional<double> read_after_ms;
    std::optional<hydra::Band> band;
    std::vector<int> elements;
    std::optional<int> after_seq;  // its head, from the play message
};

std::map<int, Press> presses_of(const DryRun& d) {
    std::map<int, std::optional<int>> after;
    for (const json& e : d.play["entries"])
        after[e["seq"].get<int>()] =
            e["after_seq"].is_null() ? std::nullopt : std::optional<int>(e["after_seq"].get<int>());
    std::map<int, Press> out;
    for (const json& n : d.tally["presses"]) {
        Press p;
        p.seq = n["seq"].get<int>();
        p.index = n["index"].get<int>();
        p.at_ms = ms_of(n["at_ms"]);
        p.judged_ms = n["judged_ms"].get<double>();
        p.read_before_ms = ms_of(n["read_before_ms"]);
        p.read_after_ms = ms_of(n["read_after_ms"]);
        p.band = band_of(n["band"]);
        p.elements = n["elements"].get<std::vector<int>>();
        REQUIRE_MESSAGE(after.count(p.seq), "seq " << p.seq << " is not in the play message");
        p.after_seq = after.at(p.seq);
        CHECK_MESSAGE(out.emplace(p.seq, p).second, "seq " << p.seq << " was sent twice");
    }
    REQUIRE_FALSE(out.empty());
    return out;
}

bool shares_element(const Press& a, const Press& b) {
    for (int x : a.elements)
        for (int y : b.elements)
            if (x == y) return true;
    return false;
}

// Whether the scheduler's order held `p` back on the read before the one it
// went down on: its head had not gone down before that read, or an earlier
// chord's press on one of its elements was still waiting or down there, or
// went up on it (a pad that goes up on a read may not go down on it on the
// GetButton path).
bool held_by_order(const Press& p, const std::map<int, Press>& all) {
    const double read = *p.read_before_ms;
    if (p.after_seq) {
        const auto head = all.find(*p.after_seq);
        if (head != all.end() && head->second.judged_ms >= read) return true;
    }
    for (const auto& [seq, q] : all) {
        if (q.index >= p.index || !shares_element(p, q)) continue;
        if (q.judged_ms >= read || (q.read_after_ms && *q.read_after_ms == read)) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("ch scheduler: a dry run that refuses exits 2, not the 1 that a named gem gives" * doctest::skip()) {
    REQUIRE_MESSAGE(fs::exists(fs::u8path(CH_HOST_EXE)), "ch_host is not built: " << CH_HOST_EXE);
    // No frame source and no schedule: the arguments are refused before anything starts.
    const hydra::app::ProgramOutput r =
        hydra::app::run_program(fs::u8path(CH_HOST_EXE).wstring(), {L"dry-run"}, true);
    INFO("ch_host dry-run printed: " << r.out);
    CHECK(r.exit_code == 2);
    CHECK(r.out.find("refused: ") != std::string::npos);
}

TEST_CASE("ch scheduler: every press on the kept run R1 went down inside its band, or was named past it" *
          doctest::skip()) {
    const DryRun& d = r1_dry_run();
    const std::map<int, Press> presses = presses_of(d);
    std::set<int> past_band;
    for (const json& s : d.tally["past_band_seqs"]) past_band.insert(s.get<int>());
    size_t banded = 0;
    for (const auto& [seq, p] : presses) {
        if (!p.band) continue;
        ++banded;
        INFO("seq " << seq << " went down on the read at " << p.judged_ms << " ms, band " << p.band->from_ms << " to "
                    << p.band->to_ms);
        if (past_band.count(seq)) {
            // Named past its band: the owner says the read is past the back edge.
            CHECK_FALSE(hydra::inside_band(*p.band, p.judged_ms));
            CHECK_FALSE(hydra::before_band_front(*p.band, p.judged_ms));
        } else {
            CHECK(hydra::inside_band(*p.band, p.judged_ms));
        }
    }
    CHECK(banded > 0);
    // Every seq named past its band is a press the run sent.
    for (int seq : past_band) CHECK_MESSAGE(presses.count(seq), "seq " << seq << " named past its band was not sent");
}

TEST_CASE("ch scheduler: every press with an aim on the kept run R1 went down on the first read at or past its aim" *
          doctest::skip()) {
    const DryRun& d = r1_dry_run();
    const std::map<int, Press> presses = presses_of(d);
    size_t aimed = 0;
    for (const auto& [seq, p] : presses) {
        if (!p.at_ms) continue;
        ++aimed;
        INFO("seq " << seq << " aimed at " << *p.at_ms << " ms went down on the read at " << p.judged_ms << " ms");
        CHECK(p.judged_ms >= *p.at_ms);
        if (!p.read_before_ms || *p.read_before_ms < *p.at_ms) continue;
        // The read before was at or past the aim, so something held the press
        // there: a band front not yet reached, or the scheduler's order.
        const bool before_front = p.band && hydra::before_band_front(*p.band, *p.read_before_ms);
        INFO("the read before, at " << *p.read_before_ms << " ms, was at or past the aim");
        CHECK((before_front || held_by_order(p, presses)));
    }
    CHECK(aimed > 0);
}

TEST_CASE("ch scheduler: on the kept run R1 each pad's presses went down in chart order, a later group after its head" *
          doctest::skip()) {
    const DryRun& d = r1_dry_run();
    const std::map<int, Press> presses = presses_of(d);
    std::map<int, std::vector<const Press*>> on_element;
    for (const auto& [seq, p] : presses)
        for (int el : p.elements) on_element[el].push_back(&p);
    for (auto& [el, list] : on_element) {
        std::stable_sort(list.begin(), list.end(), [](const Press* a, const Press* b) { return a->index < b->index; });
        for (size_t k = 1; k < list.size(); ++k) {
            if (list[k - 1]->index == list[k]->index) continue;
            INFO("element " << el << ": chord " << list[k - 1]->index << " (seq " << list[k - 1]->seq << ") then chord "
                            << list[k]->index << " (seq " << list[k]->seq << ")");
            CHECK(list[k - 1]->judged_ms < list[k]->judged_ms);
        }
    }
    size_t later = 0;
    for (const auto& [seq, p] : presses) {
        if (!p.after_seq) continue;
        const auto head = presses.find(*p.after_seq);
        if (head == presses.end()) continue;  // its head was skipped, so it was too
        ++later;
        INFO("seq " << seq << " follows seq " << *p.after_seq);
        CHECK(head->second.judged_ms < p.judged_ms);
    }
    CHECK(later > 0);
}

TEST_CASE("ch launch: on the kept replies of ls-d0-run1 both byte checks passed, the write read back, then the loader ran") {
    const json patch = read_json_file((sourcetree::root() / "tools/ch_mcp/launch_patch.json").u8string());
    const std::string replies = corpus::testdata_root() + "/ch_runs/ls-d0-run1/launch-20261031-141438.jsonl";
    REQUIRE_MESSAGE(fs::exists(fs::u8path(replies)), "missing kept replies " << replies);
    std::vector<json> status;
    std::istringstream in(hydra::read_file_text(replies));
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const json row = json::parse(line);
        if (row.value("type", std::string()) == "send" && row["payload"].contains("loader_runs"))
            status.push_back(row["payload"]);
    }
    REQUIRE_FALSE(status.empty());
    size_t patched_at = status.size();
    for (size_t k = 0; k < status.size(); ++k) {
        const json& s = status[k];
        INFO("status reply id " << s["id"]);
        if (patched_at == status.size() && s["state"] == "patched") patched_at = k;
        if (k < patched_at) {
            // Before the write: nothing written, and the loader has not run.
            CHECK(s["after"].is_null());
            CHECK(s["loader_runs"] == 0);
        } else {
            // The two byte checks read the patch file's bytes, and the write
            // read back as the patch file's new bytes.
            CHECK(s["entry_before"] == patch["entry_expect"]);
            CHECK(s["before"] == patch["expect"]);
            CHECK(s["after"] == patch["write"]);
            CHECK(s["patched_at_ms"].is_number());
            // A loader run after the write found the written bytes.
            if (s["loader_runs"].get<int>() > 0) CHECK(s["bytes_at_first_run"] == patch["write"]);
        }
    }
    REQUIRE(patched_at < status.size());
    // The loader ran after the write, on a later reply.
    CHECK(std::any_of(status.begin() + static_cast<std::ptrdiff_t>(patched_at), status.end(),
                      [](const json& s) { return s["loader_runs"].get<int>() > 0; }));
}

// ---- an anchor's band holds the read it is judged on ------------------------
// The case below plays a schedule the real schedule code makes from a
// testdata/input chart with a timed squeeze, on R1's kit log for the pads'
// kit elements. It needs ch_host, so it carries the skip mark too. Its
// headers sit here, beside the one case that reads them.

#include <fstream>

#include "app/analysis.h"
#include "app/config.h"
#include "core/replay.h"
#include "corpus_util.h"
#include "parse/song.h"
#include "replay_schedule.h"

namespace {

// A schedule file the real schedule code wrote, and what the case reads of it.
struct AnchorScheduleFile {
    std::string chart;
    std::string path;
    json doc;
};

// The first stored path, in chart_paths() order, of a testdata/input chart
// whose schedule at the default margin writes and holds an anchor press,
// written to a file with the path_source and speed_percent hydra_replay
// schedule adds (path_source names path 0, which the dry run is told). A
// chart whose schedule stops is passed over: the schedule cases of
// test_schedule_from_engine.cpp own those stops. REQUIREs that one exists.
AnchorScheduleFile anchor_schedule_file() {
    using namespace hydra;
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const std::string& chart : corpus::chart_paths()) {
        const Song& song = corpus::song(chart, cfg.reading());
        if (song.is_empty()) continue;
        const HydraRecord& rec = corpus::analyzed(chart, cfg);
        for (const Path* p : rec.all_paths()) {
            std::vector<const Activation*> acts;
            for (const Activation& a : p->walk_activations()) acts.push_back(&a);
            const PathReplay replay = replay_stored_path(song, *p, cfg.rules);
            json doc;
            try {
                doc = schedule::schedule_json(song, acts, replay.result, cfg.rules, fill_rule_for(cfg.legacy_fills),
                                              schedule::kDefaultMarginMs);
            } catch (const std::runtime_error&) {
                continue;
            }
            const bool anchored = std::any_of(doc["presses"].begin(), doc["presses"].end(),
                                              [](const json& row) { return row["rule"] == "anchor"; });
            if (!anchored) continue;
            doc["path_source"] = json{{"file", chart}, {"index", 0}};
            doc["speed_percent"] = song.speed_percent();
            AnchorScheduleFile out;
            out.chart = chart;
            out.path = (fs::u8path(testtemp::temp_dir("ch_scheduler_anchor")) / "schedule.json").u8string();
            std::ofstream f(fs::u8path(out.path), std::ios::binary | std::ios::trunc);
            f << doc.dump();
            REQUIRE(static_cast<bool>(f));
            out.doc = std::move(doc);
            return out;
        }
    }
    FAIL("no stored path of a testdata/input chart writes a schedule with an anchor press");
    return {};
}

}  // namespace

TEST_CASE("ch scheduler: no anchor is read outside its band on an even frame list" * doctest::skip()) {
    // A schedule the real schedule code wrote for a corpus path with a timed
    // squeeze, played by `ch_host dry-run` on R1's kit log over an even frame
    // list whose step is a quarter of the file's margin (test input: well
    // inside the band an anchor's late room gives). An anchor goes down on
    // the first read at or after its judge time, so a one-point band is
    // missed on almost every read; the dry run then names the anchor's entry
    // "read outside its band". Fails on a one-point band, and when the file
    // holds no anchor entry the dry run sent.
    const AnchorScheduleFile s = anchor_schedule_file();
    INFO(s.chart);
    const std::string kit_log = kRunR1 + "kit-1.jsonl";
    REQUIRE_MESSAGE(fs::exists(fs::u8path(kit_log)), "missing kept-run file " << kit_log);
    REQUIRE_MESSAGE(fs::exists(fs::u8path(CH_HOST_EXE)), "ch_host is not built: " << CH_HOST_EXE);
    const double margin = s.doc["margin_ms"].get<double>();
    REQUIRE(margin > 0.0);
    const double step = margin / 4.0;
    const fs::path out = fs::u8path(testtemp::temp_dir("ch_scheduler_anchor_dry"));
    const std::vector<std::string> args = {"dry-run",
                                           "--schedule", s.path,
                                           "--kit-log", kit_log,
                                           "--path-index", "0",
                                           "--speed", std::to_string(s.doc["speed_percent"].get<int>()),
                                           "--even-step-ms", json(step).dump(),
                                           "--out", out.u8string()};
    const hydra::app::ProgramOutput r =
        hydra::app::run_program(fs::u8path(CH_HOST_EXE).wstring(), hydra::wide_arguments(args), true);
    INFO("ch_host dry-run printed: " << r.out);
    REQUIRE((r.exit_code == 0 || r.exit_code == 1));
    const json input = read_json_file((out / "dry_run_input_even.json").u8string());
    const json tally = read_json_file((out / "dry_run_even.json").u8string());
    REQUIRE_FALSE(tally.contains("error"));
    // The anchor entries: an entry of an anchor's chord whose band is the
    // anchor row's band.
    std::set<int> anchors;
    for (const json& row : s.doc["presses"]) {
        if (row["rule"] != "anchor") continue;
        for (const json& e : input["play"]["entries"])
            if (e["index"] == row["chord"] && e.contains("band") && e["band"] == row["band"])
                anchors.insert(e["seq"].get<int>());
    }
    REQUIRE_FALSE(anchors.empty());
    std::set<int> sent;
    for (const json& n : tally["presses"]) sent.insert(n["seq"].get<int>());
    for (int seq : anchors) CHECK_MESSAGE(sent.count(seq), "anchor seq " << seq << " was never sent");
    // Every line the dry run named for reading an entry outside its band.
    const std::regex outside_line(R"(NAMED seq (\d+),.*; read outside its band)");
    std::istringstream lines(r.out);
    for (std::string line; std::getline(lines, line);) {
        std::smatch m;
        if (!std::regex_search(line, m, outside_line)) continue;
        INFO(line);
        CHECK_FALSE(anchors.count(std::stoi(m[1].str())));
    }
}
