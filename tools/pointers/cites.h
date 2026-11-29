// Two questions the pointer checker asks of a page line, beyond the verdict
// on one pointer (pointers/judge.h):
//
// Is a name on the line inside someone's quoted words? A page that quotes
// people keeps their words as typed, so a name inside the quotes is left
// alone. in_quotes() is the one answer, for the pointer check and the
// handoff scan alike.
//
// Does a line name a dated handoff file? A handoff is never a source
// (docs/agents/handoff.md, "A handoff is never a source"), so no file outside
// the handoffs folder may name one, whatever the words or git show beside it.
// handoff_cites() lists every line that does. The shape of a handoff's file
// name is the one that page gives, under "Where a handoff lives".
//
// It knows nothing of the game and includes no engine header. Its git call
// goes through precheck's launcher (precheck/git_text.h), which needs only
// hydra_platform.
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace pointers {

// Whether the byte at `column` (from 0) of `line` sits inside a double-quoted
// span of that line. A name's column is docnames::DocName::column
// (pointers/doc_names.h); a backticked name is judged by its opening
// backtick.
bool in_quotes(const std::string& line, size_t column);

// Whether a page, named by its path below the repo root ("/" or "\" between
// its parts), is one whose pages quote people word for word: a session card
// or a rulings page. Only on those pages does a quoted handoff path pass.
bool quotes_people(const std::string& shown);

// Every dated handoff path written on one line, in the order they appear,
// with the punctuation that ends a sentence taken off its end. A placeholder
// date such as "<YYYY-MM-DD>" is no handoff, so it is not listed. On a page
// that quotes people (`quotes_people`), a path inside quotes is left out.
std::vector<std::string> handoff_paths(const std::string& line, bool quotes_people);

// One cite as the checker prints it: "<shown>:<line>: <path> (cites a handoff)".
std::string cite_line(const std::string& shown, int line, const std::string& path);

// Every line that cites a handoff, as cite_line() prints it: first each
// tracked text file of the repo at `repo_root` outside its handoffs folder,
// read through git grep in the work tree, or in commit `rev` when it is not
// empty, then each page of `outside_pages` in turn. `outside_pages` holds
// (name to show, full path) of the pages the checker reads that git does not
// track, the memory notes; their quotes earn no pass. Lines are counted from
// 1 and end at a line feed, as docnames::doc_names counts them. Throws
// precheck::GitError when git grep fails, and std::runtime_error when a page
// does not open.
std::vector<std::string> handoff_cites(const std::string& repo_root,
                                       const std::vector<std::pair<std::string, std::string>>& outside_pages,
                                       const std::string& rev = "");

}  // namespace pointers
