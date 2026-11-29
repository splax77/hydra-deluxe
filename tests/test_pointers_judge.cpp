// Tests of the pointer verdict in tools/pointers/judge.h. The Hydra side is
// the real repo: its own pages, the files git tracks and its real commits.
// The hooks side is a folder this test writes in the temp folder, laid out as
// the hooks repo is (a gates folder with its hook folders, and the retired
// hook folder beside it), because the real hooks repo is not on every
// machine that runs the tests. Every file in it is input the real code reads.
// The build-folder tests read a small git repo the test writes in the temp
// folder instead, so the programs its CMakeLists.txt defines are known and
// none of them is built.

#include "doctest.h"

#include "pointers/judge.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "handoff_test_util.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"
#include "temp_util.h"

namespace {

namespace fs = std::filesystem;

using handofftest::repo_root;

std::string repo_path(const std::string& rel) { return hydra::join_folder(repo_root(), rel); }

// A hooks repo laid out in the temp folder, removed again at the end.
struct HooksFolder {
    std::string root = testtemp::temp_path("pointers_judge", "");
    std::string gates = hydra::join_folder(root, "gates");

    HooksFolder() {
        for (const char* sub : {"gates/lib", "gates/tests", "hooks"})
            fs::create_directories(hydra::os_path(hydra::join_folder(root, sub)));
    }
    ~HooksFolder() {
        std::error_code ec;
        fs::remove_all(hydra::os_path(root), ec);
    }
    // Writes an empty file at `rel` ("/" between its parts) below the hooks
    // root and gives its path, with backslashes as Windows lists it.
    std::string write(std::string rel) const {
        for (char& c : rel)
            if (c == '/') c = '\\';
        const std::string full = hydra::join_folder(root, rel);
        std::FILE* f = hydra::fopen_utf8(full, L"wb");
        REQUIRE(f != nullptr);
        std::fclose(f);
        return full;
    }
    pointers::Places places() const { return {repo_root(), gates}; }
};

// The repo's own line that gives a git show for a file that left it.
std::string real_git_show_line() {
    const std::string text = hydra::read_file_text(repo_path("src/parse/note_shuffle.h"));
    const size_t at = text.find("`git show ");
    REQUIRE(at != std::string::npos);
    const size_t start = text.rfind('\n', at) + 1;
    return text.substr(start, text.find('\n', at) - start);
}

// The path that line's git show names.
std::string git_show_path(const std::string& line) {
    const size_t colon = line.find(':', line.find("`git show "));
    return line.substr(colon + 1, line.find('`', colon) - colon - 1);
}

using hydra::starts_with;

// The CMakeLists.txt the build-output tests' repo holds: one program on one
// line, one whose sources start on the next line, one indented, one whose
// only definition is a longer name, one commented out and one named by a
// variable.
const char kFixtureCMake[] =
    "add_executable(judge_tool tools/judge_tool.cpp)\n"
    "add_executable(judge_multi\n"
    "    tools/judge_multi.cpp)\n"
    "  add_executable(judge_indented tools/judge_indented.cpp)\n"
    "add_executable(judge_long_lib tools/judge_long_lib.cpp)\n"
    "# add_executable(judge_commented tools/judge_commented.cpp)\n"
    "add_executable(${judge_var} ${judge_var_source})\n";

// A git repo in the temp folder whose root holds only kFixtureCMake, with no
// build folder: no program in it has been built. Every file in it is input
// the real code reads.
struct BuildRepo {
    precheck_fixture::FixtureRepo repo{"pointers_judge_build", {{"CMakeLists.txt", kFixtureCMake}}};
    HooksFolder hooks;
    pointers::Places places() const { return {repo.dir, hooks.gates}; }
    // The verdict on `name`, read from the repo root.
    std::optional<std::string> judge(const std::string& name) const {
        pointers::Judge j(places());
        return j.judge(name, repo.dir);
    }
};

const std::optional<std::string> kMissing("missing");

}  // namespace

TEST_CASE("a name that leads to a tracked file as written is live, from the repo root or the page's folder") {
    HooksFolder hooks;
    pointers::Judge judge(hooks.places());
    const std::string agents = repo_path("docs/agents");
    CHECK_FALSE(judge.judge("CLAUDE.md", agents).has_value());
    CHECK_FALSE(judge.judge("handoff.md", agents).has_value());
    CHECK_FALSE(judge.judge("docs/agents/handoff.md", agents).has_value());
    // A line reference on the name does not change where it leads.
    CHECK_FALSE(judge.judge("CLAUDE.md:12", agents).has_value());
    CHECK_FALSE(judge.judge("docs/agents/handoff.md#L3-L9", agents).has_value());
    // An absolute name leads where it says.
    CHECK_FALSE(judge.judge(repo_path("CLAUDE.md"), agents).has_value());
}

