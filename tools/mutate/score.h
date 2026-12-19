// One bug run's verdict, the time a bug run may take, and a run folder scored
// again from the files it holds.
//
// A bug run is one or more hydra_tests processes, its parts, each with one
// planted bug's switch on (PartRun says more). Only two things decide each
// part's verdict: doctest's own pass or fail for each test,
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

// The tests of `expected` from the place `first` on. A place counts from 1
// in the whole list, the way doctest's --first counts the tests that pass the
// filter (third_party/doctest/doctest.h), so a part of a bug's run that starts
// at `first` must report these. Throws ScoreError on place 0.
std::vector<std::string> expected_from(const std::vector<std::string>& expected, size_t first);

// How long a run on these test files took with every switch off, from the
// place `first` of their expected tests (expected_tests in map.h) on: the
// mapping run's own seconds for a run of every file from place 1 (`files`
// none), else the sum of the mapping run's own times of those tests
// (add_test_seconds in map.h puts them in). Throws ScoreError when such a test
// has no time.
double clean_seconds(const TestFiles& files, const TestMap& m, double map_seconds, size_t first = 1);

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

// A bug's run is one or more parts, each one hydra_tests process with the
// bug's switch on. The first part runs every test of the bug's files. When a
// part crashes or its time limit stops it, the next part starts at the test
// after the last one it started (next_part_start), until every test has run
// or no next part can start. A test "ran" in a part when the part started it.

// What one part of a bug's run left: the place it started at (from 1, as
// expected_from counts), its parsed listener file (none when it wrote none),
// its console output, the refusal of its file by parse_listener or by the file
// read if there was one, its exit code (none when there is none), its seconds,
// whether the time limit stopped it, and the clean time and limit the runner
// gave it.
struct PartRun {
    size_t first = 1;
    std::optional<ListenerFile> parsed;
    std::optional<std::string> log_text;
    std::optional<std::string> parse_error;
    std::optional<int64_t> exit_code;
    double seconds = 0;
    bool timed_out = false;
    std::optional<double> clean_seconds;
    std::optional<double> time_limit_seconds;
};

// Where the part after `part` starts, as a place in the bug's whole expected
// list `expected` (expected_tests in map.h), or none when no part follows.
// It is the one owner of that rule: the runner asks it after each part and
// never works the place out itself, and bug_result checks every later part's
// place against it.
std::optional<size_t> next_part_start(const PartRun& part, const std::vector<std::string>& expected);

// A part after the first of a bug's run, as bugs/<n>.json holds it. Each
// field means what BugResult's field of the same name means for the first
// part; its red tests are in the bug's own lists.
struct LaterPart {
    size_t first = 0;        // its starting place
    std::string first_test;  // the test at that place
    std::optional<int64_t> exit_code;
    double seconds = 0;  // rounded to the millisecond
    bool timed_out = false;
    std::string state;
    std::vector<std::string> why;
    std::optional<Crash> crash;
    std::optional<std::vector<std::string>> red_in_file;
    bool has_running_at_limit = false;
    std::optional<std::string> running_at_limit;
    std::optional<double> clean_seconds;
    std::optional<double> time_limit_seconds;
};

// One bug run's result. bugs/<n>.json holds it (to_json).
struct BugResult {
    int number = 0;
    TestFiles files;
    // The fields from here to time_limit_seconds are its first part's.
    std::optional<int64_t> exit_code;
    double seconds = 0;  // rounded to the millisecond
    bool timed_out = false;
    // "timed_out" (stopped at its time limit; found, D82 item 3), "crashed"
    // (found; `crash` says where and how), "incomplete" (not counted; `why`
    // says what was wrong), "caught" (a test went red that the bug explains)
    // or "survived". The bug's state is its first part's.
    std::string state;
    std::vector<std::string> why;
    std::optional<Crash> crash;
    // Every part's red tests, each part's sorted by what its own process
    // shows (sort_red_tests), in part order.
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
    // The parts after the first, in order.
    std::vector<LaterPart> later_parts;
    // The bug's expected tests that no part started, in order, and the tests
    // only a later part scored "incomplete" started. The gate does not count
    // the bug for them.
    std::vector<std::string> never_ran;
};

// Switch n's result from every part its run made, in order. Throws
// ScoreError when there is no part, when the first does not start at place 1,
// or when a later part does not start where next_part_start puts it after the
// part before: then the parts are not a run the current rules give. A last
// part that next_part_start would follow leaves the tests after it never run.
BugResult bug_result(int n, const TestMap& m, const TestFiles& files, const std::vector<PartRun>& parts);

// bug_result on a run of one part: its parsed file (null when it wrote none),
// its exit code (none when there is none), its seconds, whether the time limit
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

// The name, before its extension, of part k's files of bug n in the run
// folder's bugs folder: "<n>" for part 1, else "<n>.p<k>". Each part has a
// .out (the listener file) and a .log (the console output).
std::string part_file_stem(int n, size_t k);

// One part's file paths and the facts its process gave, which no file holds.
struct PartFiles {
    size_t first = 1;
    std::string out_path;
    std::string log_path;
    std::optional<int64_t> exit_code;
    double seconds = 0;
    bool timed_out = false;
    std::optional<double> clean_seconds;
    std::optional<double> time_limit_seconds;
};

// Part k of bug n's files in the run folder's bugs folder `bugs_dir`
// (part_file_stem names them), starting at place `first`. The one owner of
// where a part's files are: the runner names a new part's files with it, and
// stored_part_files names a stored one's.
PartFiles part_paths(const std::string& bugs_dir, int n, size_t k, size_t first);

// The parts bug n's stored json `stored` (read from `path`) says its run made,
// each with its files and the facts its process gave, which no file holds: the
// first part's at the json's top level, each later part's in its entry of
// later_parts. The one reader of those fields; rescore and the runner's resume
// both call it. Throws ScoreError on a field the json lacks.
std::vector<PartFiles> stored_part_files(const std::string& bugs_dir, int n, const nlohmann::ordered_json& stored,
                                         const std::string& path);

// A part as its files hold it, read with `read`. A file that cannot be read
// or parsed is the part's refusal (PartRun::parse_error).
PartRun part_from_files(const PartFiles& files, const ReadRunFile& read);

// bug_result on every part's files, read with part_from_files.
BugResult result_from_files(int n, const TestMap& m, const TestFiles& files, const std::vector<PartFiles>& parts,
                            const ReadRunFile& read);

// result_from_files on a run of one part.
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
// and highest limit given to a first part (null when no run was given one);
// a later part's limit is in its own entry of its bug's later_parts.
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
// rewritten by result_from_files, given each of its parts' files
// (part_file_stem) and the starting place, exit code, seconds and timed-out
// flag its old json stored for that part: those are what the process gave and
// no file holds. The clean time and time limit each part was run with are
// kept, so the map needs no test times. A bug whose stored test files
// are not the ones files_for names now stops the rescore (ScoreError), because
// its run did not run what the current rules would. summary.json, which only a
// finished run has, is written again from the new results, keeping the
// process count, wall time and time limits it had. Returns the new results by
// number.
std::vector<BugResult> rescore(const std::string& run_dir, const ListingCounts& listing, const ReadRunFile& read);

}  // namespace mutate
