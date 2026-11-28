// The git and file lookups of tools/handoff/git_lookup.h, on this repo's own
// commits, refs and files. A test that needs refs this repo does not hold
// (main behind its tip, a remote-tracking branch of its own) moves them in a
// shared clone of this repo in the temp folder, so every commit it judges is
// one of this repo's. The whole-word search reads real files of this repo,
// committed into a small temp repo under the names the case needs.

#include "doctest.h"

#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "handoff/git_lookup.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"
#include "temp_util.h"

namespace {

std::string repo_root() { return sourcetree::root().u8string(); }

// The full hash git gives a revision of this repo.
std::string rev(const std::string& dir, const std::string& name) {
    const std::vector<std::string> lines = precheck::run_git(dir, {"rev-parse", name});
    REQUIRE(lines.size() == 1);
    return lines.front();
}

// A clone of this repo in the temp folder that shares its objects and checks
// nothing out, so its refs can be moved without touching this repo's.
struct SharedClone {
    std::string dir;
    SharedClone() : dir(testtemp::temp_path("git_lookup_clone", "")) {
        testtemp::remove_dir(dir);
        precheck::run_git(repo_root(), {"clone", "-q", "--shared", "--no-checkout", repo_root(), dir});
    }
    ~SharedClone() { testtemp::remove_dir(dir); }
    void set_ref(const std::string& ref, const std::string& hash) const {
        precheck::run_git(dir, {"update-ref", ref, hash});
    }
    void drop_ref(const std::string& ref) const { precheck::run_git(dir, {"update-ref", "-d", ref}); }
};

// `name` with the case of its first letter turned over.
std::string other_case(std::string name) {
    REQUIRE(!name.empty());
    const unsigned char c = static_cast<unsigned char>(name.front());
    REQUIRE(std::isalpha(c));
    name.front() = static_cast<char>(std::islower(c) ? std::toupper(c) : std::tolower(c));
    return name;
}

}  // namespace

TEST_CASE("git_lookup: a commit counts only when it is a commit written in full") {
    const doctext::GitRepo repo(repo_root());
    const std::string tip = rev(repo_root(), "HEAD");
    CHECK(repo.is_full_commit(tip));
    // An abbreviation names the same commit but is not written in full.
    CHECK_FALSE(repo.is_full_commit(tip.substr(0, 12)));
    // The tip's tree is a real object of this repo, but not a commit.
    CHECK_FALSE(repo.is_full_commit(rev(repo_root(), "HEAD^{tree}")));
    // A branch name resolves to a commit, but is not one written as a hash.
    CHECK_FALSE(repo.is_full_commit("HEAD"));
    CHECK_FALSE(repo.is_full_commit(""));
}

TEST_CASE("git_lookup: a commit is on main and on origin/main by where each ref points") {
    const std::string tip = rev(repo_root(), "HEAD");
    const std::string parent = rev(repo_root(), "HEAD~1");
    const SharedClone clone;
    clone.set_ref("refs/heads/main", tip);
    clone.set_ref("refs/remotes/origin/main", parent);
    const doctext::GitRepo repo(clone.dir);

    // The tip is main itself; its parent is below it.
    CHECK(repo.on_main(tip));
    CHECK(repo.on_main(parent));
    // origin/main stops at the parent, so the tip is on main but not pushed.
    CHECK_FALSE(repo.on_origin_main(tip));
    CHECK(repo.on_origin_main(parent));

    clone.set_ref("refs/heads/main", parent);
    CHECK_FALSE(repo.on_main(tip));

    // A repo with no origin/main holds nothing on it.
    clone.drop_ref("refs/remotes/origin/main");
    CHECK_FALSE(repo.on_origin_main(parent));
}

TEST_CASE("git_lookup: a branch is a local or remote-tracking ref, never a symbolic one") {
    const std::string tip = rev(repo_root(), "HEAD");
    const SharedClone clone;
    clone.set_ref("refs/heads/k1-local", tip);
    clone.set_ref("refs/remotes/origin/k1-remote", tip);
    precheck::run_git(clone.dir, {"symbolic-ref", "refs/remotes/origin/HEAD", "refs/remotes/origin/k1-remote"});
    const doctext::GitRepo repo(clone.dir);

    CHECK(repo.branch_exists("k1-local"));
    CHECK(repo.branch_exists("k1-remote"));
    CHECK(repo.branch_exists("origin/k1-remote"));
    // origin/HEAD points at a branch; it is not one.
    CHECK_FALSE(repo.branch_exists("HEAD"));
    CHECK_FALSE(repo.branch_exists("origin/HEAD"));
    // Part of a branch's name is not its name.
    CHECK_FALSE(repo.branch_exists("remote"));
    CHECK_FALSE(repo.branch_exists("k1"));
    CHECK_FALSE(repo.branch_exists(""));

    clone.drop_ref("refs/heads/k1-local");
    CHECK_FALSE(repo.branch_exists("k1-local"));
}

