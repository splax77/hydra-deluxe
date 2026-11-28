// One bug run's verdict, the time a bug run may take, and a run folder scored
// again from the files it holds.
//
// A bug run is one hydra_tests process with one planted bug's switch on. Only
// two things decide its verdict: doctest's own pass or fail for each test,
// read from the listener's file (map.h reads it), and a crash that the run's
// files and exit code prove together (find_crash). bug_result is the one
// owner of that verdict; sort_red_tests says which red tests the bug explains.
// The report and the gate read the verdict bug_result stored and never work
// one out again.
//
// It decides nothing about the game and reads no chart.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"
#include "map.h"

namespace mutate {

// A run folder this file cannot score, or a file it cannot read or write.
class ScoreError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// hydra_tests' exit codes when doctest ends the run itself: every test passed,
// or some failed. Any other code (tests/run_guard.h's refusal, a crash the C
// runtime ends) means the run did not end the way a counted run ends.
constexpr int64_t kExitPassed = 0;
constexpr int64_t kExitFailed = 1;

// Writes `text` to the file `utf8_path` in a run folder, whole. Throws
// ScoreError when it cannot.
void write_run_file(const std::string& utf8_path, const std::string& text);

// The longest one bug run may take before it counts as stuck, given its own
// clean time (clean_seconds). The user chose this rule for the mutation tool,
// "own time plus 5s", in session 60c3a576 (docs/sessions/2026-11-16-60c3a576.md);
// it replaces D82 item 3's limit for this tool. No filed ruling holds it.
double test_timeout_seconds(double clean_seconds);

// The summary's words for the rule test_timeout_seconds applies.
const std::string& time_limit_rule();

// How long a run on these test files took with every switch off: the mapping
// run's own seconds for a run of every file (`files` none), else the sum of
// the mapping run's own times of the tests in those files (add_test_seconds
// in map.h puts them in). Throws ScoreError when such a test has no time.
double clean_seconds(const TestFiles& files, const TestMap& m, double map_seconds);

// The crash a run's files and exit code prove.
struct Crash {
    std::string test;  // the test that was running
    std::string how;   // how the crash shows
};

// The crash a bug run's listener file (`parsed`, null when the run wrote
// none), exit code and console output prove, or none. `expected` is the
// tests the run had to report, in order (expected_tests in map.h).
//
// Two kinds count, each only on its own evidence. doctest catches an access
// violation, an abort or a terminate (FatalConditionHandler in
// third_party/doctest/doctest.h): it fails the running test with the crash
// message, prints that message after its crash tag on the console, and exits
// with EXIT_FAILURE, or for an abort only with 3 (score.cpp says why). Windows
// ends a crash doctest cannot catch, such as a fast fail, with an error
// NTSTATUS, and the file's last record is then the start of the running test.
// Both need a whole file whose tests are the expected ones in order, up to the
// crashed one.
std::optional<Crash> find_crash(const ListenerFile* parsed, std::optional<int64_t> exit_code,
                                const std::optional<std::string>& log_text,
                                const std::vector<std::string>& expected);

// A red test the bug can explain directly, with what the listener recorded
// for it.
struct CaughtBy {
    std::string test;
    std::vector<CheckAt> checks;
    std::vector<std::string> exceptions;
};

// One run's red tests, sorted by what its own file shows. Tests red with no
// bug are in none of the three.
struct RedTests {
    // The map says the test reaches the bug, the switch was noted outside any
    // test in the mapping run, or the test noted the switch in this run.
    std::vector<CaughtBy> caught_by;
    // The test did not reach the bug, but an earlier test of the same process
    // did, or the switch was noted between tests before it, so the bug could
    // reach it through what the process keeps between tests (such as
    // tests/corpus_util.h's cached corpus work).
    std::vector<std::string> caught_through_shared_state;
    // Neither: nothing in this process ran the bug before or during the test.
    // An error, never a catch.
    std::vector<std::string> red_unexplained;
};

// Sorts switch n's run's red tests. `crashed` names a test the process died
// inside that wrote no ending of its own (find_crash's second kind); it is
// sorted as a red test after the file's last one.
RedTests sort_red_tests(int n, const TestMap& m, const ListenerFile& parsed,
                        const std::optional<std::string>& crashed = std::nullopt);

// One bug run's result. bugs/<n>.json holds it (to_json).
struct BugResult {
    int number = 0;
    TestFiles files;
    std::optional<int64_t> exit_code;
    double seconds = 0;  // rounded to the millisecond
    bool timed_out = false;
    // "timed_out" (stopped at its time limit; found, D82 item 3), "crashed"
    // (found; `crash` says where and how), "incomplete" (not counted; `why`
    // says what was wrong), "caught" (a test went red that the bug explains)
    // or "survived".
    std::string state;
    std::vector<std::string> why;
    std::optional<Crash> crash;
    RedTests red;
    // The red tests in the file, for a timed-out or incomplete run whose file
    // was read.
    std::optional<std::vector<std::string>> red_in_file;
    // For a timed-out run whose file was read: whether it has this field, and
    // the test running when the limit stopped it (none when no test was).
    bool has_running_at_limit = false;
    std::optional<std::string> running_at_limit;
    // The run's clean time and the limit it was given; the runner sets them.
    std::optional<double> clean_seconds;
    std::optional<double> time_limit_seconds;
};

// Switch n's result, from its run's parsed file (null when it wrote none), its
// exit code (none when there is none), its seconds, whether the time limit
// stopped it, its console output and the refusal of its file by
// parse_listener or by the file read, if there was one.
BugResult bug_result(int n, const TestMap& m, const TestFiles& files, const ListenerFile* parsed,
                     std::optional<int64_t> exit_code, double seconds, bool timed_out,
                     const std::optional<std::string>& log_text = std::nullopt,
                     const std::optional<std::string>& parse_error = std::nullopt);

// Reads one file a bug run left: its bytes, or none when the file does not
// exist. Throws when the file exists and cannot be read. The runner owns the
// reader, because a test process's file can stay locked for a moment after
// the process ends.
using ReadRunFile = std::function<std::optional<std::string>(const std::string& utf8_path)>;

// bug_result on a run's listener file and console output, read with `read`.
// A file that cannot be read or parsed makes the run incomplete, with the
// refusal as its reason.
BugResult result_from_files(int n, const TestMap& m, const TestFiles& files, const std::string& out_path,
                            const std::string& log_path, std::optional<int64_t> exit_code, double seconds,
                            bool timed_out, const ReadRunFile& read);

// A result as bugs/<n>.json holds it.
nlohmann::ordered_json to_json(const BugResult& r);

// The text a run folder's JSON files hold: indent 1, non-ASCII escaped, and
// a closing line break.
std::string json_file_text(const nlohmann::ordered_json& j);

// What a summary needs of mutants.json: each switch number it lists, and how
// many spots it skipped. rewrite.h's Listing is what the rewrite wrote; this
// is only the counts a summary reads back.
struct ListingCounts {
    std::vector<int> numbers;
    size_t skipped = 0;
};

// The summary's account of the bug runs' time limits: the rule and the lowest
// and highest limit given (null when no run was given one).
nlohmann::ordered_json time_limit_record(const std::vector<double>& limits);

// The counts of one run, every one read from the results. `time_limit` is the
// run's account of its limits (time_limit_record).
nlohmann::ordered_json summarize(const ListingCounts& listing, const TestMap& m, double map_seconds, int64_t map_exit,
                                 int processes, const std::vector<BugResult>& results, double wall_seconds,
                                 const nlohmann::ordered_json& time_limit);

// The --test-files a run folder's run was given, from its map.json's
// "test_files", or none: a map.json without it was a run of every file, and so
// was a folder with no map.json, whose mapping run stopped before any bug ran.
TestFiles stored_test_files(const std::string& run_dir, const ReadRunFile& read);

// The items with `sep` between them. The one joiner of the mutate tool's
// files, report and studies included.
std::string join(const std::vector<std::string>& items, const std::string& sep);

// One test of a run folder's map.json, as the runner wrote it: its id, file,
// registered line and own clean seconds (none when the map gave it none).
struct StoredMapTest {
    std::string id;
    std::string file;
    int line = 0;
    std::optional<double> seconds;
};

// map.json's tests by id. Throws ScoreError when the folder has no map.json
// or a test lacks a field the runner writes.
std::map<std::string, StoredMapTest> stored_map_tests(const std::string& run_dir, const ReadRunFile& read);

// Scores a run folder again from its files with the current rules, and starts
// no process. The map is read again from map.out. Each bugs/<n>.json is
// rewritten by result_from_files, given that run's .out and .log and the exit
// code, seconds and timed-out flag its old json stored: those are what the
// process gave and no file holds. The clean time and time limit it was run
// with are kept, so the map needs no test times. A bug whose stored test files
// are not the ones files_for names now stops the rescore (ScoreError), because
// its run did not run what the current rules would. summary.json, which only a
// finished run has, is written again from the new results, keeping the
// process count, wall time and time limits it had. Returns the new results by
// number.
std::vector<BugResult> rescore(const std::string& run_dir, const ListingCounts& listing, const ReadRunFile& read);

}  // namespace mutate
