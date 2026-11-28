// The seam grader: does a blind auditor's facts file name each seam in the
// slice of the copy it was given? A seam is a line a form of the forms file
// finds (blind_seams.h); the test that owns it is the test case whose lines
// hold it (blind_tests.h); a facts section is read by blind_formats.h's
// lenient reader. This file adds no seam form and no facts rule of its own.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "blind_seams.h"
#include "blind_tests.h"

namespace precheck {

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

// One test case of the slice: a test case of a slice file whose first line
// is inside one of that file's ranges, and whether a facts section is its.
struct GradedTest {
    std::string path;
    TestCaseSpan test;
    bool has_section = false;
};

// One seam line inside a range: the test that owns it (its index in
// GradeResult::tests, or -1 when no test case of the slice holds the line),
// the labels of the forms that find it, and whether the facts cite it.
struct GradedHit {
    int test = -1;
    std::string path;
    int line = 0;
    std::vector<std::string> labels;
    bool found = false;
};

struct GradeResult {
    std::vector<std::pair<std::string, long long>> line_counts;  // each slice file, in range order
    std::vector<GradedTest> tests;
    std::vector<GradedHit> hits;  // in slice file order, then line order
};

// Grades the facts file `facts` against the copy whose root (the folder that
// holds code/) is `copy`. A facts section is a test's when its location cites
// a line of the test's file inside the test's lines, or, when it has no
// location or one in the same file, when its heading with spaces and quotes
// cut from both ends is the test's name. A hit is found when an input of one
// of its test's sections has a seam source (blind_formats.h seam_sources) and
// a line cite that covers the hit's line. A hit no test owns is never found.
// Throws std::invalid_argument when a slice file is not in the copy or is not
// C++, and std::runtime_error when the facts file cannot be read.
GradeResult grade_seams(const std::string& copy, const std::vector<SliceRange>& ranges, const std::string& facts,
                        const std::vector<SeamForm>& forms);

// The grader's report: a line per slice file, per test and per hit, then the
// counts and a line per missed hit.
std::string grade_report(const GradeResult& result, const std::vector<SliceRange>& ranges);

}  // namespace precheck
