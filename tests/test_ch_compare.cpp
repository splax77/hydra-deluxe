// hydra_replay ch-compare, ch-sp-compare and ch-hit-report
// (tools/replay_ch_compare.h), on a kept Clone Hero run. The host's ch_compare
// and ch_sp_compare tools print these commands' lines.
//
// The run is row R1 of the CH1 plan: one whole run of Hail The Sun -
// Discography (2025) at 5000%, kept under hydra-data on this machine. Its
// chart is in the user's song library and its files run to tens of MB, so
// none of it is in the repo. The cases that read it carry doctest's skip
// mark: an ordinary run of hydra_tests leaves them out, and the main session
// runs them by name with --no-skip. A missing file fails such a case; it
// never skips on its own.

#include "doctest.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/activation_number.h"
#include "app/config.h"
#include "ch_machine/watch_activations.h"  // kWatchColumns
#include "core/note_window.h"  // kWindowBackMs
#include "core/replay.h"
#include "core/winstr.h"
#include "parse/song.h"
#include "replay_ch_compare.h"
#include "replay_json.h"  // windows_from_json
#include "search/graph.h"
#include "temp_util.h"
#include "testdata_dirs.h"  // corpus::testdata_root

using namespace hydra;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

const std::string kRun = "C:/Users/Patrick/Downloads/Hydra/hydra-data/ch-mcp-runs/2026-11-28/psb2-ls2/";
const std::string kStats = kRun + "scorestats-Hail_The_Sun_-_Discography_2025-20261128-111502.json";
const std::string kScore = kRun + "score.json";
const std::string kSchedule = kRun + "schedule.json";
const std::string kPressLog = kRun + "press-1.csv";
const std::string kWatch = kRun + "sp_watch-1.csv";
const std::string kHits = kRun + "hits-1.csv";
const std::string kMisses = kRun + "misses-1.csv";

json read_json_file(const std::string& path) {
    REQUIRE_MESSAGE(fs::exists(fs::path(path)), "missing kept-run file " << path);
    return json::parse(read_file_text(path));
}

struct Ran {
    int code = 0;
    std::vector<std::string> lines;
};

Ran run(int (*command)(const std::vector<std::string>&, std::ostream&), std::vector<std::string> args) {
    std::ostringstream out;
    Ran r;
    r.code = command(args, out);
    std::istringstream in(out.str());
    for (std::string line; std::getline(in, line);) r.lines.push_back(line);
    return r;
}

// The one line that starts with `head`; the case fails when there is not
// exactly one.
std::string line_starting(const Ran& r, const std::string& head) {
    std::vector<std::string> found;
    for (const std::string& l : r.lines)
        if (l.rfind(head, 0) == 0) found.push_back(l);
    REQUIRE_MESSAGE(found.size() == 1, "lines starting \"" << head << "\": " << found.size());
    return found.front();
}

bool holds(const std::string& line, const std::string& part) { return line.find(part) != std::string::npos; }

// The run's own settings, read from the stats file: what a run that asked for
// exactly what it played passes on the settings lines.
struct RunSettings {
    std::string checksum;
    long long speed = 0;
    bool no_fail = false;
    std::vector<std::string> modifiers;
};

RunSettings played_settings(const json& stats) {
    const json& p = stats.at("players").at(0);
    return RunSettings{stats.at("checksum").get<std::string>(), stats.at("playback_speed").get<long long>(),
                       p.at("no_fail").get<bool>(), p.at("modifiers").get<std::vector<std::string>>()};
}

std::vector<std::string> compare_args(const std::string& score, const RunSettings& s) {
    std::vector<std::string> a{"hydra_replay", "ch-compare", "--stats", kStats, "--score", score,
                               "--checksum", s.checksum, "--speed", std::to_string(s.speed),
                               "--no-fail", s.no_fail ? "on" : "off"};
    for (const std::string& m : s.modifiers) {
        a.push_back("--modifier");
        a.push_back(m);
    }
    return a;
}

// The decisive lines say pass or FAIL; the exit code is 0 exactly when the
// score line and every settings line say pass (D354 item 6).
void check_verdict_from_decisive_lines(const Ran& r) {
    bool pass = true;
    for (const char* head : {"score: ", "checksum: ", "playback_speed: ", "no_fail: ", "modifiers: "}) {
        const std::string l = line_starting(r, head);
        CHECK((holds(l, ": pass;") || holds(l, ": FAIL;")));
        pass = pass && holds(l, ": pass;");
    }
    CHECK(r.code == (pass ? 0 : 1));
}

