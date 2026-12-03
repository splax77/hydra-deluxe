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
// The activation-order cases play a schedule the real schedule code makes
// from a written chart (schedule_charts.h's plain_song, with one chord moved
// to another pad), on R1's kit log for the pads' kit elements. They need
// ch_host too, so they carry the same skip mark.
//
// The launch case reads testdata/ch_runs/ls-d0-run1 and needs no build of the
// host, so it runs in every build.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/launch_program.h"
#include "core/model.h"
#include "core/replay.h"
#include "core/rules.h"
#include "core/squeeze_split.h"
#include "core/winstr.h"
#include "load_util.h"  // kTestFillRule
#include "replay_schedule.h"
#include "schedule_charts.h"  // plain_song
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

// ---- the activation-order cases ---------------------------------------------

// The written chart's ticks: the activation's chord, the chord it pays on
// another pad, and the end of its Star Power.
constexpr int64_t kActTick = 768;
constexpr int64_t kPaidTick = 1000;
constexpr int64_t kEndTick = 3000;
// test input: a fill figure with time to spare, so the ready chord is pressed plain
constexpr double kSpareFigureMs = 100.0;
// test input: the even step of the first dry run, which is read only for the
// play message and its start clock
constexpr double kFirstStepMs = 1.0;

// A schedule the real schedule code made, written to a file, with its chord
// rows' index by tick.
struct WrittenSchedule {
    std::string path;
    json doc;
    std::map<int64_t, int> index_at_tick;
};

// plain_song's Red chart with chord 0 moved to Blue and the chord at
// kPaidTick moved to Yellow, so no chord before the activation's shares its
// Red pad and the paid chord shares no pad with it. One activation at
// kActTick ends at kEndTick; replay_path pays every chord inside it, the
// Yellow one included. schedule_json makes the schedule; path_source, which
// hydra_replay schedule adds and ch_host requires, names path 0.
WrittenSchedule paid_chord_schedule() {
    using namespace hydra;
    Song song = test::plain_song({0, kActTick, kPaidTick, 1536, 2304, kEndTick, 3840});
    song.sequence[0].chord = hydra::Chord{};
    song.sequence[0].chord.add_note(NoteColor::Blue);
    song.sequence[2].chord = hydra::Chord{};
    song.sequence[2].chord.add_note(NoteColor::Yellow);
    Activation act;
    act.timecode = song.timecode(kActTick);
    act.bank_rise_ticks = {0, kActTick};
    act.own_fill_e_offset = kSpareFigureMs;
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{kActTick, kEndTick, SpEndKind::Activation}};
    act.transfer_post = TransferScale{1.0, 1.0};
    ReplayWindow w;
    w.act_tick = kActTick;
    w.deact_tick = kEndTick;
    const ReplayResult replay = replay_path(song, {w});
    REQUIRE(replay.chords.size() == song.sequence.size());
    REQUIRE_FALSE(replay.chords[2].paid_by.empty());
    WrittenSchedule out;
    out.doc = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule,
                                      schedule::kDefaultMarginMs);
    out.doc["path_source"] = json{{"file", "a chart test_ch_scheduler.cpp writes"}, {"index", 0}};
    for (const json& row : out.doc["chords"])
        out.index_at_tick[row["tick"].get<int64_t>()] = row["index"].get<int>();
    out.path = (fs::u8path(testtemp::temp_dir("ch_scheduler_paid")) / "schedule.json").u8string();
    std::ofstream f(fs::u8path(out.path), std::ios::binary | std::ios::trunc);
    f << out.doc.dump();
    REQUIRE(static_cast<bool>(f));
    return out;
}

// `ch_host dry-run` on `s` with R1's kit log and the frame arguments
// `frame_args`. `tag` is the frame list's file tag in dry_run.cpp's run_list
// ("" for --frames, "_even" for --even-step-ms). Its refusal fails the case;
// exit 0 or 1 (a gem named or none) both carry a tally.
DryRun dry_run_written(const WrittenSchedule& s, const std::vector<std::string>& frame_args, const char* out_name,
                       const std::string& tag) {
    const std::string kit_log = kRunR1 + "kit-1.jsonl";
    REQUIRE_MESSAGE(fs::exists(fs::u8path(kit_log)), "missing kept-run file " << kit_log);
    REQUIRE_MESSAGE(fs::exists(fs::u8path(CH_HOST_EXE)), "ch_host is not built: " << CH_HOST_EXE);
    const fs::path out = fs::u8path(testtemp::temp_dir(std::string("ch_scheduler_") + out_name));
    std::vector<std::string> args = {"dry-run",
                                     "--schedule", s.path,
                                     "--kit-log", kit_log,
                                     "--path-index", "0",
                                     "--speed", std::to_string(s.doc["speed_percent"].get<int>()),
                                     "--out", out.u8string()};
    args.insert(args.end(), frame_args.begin(), frame_args.end());
    const hydra::app::ProgramOutput r =
        hydra::app::run_program(fs::u8path(CH_HOST_EXE).wstring(), hydra::wide_arguments(args), true);
    INFO("ch_host dry-run printed: " << r.out);
    REQUIRE((r.exit_code == 0 || r.exit_code == 1));
    DryRun d;
    d.tally = read_json_file((out / ("dry_run" + tag + ".json")).u8string());
    REQUIRE_FALSE(d.tally.contains("error"));
    const json input = read_json_file((out / ("dry_run_input" + tag + ".json")).u8string());
    d.play = input["play"];
    d.play["start_clock_ms"] = input["start_clock_ms"];
    return d;
}

