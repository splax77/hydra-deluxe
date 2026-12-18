// The rows and the baselines the single-owner cases read. The data lives in
// tests/single_owner/rules/ (select_rule_files in engine.cpp says which files) and
// tests/single_owner/baseline.json; load_tables in engine.cpp is their one
// reader, and these accessors return what it read.
#pragma once

#include <string>
#include <vector>

namespace single_owner {

// A file whose matches answer a different question than the rule's.
struct Exempt {
    std::string file;  // repo-relative, forward slashes
    std::string why;
};

// One named place inside the owner that may answer the question: a function,
// lambda, constant or test case, named as precheck::named_places names it in
// that file. A rule that names its owner's places instead of the whole file
// guards the rest of the owner's file too: a second answer added outside
// every named place fails like one anywhere else.
struct OwnerName {
    std::string file;  // repo-relative, forward slashes
    std::string name;  // a NamedPlace::name in that file
    std::string why;   // the owner, or the recorded decision that allows it
};

struct OwnerRule {
    std::string question;                  // plain English, shown on failure
    std::string owner;                     // the one place that answers it
    std::string pattern;                   // ECMAScript regex, matched per line
    // Optional plain text every match of `pattern` contains. The scan runs
    // the regex only on lines that hold it, which is what keeps the scan fast;
    // a self-test checks the row's own examples hold it (anchor_misses).
    std::string anchor;
    std::string calls_owner;               // a line also matching this calls the owner: it passes
    std::vector<std::string> owner_files;  // repo-relative files that may match freely
    std::vector<Exempt> exempt;
    std::string date;                      // the day the row was added
    std::string decision;                  // ADR, D-number or review key that decided it
    std::string added_by;                  // the task or review that added the row
    std::string note;                      // why the pattern is shaped as it is
    // The owner-gone guard (owner_gone) checks this file still names this
    // symbol, so a moved or deleted owner cannot leave the row checking nothing.
    std::string owner_file;                // repo-relative
    std::string owner_symbol;
    std::string rules_file;                // the file the row came from, named by select_rule_files in engine.cpp
    std::vector<std::string> must_match;   // lines the rule flags
    std::vector<std::string> must_not_match;
    std::vector<OwnerName> owner_names;    // the owner's named places; each must still exist
    // Top folders scanned, or single repo-relative files; empty means src and
    // tools.
    std::vector<std::string> scope;
    // When set, the rule checks only one function in one file: the function
    // precheck::named_places finds holding the line in function_file that
    // contains `function`, over all the lines the finder gives it. The scan
    // fails unless it finds exactly one such function.
    std::string function_file;
    std::string function;
    // Whole-line comments are skipped unless this is set (a rule about a
    // name that comments must not use).
    bool scan_comments = false;
    // The language of the files the row reads: empty for C++, "py" for
    // Python. walk_language in engine.cpp says which files each one is.
    std::string language;
};

// When a baseline entry arrived and when it must be gone. A copy may be
// parked, never kept: the scan fails the day after remove_by (baseline_due),
// and the loader refuses a remove_by further out than kBaselineMaxDays.
struct BaselineDates {
    std::string date;       // YYYY-MM-DD, the day the entry was added
    std::string added_by;   // the task or review that added it
    std::string remove_by;  // YYYY-MM-DD, the last day the entry may stay
};

struct KnownCopy {
    std::string question;   // equals a rule's question
    std::string file;       // repo-relative, forward slashes
    std::string line_text;  // the line with leading and trailing space trimmed
    std::string removed_by; // the fix that deletes it
    BaselineDates dates;
};

// A copy the clone scan tolerates for now. The key survives edits elsewhere in
// either file: the two files, the block's length and its first line. Line
// numbers are not part of it.
struct KnownClone {
    std::string file_a;  // the earlier file in sorted path order
    std::string file_b;  // the same as file_a when a file repeats itself
    int lines;           // code lines, as clone_line_text counts them
    std::string first;   // the block's first code line, as clone_line_text gives it
    BaselineDates dates;
};

const std::vector<OwnerRule>& rules();
const std::vector<KnownCopy>& known_copies();
const std::vector<KnownClone>& known_clones();

}  // namespace single_owner
