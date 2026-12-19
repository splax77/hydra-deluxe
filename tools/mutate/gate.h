// The gate on a change's new tests: did each test the change added or changed
// catch a planted bug?
//
// It reads two things and works out no verdict of its own. Which bugs each
// test reaches and which it is credited with catching come from the report's
// one result (build_report in report.h), so the gate's counts are the ones
// tests.txt gives. Which lines the change added comes from hydra_precheck's
// --added-lines mode, which prints what precheck::AddedLines
// (tools/precheck/range.h), the one owner of that question, reads from the
// range's diff. This tool links nothing of the precheck, so it starts the
// precheck and reads its output (main.cpp).
//
// A test is judged when a line the range added falls inside it. A test runs
// from its own line in the run's test list to the line before the next test
// of the same file, and the last test of a file to the file's end. A change
// that only deletes lines inside a test adds none, so the gate does not judge
// it; the reviewer catches a test weakened that way.
//
// It decides nothing about the game and reads no chart.
#pragma once

#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "report.h"

namespace mutate {

// Inputs the gate cannot read.
class GateError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The lines a range added, per file (repo-relative, forward slashes). A file
// the range touched with no added line has an empty set.
using AddedByFile = std::map<std::string, std::set<int>>;

// Reads hydra_precheck --added-lines' output: one line per file the range
// touches, "<file>\t<line>,<line>,..." with the list empty when the range
// added no line to it. Throws GateError on any other line.
AddedByFile parse_added_lines(const std::string& text);

// A path as the gate compares it: backslashes made forward slashes, because
// doctest registers a Windows path with backslashes and the precheck prints
// forward ones.
std::string gate_path(const std::string& path);

// One refused test and the bugs it reached that have a counted run that ran
// it (counted_bugs in gate.cpp).
struct RefusedTest {
    std::string line;  // its "refused:" line
    std::vector<int> bugs;
};

// What the gate says.
struct GateResult {
    std::vector<std::string> test_lines;  // one per judged test, by file then line
    std::vector<std::string> file_lines;  // the files it could not look into, and the unchanged ones
    std::vector<RefusedTest> refused;
    size_t passed = 0;
    size_t not_judged = 0;
};

// The gate's lines for the named test files `files`, from the report `r` and
// the added lines `added`. Each file is named once, in the order given. Throws
// GateError on a file named twice.
GateResult judge(const Report& r, const AddedByFile& added, const std::vector<std::string>& files);

// The printed lines: the test lines, the file lines, then
// "gate: R refused, P passed, N not judged."
std::string gate_text(const GateResult& g);

// gate.txt: each refused test's line, then each bug it reached with a counted
// run, by number, with where it is and its stored verdict.
std::string gate_file_text(const GateResult& g, const Report& r);

}  // namespace mutate
