// The old test audit's records, read for the blind recheck. The November 14
// test audit wrote one record per test case into the records folder below,
// and each record answers eleven numbered questions. Answer 9 ("Stand-in:")
// says what made-up input stands in for real data, and answer 11 ("Real:")
// says whether real input of that kind exists. The recheck joins each record
// to the test it names and flags the records whose answers 9 and 11 say the
// test runs on made-up data although real data exists.
//
// This file reads the records with git at one commit, without a checkout:
// which lines open a record, which place each record names, and which answer
// 9 and 11 rows belong to it. It also counts the rows a second way, with
// `git grep`, so a row the reader skips stops the run. It reads the test
// names a title may mean and picks the newest of a test's records, but the
// join of a record to a test of the copy is not here.
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "git_text.h"

namespace precheck {

// The audit's records, as the recheck plan names them
// (docs/superpowers/plans/2026-11-20-script-first-recheck.md, task T2).
inline constexpr const char* kRecordsCommit = "a4ad3306";
inline constexpr const char* kRecordsFolder = "docs/audit/2026-11-14-test-audit/records/";

// The highest question a record answers. No record line opens with a higher
// number: `git grep -E "^12 [A-Z]"` over the records folder at the records
// commit finds none.
inline constexpr int kLastAnswer = 11;

// A run that stopped: the reader's count of rows differs from git's, or a row
// sits where no record and no shared heading holds it. what() says which.
struct RecordsError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// One numbered answer on a record line. A line opens with its first answer
// ("9 Stand-in: none.", "- **9 Stand-in:** none", "9: ...") or with "Read:";
// each later answer on the same line follows ". " and has a higher number.
struct AnswerMark {
    std::string number;  // as written: "9", or a range or list such as "4-8" or "4/8"
    std::string text;    // the answer's text, up to the next answer on the line
    bool inline_mark = false;  // false for the answer that opens the line
};

// Every numbered answer on `line`, in order. Empty when the line opens with
// neither a number from 1 to kLastAnswer nor "Read:".
std::vector<AnswerMark> record_answers(const std::string& line);

// The text of answer 9 or 11 with its bold marks and its label ("Stand-in:"
// or "Real:") taken off, and spaces trimmed.
std::string answer_body(int answer, const std::string& text);

// The place a record title names, read from the bracket group that ends it.
struct RecordPlace {
    std::string file;  // as written; empty when the title gives only a line
    int line = 0;
};

// The place a record title names, or nothing when the title is a section
// heading. The last bracket group of the title holds the place, in one of
// these forms: "file.ext:line", ":line", "line N", a bare line number or
// range ("120" or "120-140"), or a file and "name at line N" as two of its
// parts. Parts are split at ", " and " and ".
std::optional<RecordPlace> title_place(const std::string& title);

// The test names a record title may mean, for the join to a test. `names`
// come from the title's text before its bracket group: the text whole, then
// without a leading record number ("44. "), record label ("PL1. ") or bare
// number before one identifier ("3 test_x"), and for each of those with a
// ": " in it, the part after it, and the part before it when that is one
// identifier. `tail_names` are the bracket group's parts that are not the
// place, and are tried only when no name in `names` is a test.
struct TitleNames {
    std::vector<std::string> names;
    std::vector<std::string> tail_names;
};

// The names of a title that title_place reads; empty when it reads none.
TitleNames title_names(const std::string& title);

// One answer 9 or 11 row of a record.
struct RecordRow {
    int line = 0;       // the row's line in its records file, from 1
    std::string text;   // answer_body of the row
};

// One record of the audit.
struct AuditRecord {
    std::string file;   // the records file's name, such as "A10.md"
    int line = 0;       // the title's line, from 1
    std::string title;  // as written, without the heading's #s
    int level = 0;      // the heading's # count; 0 for a title that is not a heading
    RecordPlace place;  // a short place takes its file from the nearest heading above
    std::string note;   // why place.file is empty, when the title gave none
    TitleNames names;   // title_names of the title as read (a bold title's marks dropped, short names put back)
    std::vector<RecordRow> stand_in;  // answer 9 rows
    std::vector<RecordRow> real;      // answer 11 rows
};

// An answer 9 or 11 row that belongs to no record, because the heading above
// it is shared or a section heading ended its record. The recheck lists such
// rows and gives them to no test.
struct LooseRow {
    std::string file;
    int line = 0;
    std::string heading;  // the nearest heading above
    int answer = 0;       // 9 or 11
    std::string text;     // answer_body of the row
    std::string why;      // kUnderShared or kEndedByHeading
};

inline constexpr const char* kUnderShared = "under a shared heading";
inline constexpr const char* kEndedByHeading = "its record was ended by a heading";

// Everything the reader found in the records folder.
struct RecordsRead {
    std::vector<AuditRecord> records;
    std::vector<LooseRow> shared;
    // Rows under no record and no heading that explains them, as "file:line".
    // read_records stops when there is one.
    std::vector<std::string> orphans;
    // Lines whose range or list of numbers covers 9 or 11 ("8-10 ..."), as
    // "file:line: text". The reader cannot tell which part is answer 9.
    std::vector<std::string> unread;
    // How many lines of the folder hold an answer 9 row, and an answer 11 row.
    int lines9 = 0;
    int lines11 = 0;
};

// Reads one records file's text into `into`. `name` is the file's name.
void read_record_file(const std::string& name, const std::string& text, RecordsRead& into);

// Reads every file of `folder` at `commit` (git ls-tree, then git's own
// bytes of each file). Throws RecordsError when a row is an orphan, or when
// lines9 or lines11 differs from records_grep_count's count.
RecordsRead read_records(Repo& repo, const std::string& commit, const std::string& folder);

// The `git grep -E` pattern for a line holding answer n: the line opens with
// it, or it follows ". " on a line that opens with another answer or with
// "Read:". It is written apart from record_answers on purpose, so a line one
// finds and the other does not makes the two counts differ.
std::string records_grep_pattern(int n);

// How many lines of `folder` at `commit` hold answer n, by `git grep -c -E`.
int records_grep_count(const Repo& repo, const std::string& commit, const std::string& folder, int n);

// What a record's answers say, by the plan's flag rule.
enum class RecordFlag {
    Flagged,        // answer 11 starts "yes" or answer 9 starts "none", in any letter case
    SomethingElse,  // neither
};

// The word the recheck writes for a flag: "flagged" or "says something else".
const char* flag_word(RecordFlag flag);

// A record's flag, and which answers set it ("line 9", "line 11", both
// joined by " and "), or why its answers were not read. They are read only
// when the record holds exactly one row of each answer. A record missing
// either answer, or holding two or more rows of one, says something else
// whatever its other answer says, and `why` names the missing answers ("no
// line 9 and no line 11") or, when none is missing, the repeated ones.
struct RecordVerdict {
    RecordFlag flag = RecordFlag::SomethingElse;
    std::string why;
};

RecordVerdict record_flag(const AuditRecord& record);

// Which of a test's records is the newest, by the plan's rule: the copy
// whose answer 9 row was committed last, by `git blame` at the records
// commit. A record with two answer 9 rows is timed by the later one. A copy
// with no answer 9 row has no time, so it is never the newest while another
// copy has one. Two copies at the newest time are a tie, and the test takes
// the worse flag of the two (flagged is worse).
struct NewestPick {
    // Per record, in the order given: "yes", "no" or "tie", or empty for a
    // record with no test.
    std::vector<std::string> newest;
    // Per record, its test's flag: the worse flag of the test's newest
    // copies. Meaningless where `newest` is empty.
    std::vector<RecordFlag> test_state;
    int repeated = 0;        // tests with two or more records
    int timed_repeated = 0;  // of those, tests with two or more timed records
    int all_tied = 0;        // of those, tests whose timed records share one time
};

// `keys[i]` names the test record i joins ("<test file>\t<test name>"), or is
// empty when it joins none. Throws RecordsError when timed_repeated is not
// zero and equals all_tied, because blame then tells no test's copies apart.
NewestPick pick_newest(const std::vector<AuditRecord>& records, const std::vector<std::string>& keys,
                       const Repo& repo, const std::string& commit, const std::string& folder);

}  // namespace precheck
