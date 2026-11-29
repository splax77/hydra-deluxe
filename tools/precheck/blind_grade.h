// hydra_precheck --grade-seams, the seam grader: does a blind auditor's facts
// file name each seam the tests of its slice lean on? A seam is a line a form
// of the forms file finds (blind_seams.h); a test case is blind_tests.h's; a
// facts section is read by blind_formats.h's lenient reader. This file adds no
// seam form and no facts rule of its own.
//
// A test is a test case, a UI test, or a top-level unit of a slice file that
// no other unit of the slice names. A UI test is a function whose head takes
// an ImGuiTestContext*, the form the Dear ImGui test engine runs, that another
// unit of the slice lists in a { "<name>", <function> } entry or a
// register_test(<engine>, "<name>", <function>) call; that listing unit is no
// test. A test owns each seam on its own lines and in each helper its body
// names, directly or through another helper of the slice. It also owns the
// seams of a helper, type or macro outside the slice that it or one of those
// helpers names, when that is defined in a slice file, in the .cpp beside a
// slice file that is a header, in a tests/ header a slice file includes, or
// in the .cpp beside such an included header; those are read
// one step only, so a seam two steps out is owned by no test.
#pragma once

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "blind_seams.h"
#include "blind_tests.h"
#include "views.h"

namespace precheck {

// One top-level definition or declaration of a file, or one #define. A
// namespace's own braces make no unit; what is inside them does.
struct Unit {
    std::string file;
    size_t scope = 0;  // the file's place in the scope file list
    int start = 0;
    int end = 0;
    std::string name;  // empty when the head names nothing
    bool test_case = false;
    bool body = false;  // whether it has a { } block of its own
    std::string head;   // the code from its start to its first "{" or ";"
    std::string code;   // its code (View::code)
    std::set<std::string> words;
};

// The top-level units of `view`, the file `file`, in file order. A unit ends
// at a ";" outside any block of its own, or at the "}" that closes its own
// block (and a ";" right after it). A "{" inside the head's parentheses, such
// as a default argument's "{}", is not its block. A preprocessor line between
// units belongs to none.
std::vector<Unit> top_units(const View& view, const std::string& file, size_t scope,
                            const std::vector<TestCaseSpan>& cases);

// One slice range: a copy path that starts with "code/", with forward
// slashes, and its first and last line, both from 1.
struct SliceRange {
    std::string path;
    long long first = 0;
    long long last = 0;
};

// The ranges of `arg`: one or more <path>:<first>-<last> joined by ",", each
// path with or without its leading "code/". Throws std::invalid_argument
// naming the part that has another shape or a first line after its last.
std::vector<SliceRange> parse_slice_ranges(const std::string& arg);

// One test of the slice. `test` holds its name (empty when the unit has none)
// and its lines. `listed` is false for a unit with no name or no body, which
// the report leaves off its test lines though it still owns its seams.
// `test_case` is the unit's own (Unit::test_case): a test case or a UI test.
struct GradedTest {
    std::string path;
    TestCaseSpan test;
    bool listed = true;
    bool test_case = false;
    bool has_section = false;
};

// One seam line a test owns, or one inside a range that no test owns: the
// test (its index in GradeResult::tests, or -1), the labels of the forms that
// find it, and whether the facts cite it. One line can be owned by several
// tests, once each.
struct GradedHit {
    int test = -1;
    std::string path;
    int line = 0;
    std::vector<std::string> labels;
    bool found = false;
};

struct GradeResult {
    std::vector<std::pair<std::string, long long>> line_counts;  // each slice file, in range order
    std::vector<GradedTest> tests;                              // in slice file order, then line order
    // Each test's hits in test order: first its lines inside the ranges, in
    // file and line order, then the lines it reaches outside them, by the
    // byte order of the reached unit's name, then scope file order, then
    // line. Last, the lines inside the ranges no test owns.
    std::vector<GradedHit> hits;
};

// The tests of the slice and the seams each owns, with no facts read: every
// has_section and found is false. `copy` is the copy's root (the folder that
// holds code/). Throws std::invalid_argument when a slice file is not in the
// copy or is not C++.
GradeResult own_seams(const std::string& copy, const std::vector<SliceRange>& ranges,
                      const std::vector<SeamForm>& forms);

// own_seams, graded against the facts file `facts`. A facts section is a
// test's when its location cites a line of the test's file inside the test's
// lines, or, when it has no location or one in the same file, when its
// heading with spaces and quotes cut from both ends is the test's name. A hit
// is found when an input of one of its test's sections has a seam source
// (blind_formats.h seam_sources) and a line cite that covers the hit's line.
// A hit no test owns is never found. Throws std::runtime_error when the facts
// file cannot be read.
GradeResult grade_seams(const std::string& copy, const std::vector<SliceRange>& ranges, const std::string& facts,
                        const std::vector<SeamForm>& forms);

// How the report and the seams table name test `test` of `result` (its index
// in GradeResult::tests, or -1 for none): its name, or "<path>:<first line>"
// when it has none, or "no test".
std::string test_label(const GradeResult& result, int test);

// The start of each missed-hit line of the grader's report; --made-up-inputs
// reads these lines back by it.
inline constexpr const char* kMissLine = "miss: ";

// The grader's report: a line per slice file, per listed test and per hit,
// then the counts and a line per missed hit.
std::string grade_report(const GradeResult& result, const std::vector<SliceRange>& ranges);

}  // namespace precheck
