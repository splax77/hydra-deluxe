// The listener's file read back, the map of which tests reach which switch,
// and the doctest arguments each hydra_tests run of the mutation tool takes.
//
// tools/mutate/listener.cpp writes one file per hydra_tests run; its header
// is the one home of that file's records and escapes, and parse_listener
// reads exactly those. The mapping run (every switch off) gives the map; each
// bug run then takes only the test files that hold a test reaching its
// switch (files_for), named in one doctest source-file filter (filter_arg).
// The mapping run also prints each test's own time, which parse_durations
// reads from doctest's console output.
//
// Everything here works on text the caller has read; it opens no file and
// starts no process. It decides nothing about the game and reads no chart.
#pragma once

#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace mutate {

// A listener file, map or console output this file cannot read, or a run it
// refuses to name arguments for.
class MapError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// One field of the listener's file with listener.cpp's escape_field undone.
// Throws MapError on an escape that function never writes.
std::string unescape_field(const std::string& text);

// One test's key. doctest tells test cases apart by file, line and name, so
// the key holds all three.
std::string test_id(const std::string& name, const std::string& file, int line);

// One test as its "test" record gave it.
struct TestRecord {
    std::string name;
    std::string file;   // the path doctest registered, as the listener wrote it
    int line = 0;
    bool passed = false;          // doctest's own verdict
    std::vector<int> switches;    // in the order the run first noted them
    std::optional<double> seconds;  // its own time; set by add_test_seconds
};

// Where a failed check or FAIL message sits.
struct CheckAt {
    std::string file;
    int line = 0;
};

// Switches noted while no test ran, and how many tests had ended by then.
struct OutsideNote {
    size_t tests_ended = 0;
    std::vector<int> switches;
};

// The listener's file, read.
struct ListenerFile {
    std::map<std::string, TestRecord> tests;  // by test_id
    std::vector<std::string> order;           // test ids, in the order they ended
    std::map<std::string, std::vector<CheckAt>> checks;          // by test_id
    std::map<std::string, std::vector<std::string>> exceptions;  // by test_id
    std::map<std::string, std::vector<int>> outside;  // by the record's <when>
    std::vector<OutsideNote> outside_at;               // in file order
    // Each test that started and has no "test" record: the one that was
    // running when the process died. Sorted.
    std::vector<std::string> unended;
    // The test whose start is the file's last test record, or none when the
    // last test that started also ended.
    std::optional<std::string> running_at_end;
    // True when the file ends part way through a line. That line is not read,
    // because the process was stopped while writing it.
    bool partial_line = false;
};

// Reads a listener file's text. Throws MapError on a line whose kind or field
// count the listener's header does not give, a number that is not one, a
// verdict other than passed or failed, a test written twice, and a check or
// exception record outside the test it names.
ListenerFile parse_listener(const std::string& text);

// Which tests reach which switch, from the mapping run.
struct TestMap {
    std::map<std::string, TestRecord> tests;
    std::vector<std::string> order;
    std::map<int, std::vector<std::string>> reach;  // switch -> test ids, in order
    std::vector<int> outside;                       // noted outside any test, sorted
    std::vector<std::string> red_with_no_bug;       // tests that failed with every switch off
};

// The map of the mapping run's file. `listed` is every switch number
// mutants.json lists; a reached switch outside it throws MapError, because
// then the build does not hold the copies that listing describes.
TestMap build_map(const ListenerFile& parsed, const std::set<int>& listed);

// Every switch a test reaches or that was noted outside any test, sorted.
std::vector<int> reached_switches(const TestMap& m);

// The run's --test-files, or none when every test file runs.
using TestFiles = std::optional<std::vector<std::string>>;

// --test-files as the user gave them, each name through gate_path in gate.h,
// the one owner of the slash rule that gate --files follows too. The listener
// records whichever slash this build's doctest registers, so every comparison
// with a recorded path goes through gate_path on both sides (check_test_files,
// recorded_test_files), and the mapping run's filter takes either slash
// (run_args). run() in runner.cpp calls it once, where the names enter a run.
TestFiles given_test_files(const TestFiles& names);

// The given names as the mapping run recorded them: each recorded test file
// whose gate_path is one of the names, sorted and without repeats, or none
// when every file runs. After this, files_for, expected_tests, the bug runs'
// filters and map.json's test_files all hold the recorded form.
TestFiles recorded_test_files(const TestFiles& test_files, const TestMap& m);

// The test files switch n's run takes, sorted, or none for every test file.
// A switch noted outside any test is set before any test starts, so no one
// file can be named for it: its run takes every file the whole run takes.
// Any other switch takes the files of the tests that reach it.
TestFiles files_for(int n, const TestMap& m, const TestFiles& test_files);

// The doctest arguments that run only these test files: none for every file,
// else one source-file filter naming each file whole. The escapes follow
// parseCommaSepArgs in third_party/doctest/doctest.h, which splits a filter at
// each comma not escaped. It is one argument because tests/run_guard.h
// refuses a filter given twice. doctest matches each name against the path it
// registered with * and ? as wildcards, so a file holding either, or an empty
// list, throws MapError.
std::vector<std::string> filter_arg(const TestFiles& files);

// Throws MapError when the mapping run's tests do not match --test-files: a
// named file with no recorded test, or a recorded test from a file not named.
// The names and the recorded paths are compared through gate_path, so either
// slash on either side matches.
void check_test_files(const TestFiles& test_files, const TestMap& m);

// The doctest argument the mapping run takes so its console output gives
// each test's own time (parse_durations reads it).
const std::string& duration_arg();

// One hydra_tests run's doctest arguments: the mapping run when `n` is none,
// else switch n's bug run, whose files come from files_for on `m`. `first` is
// the place a part of a bug's run starts at (PartRun in score.h): a part after
// the first also gives doctest's --first, which counts the tests that pass
// the filter from 1 (third_party/doctest/doctest.h), as expected_from in
// score.h counts the bug's expected tests. Throws MapError on place 0, and on
// any place but 1 for the mapping run, which has no parts. The mapping run's
// filter puts doctest's one-character wildcard for each slash of a name, since
// it runs before the recorded paths are known; a bug run's filter names the
// recorded paths whole (filter_arg).
std::vector<std::string> run_args(std::optional<int> n, const TestMap& m, const TestFiles& test_files,
                                  size_t first = 1);

// The mapping run's tests, in order, that a run on these files must report.
std::vector<std::string> expected_tests(const TestFiles& files, const TestMap& m);

// Each test's own seconds, by test_id, from the console output of a run given
// duration_arg(). The line shapes are doctest's ConsoleReporter
// (logTestStart, file_line_to_stream and test_case_end in doctest.h). A time
// line names its test; the nearest header before it is read only when two
// tests share that name. Throws MapError, naming the line, when a time names
// no test of the map, names two the header does not tell apart, or a test
// gets two times: a time is never guessed.
std::map<std::string, double> parse_durations(const std::string& log_text, const TestMap& m);

// Puts each test's own seconds from parse_durations into the map. Throws
// MapError when a test of the map has no time, so no clean time is a guess.
void add_test_seconds(TestMap& m, const std::map<std::string, double>& durations);

}  // namespace mutate
