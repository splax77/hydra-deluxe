// The formats of what the blind auditors write, and the checks that read
// them. A blind auditor reads Hydra's tests in a copy with every comment
// stripped (blind_copy.h) and writes three kinds of file:
//
//   a facts file, one section per test: where the test starts, what each
//   check compares and where every input the test hands the code comes from;
//   a traces file, one section per kind of stand-in (a function a test puts
//   in place of a real one): what the stand-in gives back and where from;
//   a comparison file, pass 2's output: quotes from main's comments, names,
//   messages and old records, set beside the facts file, one row per claim.
//
// These formats are this tool's own: no other part of Hydra states them. The
// format texts below are what an auditor's brief copies word for word, and
// each check reads a file only by the format its text states. A check reads
// shape and cites only, never whether a fact is right.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace precheck {

// ---- The facts file ----

// The seven source words: where an input a test hands the code comes from.
inline constexpr const char* kSourceTestdata = "a file under testdata";
inline constexpr const char* kSourceWritesItself = "a file the test writes itself";
inline constexpr const char* kSourceBuildsInCode = "a value the test builds in code";
inline constexpr const char* kSourceReplaces = "a production function the test replaces";
inline constexpr const char* kSourceProducesItself = "an error or reply the test produces itself";
inline constexpr const char* kSourceNetwork = "a real network reply";
inline constexpr const char* kCannotTell = "cannot tell";

// Every source word, in the order the format text lists them.
const std::vector<std::string>& source_words();

// The source words a seam hit may be cited under: the test made the value or
// swapped the function, so the seam is named as made up.
const std::vector<std::string>& seam_sources();

// The source words whose inputs go on the made-up-input list. An unknown
// source is listed, never passed over.
const std::vector<std::string>& made_up_sources();

// What a replaced function does in the test's hands, in the order the format
// text lists them.
const std::vector<std::string>& stand_in_words();

// The widest range one cite may name, in lines, so one range cannot cover a
// whole test.
inline constexpr int kMaxRangeLines = 30;

// An input name is a short label; a sentence does not fit.
inline constexpr size_t kMaxInputName = 60;

inline constexpr const char* kFieldSep = " | ";
inline constexpr const char* kCiteSep = " ; ";
inline constexpr const char* kTraceSep = " -> ";

// The facts format as the auditor's brief copies it.
std::string facts_format_text();

// One cite. A line cite is code/<path>:<N> or code/<path>:<A>-<B>; a bare
// cite is code/<path> with no line; a word cite is "library" or "cannot tell".
struct Cite {
    enum class Kind { Line, Bare, Word };
    Kind kind = Kind::Word;
    std::string text;  // the cite as written
    std::string path;  // "code/..." for a line or bare cite
    long long a = 0;   // first line, for a line cite
    long long b = 0;   // last line, for a line cite (a when one line)

    // Whether this is a line cite of `p` whose range holds `line`.
    bool covers(const std::string& p, long long line) const;
};

// The path with backslashes turned to slashes, slashes cut from both ends,
// and in lower case: the form two cites' paths are compared in.
std::string cite_path_key(const std::string& path);

// The cite `text` is, or nothing when it is no cite form.
std::optional<Cite> parse_cite(const std::string& text);

// Every line cite anywhere in a line, for readers that accept facts files
// written before this format.
std::vector<Cite> cites_anywhere(const std::string& line);

// The file a code/... cite names inside the copy whose root is `copy`, or
// nothing when the path is not under code/ or would leave it.
std::optional<std::string> copy_file(const std::string& copy, const std::string& cite_path);

// Whether `needle` is in `haystack` with an identifier boundary at each end
// that is an identifier character, so a side cannot be part of a longer word.
bool contains_code(const std::string& haystack, const std::string& needle);

// Whether a bare cite may back the source `source` (kSourceTestdata or
// kSourceNetwork): for testdata it names something inside code/testdata; for
// a reply, a file inside code/testdata or code/tests that is not source code.
// The folder code/testdata itself never does.
bool excusing_bare(const std::string& source, const Cite& cite);

// The value of a "<key>: <value>" field, or nothing when the field has
// another key.
std::optional<std::string> field_value(const std::string& field, const std::string& key);