// Every clue line reads one of the clue words (ch_compare::kClue*), never
// pass or FAIL.
void check_clues_decide_nothing(const Ran& r) {
    int clues = 0;
    for (const std::string& l : r.lines) {
        if (!holds(l, "(clue): ")) continue;
        ++clues;
        const std::string word = l.substr(l.find("(clue): ") + 8);
        bool known = false;
        for (const char* w : {ch_compare::kClueSame, ch_compare::kClueDiffers, ch_compare::kClueUnknown})
            known = known || word.rfind(std::string(w) + ";", 0) == 0;
        CHECK(known);
        CHECK_FALSE(holds(l, "pass"));
        CHECK_FALSE(holds(l, "FAIL"));
    }
    CHECK(clues > 0);
}

}  // namespace

TEST_CASE("ch-compare refuses a run's settings given in part, before reading a file") {
    // The files do not exist: the refusal comes first, so none is opened.
    const Ran r = run(ch_compare::run_ch_compare,
                      {"hydra_replay", "ch-compare", "--stats", "no-such-stats.json", "--score",
                       "no-such-score.json", "--checksum", "ABC"});
    CHECK(r.code == 2);
    REQUIRE(!r.lines.empty());
    CHECK(holds(r.lines.back(), "missing: --speed, --no-fail"));
}