// The one play-message entry of the chord at `tick`.
const json& entry_at_tick(const DryRun& d, const WrittenSchedule& s, int64_t tick) {
    const int index = s.index_at_tick.at(tick);
    const json* found = nullptr;
    for (const json& e : d.play["entries"]) {
        if (e["index"].get<int>() != index) continue;
        REQUIRE_MESSAGE(found == nullptr, "the chord at tick " << tick << " has more than one entry");
        found = &e;
    }
    REQUIRE_MESSAGE(found != nullptr, "the chord at tick " << tick << " has no entry");
    return *found;
}

// The last song time a read could still be before `e` may go: its band's
// back edge, or its aim when it has no band.
double last_time_of(const json& e) {
    return e["band"].is_object() ? e["band"]["to_ms"].get<double>() : e["at_ms"].get<double>();
}

// The first song time `e` may go at: its band's front edge, or its aim when
// it has no band.
double first_time_of(const json& e) {
    return e["band"].is_object() ? e["band"]["from_ms"].get<double>() : e["at_ms"].get<double>();
}

// The judged clock of each press the tally lists, by seq.
std::map<int, double> judged_by_seq(const DryRun& d) {
    std::map<int, double> out;
    for (const json& n : d.tally["presses"]) out[n["seq"].get<int>()] = n["judged_ms"].get<double>();
    return out;
}

// The written schedule, the first dry run over it, and the two entries the
// cases read: the activation's chord's and the paid Yellow chord's. REQUIREs
// the play message to name the activating entry in the paid entry's
// after_act_seqs, which is the schedule's after_activations carried out.
struct PaidCase {
    WrittenSchedule s;
    DryRun first;
    json act;
    json paid;
};

