// The blind recheck's pass bar: bars B1 to B8, each a check on the files the
// recheck writes, each giving one line. The bars are the script-first
// recheck plan's "The pass bar, set before anything runs"
// (docs/superpowers/plans/2026-11-20-script-first-recheck.md, read at commit
// 4aa54d316). The outcome, answer and result words are blind_kinds.h's; the
// record flag words are blind_records.h's.
//
// questions.md, which B4, B5 and B6 read, is plain text. It has one section
// per kind of flaw, headed "## " and the kind's name, and no other "## "
// heading. Inside a section these lines count, each "<label>: <value>":
//   tests: <the kind's count of tests, as kinds.md gives it>
//   flagged records: <the kind's count of flagged records, as kinds.md gives it>
//   example code: <path>:<line> | <text quoted from that line>
//   example record: records/<NAME>.md:<line> | <text quoted from that line>
//   unsorted: <path>:<line>, one per unsorted hit nearest this kind
// and anywhere in the file "uncovered: <name>", one per seam name
// coverage.tsv marks uncovered. A "status:" line anywhere says "open".
#pragma once

#include <string>
#include <vector>

#include "blind_kinds.h"

namespace precheck {

class Repo;

// The files the bars read, each a path. An empty path is a file not given.
struct BarFiles {
    std::string seams;      // seams.tsv: test, test_file, test_case, hit_file, hit_line
    std::string coverage;   // coverage.tsv: name, state
    std::string hits;       // hits.tsv: hit, via, outcome, status
    std::string joined;     // joined.tsv: test, test file, state, result, kinds, records, status
    std::string kinds_md;   // kinds.md: one "## " section per outcome
    std::string matched;    // matched.tsv: record, match, test name, test file, newest copy, test state
    std::string unmatched;  // unmatched.tsv: record, match
    std::string questions;  // questions.md, in the shape above
    std::string answers;    // answers.tsv: kind, answer, exceptions
    // Where B4 reads an example's code line: the copy's folder, whose code/
    // holds the copied files, or, when it is empty, the file at
    // `code_commit` in the repo handed to check_bars.
    std::string copy;
    std::string code_commit = kKindsBase;
};

// Each file under its own name in `folder`: seams.tsv, coverage.tsv,
// hits.tsv, joined.tsv, kinds.md, matched.tsv, unmatched.tsv, questions.md
// and answers.tsv.
BarFiles bar_files_in(const std::string& folder);

// "B1" to "B8", in order.
const std::vector<std::string>& bar_names();

// One bar's verdict and the line that says why.
struct BarVerdict {
    std::string bar;
    bool passed = false;
    std::string line;
};

// Checks each of `bars` (names from bar_names) on `files`, in the order
// given. A bar whose file is missing, or lacks a column it reads, fails with
// a line that says so. `repo` reads B4's record lines at the records commit
// (blind_records.h), and its code lines when `files.copy` is empty; with no
// repo, B4 fails on any example it cannot read. Throws
// std::invalid_argument for a name that is not a bar.
std::vector<BarVerdict> check_bars(const BarFiles& files, const std::vector<std::string>& bars, Repo* repo);

}  // namespace precheck