TEST_CASE("ch-compare: the game's score from the stats file beside ReplayScore::total() for the run's path" *
          doctest::skip()) {
    const json stats = read_json_file(kStats);
    const json score = read_json_file(kScore);

    // Hydra's total for the path the score file names, worked out here by
    // the engine under the settings the file names.
    app::Settings s;
    s.view_prodrums = true;
    s.view_bass2x = true;
    s.speed_percent = score.at("speed_percent").get<int>();
    REQUIRE(s.chartmode_key() == score.at("chartmode").get<std::string>());
    const std::string chart = score.at("chart").get<std::string>();
    Song song = load_songpath(chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    const json dump = read_json_file(score.at("path_source").at("file").get<std::string>());
    std::vector<ReplayWindow> windows =
        windows_from_json(dump.at("paths").at(score.at("path_source").at("index").get<size_t>()));
    for (ReplayWindow& w : windows) (void)resolve_window_sqout(song, w);
    const int64_t hydra_total = replay_path(song, windows, s.rules).final.total();

    const RunSettings asked = played_settings(stats);
    const Ran r = run(ch_compare::run_ch_compare, compare_args(kScore, asked));
    const std::string line = line_starting(r, "score: ");
    CHECK(holds(line, "game " + std::to_string(stats.at("players").at(0).at("score").get<long long>()) + " "));
    CHECK(holds(line, "Hydra final.total " + std::to_string(hydra_total) + " "));
    for (const char* head : {"checksum: ", "playback_speed: ", "no_fail: ", "modifiers: "})
        CHECK(holds(line_starting(r, head), ": pass;"));
    check_verdict_from_decisive_lines(r);
    check_clues_decide_nothing(r);
}

TEST_CASE("ch-compare: the settings guard fails the run on each setting the run did not use" * doctest::skip()) {
    const RunSettings played = played_settings(read_json_file(kStats));
    struct Case {
        const char* head;
        RunSettings asked;
    };
    RunSettings checksum = played;
    checksum.checksum += "0";
    RunSettings speed = played;
    speed.speed += 1;
    RunSettings no_fail = played;
    no_fail.no_fail = !no_fail.no_fail;
    RunSettings modifiers = played;
    modifiers.modifiers.push_back("NoteShuffle");
    for (const Case& c : {Case{"checksum: ", checksum}, Case{"playback_speed: ", speed},
                          Case{"no_fail: ", no_fail}, Case{"modifiers: ", modifiers}}) {
        CAPTURE(c.head);
        const Ran r = run(ch_compare::run_ch_compare, compare_args(kScore, c.asked));
        CHECK(holds(line_starting(r, c.head), ": FAIL;"));
        CHECK(r.code == 1);
        for (const char* head : {"checksum: ", "playback_speed: ", "no_fail: ", "modifiers: "})
            if (std::string(head) != c.head) CHECK(holds(line_starting(r, head), ": pass;"));
        check_verdict_from_decisive_lines(r);
    }
}

TEST_CASE("ch-compare: a score file for another path changes clue lines, and only the decisive lines decide" *
          doctest::skip()) {
    const json score = read_json_file(kScore);
    const int run_index = score.at("path_source").at("index").get<int>();
    const int other = run_index == 0 ? 1 : 0;
    const std::string out = testtemp::temp_path("ch_compare_other_path", ".json");
    fs::remove(fs::path(out));
    // `hydra_replay score` writes the other path's file, as it wrote the run's.
    const std::string cmd = std::string("\"\"") + HYDRA_REPLAY_EXE + "\" score --chart \"" +
                            score.at("chart").get<std::string>() + "\" --path \"" +
                            score.at("path_source").at("file").get<std::string>() + "\" --index " +
                            std::to_string(other) + " --prodrums 1 --bass2x 1 --speed " +
                            std::to_string(score.at("speed_percent").get<int>()) + " --out \"" + out + "\"\"";
    REQUIRE(std::system(cmd.c_str()) == 0);

    const RunSettings played = played_settings(read_json_file(kStats));
    for (const std::string& file : {kScore, out}) {
        CAPTURE(file);
        const Ran r = run(ch_compare::run_ch_compare, compare_args(file, played));
        check_clues_decide_nothing(r);
        check_verdict_from_decisive_lines(r);
        CHECK(holds(line_starting(r, "path (reported): "),
                    "path " + std::to_string(ch_compare::path_number(file == kScore ? run_index : other)) + " of"));
    }
}

TEST_CASE("ch-sp-compare: each flag lands on the latest chord pressed at or before it" * doctest::skip()) {
    const ch_compare::CsvTable watch = ch_compare::read_csv(kWatch);
    const std::vector<ch_compare::LoggedPress> presses = ch_compare::read_press_log(kPressLog);
    const std::vector<ch_compare::FirstPress> firsts = ch_compare::first_presses(presses);
    const std::vector<ch_compare::GameActivation> flags = ch_compare::game_activations(watch);
    REQUIRE(!flags.empty());
    for (const ch_compare::GameActivation& a : flags) {
        const double at = ch_compare::watch_clock_ms(watch, a.flip_row);
        CAPTURE(a.number);
        const std::optional<ch_compare::FirstPress> landed = ch_compare::landing_chord(firsts, at);
        bool pressed_before = false;
        bool later_before = false;
        for (const ch_compare::LoggedPress& p : presses) {
            if (!p.judged_ms || *p.judged_ms > at) continue;
            if (!landed) { later_before = true; continue; }
            if (p.chord == landed->chord) pressed_before = true;
            if (p.chord > landed->chord) later_before = true;
        }
        if (landed) CHECK(pressed_before);
        CHECK_FALSE(later_before);
    }

    // The command prints one activation line per flag, numbered from 1.
    const Ran r = run(ch_compare::run_ch_sp_compare,
                      {"hydra_replay", "ch-sp-compare", "--watch", kWatch, "--score", kScore, "--schedule",
                       kSchedule, "--press-log", kPressLog});
    CHECK(r.code == 0);
    REQUIRE(!r.lines.empty());
    // With a press log, the first line says the judged times were used.
    CHECK(r.lines.front().rfind("press times: the game's judged times", 0) == 0);
    for (const ch_compare::GameActivation& a : flags)
        line_starting(r, "activation " + std::to_string(a.number) + " at ");
}

TEST_CASE("ch-sp-compare refuses a run with no score file, before reading a file") {
    // The files do not exist: the refusal comes first, so none is opened.
    const Ran r = run(ch_compare::run_ch_sp_compare,
                      {"hydra_replay", "ch-sp-compare", "--watch", "no-such-watch.csv", "--schedule",
                       "no-such-schedule.json"});
    CHECK(r.code == 2);
    REQUIRE(!r.lines.empty());
    CHECK(holds(r.lines.back(), "--score"));
}

TEST_CASE("ch-sp-compare: Hydra's activations are the score file's" * doctest::skip()) {
    const json score = read_json_file(kScore);
    const std::vector<ch_compare::HydraActivation> acts = ch_compare::score_activations(kScore);
    REQUIRE(acts.size() == score.at("activations").size());
    // Each activation's chord is the score's chord at its activation tick.
    std::map<long long, int> chord_at_tick;
    for (const json& c : score.at("chords")) chord_at_tick[c.at("tick").get<long long>()] = c.at("index").get<int>();
    for (size_t k = 0; k < acts.size(); ++k) {
        CAPTURE(k);
        CHECK(acts[k].act_tick == score.at("activations").at(k).at("act_tick").get<long long>());
        const auto it = chord_at_tick.find(acts[k].act_tick);
        CHECK(acts[k].chord.has_value() == (it != chord_at_tick.end()));
        if (acts[k].chord && it != chord_at_tick.end()) CHECK(*acts[k].chord == it->second);
    }

    const Ran r = run(ch_compare::run_ch_sp_compare,
                      {"hydra_replay", "ch-sp-compare", "--watch", kWatch, "--score", kScore, "--schedule",
                       kSchedule, "--press-log", kPressLog});
    CHECK(holds(line_starting(r, "activations: "),
                "Hydra " + std::to_string(acts.size()) + " (" + kScore + ")"));
}

TEST_CASE("ch-sp-compare with no press log lands flags by the schedule's planned press times" * doctest::skip()) {
    const json schedule = read_json_file(kSchedule);
    const std::vector<ch_compare::FirstPress> planned = ch_compare::planned_first_presses(kSchedule);
    // One planned time per chord the schedule's presses name, in chord order.
    std::set<int> pressed;
    for (const json& p : schedule.at("presses")) pressed.insert(p.at("chord").get<int>());
    REQUIRE(planned.size() == pressed.size());
    auto want = pressed.begin();
    for (const ch_compare::FirstPress& f : planned) CHECK(f.chord == *want++);

    const Ran r = run(ch_compare::run_ch_sp_compare,
                      {"hydra_replay", "ch-sp-compare", "--watch", kWatch, "--score", kScore, "--schedule",
                       kSchedule});
    CHECK(r.code == 0);
    REQUIRE(!r.lines.empty());
    // With none, it says the planned times were used.
    CHECK(r.lines.front().rfind("press times: planned", 0) == 0);
    // Each flag is landed on the latest chord planned at or before it, as
    // with judged times.
    const ch_compare::CsvTable watch = ch_compare::read_csv(kWatch);
    for (const ch_compare::GameActivation& a : ch_compare::game_activations(watch)) {
        CAPTURE(a.number);
        const std::string line = line_starting(r, "activation " + std::to_string(a.number) + " at ");
        if (a.flip_row == 0) continue;
        const std::optional<ch_compare::FirstPress> landed =
            ch_compare::landing_chord(planned, ch_compare::watch_clock_ms(watch, a.flip_row));
        if (landed) CHECK(holds(line, "chord " + std::to_string(landed->chord) + " ("));
    }
}

namespace {

// The schedule `hydra_replay schedule` wrote for the probe chart Trippin SP
// Spike, kept in the repo beside the host's tests: its activation at tick
// 34944 needs the early hit, so its ready chord has early_fill presses. The
// host's test_play_message.cpp reads the same file.
const std::string kEarlyFillSchedule =
    corpus::testdata_root() + "/../tools/ch_host/tests/data/early_fill_schedule.json";

// A time as the report prints it (ms_text in tools/replay_ch_compare.cpp).
std::string report_ms(double ms) {
    std::ostringstream s;
    s.setf(std::ios::fixed);
    s.precision(1);
    s << ms << " ms";
    return s.str();
}

// ch-sp-compare over `schedule` with a watch file that has the watch's header
// and no rows, so the game made no activation and every ready line's Hydra
// part comes from the schedule alone. The schedule is also the score file:
// its activations carry the act_tick and deact_ms score_activations reads,
// and its chords their tick and index, from the same path.
Ran sp_compare_on_schedule(const json& schedule, const std::string& tag) {
    const testtemp::ScopedFile watch(tag + "_watch", ".csv");
    const testtemp::ScopedFile file(tag + "_schedule", ".json");
    {
        std::ofstream w(hydra::os_path(watch.path), std::ios::binary);
        bool first = true;
        for (const char* col : ch_machine::kWatchColumns) {
            w << (first ? "" : ",") << col;
            first = false;
        }
        w << "\n";
        std::ofstream s(hydra::os_path(file.path), std::ios::binary);
        s << schedule.dump();
    }
    return run(ch_compare::run_ch_sp_compare, {"hydra_replay", "ch-sp-compare", "--watch", watch.path, "--score",
                                               file.path, "--schedule", file.path});
}

std::string ready_line(const Ran& r, size_t k) {
    return line_starting(r, "ready for activation " + std::to_string(app::activation_number(k)) + ": ");
}

}  // namespace

TEST_CASE("ch-sp-compare: the ready line holds the early_fill press's judge time from the file, and only when the "
          "file says the fill needs the early hit") {
    const json schedule = read_json_file(kEarlyFillSchedule);
    const json& acts = schedule.at("activations");
    REQUIRE(!acts.empty());
    std::map<int, double> chord_ms;
    for (const json& c : schedule.at("chords")) chord_ms[c.at("index").get<int>()] = c.at("ms").get<double>();

    SUBCASE("as written") {
        const Ran r = sp_compare_on_schedule(schedule, "ch_sp_compare_early_fill");
        REQUIRE(r.code == 0);
        size_t with = 0;
        for (size_t k = 0; k < acts.size(); ++k) {
            CAPTURE(k);
            const std::string line = ready_line(r, k);
            const json& ef = acts.at(k).at("early_fill");
            if (!ef.at("needs_early_hit").get<bool>()) {
                CHECK_FALSE(holds(line, "early_fill press"));
                CHECK_FALSE(holds(line, "early fill"));
                continue;
            }
            ++with;
            // The judge target of the ready chord's first early_fill press in
            // file order: its chord's ms plus its aim_ms, both the file's.
            const int chord = ef.at("ready_chord").get<int>();
            const json* first = nullptr;
            for (const json& p : schedule.at("presses"))
                if (p.at("chord").get<int>() == chord && p.at("rule").get<std::string>() == "early_fill") {
                    first = &p;
                    break;
                }
            REQUIRE(first != nullptr);
            CHECK(holds(line, "the early_fill press of chord " + std::to_string(chord) + " judged at " +
                                  report_ms(chord_ms.at(chord) + first->at("aim_ms").get<double>())));
        }
        CHECK(with > 0);
    }
    SUBCASE("the file's needs_early_hit decides, not the tool") {
        // The same file with every activation's needs_early_hit false: no
        // ready line names an early-fill press, though the presses and the
        // figures are still in the file.
        json said_no = schedule;
        for (json& act : said_no.at("activations")) act.at("early_fill").at("needs_early_hit") = false;
        const Ran r = sp_compare_on_schedule(said_no, "ch_sp_compare_early_fill_no");
        REQUIRE(r.code == 0);
        for (size_t k = 0; k < acts.size(); ++k) {
            CAPTURE(k);
            const std::string line = ready_line(r, k);
            CHECK_FALSE(holds(line, "early_fill press"));
            CHECK_FALSE(holds(line, "judged at"));
        }
    }
    SUBCASE("a schedule made before early fills were planned records none, and no time is printed") {
        json older = schedule;
        for (json& act : older.at("activations")) act.erase("early_fill");
        const Ran r = sp_compare_on_schedule(older, "ch_sp_compare_early_fill_older");
        REQUIRE(r.code == 0);
        for (size_t k = 0; k < acts.size(); ++k) {
            CAPTURE(k);
            const std::string line = ready_line(r, k);
            CHECK(holds(line, "the schedule records no early fill for it"));
            CHECK_FALSE(holds(line, "judged at"));
        }
    }
}

TEST_CASE("ch-hit-report: the hit trace's rows joined to the presses by frame" * doctest::skip()) {
    const ch_compare::CsvTable hits = ch_compare::read_csv(kHits);
    std::set<long long> pressed_frames;
    for (const ch_compare::LoggedPress& p : ch_compare::read_press_log(kPressLog))
        if (p.down_frame) pressed_frames.insert(*p.down_frame);
    const size_t kind = hits.column("kind");
    const size_t frame = hits.column("frame");
    size_t hit_rows = 0, unpressed = 0;
    for (const std::vector<std::string>& row : hits.rows) {
        if (row[kind] != "hit") continue;
        ++hit_rows;
        if (row[frame].empty() || !pressed_frames.count(std::stoll(row[frame]))) ++unpressed;
    }

    const Ran r = run(ch_compare::run_ch_hit_report,
                      {"hydra_replay", "ch-hit-report", "--hits", kHits, "--misses", kMisses, "--press-log",
                       kPressLog});
    CHECK(r.code == 0);
    CHECK(holds(line_starting(r, "Hit report: "), "Hit report: " + std::to_string(hit_rows) + " hits,"));
    CHECK(line_starting(r, "Hits with no press down on their frame: ") ==
          "Hits with no press down on their frame: " + std::to_string(unpressed));
}

// ---- ch-note-counts ------------------------------------------------------------
// The kept args-mode trace of live step L3 and its Window Map probe song's
// manifest are in the repo (testdata/ch_runs/2026-10-28-l3), so these cases
// run in every hydra_tests run.

namespace {

std::string l3_file(const std::string& name) { return corpus::testdata_root() + "/ch_runs/2026-10-28-l3/" + name; }

// How many lines of a trace log are `send` messages carrying a call.
size_t calls_in(const std::string& trace) {
    std::istringstream in(read_file_text(trace));
    size_t n = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.empty()) continue;
        const json m = json::parse(line);
        if (m.contains("payload") && m["payload"].is_object() && m["payload"].contains("call")) ++n;
    }
    return n;
}

