// hydra_precheck --match-records: the join of each old audit record to the
// test it names in a blind copy, and the two tables the recheck reads from it,
// matched.tsv and unmatched.tsv (--kinds and --check-bars read them).
//
// The records, their places, their name candidates, their flags and the pick
// of a test's newest record are blind_records.h's. The copy's files, with
// their views and a C++ file's top_units, are blind_kinds.h's KindsCopy; the
// table writer is blind_kinds.h's table_text. This file adds the join: which file of the copy a record's
// place means, which of its name candidates is a test there, and whether that
// test still starts on the line the record gives.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "blind_kinds.h"
#include "blind_records.h"
#include "git_text.h"
#include "views.h"

namespace precheck {

// The words the match column writes for a record's join.
inline constexpr const char* kSamePlace = "same test, same place";
inline constexpr const char* kMoved = "same test, moved";
inline constexpr const char* kTestGone = "test gone";
inline constexpr const char* kNoTest = "record names no test the script can find";

// The names a Python file defines that a record may name, each with the line
// of its "def" or "class" word, from 1, in file order: every function and
// class at the file's top level, and every function directly in the body of
// a top-level class. A def or class inside any other block (an if, a with, a
// function, a class inside a class) is not one. Read from the code view, so
// a "def" inside a string or comment is none. The file is taken to be valid
// Python; the reader checks no syntax.
std::vector<std::pair<std::string, int>> python_defs(const View& view);

// The tests and helpers of the copy whose root is `copy` (the folder that
// holds code/), read once per file.
class CopyTests {
public:
    explicit CopyTests(std::string copy);

    // The repo path a record's place file means: a path with a folder as
    // written, and a bare file name only when exactly one file under code/
    // has that name. On a miss, `note` says how many files have it.
    std::optional<std::string> resolve(const std::string& file, std::string& note);

    // Each name `path` (a repo path) defines, to the lines it starts on, in
    // file order; nothing when the copy holds no such file. A C++ file's names
    // are its top_units' names (KindsFile::units), a test case named by the
    // string its literal means; a Python file's are python_defs; any other
    // file defines none.
    const std::optional<std::map<std::string, std::vector<int>>>& names(const std::string& path);

private:
    std::string copy_;
    KindsCopy files_;  // the copy's files and their views and units, read once each
    std::optional<std::map<std::string, std::vector<std::string>>> by_base_;
    std::map<std::string, std::optional<std::map<std::string, std::vector<int>>>> cache_;
};

// One record joined to its test.
struct MatchedRecord {
    const AuditRecord* record = nullptr;
    std::string match = kNoTest;  // one of the four words above
    std::string note;             // why no test was picked, when one was not
    std::string test_file;        // the resolved repo path, when the place gave one
    std::string test_name;
    std::vector<int> test_lines;  // the lines test_name starts on in test_file
    RecordVerdict verdict;
    std::string newest;      // NewestPick::newest
    std::string test_state;  // flag_word of NewestPick::test_state; empty when no test
};

// Joins `record` to a test of `tests`. A record whose place names no file, or
// a bare name the copy does not hold exactly once, joins none. A file the
// copy lacks is a test gone. The record's title names are tried first, and
// its bracket names only when no title name is a name of the file; two
// different names that both are leave the record unjoined, with a note.
MatchedRecord match_record(const AuditRecord& record, CopyTests& tests);

// Every record of `read` joined, flagged and given its newest copy
// (pick_newest, which throws RecordsError when blame tells no copies apart).
std::vector<MatchedRecord> match_records(const RecordsRead& read, CopyTests& tests, const Repo& repo,
                                         const std::string& commit, const std::string& folder);

// The matched table of `rows`: one row per record, in the given order.
Table matched_table(const std::vector<MatchedRecord>& rows);

// The rows that joined no test: a test gone, or no test found.
std::vector<MatchedRecord> unmatched_rows(const std::vector<MatchedRecord>& rows);

}  // namespace precheck
