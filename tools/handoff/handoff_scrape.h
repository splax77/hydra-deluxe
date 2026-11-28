// The handoff checker's scrape mode, for an older handoff with no `## Claims`
// table: find the names its text writes, look each one up in the repo, and
// print which exist, which are missing and which files changed since the
// handoff was written.
//
// What scrape mode reads, its three sections, its summary line and its exit
// code are docs/agents/handoff.md's, "The handoff checker". Where that page
// leaves a detail open (the line printed for each name, which names a change
// is looked for on), this file is the one place that decides it; each choice
// says why beside it. Names are read by pointers/doc_names.h, the document
// checkers' one tokeniser, and each fact is asked of git_lookup.h.
// It links nothing of Hydra's but hydra_platform, through git_lookup.
#pragma once

#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "git_lookup.h"

namespace doctext {

// Whether `s` is a calendar date written YYYY-MM-DD, the form
// docs/agents/handoff.md gives for a handoff's file name and for --since.
bool is_iso_date(std::string_view s);

// The date a handoff was written: the YYYY-MM-DD its file name starts with,
// as docs/agents/handoff.md, "Where a handoff lives", names the file. Empty
// when the name does not start with a date.
std::string date_from_file_name(std::string_view path);

// Scrape mode over a whole handoff, reading the names docnames::doc_names
// (pointers/doc_names.h) finds in it, judged against `repo` and, for a line
// that names another repo's root folder, in that repo too. Writes the
// EXISTS, MISSING and CHANGED SINCE <since> sections and the summary line to
// `out`. `since` is a date is_iso_date() accepts. Returns the exit code: 0
// when no name is missing, else 1. Throws RepoError when git cannot answer.
int check_scrape(std::string_view markdown, const GitRepo& repo, std::string_view since, std::ostream& out);

}  // namespace doctext