std::string window_text() {
    std::ostringstream s;
    s << kWindowBackMs;
    return s.str();
}

std::vector<std::string> note_count_args(const std::string& trace, const std::string& manifest) {
    return {"hydra_replay", "ch-note-counts", "--trace", trace, "--manifest", manifest};
}

// The number before " of " in a count line, and the one after it.
std::pair<long long, long long> note_count_of(const std::string& line) {
    const size_t colon = line.rfind(": ");
    REQUIRE(colon != std::string::npos);
    const size_t of = line.find(" of ", colon);
    REQUIRE(of != std::string::npos);
    return {std::stoll(line.substr(colon + 2, of - colon - 2)), std::stoll(line.substr(of + 4))};
}

}  // namespace

TEST_CASE("ch-note-counts: the kept trace's calls and the manifest's notes, counted against the note window") {
    const std::string trace = l3_file("trace-wm-args.jsonl");
    const std::string manifest = l3_file("Window Map/manifest.json");
    const size_t calls = calls_in(trace);
    const size_t notes = json::parse(read_file_text(manifest)).at("notes").size();
    REQUIRE(calls > 0);
    const Ran r = run(ch_compare::run_ch_note_counts, note_count_args(trace, manifest));
    REQUIRE(r.code == 0);
    const auto within = note_count_of(line_starting(r, "calls within " + window_text() + " ms of their nearest note"));
    CHECK(within.second == static_cast<long long>(calls));
    CHECK(within.first <= within.second);
    const auto alone = note_count_of(line_starting(r, "notes with no call within " + window_text() + " ms: "));
    CHECK(alone.second == static_cast<long long>(notes));
    CHECK(alone.first <= alone.second);

    // --since skips calls for the first count only; past the last call none is left.
    std::vector<std::string> args = note_count_args(trace, manifest);
    args.insert(args.end(), {"--since", std::to_string(calls)});
    const Ran past = run(ch_compare::run_ch_note_counts, args);
    REQUIRE(past.code == 0);
    CHECK(note_count_of(line_starting(past, "calls within ")) == std::pair<long long, long long>{0, 0});
    CHECK(note_count_of(line_starting(past, "notes with no call within ")) == alone);
}

