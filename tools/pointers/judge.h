// Whether one name a page gives for a file still leads to a live file, and
// when it does not, why. This is the pointer checker's verdict on a single
// pointer; which names count as pointers is docnames::names_file
// (pointers/doc_names.h), and which pages are read is the checker's own loop.
//
// A file is "live" only as written: from the page's own folder, the Hydra
// repo's root or the hooks repo's root (and, for a bare hook name, a hook
// folder of the gates folder), spelled in the case the folders hold. Windows
// opens a file under any case, so a wrong-case name would pass here and fail
// on another machine; a file that merely ends the same way is a hint, never a
// pass.
//
// A program in the build folder is live when the repo builds it, built yet or
// not: a name "build-cpp\Release\<name>.exe" (a leading ".\" allowed, either
// slash) is live when the repo root's CMakeLists.txt has a line that opens,
// after blanks, with "add_executable(<name>" and the name ends there. That
// file is the one place that says which programs the repo builds; a folder
// holds only what has been built in it. A program whose target is gone is
// missing.
//
// It knows nothing of the game and includes no engine header. Its git calls
// go through precheck's launcher and git runner (precheck/git_text.h), which
// need only hydra_platform.
#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace pointers {

// The folders a pointer is read against.
struct Places {
    // The Hydra repo's work tree, as the caller names it.
    std::string repo_root;
    // The hooks repo's gates folder. Its parent folder is the hooks repo's
    // root, and the "hooks" folder beside it is the retired hook folder.
    std::string gates;
};

// Whether `rel`, a path below `root` with "/" or "\" between its parts, is
// spelled in the case the folders on disk hold, part by part. An empty `rel`
// names `root` itself and is true. False when any part is missing. Only the
// parts below `root` are compared; `root`'s own spelling is the caller's.
bool exact_case(const std::string& root, const std::string& rel);

// Whether `path` sits somewhere below `folder`, each folder above it compared
// by hydra::same_folder. The folder itself is not below itself.
bool inside(const std::string& folder, const std::string& path);

// Whether a name is the bare name of a hook script: no folder in it, and one
// of the extensions hook scripts are written in.
bool is_hook_name(const std::string& name);

class Judge {
public:
    explicit Judge(Places places);

    // Nothing when the pointer leads to a live file as written. Otherwise why
    // not, as the checker prints it: "missing"; "retired" (the file is, or
    // was last, in the retired hook folder); or "found at <name>", with
    // " and <n> more" when several live files are near it. A line reference
    // on the name ("a.cpp:12") is ignored. This reads no page line, so a git
    // show beside the pointer is has_fallback's question.
    std::optional<std::string> judge(const std::string& name, const std::string& page_folder);

    // Whether `line`, the pointer's own line, gives a backticked
    // `git show <commit>:<path>` of the same path at a commit where that path
    // opens. That is how a page keeps naming a file that left the repo
    // (CLAUDE.md, "Doc review", gives the form). The git show is run in the
    // Hydra repo, or in the hooks repo when the line says "hooks repo" in any
    // case. A git show that does not open is no fallback.
    bool has_fallback(const std::string& name, const std::string& line);

    const std::string& hooks_root() const { return hooks_root_; }

private:
    // The live file `full` is fine, or "retired" when it sits in the retired
    // hook folder.
    std::optional<std::string> live(const std::string& full) const;
    // Why `written`, which leads nowhere live, is broken.
    std::string broken(const std::string& written);
    // (lower-case key, name to show) of every live file a hint may name.
    const std::vector<std::pair<std::string, std::string>>& index();
    // Lower-case names of the files in the retired hook folder.
    const std::set<std::string>& old_names();
    // The names of the programs the repo root's CMakeLists.txt defines, read
    // once per Judge.
    const std::set<std::string>& built_programs();

    Places places_;
    std::string hooks_root_;
    std::string old_hooks_;
    std::optional<std::vector<std::pair<std::string, std::string>>> index_;
    std::optional<std::set<std::string>> old_names_;
    std::optional<std::set<std::string>> built_programs_;
    // (repo root, "<commit>:<path>") -> whether it opens.
    std::map<std::pair<std::string, std::string>, bool> opens_;
};

}  // namespace pointers