const PaidCase& paid_case() {
    static const PaidCase c = [] {
        PaidCase out;
        out.s = paid_chord_schedule();
        out.first = dry_run_written(out.s, {"--even-step-ms", json(kFirstStepMs).dump()}, "paid_first", "_even");
        out.act = entry_at_tick(out.first, out.s, kActTick);
        out.paid = entry_at_tick(out.first, out.s, kPaidTick);
        const json& named = out.paid["after_act_seqs"];
        REQUIRE(named.is_array());
        CHECK(std::find(named.begin(), named.end(), out.act["seq"]) != named.end());
        return out;
    }();
    return c;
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

TEST_CASE("ch scheduler: a chord an activation pays on another pad goes down on a read after its activating gem" *
          doctest::skip()) {
    // The even step is wide enough that the first read after the start clock
    // is past both entries' last times, so the activating gem and the paid
    // Yellow chord are both free to go on that one read: nothing earlier
    // holds their pads, and neither is a later group. Fails when the kit
    // ignores after_act_seqs, because both then go down on that read.
    const PaidCase& c = paid_case();
    const double start = c.first.play["start_clock_ms"].get<double>();
    const double last = std::max(last_time_of(c.act), last_time_of(c.paid));
    REQUIRE(last > start);
    const double step = 2.0 * (last - start);
    const DryRun d = dry_run_written(c.s, {"--even-step-ms", json(step).dump()}, "paid_wide", "_even");
    const std::map<int, double> judged = judged_by_seq(d);
    const int act_seq = c.act["seq"].get<int>();
    const int paid_seq = c.paid["seq"].get<int>();
    REQUIRE(judged.count(act_seq));
    REQUIRE(judged.count(paid_seq));
    INFO("step " << step << " ms; activating seq " << act_seq << " judged at " << judged.at(act_seq)
                 << " ms, paid seq " << paid_seq << " judged at " << judged.at(paid_seq) << " ms");
    // The premise: the activating gem's read was past the paid entry's last
    // time, so its aim and band front held it on no read from there on.
    REQUIRE(judged.at(act_seq) > last);
    CHECK(judged.at(paid_seq) > judged.at(act_seq));
}

TEST_CASE("ch scheduler: a paid chord whose activating gem was skipped at load still goes down" * doctest::skip()) {
    // The frame list is even and starts where the activating entry is less
    // than the start lead ahead of the clock and the paid entry is not, so
    // the first read skips the activating entry alone. Fails when the kit
    // waits for a skipped entry: the paid entry then never goes down and the
    // dry run fails with it still open.
    const PaidCase& c = paid_case();
    const double act_last = last_time_of(c.act);
    const double paid_first = first_time_of(c.paid);
    REQUIRE(act_last < paid_first);
    const double clock0 = (act_last + paid_first) / 2.0 - c.first.play["start_lead_ms"].get<double>();
    const fs::path frames = fs::u8path(testtemp::temp_dir("ch_scheduler_paid_skip_frames")) / "frame_clock.csv";
    {
        std::ofstream f(frames, std::ios::binary | std::ios::trunc);
        f << "frame,clock_ms\n0," << json(clock0).dump() << "\n1," << json(clock0 + kFirstStepMs).dump() << "\n";
        REQUIRE(static_cast<bool>(f));
    }
    const DryRun d = dry_run_written(c.s, {"--frames", frames.u8string()}, "paid_skip", "");
    const int act_seq = c.act["seq"].get<int>();
    const int paid_seq = c.paid["seq"].get<int>();
    std::set<int> skipped;
    for (const json& s : d.tally["skipped_seqs"]) skipped.insert(s.get<int>());
    REQUIRE_MESSAGE(skipped.count(act_seq), "the activating seq " << act_seq << " was not skipped at load");
    CHECK_FALSE(skipped.count(paid_seq));
    CHECK_MESSAGE(judged_by_seq(d).count(paid_seq), "the paid seq " << paid_seq << " was never sent");
}

TEST_CASE("ch scheduler: a play message whose entry has no after_act_seqs is refused at load" * doctest::skip()) {
    // The play message the dry run built, loaded into PressSchedule under
    // Node as it is and with the paid entry's after_act_seqs taken out.
    // Fails when the kit reads a missing list as an empty one.
    const PaidCase& c = paid_case();
    wchar_t buf[MAX_PATH];
    const DWORD n = SearchPathW(nullptr, L"node.exe", nullptr, MAX_PATH, buf, nullptr);
    REQUIRE_MESSAGE((n != 0 && n < MAX_PATH), "node is not on PATH");
    const std::wstring node(buf);
    const fs::path dir = fs::u8path(testtemp::temp_dir("ch_scheduler_no_list"));
    const std::string ts = (sourcetree::root() / "tools/ch_mcp/agent/press_schedule.ts").generic_u8string();
    const auto load = [&](const json& play, const char* name) {
        const std::string path = (dir / name).generic_u8string();
        {
            std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc);
            f << play.dump();
            REQUIRE(static_cast<bool>(f));
        }
        const std::string script = "import { readFileSync } from \"node:fs\";\n"
                                   "const { PressSchedule } = await import(" + json("file:///" + ts).dump() + ");\n"
                                   "const play = JSON.parse(readFileSync(" + json(path).dump() + ", \"utf8\"));\n"
                                   "let out;\n"
                                   "try { out = { slots: new PressSchedule(play, () => 0).slots.size }; }\n"
                                   "catch (e) { out = { error: String(e.message) }; }\n"
                                   "console.log(JSON.stringify(out));\n";
        const hydra::app::ProgramOutput r =
            hydra::app::run_program(node, {L"--input-type=module", L"-e", hydra::wide_argument(script)}, true);
        INFO("node printed: " << r.out);
        REQUIRE(r.exit_code == 0);
        return json::parse(r.out);
    };
    json play = c.first.play;
    play.erase("start_clock_ms");
    // As built, the message loads, one slot per entry.
    const json whole = load(play, "whole.json");
    REQUIRE_FALSE(whole.contains("error"));
    CHECK(whole["slots"].get<size_t>() == play["entries"].size());
    for (json& e : play["entries"])
        if (e["seq"] == c.paid["seq"]) e.erase("after_act_seqs");
    // With the list taken out, the load refuses and names that entry.
    const json cut = load(play, "no_list.json");
    REQUIRE(cut.contains("error"));
    const std::string error = cut["error"].get<std::string>();
    INFO("the refusal: " << error);
    CHECK(error.find("entry " + c.paid["seq"].dump()) != std::string::npos);
    CHECK(error.find("after_act_seqs") != std::string::npos);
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
