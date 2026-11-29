// The kind of flaw a seam hit is: what the test's stand-in does to the real
// step it replaces. A seam is a line where a test swaps a production
// function, or a production value, for its own (blind_seams.h finds them).
// The kinds and the rule that sorts a hit into one are the script-first
// recheck plan's, "The kinds of flaw" and "How a script gives each hit its
// kind" (docs/superpowers/plans/2026-11-20-script-first-recheck.md, read at
// commit 4aa54d316). This file holds that rule's step 2, which the hook's
// declared type settles, and step 3, which reads the replacement's body. It
// takes the hook's declaration and the hit's file text from its caller.
//
// Every text this file reads is a file's masked code (code_mask.h): comments
// and the inside of string literals are spaces, so a bracket, a "return" or
// a "throw" in a comment or a string is never read.
#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "blind_grade.h"
#include "definitions.h"
#include "views.h"

namespace precheck {

class Repo;

// The six outcomes a hit can have: the four kinds of flaw, a hit that
// replaces nothing, and one the rule cannot sort.
enum class HitOutcome {
    FakeData,         // hands the code a value in place of the real one
    ForcedWait,       // holds a real step until the test lets it go
    ForcedFailure,    // makes a real step fail or throw
    MidStep,          // runs the test's own code in the middle of a step
    ReplacesNothing,  // a getter, a cleared hook, the real function passed through
    Unsorted,         // a shape the rule does not settle
};

// The outcome as the recheck's tables write it: "fake data", "forced wait",
// "forced failure", "test code run mid-step", "replaces nothing", "unsorted".
const char* outcome_name(HitOutcome outcome);

// The hook a hit names, as its declaration in src/ reads.
struct HookShape {
    std::string name;            // the hook word, without its namespace
    bool has_param = false;      // the declaration takes a parameter
    bool returns_void = true;    // its return type is void
    bool param_is_function = false;  // its first parameter is a function type
    // The first parameter's type (param_type_text), each run of white space
    // one space; empty when it takes none.
    std::string first_type;
};

// Whether `type`, a declared parameter type, is a function type:
// std::function, or a function pointer. A name in `aliases` (a `using` name
// mapped to what it names) is read through to what it names, as often as it
// takes, and a name that leads back to itself is not a function type. A
// leading const and a trailing & or && are read through too.
bool is_function_type(const std::string& type, const std::map<std::string, std::string>& aliases);

// Every `using <name> = <type>;` in `code`, name mapped to type (trimmed).
// A name declared twice keeps its first type.
std::map<std::string, std::string> using_aliases(const std::string& code);

// Step 1: the hook `hook` as its declaration on line `line` (from 1) of
// `code` reads: whether it takes a parameter, whether it returns void, and
// whether its first parameter's type is a function type (is_function_type,
// through `aliases`). The return type is the text before the hook's name in
// that declaration, after the last ";", "{" or "}", with any namespace
// qualifier, "inline", "static", "extern" and [[...]] attributes left out.
// Nothing when the line does not hold the hook's name followed by "(", or
// its parameter list never closes.
std::optional<HookShape> read_hook_declaration(const std::string& code, int line,
                                               const std::string& hook,
                                               const std::map<std::string, std::string>& aliases);

// What one step of the rule found: the outcome and which line of the rule fit.
struct TypeSort {
    HitOutcome outcome = HitOutcome::Unsorted;
    std::string note;
};

// Step 2: the outcome the hook's type alone settles, or nothing when the
// replacement's body must be read. `argument` is the text the hit hands the
// hook (replacement_text below), trimmed. In order, the first that fits:
// a hook with no parameter and a non-void return is a getter (replaces
// nothing); a hook whose name starts "fail_" is a forced failure; a hook
// handed "{}" is cleared (replaces nothing); a hook whose parameter is not a
// function type takes a plain value (fake data).
std::optional<TypeSort> sort_by_type(const HookShape& hook, const std::string& argument);

// The offset of the bracket that closes the "(", "[" or "{" at `open` in
// `code`, or nothing when `open` is not one of those or it never closes.
// A closer of the wrong kind before the match ends the search with nothing.
std::optional<size_t> close_bracket(const std::string& code, size_t open);

// `text` cut at each `sep` that sits outside every bracket pair, each part
// trimmed. Angle brackets count as a pair only when `angles` is true.
std::vector<std::string> split_top(const std::string& text, char sep, bool angles);

// The text a hit hands its hook, read from the hook word's end, `word_end`,
// in `code`. When "(" follows the word, it is the inside of that call. When
// "," follows, the word is the first argument of a call such as
// ScopedHook(<hook>, <replacement>), and the text is the rest of that call
// up to its ")". Nothing when neither follows or the call never closes.
// The span is [first, second) in `code`.
std::optional<std::pair<size_t, size_t>> replacement_text(const std::string& code, size_t word_end);

// A lambda read from its "[" on.
struct Lambda {
    std::string captures;             // the text inside [ ]
    std::vector<std::string> params;  // each parameter's name, in order
    size_t body_begin = 0;            // the offset just after its "{"
    size_t body_end = 0;              // the offset of its "}"
};

// The lambda whose "[" is the first character from `begin` on that is not a
// space, read in `code`, or nothing when no lambda starts there or one of its
// brackets never closes. A parameter with no name (a type alone) has an empty
// entry, so the count of params is the count of parameters.
std::optional<Lambda> read_lambda(const std::string& code, size_t begin);

// What step 3 found in a replacement's body.
struct BodySort {
    HitOutcome outcome = HitOutcome::Unsorted;
    std::string note;  // which line of the rule fit, and what it read
    std::string mark;  // what the body does beyond its kind, "; " joined, or empty
};

// Step 3: sort the body of `lambda`, read in `code`, that replaces `hook`.
// `defined` is the names of the functions the hit's file defines (the
// definition finder, definitions.h): with a default capture ([&] or [=]),
// a called name that is not among them is a name the lambda captured.
//
// A lambda nested in the body (a wait's condition, say) is not the
// replacement's own code, so its inside is left out. The real function's own
// answer is a `return` of a hydra:: function called with arguments that are
// each one of the lambda's parameters, a std::move(...) around one read
// through. The first line that fits wins:
//   1. its only statement is a throw: forced failure;
//   - it returns the answer of a call to a name the lambda captured: unsorted;
//   2. it returns any other value, or the hook is set_downloader and the body
//      is more than one throw: fake data;
//   3. it calls a wait (wait_until, any wait_ call, sleep_for or .wait():
//      forced wait;
//   4. its only statement returns the real function's own answer: replaces
//      nothing;
//   5. a body that returns no value and throws nothing: test code run
//      mid-step. Any other body (the real answer and more, or a throw and
//      more, with no wait) is unsorted.
// A fake-data body that also waits or throws is marked, and so is a waiting
// body that throws or also calls a plain function that is not a wait.
BodySort sort_body(const std::string& code, const Lambda& lambda, const std::string& hook,
                   const std::set<std::string>& defined);

// The lambda that the helper function `name`, defined in `code`, returns:
// the first definition of `name` (its name, its parameter list, any const,
// noexcept or override, then "{"), and the first "return [" in its body that
// reads as a lambda. Nothing when `code` defines no such helper.
std::optional<Lambda> helper_lambda(const std::string& code, const std::string& name);


// The outcome whose name (outcome_name) is `name`, or nothing.
std::optional<HitOutcome> outcome_from_name(const std::string& name);

// Whether `outcome` is one of the four kinds of flaw, not "replaces nothing"
// or "unsorted".
bool is_flaw_kind(HitOutcome outcome);

// A tab-separated table as the recheck writes them (hits.tsv, joined.tsv,
// matched.tsv and the others): a header line of column names, then one row
// per line. Cells hold no quoting; a tab always ends a cell.
struct Table {
    std::vector<std::string> columns;
    std::vector<std::vector<std::string>> rows;
    // The index of the column named `name`, or nothing.
    std::optional<size_t> column(const std::string& name) const;
    // Row `row`'s cell in the column at `col`, or "" when the row is short.
    const std::string& cell(size_t row, size_t col) const;
};

// `text` read as a Table. A "\r" before each line break is dropped, and so
// is a last line that is empty.
Table parse_table(const std::string& text);

// The parts of a list cell, which the recheck joins with " | " (the kinds,
// hits and records of a joined.tsv row, an answer's exceptions), each part
// trimmed, empty parts left out.
std::vector<std::string> split_list(const std::string& cell);

// The words of the user's answers and of a test's result, as the recheck
// plan's T3 writes them ("--answers" and the joined table).
inline constexpr const char* kContradicted = "contradicted";
inline constexpr const char* kTheRecordStands = "the record stands";
inline constexpr const char* kNotAnswered = "not answered";
inline constexpr const char* kNoRecord = "no record";
inline constexpr const char* kStandInFoundRecordStands = "stand-in found, record stands";
inline constexpr const char* kOpenStatus = "open";

// The user's answer for one kind of flaw, and the tests the user named where
// it does not hold.
struct KindAnswer {
    std::string answer = kNotAnswered;
    std::set<std::string> exceptions;
};

// Kind name to its answer. A kind with no row is not answered.
using KindAnswers = std::map<std::string, KindAnswer>;

// The answers of `table`, which has the columns "kind", "answer" and
// optionally "exceptions" (split_list). Throws std::invalid_argument when a
// column is missing, a kind is not one of the four, or an answer is not
// "contradicted", "the record stands" or "not answered".
KindAnswers read_answers(const Table& table);

// The answer kind `kind` has for the test `test`: a test the user named is
// given the other answer, unless the kind is not answered.
std::string answer_for(const std::string& kind, const std::string& test, const KindAnswers& answers);

// A test's result through the answers, by the plan's rule. A test whose
// state is not "flagged" keeps its state. A flagged one is "contradicted"
// when at least one of its kinds is answered "contradicted" for it, and
// "stand-in found, record stands" when it has a kind and every one is
// answered "the record stands" for it; otherwise it stays "flagged". Names
// in `kinds` that are not one of the four kinds of flaw never move it.
std::string answered_result(const std::string& state, const std::vector<std::string>& kinds,
                            const std::string& test, const KindAnswers& answers);

// Whether `word` is a hook word: it starts "set_" with a word character
// after, or it ends "_for_test" with one before. The seam forms file
// (blind_seams.h) finds the same names with its "for_test name" and set_
// forms; the kinds step names the hook by this word.
bool is_hook_word(const std::string& word);

// Step 1's first part: the first hook word on `line` (masked code), as its
// offset in the line and the word. Each run of word characters is one word.
// Nothing when the line holds none.
std::optional<std::pair<size_t, std::string>> hook_word_in(const std::string& line);

// The type of `param`, one declared parameter: the text before its name, with
// any default ("= ...") cut off, or the whole parameter when it names no
// separate type (a type alone, such as "int" or "const Foo").
std::string param_type_text(const std::string& param);

// The declared type as hits.tsv shows it, read from the first parameter's
// type `type`: with every "const", "&" and "*" taken out, a std::function is
// shown as that; a name `aliases` maps (read by its last name part, as often
// as it takes) is shown as "<type> = <what the last alias names>" once one
// names a std::function, or else when the chain ends; a type that loses
// nothing is shown as itself, and one that loses a const or an & as
// "<type> = <what is left>". The bool is whether the type is a function type
// by that reading.
std::pair<bool, std::string> declared_type_text(const std::string& type,
                                                const std::map<std::string, std::string>& aliases);

// The commit the joined table says each test file has changed since: the
// copy the old test audit's records were read against.
inline constexpr const char* kKindsBase = "539c6de0";

// seams.tsv's test_case word for a row whose owner is a test case.
inline constexpr const char* kTestCaseWord = "yes";

// One row of hits.tsv: a hit line and what it was read through. A hit line
// has more than one row when it is a wrapper or a helper's parameter.
struct HitRow {
    std::string hit;       // "<file>:<line>" of the hit
    std::string via;       // the line it was read through, or empty
    std::string hook;      // the hook word, or empty
    std::string declared;  // the hook's declared type as read
    std::string body;      // "<file>:<first>-<last>" of the body read, or empty
    std::string outcome;   // outcome_name of the outcome
    std::string mark;
    std::string note;
};

// One file of a blind copy (blind_copy.h), read once. Its view's `code` is
// the masked code every step reads, and the view's line_of turns an offset in
// it into a line.
struct KindsFile {
    std::string path;               // the repo path, without the copy's leading "code/"
    View view;                      // views.h
    std::vector<Definition> defs;   // definitions.h, names only
    std::set<std::string> defined;  // the names of defs
    // Its top-level definitions (blind_grade.h top_units), a test case's
    // named by the test; steps 4 and 5 find a class, a helper or a wrapper
    // by them.
    std::vector<Unit> units;
};

// Every file under code/<folder> of the copy whose root is `root`, as repo
// paths (without the leading "code/"): a folder's own files in byte order,
// then each subfolder's in byte order of its name. Throws
// std::invalid_argument when the copy has no such folder.
std::vector<std::string> copy_files_under(const std::string& root, const std::string& folder);

// The files of a blind copy, each read the first time a step asks for it.
class KindsCopy {
public:
    // `root` is the copy's root folder, the one that holds code/.
    explicit KindsCopy(std::string root);
    // The file at repo path `path` under the copy's code/, or null when the
    // copy holds no such file.
    const KindsFile* file(const std::string& path);
    // The C++ files (range.h, is_cpp) of copy_files_under(root, folder), in
    // its order.
    std::vector<std::string> cpp_files_under(const std::string& folder);
    // Every using alias (using_aliases) of the copy's src/ headers, read in
    // cpp_files_under's order; a name keeps the first type it is given.
    const std::map<std::string, std::string>& aliases();
    // The copy's tests/ headers, in cpp_files_under's order.
    const std::vector<std::string>& test_headers();
    // The copy's files that pair with `path`: its source file for a header,
    // its header for a source file.
    std::vector<std::string> paired(const std::string& path);

private:
    std::string root_;
    std::map<std::string, std::optional<KindsFile>> files_;
    std::optional<std::map<std::string, std::string>> aliases_;
    std::optional<std::vector<std::string>> test_headers_;
};

// Steps 2 and 3 for the hook word `hook`, which starts at `word_begin` in the
// masked code of `file`, declared as `shape` (nothing when coverage.tsv names
// no declaration that reads). `row` holds the hit and via cells; the rows
// returned fill the rest. The replacement is the first argument of the call
// the word makes. When no "(" follows the word, the word is the first
// argument of a call that installs a ScopedHook (ScopedHook(...), an
// .emplace(...), or the initialiser of a member the file or its pair declares
// as a ScopedHook or std::optional<ScopedHook>), and the replacement is that
// call's next argument; any other such word is passed on with no
// replacement. A replacement that is a lambda is sorted by its body (the
// body cell names its file and the lines of its braces). One that calls a
// helper is sorted by the lambda the helper returns, found in the hit's file,
// its pair, then the copy's tests/ headers. One that is a parameter of the
// function around the hit gives one row per call of that function in the
// copy's tests/, each with that call's place as its via cell, sorted by the
// argument the call hands; a call already followed is not followed again.
std::vector<HitRow> sort_hit(KindsCopy& copy, const KindsFile& file, size_t word_begin, const std::string& hook,
                             const std::optional<HookShape>& shape, HitRow row);

// The hit lines of a seams.tsv, as (file, line), in that order.
using HitLines = std::set<std::pair<std::string, int>>;

// Step 1 and on for the hit line `line` (from 1) of the copy file `path`:
// the first hook word on the line (hook_word_in), its declaration read at
// the place `declared_at` (coverage.tsv's name to "<path>:<line>") gives,
// through the copy's aliases, then sort_hit.
//
// A line with no hook word is step 4's: it takes the rows of the line it
// belongs to, with this line as their hit and that line as their via cell. A
// selected-> assignment is fake data with no hook. A ScopedHook member goes
// to its initialiser (in the unit around it, or the same-named unit of the
// paired file that names it with "::", such as a constructor or an
// .emplace); a ScopedHook function header or `ScopedHook x = helper(...)` to
// the hook word of the helper's `return ScopedHook(<hook>, ...)`; any other
// ScopedHook statement to its first hook word, on a later line. A line that
// declares a variable of a type (step 5, a wrapper) takes the rows of each
// line of `hit_lines` inside the type's definition and the paired file's
// units that name it with "::", each once. Definitions are the copy's
// top_units (KindsFile::units). A line is followed only so far, then is one
// unsorted row.
std::vector<HitRow> sort_hit_line(KindsCopy& copy, const std::map<std::string, std::string>& declared_at,
                                  const HitLines& hit_lines, const std::string& path, int line);

// The distinct hit lines of `seams` (a seams.tsv: hit_file, hit_line), by
// file in byte order and then line, each through sort_hit_line with
// `coverage` (a coverage.tsv: name, declared_at). `hit_lines` gets the count
// of lines read. Throws std::invalid_argument when a column is missing or a
// hit_line is not a line number.
std::vector<HitRow> sort_seam_hits(KindsCopy& copy, const Table& seams, const Table& coverage,
                                   size_t& hit_lines);

// The files changed between kKindsBase and `at` in `repo`, as git's diff of
// the two names them.
std::set<std::string> changed_since_base(Repo& repo, const std::string& at);

// Whether a matched.tsv "newest copy" cell (blind_records.h,
// NewestPick::newest) names one of a test's newest records, alone ("yes") or
// in a tie ("tie").
bool is_newest_copy(const std::string& cell);

// The columns of hits.tsv and joined.tsv, in order.
const std::vector<std::string>& hit_columns();
const std::vector<std::string>& joined_columns();

// The rows of `table`, a hits.tsv. Throws std::invalid_argument when one of
// hit_columns is missing.
std::vector<HitRow> read_hit_rows(const Table& table);

// `rows` as hits.tsv's table, every row's status "open".
Table hits_table(const std::vector<HitRow>& rows);

// `table` as the recheck writes it: each line its cells joined by tabs, each
// line ended by "\n". A tab or a line break inside a cell becomes a space.
std::string table_text(const Table& table);

// The joined table: one row per test that owns a hit, in the order `seams`
// (a seams.tsv) first names it among its rows whose test_case is "yes". Its
// hits are its seams rows' "<hit_file>:<hit_line>", each once, in order; its
// outcomes are those of `rows` at those hits, in outcome order, and its kinds
// the four kinds of flaw among them. Its records are the `matched` rows
// (a matched.tsv) of the same test name and test file (less a leading
// "code/"): those whose newest copy is "yes" or "tie", or all of them when
// none is. Its state is the first such record's test state, or "no record";
// its result is answered_result through `answers`, or the state when
// `answers` is null. Its changed cell is "yes" or "no" by whether `changed`
// holds the test file, or empty when `changed` is nothing.
Table join_tests(const Table& seams, const std::vector<HitRow>& rows, const Table& matched,
                 const std::optional<std::set<std::string>>& changed, const KindAnswers* answers);

// kinds.md: one section per outcome, in outcome order, with its hit rows,
// hit lines, tests (rows of `joined` whose outcomes hold it) and their
// flagged records, then each such test, then each hit row of the outcome
// that is unsorted or marked.
std::string kinds_markdown(const std::vector<HitRow>& rows, const Table& joined);

// What the kinds step prints: the hit lines read (`hit_lines`), the rows
// written, each outcome's rows and hit lines, the hit lines with more than
// one outcome and the marked rows, a line each.
std::string kinds_summary(size_t hit_lines, const std::vector<HitRow>& rows);

// The "results:" line: each result in `joined` with its count, in byte
// order, ", " joined, ended by "\n".
std::string results_line(const Table& joined);

}  // namespace precheck
