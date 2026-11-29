// hydra_precheck --find-seams: every seam hit in every test file of a blind
// copy (blind_copy.h), with its kind, written as the three tables the kinds
// step and the pass bar read (blind_kinds.h, blind_bars.h). Which lines are
// seams and which test owns each is own_seams' (blind_grade.h); this file
// adds no seam form and no ownership rule. It walks the copy and writes the
// tables.
#pragma once

#include <string>
#include <vector>

#include "blind_kinds.h"
#include "blind_seams.h"

namespace precheck {

// The three tables of one copy.
//   seams       one row per test and hit own_seams gives, each file of the
//               copy's tests/ and tools/ graded on its own with the whole
//               file as the slice. test_case is kTestCaseWord for a test case
//               or a UI test (GradedTest::test_case), "no" for another test,
//               and empty for a hit no test owns. A hit's kind is its kind
//               word and its file, so one word in two files is two kinds.
//   coverage    each seam name a src/ header declares and a tests/ file
//               names, with where, and whether any hit line names it.
//   file_kinds  per folder and suffix: files, files with no test, tests and
//               hits. A file the seam finder does not read
//               (seam_finder_reads) is counted as skipped, so none is left
//               out silently.
// file_kinds.tsv's state words: a kind whose files were read, and one whose
// files the seam finder does not read. A skipped row's no_test, tests and
// hits cells are empty.
inline constexpr const char* kReadState = "read";
inline constexpr const char* kSkippedState = "skipped";

struct FoundSeams {
    Table seams;
    Table coverage;
    Table file_kinds;
};

// The tables of the copy whose root is `copy` (the folder that holds code/),
// searched with `forms`. Throws std::invalid_argument when the copy has no
// code/tests, code/tools or code/src folder, and std::runtime_error naming
// the file when own_seams fails on one.
FoundSeams find_copy_seams(const std::string& copy, const std::vector<SeamForm>& forms);

}  // namespace precheck
