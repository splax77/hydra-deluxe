// Tests of the document tokeniser in tools/pointers/doc_names.h. Every input
// is real: the repo's own pages, the files git tracks, its remote and its
// commit messages, and a branch git makes in a throwaway repo. A test that
// wraps a real name in backticks or adds a line reference to it writes that
// text itself, as input.

#include "doctest.h"

#include "pointers/doc_names.h"

#include <set>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"

namespace {

// The page's lines as a reader numbers them: line n is element n - 1.
std::vector<std::string> page_lines(const std::string& page) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= page.size()) {
        size_t stop = page.find('\n', at);
        if (stop == std::string::npos) stop = page.size();
        std::string line = page.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
        at = stop + 1;
    }
    return out;
}

// CLAUDE.md and every markdown page under docs/agents: the pages the pointer
// check reads in this repo.
std::vector<std::string> checked_pages() {
    std::vector<std::string> out = {"CLAUDE.md"};
    for (const std::string& rel : sourcetree::git_listed(sourcetree::root(), "docs/agents"))
        if (rel.size() > 3 && rel.compare(rel.size() - 3, 3, ".md") == 0) out.push_back(rel);
    return out;
}

std::string read_page(const std::string& rel) {
    return hydra::read_file_text(sourcetree::root().u8string() + "/" + rel);
}

// The lines git prints for `args`, run in the repo.
std::vector<std::string> tokens_repo_git(const std::vector<std::string>& args) {
    return precheck::run_git(sourcetree::root().u8string(), args);
}

// The files git lists under the folders whose names the pages point at most.
std::vector<std::string> tracked_files() {
    std::vector<std::string> out;
    for (const char* folder : {"src", "tools", "tests", "docs/agents"})
        for (std::string& rel : sourcetree::git_listed(sourcetree::root(), folder)) out.push_back(rel);
    return out;
}

const docnames::DocName* find_name(const std::vector<docnames::DocName>& names, const std::string& text) {
    for (const docnames::DocName& n : names)
        if (n.text == text) return &n;
    return nullptr;
}

}  // namespace

TEST_CASE("every name on a real page sits at the line and column it is given, in page order") {
    size_t total = 0;
    for (const std::string& rel : checked_pages()) {
        CAPTURE(rel);
        const std::string page = read_page(rel);
        const std::vector<std::string> lines = page_lines(page);
        const std::vector<docnames::DocName> names = docnames::doc_names(page);
        total += names.size();
        int last_line = 0;
        size_t last_column = 0;
        for (const docnames::DocName& n : names) {
            CAPTURE(n.line);
            CAPTURE(n.text);
            CHECK(n.line >= 1);
            CHECK(static_cast<size_t>(n.line) <= lines.size());
            if (n.line < 1 || static_cast<size_t>(n.line) > lines.size()) continue;
            const std::string& line = lines[static_cast<size_t>(n.line) - 1];
            CHECK(n.column < line.size());
            if (n.column >= line.size()) continue;
            if (n.backticked) {
                CHECK(line[n.column] == '`');
                CHECK(line.find(n.text, n.column) != std::string::npos);
            } else {
                CHECK(line.compare(n.column, n.text.size(), n.text) == 0);
            }
            CHECK(!n.text.empty());
            // Page order: by line, and by column within a line.
            CHECK((n.line > last_line || n.column >= last_column));
            last_line = n.line;
            last_column = n.column;
        }
    }
    CHECK(total > 0);
}

TEST_CASE("a file the repo tracks is a path that names a file, with or without a line reference") {
    const std::vector<std::string> files = tracked_files();
    REQUIRE(!files.empty());
    for (const std::string& rel : files) {
        CAPTURE(rel);
        CHECK(docnames::shape(rel) == docnames::Shape::Path);
        CHECK(docnames::names_file(rel, {}));
        for (const char* ref : {":12", ":12-40", "#L3", "#L3-L9"}) {
            const std::string with_ref = rel + ref;
            CAPTURE(with_ref);
            CHECK(docnames::strip_line_ref(with_ref) == rel);
            CHECK(docnames::names_file(with_ref, {}));
        }
        // Written in backticks on a line, it is the one name there.
        const std::vector<docnames::DocName> names = docnames::doc_names("See `" + rel + "` for it.");
        CHECK(names.size() == 1);
        if (names.size() != 1) continue;
        CHECK(names[0].text == rel);
        CHECK(names[0].backticked);
        CHECK(names[0].line == 1);
    }
}

TEST_CASE("a commit the repo holds is a commit, and a branch it holds is a branch, never a file") {
    const std::vector<std::string> full = tokens_repo_git({"log", "-n", "50", "--format=%H"});
    const std::vector<std::string> abbrev = tokens_repo_git({"log", "-n", "50", "--format=%h"});
    REQUIRE(!full.empty());
    REQUIRE(!abbrev.empty());
    for (const std::vector<std::string>* list : {&full, &abbrev})
        for (const std::string& hash : *list) {
            CAPTURE(hash);
            CHECK(docnames::shape(hash) == docnames::Shape::Commit);
        }

    // The branch half reads a throwaway repo this test makes, because a fresh
    // clone (such as CI's checkout) holds no local claude/ branch. Git itself
    // makes the branch and lists it back, so the name is one git accepts.
    const precheck_fixture::FixtureRepo repo("pointers_tokens_branch", {{"README.md", "# Throwaway\n"}});
    precheck_fixture::fixture_git(repo.dir, {"branch", "claude/tokens-throwaway"});
    const std::vector<std::string> branches =
        precheck::run_git(repo.dir, {"for-each-ref", "--format=%(refname:short)", "refs/heads/claude/"});
    REQUIRE(branches == std::vector<std::string>{"claude/tokens-throwaway"});
    for (const std::string& branch : branches) {
        CAPTURE(branch);
        CHECK(docnames::shape(branch) == docnames::Shape::Branch);
        CHECK(!docnames::names_file(branch, {}));
    }
}

