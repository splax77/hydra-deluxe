// The handoff checker's table mode (tools/handoff/handoff_table.h) on
// handoff text written below as the tests' input, judged against this repo.
// The text holds prose and Claims rows taken word for word from older
// handoffs, only the ones the tests check. A case that needs a wrong row
// takes a row of that text and spoils one thing in it, so every name the
// checker looks up is one a handoff wrote. The commit-row case is the one
// exception to "this repo": a commit row's answer hangs on which branches the
// checkout holds, so that case judges its row in a throwaway repo it makes,
// with the throwaway commit's hash put in place of the row's own.

#include "doctest.h"

#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "core/strutil.h"
#include "handoff/git_lookup.h"
#include "handoff/handoff_table.h"
#include "handoff_test_util.h"
#include "pointers/doc_names.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"

namespace {

using handofftest::replaced;
using hydra::starts_with;

// A handoff whose Claims table holds path, state and ruling rows. Its prose
// names the Clone Hero index page as well as its row.
constexpr const char* kDocsGapsHandoff = R"md(# Handoff: find documentation missing from the Clone Hero pages (2026-11-08, session 31e4f22f-bf4a-4106-bbf3-bcd268d0d75e)

## What is next

1. **Read `docs/clone-hero/README.md`** for the four labels and how a block is shaped.

## Claims

| Kind | Value | Claim | How to check |
|---|---|---|---|
| path | `docs/clone-hero/README.md` | the index of the Clone Hero reference and its four labels | open it |
| path | `docs/clone-hero/05-star-power.md` | SP-29 and SP-30 labelled Unknown, saying `0x20F4950` and `0x20F6FF0` are not listed | grep `SP-29`, `SP-30` |
| path | `docs/clone-hero/03-timing.md` | TM-25 (window edge) and TM-50 (two-note press, live runs only) | grep `TM-25`, `TM-50` |
| state | no page has been changed for this; the search has not started | as written | `git log -- docs/clone-hero` |
| ruling | `31e4f22f-bf4a-4106-bbf3-bcd268d0d75e` | "are the facts actually unknown or did you never check what we already have documented?" | the transcript |
)md";

// A handoff whose Claims table holds branch and commit rows; every commit it
// names has since been merged into main.
constexpr const char* kUnknownsHandoff = R"md(# Handoff: checking every Unknown block of the Clone Hero reference

## Claims

| Kind | Value | Claim | How to check |
|---|---|---|---|
| branch | `claude/ch-unknowns-plan` | the reviewed, approved unknowns plan; not merged | `git log main..claude/ch-unknowns-plan` |
| commit | `c9b45492d16588f4162ddd148e310f97f586df03` | the plan branch's tip; not on main, not pushed | `git branch --contains c9b45492d16588f4162ddd148e310f97f586df03` |
| branch | `claude/ch-unk-w1` | W1 results (CR-03, CR-05, CR-07, CR-12, CR-17, CR-18, CR-24, CR-51), three passes, checked | `git log main..claude/ch-unk-w1` |
| commit | `15bee3c0a18b1979521da0c7fe90cc531b30e790` | W1 tip; not on main | the checker |
)md";

std::string docs_gaps_handoff() { return kDocsGapsHandoff; }

std::string unknowns_handoff() { return kUnknownsHandoff; }

struct TableRun {
    int exit_code = 0;
    std::vector<std::string> out;
    std::string err;
};

// The table mode on `markdown`, judged against the git repo at `folder`.
TableRun run_table(const std::string& markdown, const std::string& folder = sourcetree::root().u8string()) {
    const doctext::GitRepo repo(folder);
    std::ostringstream out, err;
    TableRun r;
    r.exit_code = doctext::check_table(markdown, repo, out, err);
    std::istringstream printed(out.str());
    for (std::string line; std::getline(printed, line);) r.out.push_back(line);
    r.err = err.str();
    return r;
}

// The printed line of the row whose Value is `value`.
std::string line_for(const TableRun& r, std::string_view kind, std::string_view value) {
    const std::string middle = " | " + std::string(kind) + " | " + std::string(value) + " | ";
    for (const std::string& l : r.out)
        if (l.find(middle) != std::string::npos) return l;
    return {};
}

// `text` cut to everything above its first table row, plus the one row whose
// Value is `value`, so a run's exit code answers for that row alone.
std::string handoff_with_one_row(const std::string& text, const std::string& value) {
    const std::string rule = "|---|---|---|---|\n";
    const std::size_t head_end = text.find(rule);
    REQUIRE(head_end != std::string::npos);
    const std::size_t cell = text.find("| `" + value + "` |");
    REQUIRE(cell != std::string::npos);
    const std::size_t row_begin = text.rfind('\n', cell) + 1;
    const std::size_t row_end = text.find('\n', cell) + 1;
    return text.substr(0, head_end + rule.size()) + text.substr(row_begin, row_end - row_begin);
}

}  // namespace