TEST_CASE("git_lookup: a path counts only when every part is spelled as its folder lists it") {
    const doctext::GitRepo repo(repo_root());
    CHECK(repo.path_exists_exact_case("CMakeLists.txt"));
    CHECK(repo.path_exists_exact_case("tools/handoff/git_lookup.h"));
    CHECK(repo.path_exists_exact_case("tools\\handoff\\git_lookup.h"));
    CHECK(repo.path_exists_exact_case("tools/handoff"));
    CHECK(repo.path_exists_exact_case("tools/handoff/"));

    // Windows opens the wrong-case name, which is why the plain open is not
    // the test.
    REQUIRE(hydra::file_exists_utf8(hydra::join_folder(repo.root(), "cmakeLists.txt")));
    CHECK_FALSE(repo.path_exists_exact_case("cmakeLists.txt"));
    CHECK_FALSE(repo.path_exists_exact_case("tools/" + other_case("handoff") + "/git_lookup.h"));

    // A file is not a folder, and "." and ".." are not followed.
    CHECK_FALSE(repo.path_exists_exact_case("CMakeLists.txt/git_lookup.h"));
    CHECK_FALSE(repo.path_exists_exact_case("tools/./handoff"));
    CHECK_FALSE(repo.path_exists_exact_case("tools/../CMakeLists.txt"));
    CHECK_FALSE(repo.path_exists_exact_case(""));

    // A full path is judged below its drive, the same way.
    const std::string full = repo.root() + "/tools/handoff/git_lookup.h";
    CHECK(repo.path_exists_exact_case(full));
    CHECK_FALSE(repo.path_exists_exact_case(repo.root() + "/tools/handoff/" + other_case("git_lookup.h")));
}

TEST_CASE("git_lookup: a name is found as a whole word in this repo's code") {
    const doctext::GitRepo repo(repo_root());
    // doc_names.h declares it, and the handoff checker looks names up here.
    CHECK(repo.name_in_code("function_name"));
    CHECK_FALSE(repo.name_in_code(""));
}

TEST_CASE("git_lookup: a name only the docs hold, or only part of a word, is not found") {
    // Real files of this repo, committed into a small repo under the names
    // each case needs.
    const std::string tokens_h = hydra::read_file_text(repo_root() + "/tools/pointers/doc_names.h");
    const std::string handoff_md = hydra::read_file_text(repo_root() + "/docs/agents/handoff.md");
    // A word handoff.md writes and doc_names.h does not hold at all.
    const std::string doc_word = "Scrape";
    REQUIRE(handoff_md.find(doc_word) != std::string::npos);
    REQUIRE(tokens_h.find(doc_word) == std::string::npos);
    // The start of a name doc_names.h declares, which it holds only inside
    // that name.
    const std::string whole = "function_name";
    const std::string part = whole.substr(0, whole.size() - 1);
    for (size_t at = tokens_h.find(part); at != std::string::npos; at = tokens_h.find(part, at + 1))
        REQUIRE(tokens_h.compare(at, whole.size(), whole) == 0);

    precheck_fixture::FixtureRepo fixture("git_lookup_words", {{"tools/doc_names.h", tokens_h},
                                                              {"docs/agents/handoff.md", handoff_md},
                                                              {"docs/agents/handoff.txt", handoff_md},
                                                              {"tools/handoff.md", handoff_md}});
    const doctext::GitRepo repo(fixture.dir);
    CHECK(repo.name_in_code(whole));
    CHECK_FALSE(repo.name_in_code(part));
    // A markdown file outside the docs folder, and a file of another kind
    // inside it, are both docs to the search.
    CHECK_FALSE(repo.name_in_code(doc_word));

    // The same text under a name that is not a doc is code to the search.
    fixture.commit_tip({{"tools/handoff.txt", handoff_md}});
    CHECK(repo.name_in_code(doc_word));
}