TEST_CASE("ch-note-counts: a call on the window's edge counts, one past it does not") {
    // Two notes far apart. One call sits exactly the window's back edge after
    // the first note; the other sits just past the edge after the second.
    const std::string dir = testtemp::temp_dir("ch_note_counts");
    const std::string manifest = dir + "/manifest.json";
    const std::string trace = dir + "/trace.jsonl";
    const double first = 1000.0;
    const double second = first + 100 * kWindowBackMs;
    json notes = json::array();
    notes.push_back({{"index", 0}, {"time_ms", first}});
    notes.push_back({{"index", 1}, {"time_ms", second}});
    std::ofstream(manifest) << json{{"notes", notes}}.dump();
    {
        std::ofstream t(trace);
        for (const double ms : {first + kWindowBackMs, second + kWindowBackMs + 1}) {
            json payload = {{"call", "hit"}, {"songTime", ms / 1000.0}, {"args", json::array()}};
            t << json{{"type", "send"}, {"payload", payload}}.dump() << "\n";
        }
        // A message that is not a call is passed over.
        t << json{{"type", "send"}, {"payload", {{"done", "song over"}}}}.dump() << "\n";
    }
    const Ran r = run(ch_compare::run_ch_note_counts, note_count_args(trace, manifest));
    REQUIRE(r.code == 0);
    CHECK(note_count_of(line_starting(r, "calls within ")) == std::pair<long long, long long>{1, 2});
    CHECK(note_count_of(line_starting(r, "notes with no call within ")) == std::pair<long long, long long>{1, 2});
    testtemp::remove_dir(dir);
}

