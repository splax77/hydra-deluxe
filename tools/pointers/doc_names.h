// The names a markdown page mentions, each sorted by its shape. This is the
// one tokeniser for the C++ tools that check documents against the repo: the
// pointer checker calls it, and the handoff checker's rebuild calls it too
// instead of growing its own. It reads text only and never calls git; whether
// a name leads anywhere is the caller's question.
//
// It knows nothing of the game and includes no engine header. It links only
// hydra_platform, for the UTF-8 owner in core/winstr.h.
#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace docnames {

// One name on a page. `line` counts from 1. A line ends at a line feed, and a
// carriage return just before it is not part of the line, the way git and an
// editor count lines. `column` is the byte offset, from 0, of the name's
// first byte on that line; for a backticked name it is the opening backtick.
// `text` is the name as written, without its backticks or the spaces inside
// them.
struct DocName {
    int line = 0;
    size_t column = 0;
    std::string text;
    bool backticked = false;
};

// What a name looks like it names. Prose is a name of no shape: a command, a
// sentence, a number.
enum class Shape { Prose, Commit, Branch, Function, Path };

// Extensions of files people write and commit. Build outputs and runtime files
// (.exe, .db, .ini) are left out on purpose: a bare "hydra.db" names a file on
// someone's disk, not one the repo can show.
extern const char* const kKnownExtensions[];
extern const size_t kKnownExtensionCount;

// The prefixes a branch name of this project starts with. A caller that can
// ask git should also take any name git knows as a branch, before the path
// test, because a branch name can hold a "/".
extern const char* const kBranchPrefixes[];
extern const size_t kBranchPrefixCount;

// Every name the page mentions, by line and then by column. Read are every
// backticked span, every bare hex word and every bare path. Inside a fenced
// code block nothing is in backticks, so only bare words are read there. A hex
// word written as a session or agent id is left out. A bare hex word with no
// digit, or with no letter, is left out too: English words ("defaced") and
// plain numbers take that shape, so a bare hash that is all digits is missed.
// In backticks every hex word counts. `page` is UTF-8.
std::vector<DocName> doc_names(const std::string& page);

// The shape of one name. A function is tested before a path, so a call that
// holds a path argument stays a call.
Shape shape(const std::string& name);

// The four tests shape() asks, in the order it asks them.
bool is_commit(const std::string& name);
bool is_branch_shape(const std::string& name);
bool is_function(const std::string& name);
bool is_path(const std::string& name);

// Whether a name of path shape names a file, given the branch and remote repo
// names the caller read from git (`refs`). It turns down the names that only
// look like a file: a colon past the drive (a registry key), a leading slash
// (a slash command, a widget id, a compiler flag or a URL's path), a leading
// "[" (a bracketed counter), an elided "..." part, a widget id with "##", a
// file inside .git (one exists only mid-merge), a list of alternatives written
// with slashes ("a.cpp/b.cpp", ".db/.ini"), and any name in `refs`.
bool names_file(const std::string& name, const std::set<std::string>& refs);

// The path part of a name that ends in a line reference, such as
// "src/a.cpp:142" or "src/a.cpp#L3-L9". A drive letter's colon is kept.
std::string strip_line_ref(const std::string& name);

// The last identifier of a function name: "app::Clock::now()" gives "now".
// Empty when the name is not a function.
std::string function_name(const std::string& name);

bool has_separator(const std::string& name);

// A name that starts with a drive ("C:\" or "C:/") or with "~".
bool is_absolute(const std::string& name);

// Every absolute Windows path written on one line, bare or in backticks, with
// the punctuation that ends a sentence taken off its end.
std::vector<std::string> absolute_paths(const std::string& line);

// The cells of one table row (GitHub's table extension), each trimmed, with
// an escaped bar (\|) turned back into a bar.
std::vector<std::string> split_row(const std::string& line);

// Whether the page has a heading that is exactly `## Claims`, the heading
// docs/agents/handoff.md gives a handoff's claims.
bool has_claims_heading(const std::string& page);

// One body row of a table in the `## Claims` section: its line, counted from
// 1, and its cells.
struct ClaimsRow {
    int line = 0;
    std::vector<std::string> cells;
};

// Every body row of every table in the `## Claims` section, in page order.
// The section runs to the next heading of level one or two. Nothing inside a
// fenced code block counts.
std::vector<ClaimsRow> claims_rows(const std::string& page);

}  // namespace docnames