TEST_CASE("the repo's remote owner and name look like a path and are turned down once the caller knows them") {
    const std::vector<std::string> urls = tokens_repo_git({"remote", "get-url", "origin"});
    REQUIRE(urls.size() == 1);
    std::string slug = urls[0];
    if (slug.size() > 4 && slug.compare(slug.size() - 4, 4, ".git") == 0) slug.resize(slug.size() - 4);
    const size_t last = slug.find_last_of("/:");
    REQUIRE(last != std::string::npos);
    const size_t owner = slug.find_last_of("/:", last - 1);
    slug = slug.substr(owner == std::string::npos ? 0 : owner + 1);
    CAPTURE(slug);
    REQUIRE(slug.find('/') != std::string::npos);
    CHECK(docnames::shape(slug) == docnames::Shape::Path);
    CHECK(docnames::names_file(slug, {}));
    CHECK(!docnames::names_file(slug, {slug}));
}

TEST_CASE("an agent id or a session id in a real commit trailer is not read as a commit") {
    // Only the trailer lines are read. A commit's prose can name an id with
    // no "session" or "agent" word before it ("and a08f8813's stamp"), and no
    // tokeniser can tell that from a commit by the words around it, so the
    // prose is no test of the id rule (doc_names in pointers/doc_names.h).
    const std::vector<std::string> bodies = tokens_repo_git({"log", "-n", "200", "--format=%B"});
    std::string text;
    std::set<std::string> ids;
    for (const std::string& line : bodies)
        for (const char* key : {"Agent: ", "Session: "})
            if (line.rfind(key, 0) == 0) {
                ids.insert(line.substr(std::string(key).size()));
                text += line + "\n";
            }
    // At least one agent id that is all lower-case hex, so the id rule is the
    // only thing keeping it out.
    bool hex_agent = false;
    for (const std::string& id : ids)
        if (id.size() >= 7 && id.size() <= 40 && docnames::is_commit(id) &&
            id.find_first_of("abcdef") != std::string::npos && id.find_first_of("0123456789") != std::string::npos)
            hex_agent = true;
    REQUIRE(hex_agent);
    for (const docnames::DocName& n : docnames::doc_names(text)) {
        CAPTURE(n.text);
        for (const std::string& id : ids) CHECK(id.find(n.text) == std::string::npos);
    }
}

TEST_CASE("a slash command on a real page is a path shape that names no file, and the file beside it does") {
    const std::vector<docnames::DocName> names = docnames::doc_names(read_page("docs/agents/handoff.md"));
    const docnames::DocName* command = find_name(names, "/handoff");
    const docnames::DocName* file = find_name(names, ".claude/commands/handoff.md");
    REQUIRE(command != nullptr);
    REQUIRE(file != nullptr);
    CHECK(command->backticked);
    CHECK(docnames::shape(command->text) == docnames::Shape::Path);
    CHECK(!docnames::names_file(command->text, {}));
    CHECK(docnames::names_file(file->text, {}));
}

TEST_CASE("a widget ref on a real page is a pattern, not a name of any shape") {
    const std::vector<docnames::DocName> names = docnames::doc_names(read_page("docs/agents/ui-testing.md"));
    const docnames::DocName* ref = find_name(names, "**/##search");
    REQUIRE(ref != nullptr);
    CHECK(docnames::shape(ref->text) == docnames::Shape::Prose);
    CHECK(!docnames::names_file(ref->text, {}));
}

TEST_CASE("a real function name is a function, even when its call holds a path") {
    // Both names are real: run_git in tools/precheck/git_text.h and
    // read_file_text in src/core/winstr.h.
    const std::string header = read_page("tools/precheck/git_text.h");
    REQUIRE(header.find("run_git(") != std::string::npos);
    CHECK(docnames::shape("precheck::run_git") == docnames::Shape::Function);
    CHECK(docnames::function_name("precheck::run_git") == "run_git");
    const std::string call = "hydra::read_file_text(docs/agents/handoff.md)";
    CHECK(docnames::shape(call) == docnames::Shape::Function);
    CHECK(docnames::function_name(call) == "read_file_text");
}

TEST_CASE("an absolute path on a real line comes out without the backtick or the sentence's end") {
    const std::vector<std::string> lines = page_lines(read_page("docs/agents/brief-preamble.md"));
    std::string line;
    for (const std::string& l : lines)
        if (l.find("global `CLAUDE.md`, at `") != std::string::npos) line = l;
    REQUIRE(!line.empty());
    const std::vector<std::string> paths = docnames::absolute_paths(line);
    REQUIRE(!paths.empty());
    bool global = false;
    for (const std::string& p : paths) {
        CAPTURE(p);
        CHECK(line.find(p) != std::string::npos);
        CHECK(docnames::is_absolute(p));
        CHECK(p.find('`') == std::string::npos);
        CHECK(p.back() != '.');
        if (p.size() > 17 && p.compare(p.size() - 17, 17, ".claude\\CLAUDE.md") == 0) global = true;
    }
    CHECK(global);
    // The same path is also a backticked name of path shape on that line.
    bool named = false;
    for (const docnames::DocName& n : docnames::doc_names(line))
        if (n.backticked && docnames::is_absolute(n.text) && docnames::shape(n.text) == docnames::Shape::Path)
            named = true;
    CHECK(named);
}