TEST_CASE("ch-note-counts takes the notes from a score file instead, one per chord of the file") {
    // `hydra_replay score` writes the score file for the kept probe song's own
    // chart, as ch_trace_start's caller makes it.
    const testtemp::ScopedFile score("ch_note_counts_score", ".json");
    const std::string chart = l3_file("Window Map/notes.chart");
    const std::string cmd = std::string("\"\"") + HYDRA_REPLAY_EXE + "\" score --chart \"" + chart + "\" --out \"" +
                            score.path + "\"\"";
    REQUIRE(std::system(cmd.c_str()) == 0);
    const size_t chords = json::parse(read_file_text(score.path)).at("chords").size();
    REQUIRE(chords > 0);

    const std::string trace = l3_file("trace-wm-args.jsonl");
    const Ran r =
        run(ch_compare::run_ch_note_counts, {"hydra_replay", "ch-note-counts", "--trace", trace, "--score", score.path});
    REQUIRE(r.code == 0);
    CHECK(note_count_of(line_starting(r, "calls within ")).second == static_cast<long long>(calls_in(trace)));
    const auto alone = note_count_of(line_starting(r, "notes with no call within " + window_text() + " ms: "));
    CHECK(alone.second == static_cast<long long>(chords));
    CHECK(alone.first <= alone.second);
}

