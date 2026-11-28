// The handoff checker's table mode (tools/handoff/handoff_table.h) on real
// handoffs read out of this repo's history with `git show`, judged against
// this repo. A case that needs a wrong row takes a real row and spoils one
// thing in it, so every name the checker looks up is one a handoff wrote.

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
#include "source_tree.h"

namespace {

using handofftest::committed_handoff;
using handofftest::replaced;
using hydra::starts_with;

// A handoff whose Claims table holds path, state and ruling rows.
std::string docs_gaps_handoff() {
    return committed_handoff(
        "6d293a969c7196780f3ab9aadd1fcf7b02129ac3:docs/handoffs/2026-11-08-clone-hero-docs-gaps-handoff.md");
}

// A handoff whose Claims table holds branch and commit rows; every commit it
// names has since been merged into main.
std::string unknowns_handoff() {
    return committed_handoff(
        "18fc59cbb6b9e36ae597b738b98c3e4c68463df9:docs/handoffs/2026-11-08-clone-hero-unknowns-handoff.md");
}

struct Run {
    int exit_code = 0;
    std::vector<std::string> out;
    std::string err;
};

Run run_table(const std::string& markdown) {
    const doctext::GitRepo repo(sourcetree::root().u8string());
    std::ostringstream out, err;
    Run r;
    r.exit_code = doctext::check_table(markdown, repo, out, err);
    std::istringstream printed(out.str());
    for (std::string line; std::getline(printed, line);) r.out.push_back(line);
    r.err = err.str();
    return r;
}

// The printed line of the row whose Value is `value`.
std::string line_for(const Run& r, std::string_view kind, std::string_view value) {
    const std::string middle = " | " + std::string(kind) + " | " + std::string(value) + " | ";
    for (const std::string& l : r.out)
        if (l.find(middle) != std::string::npos) return l;
    return {};
}

}  // namespace

TEST_CASE("handoff_table: one line per Claims row, then one summary line") {
    const std::string text = docs_gaps_handoff();
    const std::vector<docnames::ClaimsRow> rows = docnames::claims_rows(text);
    REQUIRE(!rows.empty());
    const Run r = run_table(text);
    REQUIRE(r.out.size() == rows.size() + 1);
    CHECK(starts_with(r.out.back(), "checked " + std::to_string(rows.size()) + " rows: "));
    CHECK(r.err.empty());
}

TEST_CASE("handoff_table: state and ruling rows are left to the session") {
    const std::string text = docs_gaps_handoff();
    const std::vector<docnames::ClaimsRow> rows = docnames::claims_rows(text);
    const Run r = run_table(text);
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
    const Run r = run_table(text);
    // CLAUDE.md sends every Clone Hero question to this page, so it stays.
    CHECK(starts_with(line_for(r, "path", "docs/clone-hero/README.md"), "ok | "));

    // The prose names the page too, so the replacement is anchored on the row.
    const Run wrong_case =
        run_table(replaced(text, "| path | `docs/clone-hero/README.md` |", "| path | `docs/clone-hero/readme.md` |"));
    CHECK(starts_with(line_for(wrong_case, "path", "docs/clone-hero/readme.md"), "missing | "));
    CHECK(wrong_case.exit_code == 1);
}

TEST_CASE("handoff_table: a merged commit is found, and a cut hash is missing") {
    const std::string text = unknowns_handoff();
    const std::string hash = "c9b45492d16588f4162ddd148e310f97f586df03";
    const Run r = run_table(text);
    const std::string full = line_for(r, "commit", hash);
    REQUIRE(!full.empty());
    // On main now, so the row is ok or, where origin/main lags, not-pushed.
    CHECK((starts_with(full, "ok | ") || starts_with(full, "not-pushed | ")));

    const std::string cut = hash.substr(0, 12);
    const Run spoiled = run_table(replaced(text, "`" + hash + "`", "`" + cut + "`"));
    CHECK(starts_with(line_for(spoiled, "commit", cut), "missing | "));
    CHECK(spoiled.exit_code == 1);
}

TEST_CASE("handoff_table: the exit code is 0 exactly when every judged row is ok") {
    for (const std::string& text : {docs_gaps_handoff(), unknowns_handoff()}) {
        const Run r = run_table(text);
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
    const Run r = run_table(text.substr(0, heading) + "\n## Claims\n");
    CHECK(r.exit_code == 1);
    CHECK(!r.err.empty());
    REQUIRE(r.out.size() == 1);
    CHECK(starts_with(r.out.front(), "checked 0 rows: "));
}
