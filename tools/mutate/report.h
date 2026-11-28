// The report of one mutation run, written as three text files.
//
// It reads what the runner left in a run folder and the build's mutants.json.
// It never works out a verdict: each bug's state is the one its
// bugs/<n>.json holds, and bug_result in score.h is the one owner of scoring.
// A run scored by older rules is brought up to date first with rescore
// (score.h). The map, which test reaches which bug, is read from the run's
// map.out by map.h's build_map.
//
// The three files:
//
//     report.txt   the limits, the counts and the lists of bugs by state
//     bugs.txt     each bug: file, line, the change, its verdict and every
//                  test that went red in its run, with the checks that failed
//     tests.txt    each test: how many bugs it reaches and how many it
//                  caught, the tests that caught none first
//
// Every count in them comes from build_report's one result, so the three
// files cannot disagree. It decides nothing about the game and reads no chart.
#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "map.h"
#include "score.h"

namespace mutate {

// A run folder or mutants.json the report cannot read, or files that do not
// belong together.
class ReportError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// One switch as mutants.json lists it, with what the report names it by.
// listing_json in rewrite.h is the one home of that file's shape.
struct ReportMutant {
    int number = 0;
    std::string file;
    int line = 0;
    std::string change;
};

// One skipped spot as mutants.json lists it.
struct ReportSkip {
    std::string file;
    int line = 0;
    std::string change;
    std::string reason;  // a key of the file's skip_reasons
};

// One test a bug run credits with catching its bug, and how.
struct Catch {
    std::string test;
    bool through_shared_state = false;  // false: the bug explains it directly
    std::vector<CheckAt> checks;
    std::vector<std::string> exceptions;
};

// One test of the mapping run in the report.
struct ReportTest {
    std::vector<int> reaches;  // the switches it reaches, sorted, each once
    std::vector<int> caught;   // the bugs it is credited with, by number
};

// Everything the three files say.
struct Report {
    std::string run;  // the run folder's own name
    std::vector<ReportMutant> mutants;  // in mutants.json's order
    std::map<int, ReportMutant> mutant_by_number;
    std::vector<ReportSkip> skipped;
    std::map<std::string, std::string> skip_reason_words;  // the file's skip_reasons
    TestMap map;
    std::map<int, BugResult> bugs;             // by number, as their json files hold them
    std::map<int, std::vector<Catch>> catches;  // by bug number
    std::map<std::string, ReportTest> tests;    // by test_id, every test of the map
    std::map<std::string, std::vector<int>> lists;  // bug numbers by state, sorted
    std::vector<int> not_reached;  // listed switches no test reaches
    std::vector<int> not_run;      // reached switches with no bug run
    std::vector<std::pair<int, std::string>> errors;  // each bug's red tests with no cause its run shows
    size_t catch_total = 0;
};

// The words the report gives each state bug_result can store. Each verdict
// comes from its bug's one run, so the words say so.
const std::vector<std::pair<std::string, std::string>>& state_words();

// One bugs/<n>.json read back into the result score.h's to_json wrote it
// from, every field to_json writes. `path` names the file in a refusal.
// Throws ReportError on a field it lacks or a state the report has no words
// for.
BugResult stored_result(const nlohmann::ordered_json& j, const std::string& path);

// Every bugs/<n>.json of the run folder `run_dir`, read with `read` and
// stored_result, by number. Throws ReportError when a file is not the bug it
// is named after. build_report reads its bugs with it.
std::map<int, BugResult> load_bugs(const std::string& run_dir, const ReadRunFile& read);

// The tests a bug run credits with catching its bug, each once: the ones the
// bug explains directly first, then the ones it reached through state an
// earlier test left. A red test with no cause the run shows is never one.
std::vector<Catch> catches(const BugResult& bug);

// The report of the run folder `run_dir` and the mutants.json its build was
// made from, read with `read`. Throws ReportError when the folder has no
// map.out or red_with_no_bug.txt, when red_with_no_bug.txt is not what the
// mapping run shows, when a bug file is not the bug it is named after or names
// a switch mutants.json does not list, and when a bug credits a test the
// mapping run does not hold. mutants.json is first checked by the runner's
// read_listing (runner.h), whose RunError it lets through, as it does map.h's
// MapError.
Report build_report(const std::string& run_dir, const std::string& mutants_path, const ReadRunFile& read);

// The tests in tests.txt's order: fewest catches first, then most bugs
// reached, then by name.
std::vector<std::string> zero_first(const Report& r);

std::string report_text(const Report& r);
std::string bugs_text(const Report& r);
std::string tests_text(const Report& r);

// Builds the report and writes the three files into `out_dir`, or into the
// run folder when none is given. Returns what it wrote them from.
Report write_report(const std::string& run_dir, const std::string& mutants_path, const ReadRunFile& read,
                    const std::optional<std::string>& out_dir = std::nullopt);

}  // namespace mutate