// One input line, as the lenient reader takes it.
struct FactsInput {
    int line = 0;                         // 1-based line in the facts file
    std::string name;
    std::optional<std::string> source;
    std::vector<Cite> trace;              // every line cite on the input's line
    std::optional<std::string> replaces;
    std::optional<std::string> stands_in;
    std::string raw;                      // the whole line
};

// One test's section, as the lenient reader takes it.
struct FactsSection {
    std::string name;
    int line = 0;                         // 1-based line of its heading
    std::optional<Cite> location;         // the first line cite of its location line
    std::vector<FactsInput> inputs;
};

// The sections of any facts file, new or older than this format. It reads
// only "## ", "location: " and "input: " lines, and takes each input's name,
// its first source, replaces, stands in and trace fields and the line cites
// anywhere on its line. A field it cannot find stays empty. Throws
// std::runtime_error when the file cannot be read.
std::vector<FactsSection> read_facts_lenient(const std::string& path);

// What check_facts found.
struct FactsCheck {
    std::vector<std::pair<int, std::string>> errors;  // facts line, reason; sorted
    int tests = 0;
    int checks = 0;
    int inputs = 0;
    int cannot_tell = 0;  // how many fields say "cannot tell"
};

// Checks the facts file `facts` against the format, every cite against the
// copy whose root (the folder holding code/) is `copy`. Throws
// std::runtime_error when the facts file cannot be read.
FactsCheck check_facts(const std::string& copy, const std::string& facts);

// The report check_facts prints: one "line N: reason" line per problem, then
// a "rejected:" or "ok:" line with the counts.
std::string facts_report(const FactsCheck& check);

// ---- The made-up-input list ----

// Whether input `in` goes on the made-up-input list: its source is one of
// made_up_sources() or no source word at all, or it is labelled a file under
// testdata or a real network reply but no cite of its trace field can back
// the label (excusing_bare). Whether the cited file is there is
// check_facts's question, not this one's.
bool is_made_up(const FactsInput& in);

// What made_up_list wrote.
struct MadeUpList {
    std::string text;  // the Markdown table
    int rows = 0;
};

// The made-up-input list: a table with one row per input of the facts file
// `facts` that is_made_up holds for, then one per "miss: " line of the seam
// grader's report `grader_output` (blind_grade.h's grade_report). Every row
// is open; nothing here closes one. Throws std::runtime_error when a file
// cannot be read or a miss line does not hold three fields.
MadeUpList made_up_list(const std::string& facts, const std::string& grader_output);

// ---- The traces file ----

// The traces format as the trace brief copies it.
std::string traces_format_text();

// What check_traces found.
struct TracesCheck {
    std::vector<std::string> errors;  // "<file>:<line>: reason" or "<file>: reason", in the order found
    int kinds = 0;                    // kind headings in the kinds file
    int traced = 0;                   // kinds traced or marked not traced
};

// Checks each trace file against the format and against the kinds file
// `kinds_md` (its "## " headings are the kinds): every kind has exactly one
// trace or one "not traced" line, every trace names a kind, every cite is a
// line that exists in the copy whose root is `copy`, and no line holds a
// status or claim word. Throws std::runtime_error when a file cannot be read.
TracesCheck check_traces(const std::string& copy, const std::string& kinds_md,
                         const std::vector<std::string>& trace_files);

// The report check_traces prints: one line per problem, then a "FAIL:" or
// "OK:" line with the counts.
std::string traces_report(const TracesCheck& check);

// ---- The comparison file ----

// A quote shorter than this could sit in almost any line, so it proves
// nothing about its line.
inline constexpr size_t kMinQuote = 10;

// The comparison format, as a brief states it.
std::string compare_format_text();

// Checks the comparison file `compare` against the format, beside the facts
// file `facts` that pass 1 wrote. A claim's quote is looked up in the line it
// cites, read from main's checkout at `main_root`. Returns every rejection as
// (comparison line, reason), sorted by line; line 0 means the file as a
// whole. Empty means clean. Throws std::runtime_error when the comparison or
// facts file cannot be read.
std::vector<std::pair<int, std::string>> check_compare(const std::string& compare, const std::string& facts,
                                                       const std::string& main_root);

// The report check_compare prints: one "<file>:<line>: reason" per
// rejection, then "<N> rejections", or "ok".
std::string compare_report(const std::string& compare,
                           const std::vector<std::pair<int, std::string>>& rejections);

}  // namespace precheck
