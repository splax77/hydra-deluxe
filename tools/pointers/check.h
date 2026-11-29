// The pointer checker as a whole: which pages it reads, the loop that asks
// each name on them the questions the other parts answer, and the command
// line around it.
//
// A pointer is a name a page gives for a file: a path, or the bare name of a
// hook script. The checker reads CLAUDE.md, every page under docs/agents/ and
// the top-level memory notes, and lists each pointer that no longer leads to
// a live file. It also lists every line outside the handoffs folder that
// names a dated handoff, because a handoff is never a source
// (docs/agents/handoff.md). It never fixes a page.
//
// Which names count is docnames::names_file (pointers/doc_names.h). The
// verdict on one pointer, and the git show a line may give for a file that
// left the repo, are Judge's (pointers/judge.h). Whether a name sits inside
// someone's quoted words, and the handoff scan, are pointers/cites.h's.
//
// It knows nothing of the game and includes no engine header. It links only
// hydra_platform and precheck's git runner (precheck/git_text.h).
#pragma once

#include <set>
#include <string>
#include <vector>

#include "pointers/judge.h"  // Commit

namespace pointers {

// One page the checker reads.
struct Page {
    // The name a broken line shows: the path below the repo root with "\"
    // between its parts, as Windows writes a relative path; a memory note
    // shows as its folder's own name and its file name.
    std::string shown;
    // The full path, UTF-8.
    std::string full;
    // Whether the page sits inside the repo's work tree. A page outside it is
    // one git does not track, so the handoff scan reads it itself.
    bool in_repo = false;
    // Whether the page is a rulings page (below docs/agents/rulings/). A
    // ruling keeps the user's words as typed, so a pointer inside its quotes
    // is not checked.
    bool ruling = false;
    // The page's path in the commit it is read from, "/" between its parts;
    // empty when its text is read from disk.
    std::string stored;
};

// Every page read, in order: CLAUDE.md at the repo root, then each .md page
// under docs/agents/ (a folder's own pages by name, then each subfolder by
// name), then each .md file at the top of `memory`. The memory folder is read
// at its top only: its archive subfolder holds retired notes, which name
// retired things on purpose. A page that is not there is left out. With
// `commit`, the repo's pages are the ones that commit holds; the memory notes
// are read from disk either way, since no commit holds them.
std::vector<Page> documents(const std::string& repo_root, const std::string& memory,
                            const Commit* commit = nullptr);

// The names git knows that are not files, so a page that writes one is not
// pointing at a file: every local and remote-tracking branch of both repos,
// by its short name, and each remote repo's "owner/name" as its remote URL
// spells it. A hooks folder that sits in no git repo adds none. Throws
// precheck::GitError when a git call fails.
std::set<std::string> ref_names(const std::string& repo_root, const std::string& hooks_root);

// What one run found.
struct Findings {
    // "<shown>:<line>: <pointer> (<why>)" for each broken pointer, in page
    // order and then in the order the page gives them.
    std::vector<std::string> broken;
    // How many pointers were judged.
    int checked = 0;
    // Each line that cites a handoff, as pointers::cite_line prints it.
    std::vector<std::string> cites;
    // For each line of `broken`, in its order, the same finding with its line
    // number left out ("<shown>: <pointer> (<why>)"), so the findings of two
    // commits compare when a page's lines shift.
    std::vector<std::string> keys;

    bool clean() const { return broken.empty() && cites.empty(); }
};

// Reads every page and judges every pointer on it, then scans for handoff
// cites. Two pointers are left out on top of names_file: one on a line that
// starts "Sessions:", the line a memory note ends with, which names session
// cards by their card names (CLAUDE.md, "Past sessions"); and, on a rulings
// page, one inside quotes. A
// pointer whose own line gives a git show that opens is not broken. With
// `rev`, the repo's pages, its files and the handoff scan are read from that
// commit (Places::commit, pointers/judge.h, says what still comes from disk).
// Throws precheck::GitError when git fails or `rev` is no commit, and
// std::runtime_error when a page does not open.
Findings check(const std::string& repo_root, const std::string& memory, const std::string& gates,
               const std::string& rev = "");

// "pointers: <n> checked, <n> broken; handoff cites: <n>".
std::string summary(const Findings& f);

// The broken lines of `now` that `before` does not account for: a finding
// counts as added when `now` holds more copies of its key than `before` does,
// and the copies past `before`'s count are the ones given, in `now`'s order.
// Handoff cites are not compared.
std::vector<std::string> added_breaks(const Findings& before, const Findings& now);

// The memory notes folder and the hooks repo's gates folder on this machine
// (docs/agents/this-machine.md names the gates folder; the memory folder is
// the "memory" folder beside the session transcripts CLAUDE.md's "Past
// sessions" names).
extern const char kMemoryDefault[];
extern const char kGatesDefault[];

// What run() prints and the exit code it gives.
struct Outcome {
    std::string out;  // for stdout
    std::string err;  // for stderr
    int code = 0;
};

// The command line, without the program's own name:
//
//     hydra_pointers [--memory <folder>] [--gates <folder>] [--repo <root>]
//                    [--rev <commit> [--since <commit>]] [--session-start]
//
// By hand it prints each broken line and each cite, then the summary line,
// and exits 0 when nothing is broken and nothing cites a handoff, 1 otherwise,
// and 2 on a bad argument (a usage line and the reason go to stderr). When
// the check itself fails (git or a page will not open, or --rev or --since
// is no commit) it says why on stderr, prints no summary, and exits 1, since
// it cannot say the pages are sound. --repo defaults to the git work tree
// holding `exe_folder`.
//
// --rev checks that commit of the --repo repo instead of its work tree, as
// check() says. With --since as well it checks both commits and prints only
// added_breaks(), then the line "pointers: <n> added since <since>; <rev's
// summary>"; it exits 1 when a break was added and 0 otherwise, whatever the
// handoff cites. --since without --rev, and either with --session-start, is a
// bad argument.
//
// With --session-start (the SessionStart hook's form) it always exits 0. It
// prints nothing when all is well; a hook reply holding the broken lines,
// the cites and the summary as additionalContext when something is broken;
// and a systemMessage saying nothing was checked when the check itself failed
// or an argument was wrong. Each reply is one line of JSON with every
// character past ASCII escaped.
Outcome run(const std::vector<std::string>& args, const std::string& exe_folder);

}  // namespace pointers
