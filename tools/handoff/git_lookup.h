// The facts a document checker asks git and the disk about the names a
// document writes: does a commit exist, is it on main and on origin/main,
// does a branch exist, is a path spelled the way its folders spell it, and
// does a name appear in the repo's code.
//
// These are facts about files and git, not about the game, so the tools that
// check documents answer them here themselves. It links hydra_platform alone
// (CMakeLists.txt): starting git goes through app/launch_program.h, and
// folder listings and text conversion through core/winstr.h.
//
// What each kind of claim means is docs/agents/handoff.md's to say; each
// function below names the part of that page it answers.
#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace doctext {

// git could not be run, or gave an answer that is neither yes nor no.
// what() names the git command and what git printed.
struct RepoError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What one git run gave back.
struct GitRun {
    int exit_code = 0;
    std::string out;  // stdout, as git wrote it
    std::string err;  // stderr, as git wrote it
};

// Runs `git -C <dir> <args>` to its end, with nothing on its stdin, and
// returns its exit code and both outputs. git is found on PATH. Throws
// RepoError when git cannot be started.
GitRun run_git(const std::string& dir, const std::vector<std::string>& args);

// A git work tree, judged as it is on disk and in its refs.
class GitRepo {
public:
    // Opens the work tree that holds `folder`. Throws RepoError when `folder`
    // is not inside one.
    explicit GitRepo(const std::string& folder);

    // The work tree's top folder, as git prints it.
    const std::string& root() const { return root_; }

    // Whether `hash` names a commit and is written in full: git's own full
    // spelling of the commit is exactly `hash`. An abbreviated hash is not in
    // full, as docs/agents/handoff.md's "Rules for the table" asks.
    bool is_full_commit(std::string_view hash) const;

    // Whether the commit `hash` is on `main` (the branch refs/heads/main), and
    // whether it is on `origin/main` (refs/remotes/origin/main): the ref
    // exists, and the commit is the ref's tip or one of its ancestors. A ref
    // the repo does not have holds no commit. Throws RepoError when `hash`
    // names no commit.
    bool on_main(std::string_view hash) const;
    bool on_origin_main(std::string_view hash) const;

    // Whether git knows a branch by this name: a local branch
    // (refs/heads/<name>), or a remote-tracking one, written with its remote
    // ("origin/x", refs/remotes/origin/x) or without it ("x" for
    // refs/remotes/<any remote>/x). A symbolic ref such as origin/HEAD only
    // points at a branch, so it is not one.
    bool branch_exists(std::string_view name) const;

    // Whether a file or folder exists at `path`, with every part spelled in
    // the case its folder lists it. On Windows a file opens under any case,
    // so a wrong-case path would pass a plain open here and fail on a machine
    // whose disk tells case apart. A relative path is read from root(); an
    // absolute one as written, below its drive or share. A trailing separator
    // is allowed; "." and ".." parts are not followed.
    bool path_exists_exact_case(std::string_view path) const;

    // Whether `name` appears as a whole word in a text file git tracks in the
    // work tree, outside the docs. A doc that names a function is no proof the
    // function exists (a handoff names every function it claims), so the docs
    // are left out; kDocPathspecs says which files those are. An empty name
    // appears nowhere.
    bool name_in_code(std::string_view name) const;

private:
    bool contains(const std::string& ref, std::string_view hash) const;

    std::string root_;
};

// The git pathspecs that leave the docs out of name_in_code's search. The one
// place that says which files count as docs there.
inline constexpr const char* kDocPathspecs[] = {":(exclude)*.md", ":(exclude)docs/"};

}  // namespace doctext