TEST_CASE("a name spelled in another case is broken, and the file it meant is the hint") {
    HooksFolder hooks;
    pointers::Judge judge(hooks.places());
    const std::optional<std::string> v = judge.judge("claude.md", repo_root());
    REQUIRE(v.has_value());
    CHECK(starts_with(*v, "found at CLAUDE.md"));
    CHECK(judge.judge("Docs/Agents/handoff.md", repo_root()).has_value());
}

TEST_CASE("a name that only ends a tracked path is broken, never live, and names that path") {
    HooksFolder hooks;
    pointers::Judge judge(hooks.places());
    const std::optional<std::string> v = judge.judge("agents/handoff.md", repo_root());
    REQUIRE(v.has_value());
    CHECK(starts_with(*v, "found at docs/agents/handoff.md"));
}

TEST_CASE("a name nothing near it matches is missing") {
    HooksFolder hooks;
    pointers::Judge judge(hooks.places());
    const std::string name = "docs/agents/handoff.md.gone";
    for (const std::string& f : precheck::run_git(repo_root(), {"ls-files"}))
        REQUIRE(f.find("handoff.md.gone") == std::string::npos);
    CHECK(judge.judge(name, repo_root()) == std::optional<std::string>("missing"));
}

TEST_CASE("a bare hook name leads to a hook folder of the gates folder, and only a hook name does") {
    HooksFolder hooks;
    hooks.write("gates/lib/judge_lib_hook.ps1");
    hooks.write("gates/tests/judge_test_hook.py");
    const std::string note = hooks.write("gates/lib/judge_lib_note.txt");
    pointers::Judge judge(hooks.places());
    CHECK_FALSE(judge.judge("judge_lib_hook.ps1", repo_root()).has_value());
    CHECK_FALSE(judge.judge("judge_test_hook.py", repo_root()).has_value());
    // A file in a hook folder that is no hook script is not looked for there;
    // the hint shows it by its full path.
    const std::optional<std::string> v = judge.judge("judge_lib_note.txt", repo_root());
    REQUIRE(v.has_value());
    CHECK(*v == "found at " + note);
    // The hook name in another case is broken too.
    CHECK(judge.judge("Judge_Lib_Hook.ps1", repo_root()).has_value());
}

TEST_CASE("a file in the retired hook folder is retired, whether it is named there or only by its name") {
    HooksFolder hooks;
    hooks.write("hooks/judge_retired_hook.py");
    pointers::Judge judge(hooks.places());
    CHECK(judge.judge("hooks/judge_retired_hook.py", repo_root()) == std::optional<std::string>("retired"));
    CHECK(judge.judge("judge_retired_hook.py", repo_root()) == std::optional<std::string>("retired"));
}

TEST_CASE("a real git show on the pointer's own line keeps a removed file named, only where it opens") {
    HooksFolder hooks;
    pointers::Judge judge(hooks.places());
    const std::string line = real_git_show_line();
    const std::string path = git_show_path(line);
    // The file left the repo, so the name alone is broken.
    REQUIRE(judge.judge(path, repo_root()).has_value());
    CHECK(judge.has_fallback(path, line));
    CHECK(judge.has_fallback(path + ":8", line));
    // A git show of another path is no fallback for this one.
    CHECK_FALSE(judge.has_fallback("src/parse/note_shuffle.h", line));
    // The repo's first commit holds no such file, so the same git show at it
    // does not open.
    const std::string first = precheck::run_git(repo_root(), {"rev-list", "--max-parents=0", "HEAD"}).at(0);
    std::string at_first = line;
    const size_t hash = at_first.find("`git show ") + 10;
    at_first.replace(hash, at_first.find(':', hash) - hash, first);
    CHECK_FALSE(judge.has_fallback(path, at_first));
    // "hooks repo" on the line sends the git show to the hooks repo, which
    // here is a folder git does not know, so nothing opens there.
    CHECK_FALSE(judge.has_fallback(path, line + " (run it in the Hooks Repo)"));
}

