// hydra_replay ch-compare, ch-sp-compare and ch-hit-report
// (tools/replay_ch_compare.h), on a kept Clone Hero run.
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
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/config.h"
#include "core/replay.h"
#include "core/winstr.h"
#include "parse/song.h"
#include "replay_ch_compare.h"
#include "replay_json.h"  // windows_from_json
#include "search/graph.h"
#include "temp_util.h"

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
                      {"hydra_replay", "ch-sp-compare", "--watch", kWatch, "--schedule", kSchedule,
                       "--press-log", kPressLog});
    CHECK(r.code == 0);
    for (const ch_compare::GameActivation& a : flags)
        line_starting(r, "activation " + std::to_string(a.number) + " at ");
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
