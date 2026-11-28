#include "git_lookup.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <filesystem>

#include "core/winstr.h"
#include "precheck/git_text.h"

namespace doctext {

namespace {

std::string trimmed(const std::string& s) {
    const size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    const size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::vector<std::string> lines_of(const std::string& out) {
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < out.size()) {
        size_t nl = out.find('\n', at);
        if (nl == std::string::npos) nl = out.size();
        std::string line = out.substr(at, nl - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        at = nl + 1;
    }
    return lines;
}

std::string shown(const std::vector<std::string>& args) {
    std::string s = "git";
    for (const std::string& a : args) s += " " + a;
    return s;
}

// git's answer to a yes-or-no command: exit 0 is yes, 1 is no, and anything
// else is a failure, as git documents for `merge-base --is-ancestor` and
// `grep -q`.
bool yes_or_no(const std::string& dir, const std::vector<std::string>& args) {
    const GitRun r = run_git(dir, args);
    if (r.exit_code == 0) return true;
    if (r.exit_code == 1) return false;
    throw RepoError(shown(args) + " failed: " + trimmed(r.err.empty() ? r.out : r.err));
}

}  // namespace

GitRun run_git(const std::string& dir, const std::vector<std::string>& args) {
    // precheck's process launcher starts git; this keeps git's exit code,
    // which precheck::run_git turns into a throw, because a yes-or-no git
    // command answers "no" with exit 1.
    std::vector<std::string> argv{"git", "-C", dir};
    argv.insert(argv.end(), args.begin(), args.end());
    GitRun run;
    try {
        precheck::ChildProcess git(argv);
        // git reads nothing: its stdin is closed before it reads.
        git.close_stdin();
        run.out = git.read_all();
        run.exit_code = git.wait(run.err);
    } catch (const precheck::GitError& e) {
        throw RepoError(shown(args) + " could not start: " + e.what());
    }
    return run;
}

GitRepo::GitRepo(const std::string& folder) {
    const GitRun r = run_git(folder, {"rev-parse", "--show-toplevel"});
    const std::vector<std::string> lines = lines_of(r.out);
    if (r.exit_code != 0 || lines.empty() || lines.front().empty())
        throw RepoError("not inside a git work tree: " + folder + " (" + trimmed(r.err) + ")");
    root_ = lines.front();
}

bool GitRepo::is_full_commit(std::string_view hash) const {
    // A leading dash would reach git as an option, and no hash starts with one.
    if (hash.empty() || hash.front() == '-') return false;
    const std::string name(hash);
    const GitRun r = run_git(root_, {"rev-parse", "--verify", "--quiet", name + "^{commit}"});
    if (r.exit_code != 0) return false;
    return trimmed(r.out) == name;
}

bool GitRepo::contains(const std::string& ref, std::string_view hash) const {
    if (run_git(root_, {"rev-parse", "--verify", "--quiet", ref}).exit_code != 0) return false;
    return yes_or_no(root_, {"merge-base", "--is-ancestor", std::string(hash), ref});
}

bool GitRepo::on_main(std::string_view hash) const { return contains("refs/heads/main", hash); }

bool GitRepo::on_origin_main(std::string_view hash) const { return contains("refs/remotes/origin/main", hash); }

bool GitRepo::branch_exists(std::string_view name) const {
    if (name.empty()) return false;
    const std::string want(name);
    const std::vector<std::string> args = {"for-each-ref", "--format=%(refname) %(symref)", "refs/heads",
                                           "refs/remotes"};
    const GitRun r = run_git(root_, args);
    if (r.exit_code != 0) throw RepoError(shown(args) + " failed: " + trimmed(r.err));
    const std::string heads = "refs/heads/";
    const std::string remotes = "refs/remotes/";
    for (const std::string& line : lines_of(r.out)) {
        // A ref name holds no space, so the first space ends it, and what
        // follows is the ref it points at when it is a symbolic one.
        const size_t space = line.find(' ');
        const std::string ref = line.substr(0, space);
        if (space != std::string::npos && !trimmed(line.substr(space + 1)).empty()) continue;
        if (ref == heads + want || ref == remotes + want) return true;
        if (ref.compare(0, remotes.size(), remotes) == 0) {
            const size_t after_remote = ref.find('/', remotes.size());
            if (after_remote != std::string::npos && ref.compare(after_remote + 1, std::string::npos, want) == 0)
                return true;
        }
    }
    return false;
}

bool GitRepo::path_exists_exact_case(std::string_view path) const {
    namespace fs = std::filesystem;
    const fs::path p = fs::u8path(std::string(path));
    // A path tied to a drive or a root but not both ("C:x", "\x") names no
    // one place, so it is not judged.
    if (!p.is_absolute() && (p.has_root_name() || p.has_root_directory())) return false;
    std::string folder = p.is_absolute() ? p.root_path().u8string() : root_;
    const fs::path rest = p.is_absolute() ? p.relative_path() : p;
    bool walked = false;
    for (const fs::path& part : rest) {
        const std::string name = part.u8string();
        if (name.empty()) continue;  // the empty part a trailing separator leaves
        if (name == "." || name == "..") return false;
        bool listed = false;
        for (const hydra::DirEntry& entry : hydra::list_dir(folder))
            if (entry.name == name) {
                listed = true;
                break;
            }
        if (!listed) return false;
        folder = hydra::join_folder(folder, name);
        walked = true;
    }
    return walked;
}

bool GitRepo::name_in_code(std::string_view name) const {
    if (name.empty()) return false;
    std::vector<std::string> args = {"grep", "-q", "-I", "-w", "-F", "-e", std::string(name), "--", "."};
    for (const char* spec : kDocPathspecs) args.push_back(spec);
    return yes_or_no(root_, args);
}

}  // namespace doctext
