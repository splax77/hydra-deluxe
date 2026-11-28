// The handoff checker's table mode: judge each row of a handoff's `## Claims`
// table against a repo, print one line per row and one summary line, and say
// whether the run passes.
//
// What each kind of row means, which kinds are left to the session, and what
// the printed lines and the exit code say are docs/agents/handoff.md's, "The
// handoff checker". The rows are read by pointers/doc_names.h, the document
// checkers' one tokeniser, and each fact is asked of git_lookup.h; this file
// only joins the two. It links nothing of Hydra's
// but hydra_platform, through git_lookup.
#pragma once

#include <ostream>
#include <string>
#include <string_view>

#include "git_lookup.h"

namespace doctext {

// The status a row is given. `unknown` is a row whose Kind is none of the
// seven docs/agents/handoff.md lists: the checker cannot judge it, and it is
// not one the page leaves to the session, so it fails the run.
enum class RowStatus { ok, missing, not_on_main, not_pushed, manual, unknown };

// The word a status prints as: "ok", "missing", "not-on-main", "not-pushed",
// "manual" or "unknown".
std::string_view status_word(RowStatus status);

// The status of one row, from its Kind (one of the seven words
// docs/agents/handoff.md writes, spelled as it writes them) and its Value (the name the row claims, already taken out of its
// backticks).
RowStatus row_status(std::string_view kind, std::string_view value, const GitRepo& repo);

// Table mode over a whole handoff. Writes one line per Claims row to `out`,
// `<status> | <kind> | <value> | <claim>`, then the summary line
// `checked N rows: ...`, which counts each status. A Claims heading with no
// row under it writes an error line to `err`, because a table nobody could
// read must not pass as nothing to check. Returns the exit code: 0 when there
// is at least one row and every row is `ok` or `manual`, else 1. Throws
// RepoError when git cannot answer.
int check_table(std::string_view markdown, const GitRepo& repo, std::ostream& out, std::ostream& err);

}  // namespace doctext