TEST_CASE("ch-note-counts refuses both --manifest and --score, and neither, with exit 2") {
    const std::string trace = l3_file("trace-wm-args.jsonl");
    const std::string manifest = l3_file("Window Map/manifest.json");
    const Ran both = run(ch_compare::run_ch_note_counts, {"hydra_replay", "ch-note-counts", "--trace", trace,
                                                          "--manifest", manifest, "--score", manifest});
    CHECK(both.code == 2);
    CHECK(holds(both.lines.back(), "exactly one of --manifest"));
    const Ran neither = run(ch_compare::run_ch_note_counts, {"hydra_replay", "ch-note-counts", "--trace", trace});
    CHECK(neither.code == 2);
    CHECK(holds(neither.lines.back(), "exactly one of --manifest"));
}

TEST_CASE("ch-note-counts refuses a score file whose chord has no ms, naming the file, with exit 2") {
    // The kept probe song's own score file, with its first chord's time taken out.
    const testtemp::ScopedFile score("ch_note_counts_no_ms", ".json");
    const std::string chart = l3_file("Window Map/notes.chart");
    const std::string cmd = std::string("\"\"") + HYDRA_REPLAY_EXE + "\" score --chart \"" + chart + "\" --out \"" +
                            score.path + "\"\"";
    REQUIRE(std::system(cmd.c_str()) == 0);
    json written = json::parse(read_file_text(score.path));
    REQUIRE_FALSE(written.at("chords").empty());
    written["chords"][0].erase("ms");
    std::ofstream(score.path, std::ios::trunc) << written.dump();

    const Ran r = run(ch_compare::run_ch_note_counts,
                      {"hydra_replay", "ch-note-counts", "--trace", l3_file("trace-wm-args.jsonl"), "--score", score.path});
    CHECK(r.code == 2);
    CHECK(holds(r.lines.back(), score.path));
    CHECK(holds(r.lines.back(), "`ms`"));
}

TEST_CASE("ch-note-counts refuses a missing flag and an unreadable trace with exit 2") {
    const std::string manifest = l3_file("Window Map/manifest.json");
    const Ran no_trace = run(ch_compare::run_ch_note_counts, {"hydra_replay", "ch-note-counts", "--manifest", manifest});
    CHECK(no_trace.code == 2);
    CHECK(holds(no_trace.lines.back(), "--trace"));
    const Ran missing = run(ch_compare::run_ch_note_counts, note_count_args(l3_file("no-such-trace.jsonl"), manifest));
    CHECK(missing.code == 2);
    CHECK(holds(missing.lines.back(), "no-such-trace.jsonl"));
}