TEST_CASE("exact_case compares every part below the root with the folder's own spelling") {
    CHECK(pointers::exact_case(repo_root(), "docs/agents/handoff.md"));
    CHECK(pointers::exact_case(repo_root(), "docs\\agents\\handoff.md"));
    CHECK(pointers::exact_case(repo_root(), ""));
    CHECK_FALSE(pointers::exact_case(repo_root(), "docs/Agents/handoff.md"));
    CHECK_FALSE(pointers::exact_case(repo_root(), "docs/agents/HANDOFF.md"));
    CHECK_FALSE(pointers::exact_case(repo_root(), "docs/agents/handoff.md.gone"));
}

TEST_CASE("a folder holds only what sits below it, whatever the current folder is") {
    // The current folder is the case that once went wrong: a bare drive at
    // the top of the walk was read as the current folder.
    const std::string cwd = hydra::wide_to_utf8(fs::current_path().wstring());
    REQUIRE(cwd.size() > 2);
    REQUIRE(cwd[1] == ':');
    REQUIRE_FALSE(hydra::parent_folder(cwd).empty());  // the current folder is not a drive's root
    const std::string drive = cwd.substr(0, 2);
    const std::string elsewhere = drive + "\\hydra_test_pointers_no_such_folder\\note.md";
    CHECK_FALSE(pointers::inside(cwd, elsewhere));
    CHECK(pointers::inside(drive + "\\", elsewhere));
    CHECK(pointers::inside(cwd, hydra::join_folder(cwd, "note.md")));
    CHECK_FALSE(pointers::inside(cwd, cwd));
}

TEST_CASE("a program in the build folder is live when CMakeLists.txt defines it, built or not") {
    BuildRepo r;
    REQUIRE_FALSE(hydra::file_exists_utf8(hydra::join_folder(r.repo.dir, "build-cpp")));
    CHECK_FALSE(r.judge("build-cpp\\Release\\judge_tool.exe").has_value());
    CHECK_FALSE(r.judge("build-cpp/Release/judge_tool.exe").has_value());
    CHECK_FALSE(r.judge(".\\build-cpp\\Release\\judge_tool.exe").has_value());
    CHECK_FALSE(r.judge("./build-cpp/Release/judge_tool.exe").has_value());
    CHECK_FALSE(r.judge("build-cpp\\Release\\judge_tool.exe:12").has_value());
    CHECK_FALSE(r.judge("build-cpp\\Release\\judge_multi.exe").has_value());
    CHECK_FALSE(r.judge("build-cpp\\Release\\judge_indented.exe").has_value());
}

TEST_CASE("a program in the build folder whose target CMakeLists.txt does not define is missing") {
    BuildRepo r;
    CHECK(r.judge("build-cpp\\Release\\judge_gone.exe") == kMissing);
    // A target named by a variable names no program.
    CHECK(r.judge("build-cpp\\Release\\judge_var.exe") == kMissing);
}

TEST_CASE("a target defined only under a longer name does not make the shorter program live") {
    BuildRepo r;
    CHECK(r.judge("build-cpp\\Release\\judge_long.exe") == kMissing);
}

TEST_CASE("a commented-out add_executable line defines no program") {
    BuildRepo r;
    CHECK(r.judge("build-cpp\\Release\\judge_commented.exe") == kMissing);
}

TEST_CASE("a defined program under a misspelt or other configuration folder is missing") {
    BuildRepo r;
    CHECK(r.judge("build-cpp\\Relase\\judge_tool.exe") == kMissing);
    CHECK(r.judge("build-cpp\\Debug\\judge_tool.exe") == kMissing);
    CHECK(r.judge("build\\Release\\judge_tool.exe") == kMissing);
}

TEST_CASE("a file under the build folder that is not a program is judged as any other name") {
    BuildRepo r;
    // The target is defined, yet its other outputs are not live by it.
    CHECK(r.judge("build-cpp\\Release\\judge_tool.pdb") == kMissing);
    CHECK(r.judge("build-cpp\\Release\\judge_tool") == kMissing);
    // Such a file on disk is live as written, the same as any other file.
    precheck_fixture::write_fixture_file(r.repo.dir, "build-cpp/Release/judge_tool.pdb", "");
    CHECK_FALSE(r.judge("build-cpp\\Release\\judge_tool.pdb").has_value());
}

TEST_CASE("a hook name is a bare script name in a hook script's language") {
    CHECK(pointers::is_hook_name("judge_hook.py"));
    CHECK(pointers::is_hook_name("judge_hook.PS1"));
    CHECK_FALSE(pointers::is_hook_name("gates/judge_hook.py"));
    CHECK_FALSE(pointers::is_hook_name("handoff.md"));
    CHECK_FALSE(pointers::is_hook_name(".py"));
}
