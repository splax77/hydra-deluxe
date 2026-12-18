// Two studies of one finished mutation run, read from its folder. Neither
// decides a verdict: every bug state, red test, catch and clean time they
// print is the one report.h, score.h and the run's files already hold.
//
// first-use: each copied test line (first_use_lines.txt) beside the test it
// sits in and what the run says that test caught. The test for a line is the
// test of the map in that file whose registered line is the nearest at or
// before it. A line outside every test case the precheck's named-place finder
// reads (precheck::place_at, in tools/precheck/definitions.h) gets no test and
// is marked so. "Bugs it caught" is build_report's own count for the
// test, the same as the run's tests.txt, shared-state catches included.
//
// timeout-split: the run's timed-out bugs split two ways. First by the test
// that was running when the limit stopped them (BugResult's running_at_limit
// and red_in_file) against a clean-time line the caller gives; no line is
// built in. Then by whether that test's body reaches one of the shared test
// waits tests/wait_util.h defines, to any depth through the functions of its
// own file and the headers it includes with quotes. This is a ceiling: a test
// that reaches a wait may have been stuck somewhere else.
//
// It decides nothing about the game and reads no chart.
#pragma once

#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "report.h"
#include "score.h"

namespace mutate {

// An input either study cannot read.
class StudyError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// ---- first-use ----

// One copied line: its slice, re-read line, test file and line.
struct FirstUseEntry {
    std::string slice;
    std::string md;
    std::string file;  // with forward slashes
    int line = 0;
};

// The copied lines, and the rows the copy could not place, as given.
struct FirstUseLines {
    std::vector<FirstUseEntry> entries;
    std::vector<std::string> not_placed;
};

// Reads first_use_lines.txt's text. Throws StudyError on an entry row it
// cannot read.
FirstUseLines read_first_use_lines(const std::string& text);

// One row of the table.
struct FirstUseRow {
    FirstUseEntry entry;
    std::optional<std::string> test;     // the test's name; none outside every test case
    std::optional<std::string> test_id;
    size_t reaches = 0;
    std::vector<int> caught;  // the report's catches for the test, sorted
    std::vector<int> shared;  // the part of them through shared state, sorted
    std::vector<int> exact;   // bugs whose failed checks name this exact line, sorted
};

// One row per copied line, every figure read from the report `r`. `read`
// reads a test file of the checkout at `repo`.
std::vector<FirstUseRow> first_use_rows(const std::vector<FirstUseEntry>& entries, const Report& r,
                                        const std::string& repo, const ReadRunFile& read);

// The table file's text.
std::string first_use_table(const std::vector<FirstUseRow>& rows, const std::vector<std::string>& not_placed,
                            const std::string& run_name);

// The one line the command prints after writing the table.
std::string first_use_summary(const std::vector<FirstUseRow>& rows, size_t not_placed);

// ---- timeout-split ----

// The test sources of a checkout, and which functions in them reach a wait.
class WaitSources {
public:
    // Reads tests/wait_util.h's waits at once. Throws StudyError when it holds
    // no function, or a looping function that sleeps nowhere this reads.
    WaitSources(std::string repo, ReadRunFile read);

    const std::set<std::string>& waits() const { return waits_; }

    // (the body names a wait itself, the helpers it calls that reach one,
    // sorted), for the test case registered at `line` of `rel`.
    std::pair<bool, std::vector<std::string>> reaches_wait(const std::string& rel, int line);

private:
    const std::optional<std::string>& text(const std::string& rel);
    const std::map<std::string, std::vector<std::string>>& defs(const std::string& rel);
    std::vector<std::string> closure(const std::string& rel);
    const std::map<std::string, std::string>& helpers(const std::string& rel);
    // The first line of each test case head in `rel`, as the precheck's
    // named-place finder reads them, in order.
    const std::vector<int>& test_heads(const std::string& rel);
    std::string body(const std::string& rel, int line);

    std::string repo_;
    ReadRunFile read_;
    std::map<std::string, std::optional<std::string>> texts_;
    std::map<std::string, std::map<std::string, std::vector<std::string>>> defs_;
    std::map<std::string, std::map<std::string, std::string>> helpers_;
    std::map<std::string, std::vector<int>> heads_;
    std::set<std::string> waits_;
};

// The four groups of the first split, and the bugs whose run left no result
// file to read.
struct TimeoutGroups {
    std::vector<int> red_already, fast, slow, between, no_result;
    std::optional<double> slow_median_clean;
};

// The timed-out bugs of `bugs`, in number order.
std::vector<const BugResult*> timed_out_bugs(const std::map<int, BugResult>& bugs);

// Each timed-out bug in its group, against the clean-time line `fast_below`.
// Throws StudyError when a bug stopped in a test map.json gives no clean time.
TimeoutGroups split_groups(const std::vector<const BugResult*>& bugs,
                           const std::map<std::string, StoredMapTest>& tests, double fast_below);

// One test running at a limit, on its side of the second split.
struct WaitRow {
    std::string test, file;
    int line = 0;
    bool waits = false;
    bool direct = false;
    std::vector<std::string> helpers;
    std::vector<int> bugs, no_red;
};

struct WaitSplit {
    // [tests, bugs, bugs with no failing test] on each side
    size_t totals_waits[3] = {0, 0, 0};
    size_t totals_no_wait[3] = {0, 0, 0};
    std::vector<WaitRow> rows;  // the "waits" side first, then by file and line
};

WaitSplit wait_split(const std::vector<const BugResult*>& bugs, const std::map<std::string, StoredMapTest>& tests,
                     WaitSources& src);

// The text the command prints. `fast_below` is printed with
// python_float_text.
std::string split_text(const TimeoutGroups& g, const WaitSplit& w, double fast_below);

// A float the way Python's repr writes it: the shortest text that reads back
// the same, with ".0" on a whole number, and an exponent from 1e16 up and
// below 1e-4.
std::string python_float_text(double v);

}  // namespace mutate