TEST_CASE("handoff_table: one line per Claims row, then one summary line") {
    const std::string text = docs_gaps_handoff();
    const std::vector<docnames::ClaimsRow> rows = docnames::claims_rows(text);
    REQUIRE(!rows.empty());
    const TableRun r = run_table(text);
    REQUIRE(r.out.size() == rows.size() + 1);
    CHECK(starts_with(r.out.back(), "checked " + std::to_string(rows.size()) + " rows: "));
    CHECK(r.err.empty());
}

TEST_CASE("handoff_table: state and ruling rows are left to the session") {
    const std::string text = docs_gaps_handoff();
    const std::vector<docnames::ClaimsRow> rows = docnames::claims_rows(text);
    const TableRun r = run_table(text);
    REQUIRE(r.out.size() == rows.size() + 1);
    int manual_rows = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const std::string& kind = rows[i].cells.front();
        if (kind != "state" && kind != "ruling") continue;
        ++manual_rows;
        CHECK(starts_with(r.out[i], "manual | " + kind + " | "));
    }
    CHECK(manual_rows > 0);
}

TEST_CASE("handoff_table: a path row passes only when the path exists as spelled") {
    const std::string text = docs_gaps_handoff();
    const TableRun r = run_table(text);
    // CLAUDE.md sends every Clone Hero question to this page, so it stays.
    CHECK(starts_with(line_for(r, "path", "docs/clone-hero/README.md"), "ok | "));

    // The prose names the page too, so the replacement is anchored on the row.
    const TableRun wrong_case =
        run_table(replaced(text, "| path | `docs/clone-hero/README.md` |", "| path | `docs/clone-hero/readme.md` |"));
    CHECK(starts_with(line_for(wrong_case, "path", "docs/clone-hero/readme.md"), "missing | "));
    CHECK(wrong_case.exit_code == 1);
}

TEST_CASE("handoff_table: a merged commit is found, and a cut hash is missing") {
    // The row a handoff wrote, with its hash (named in two cells) swapped for
    // a commit of the throwaway repo below.
    const std::string written = "c9b45492d16588f4162ddd148e310f97f586df03";
    const std::string row = handoff_with_one_row(unknowns_handoff(), written);
    const auto row_naming = [&](const std::string& hash) {
        return replaced(replaced(row, written, hash), written, hash);
    };

    // Its main holds one commit, and origin/main points at that same commit.
    const precheck_fixture::FixtureRepo fixture("handoff_table_commit", {{"README.md", "# Throwaway\n"}});
    const std::vector<std::string> head = precheck::run_git(fixture.dir, {"rev-parse", "HEAD"});
    REQUIRE(head.size() == 1);
    const std::string hash = head.front();
    precheck_fixture::fixture_git(fixture.dir, {"update-ref", "refs/remotes/origin/main", hash});
    const std::string text = row_naming(hash);

    const TableRun r = run_table(text, fixture.dir);
    CHECK(starts_with(line_for(r, "commit", hash), "ok | "));
    CHECK(r.exit_code == 0);

    const std::string cut = hash.substr(0, 12);
    const TableRun spoiled = run_table(replaced(text, "`" + hash + "`", "`" + cut + "`"), fixture.dir);
    CHECK(starts_with(line_for(spoiled, "commit", cut), "missing | "));
    CHECK(spoiled.exit_code == 1);

    // With origin/main gone, the same commit is on main but not pushed.
    precheck_fixture::fixture_git(fixture.dir, {"update-ref", "-d", "refs/remotes/origin/main"});
    CHECK(starts_with(line_for(run_table(text, fixture.dir), "commit", hash), "not-pushed | "));

    // A commit only a side branch holds is not on main.
    precheck_fixture::fixture_git(fixture.dir, {"checkout", "-q", "-b", "side"});
    fixture.commit_tip({{"side.md", "side\n"}});
    const std::vector<std::string> side = precheck::run_git(fixture.dir, {"rev-parse", "HEAD"});
    REQUIRE(side.size() == 1);
    CHECK(starts_with(line_for(run_table(row_naming(side.front()), fixture.dir), "commit", side.front()),
                      "not-on-main | "));
}

TEST_CASE("handoff_table: the exit code is 0 exactly when every judged row is ok") {
    for (const std::string& text : {docs_gaps_handoff(), unknowns_handoff()}) {
        const TableRun r = run_table(text);
        REQUIRE(r.out.size() >= 2);
        bool all_pass = true;
        for (std::size_t i = 0; i + 1 < r.out.size(); ++i)
            if (!starts_with(r.out[i], "ok | ") && !starts_with(r.out[i], "manual | ")) all_pass = false;
        CHECK(r.exit_code == (all_pass ? 0 : 1));
    }
}

TEST_CASE("handoff_table: a Claims heading with no rows fails") {
    const std::string text = docs_gaps_handoff();
    const std::size_t heading = text.find("\n## Claims\n");
    REQUIRE(heading != std::string::npos);
    const TableRun r = run_table(text.substr(0, heading) + "\n## Claims\n");
    CHECK(r.exit_code == 1);
    CHECK(!r.err.empty());
    REQUIRE(r.out.size() == 1);
    CHECK(starts_with(r.out.front(), "checked 0 rows: "));
}
