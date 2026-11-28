// Tests of the quote test and the handoff scan in tools/pointers/cites.h. The
// lines are the repo's own: a session card that quotes a handoff path the
// user typed, the handoff page's own placeholder name, and a rulings page that
// quotes a question naming a file. The scan runs on the real repo, and on a
// small git repo in the temp folder whose pages hold those real lines, so a
// line can be put in a folder the real repo has no page in. No dated handoff
// path is written in this file: the scan reads every tracked file, this one
// too, and a path here would cite a handoff.

#include "doctest.h"

#include "pointers/cites.h"

#include <string>
#include <utility>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "pointers/doc_names.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"
#include "temp_util.h"

namespace {

// A session card whose quoted user words name a handoff file.
const char kQuotingCard[] = "docs/sessions/2026-10-14-d6a46eba.md";

std::string repo_text(const std::string& rel) {
    return hydra::read_file_text(hydra::join_folder(sourcetree::root().u8string(), rel));
}

// The first line of a repo file that holds `needle`, without its line break.
std::string repo_line(const std::string& rel, const std::string& needle) {
    const std::string text = repo_text(rel);
    const size_t at = text.find(needle);
    REQUIRE(at != std::string::npos);
    const size_t start = text.rfind('\n', at) + 1;
    size_t stop = text.find('\n', at);
    if (stop == std::string::npos) stop = text.size();
    std::string line = text.substr(start, stop - start);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

// Line `n` (from 1) of a page, without its line break.
std::string line_of(const std::string& page, int n) {
    size_t start = 0;
    for (int i = 1; i < n; ++i) {
        start = page.find('\n', start);
        REQUIRE(start != std::string::npos);
        ++start;
    }
    size_t stop = page.find('\n', start);
    if (stop == std::string::npos) stop = page.size();
    std::string line = page.substr(start, stop - start);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

// The card's line that quotes the handoff path.
std::string quoting_line() { return repo_line(kQuotingCard, "handoffs"); }

// The handoff path that line names, as the scan reads it when nothing passes
// it over.
std::string quoted_path() {
    const std::vector<std::string> paths = pointers::handoff_paths(quoting_line(), false);
    REQUIRE(paths.size() == 1);
    return paths[0];
}

std::string without_quotes(std::string s) {
    std::string out;
    for (char c : s)
        if (c != '"') out += c;
    return out;
}

// The last part of a path written with either slash.
std::string last_part(const std::string& p) {
    const size_t at = p.find_last_of("/\\");
    return at == std::string::npos ? p : p.substr(at + 1);
}

}  // namespace

TEST_CASE("the handoff path on a card's line is read whole, up to the quote that closes it") {
    const std::string line = quoting_line();
    const std::string p = quoted_path();
    const size_t at = line.find(p);
    REQUIRE(at != std::string::npos);
    CHECK(hydra::starts_with(p, "docs"));
    REQUIRE(at + p.size() < line.size());
    CHECK(line[at + p.size()] == '"');
}

TEST_CASE("a handoff path inside quotes passes on a page that quotes people, and only there") {
    const std::string line = quoting_line();
    CHECK(pointers::handoff_paths(line, true).empty());
    CHECK(pointers::handoff_paths(line, false) == std::vector<std::string>{quoted_path()});
    // The same words with the quotes gone are a citation even on a card.
    CHECK(pointers::handoff_paths(without_quotes(line), true) == std::vector<std::string>{quoted_path()});
}

TEST_CASE("in_quotes says whether a column sits between an opening and a closing double quote") {
    const std::string line = quoting_line();
    const size_t at = line.find(quoted_path());
    CHECK(pointers::in_quotes(line, at));
    CHECK_FALSE(pointers::in_quotes(line, 0));
    CHECK_FALSE(pointers::in_quotes(line, line.size()));
    CHECK_FALSE(pointers::in_quotes(without_quotes(line), at));
}

TEST_CASE("in_quotes finds a file name the tokeniser reads inside a rulings page's quoted question") {
    const std::string rel = "docs/agents/rulings/clone-hero.md";
    const std::string name = "src/store/stored_versions.h";
    const std::string page = repo_text(rel);
    // The quoted question gives the file name inside its parentheses.
    const std::string line = repo_line(rel, "(" + name);
    bool seen = false;
    for (const docnames::DocName& d : docnames::doc_names(page)) {
        if (d.text != name || line_of(page, d.line) != line) continue;
        seen = true;
        CHECK(pointers::in_quotes(line, d.column));
    }
    CHECK(seen);
}

TEST_CASE("the punctuation that ends a sentence, and the marks around a path, are not part of it") {
    const std::string p = quoted_path();
    CHECK(pointers::handoff_paths("see " + p + ". Then", false) == std::vector<std::string>{p});
    CHECK(pointers::handoff_paths("see " + p + ";, then", false) == std::vector<std::string>{p});
    CHECK(pointers::handoff_paths("(" + p + ")", false) == std::vector<std::string>{p});
    CHECK(pointers::handoff_paths("`" + p + "`", false) == std::vector<std::string>{p});
    CHECK(pointers::handoff_paths(p + " and " + p, false) == std::vector<std::string>{p, p});
}

TEST_CASE("a handoff name with a placeholder date names no handoff") {
    const std::string line = repo_line("docs/agents/handoff.md", "-<slug>-handoff.md");
    REQUIRE(line.find("handoffs") != std::string::npos);
    CHECK(pointers::handoff_paths(line, false).empty());
}

TEST_CASE("the session cards and the rulings pages are the pages that quote people") {
    CHECK(pointers::quotes_people(kQuotingCard));
    CHECK(pointers::quotes_people("docs\\sessions\\2026-10-14-d6a46eba.md"));
    CHECK(pointers::quotes_people("docs/agents/rulings/clone-hero.md"));
    CHECK_FALSE(pointers::quotes_people("docs/agents/handoff.md"));
    CHECK_FALSE(pointers::quotes_people("CLAUDE.md"));
}

TEST_CASE("the scan cites a handoff anywhere but its own folder and a quoting page's quotes") {
    const std::string line = quoting_line();
    const std::string p = quoted_path();
    const precheck_fixture::FixtureRepo repo("pointers_cites_repo", {
        {"docs/sessions/card.md", line + "\n"},
        {"docs/plans/plan.md", "# Plan\n" + line + "\n"},
        {"docs/handoffs/" + last_part(p), without_quotes(line) + "\n"},
    });
    const std::string memory = testtemp::temp_dir("pointers_cites_memory");
    precheck_fixture::write_fixture_file(memory, "note.md", "# Note\n\n" + line + "\n");
    const std::string note = hydra::join_folder(memory, "note.md");

    const std::vector<std::string> cites = pointers::handoff_cites(repo.dir, {{"memory/note.md", note}});
    testtemp::remove_dir(memory);
    REQUIRE(cites.size() == 2);
    // The plan's line, tracked and outside any quoting folder, then the memory
    // note's line: a page outside the repo earns no pass for quotes. The card's
    // quoted path and the handoff's own file are not cited.
    CHECK(cites[0] == pointers::cite_line("docs/plans/plan.md", 2, p));
    CHECK(cites[1] == pointers::cite_line("memory/note.md", 3, p));
}

TEST_CASE("the scan of the real repo passes over the card that quotes a handoff path") {
    const std::vector<std::string> cites = pointers::handoff_cites(sourcetree::root().u8string(), {});
    for (const std::string& c : cites) {
        INFO(c);
        CHECK_FALSE(hydra::starts_with(c, std::string(kQuotingCard) + ":"));
        CHECK_FALSE(hydra::starts_with(c, "docs/handoffs/"));
    }
}

TEST_CASE("the scan says so when git grep cannot run in the folder") {
    const std::string plain = testtemp::temp_dir("pointers_cites_plain");
    CHECK_THROWS_AS(pointers::handoff_cites(plain, {}), precheck::GitError);
    testtemp::remove_dir(plain);
}
