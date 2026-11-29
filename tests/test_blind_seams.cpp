// hydra_precheck --seams (tools/precheck/blind_seams.h): each case reads the
// repo's own forms file and real test files of this checkout.
#include "doctest.h"

#include <filesystem>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "blind_test_util.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "precheck/blind_seams.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"

#ifndef HYDRA_PRECHECK_EXE
#error "HYDRA_PRECHECK_EXE must be defined (see CMakeLists.txt)"
#endif

using namespace precheck;
using precheck_fixture::ExeOutput;
using precheck_fixture::run_precheck_exe;
using blind_test::repo_file;

namespace {

const std::vector<SeamForm>& forms() {
    static const std::vector<SeamForm> f = parse_seam_forms(repo_file(kSeamFormsFile));
    return f;
}

bool has_label(const SeamHit& h, const std::string& label) {
    for (const std::string& l : h.labels)
        if (l == label) return true;
    return false;
}

}  // namespace

TEST_CASE("blind seams: every form reads as a regex and finds its own example line where the file holds it") {
    REQUIRE_FALSE(forms().empty());
    for (const SeamForm& f : forms()) {
        CAPTURE(f.label);
        const std::string text = repo_file(f.example_file);
        const std::vector<std::string> lines = split_lines(text);
        std::vector<int> example_at;
        for (size_t i = 0; i < lines.size(); ++i)
            if (hydra::trim(lines[i]) == f.example) example_at.push_back(static_cast<int>(i) + 1);
        // The example is a whole line of its file, so the form is checked on
        // code a test really holds.
        REQUIRE_FALSE(example_at.empty());
        CHECK(std::regex_search(f.example, f.regex));
        // And the finder, which reads the line with comments and strings
        // blanked, gives the form's label on that line.
        const std::vector<SeamHit> hits = find_seams(text, f.example_file, forms());
        bool found = false;
        for (const SeamHit& h : hits)
            for (int n : example_at)
                if (h.line == n && has_label(h, f.label)) found = true;
        CHECK(found);
    }
}

TEST_CASE("blind seams: the file that defines ScopedHook holds no seam") {
    // tests/scoped_hook.h declares the class, its constructors and its
    // destructor, and names set_fetcher and a _for_test name in a comment.
    // None of those lines swaps anything in, so the finder lists none.
    const std::string file = "tests/scoped_hook.h";
    const std::string text = repo_file(file);
    REQUIRE(text.find("class ScopedHook") != std::string::npos);
    REQUIRE(text.find("~ScopedHook") != std::string::npos);
    REQUIRE(text.find("set_fetcher") != std::string::npos);
    const std::vector<SeamHit> hits = find_seams(text, file, forms());
    for (const SeamHit& h : hits) {
        CAPTURE(h.line);
        CAPTURE(split_lines(text)[h.line - 1]);
    }
    CHECK(hits.empty());
}

TEST_CASE("blind seams: the command prints the finder's lines for a real test file") {
    for (const SeamForm& f : forms()) {
        CAPTURE(f.example_file);
        const ExeOutput run = run_precheck_exe({"--repo", sourcetree::root().u8string(), "--seams", f.example_file});
        REQUIRE(run.exit_code == 0);
        std::string want;
        for (const SeamHit& h : find_seams(repo_file(f.example_file), f.example_file, forms())) {
            want += std::to_string(h.line) + " | ";
            for (size_t i = 0; i < h.labels.size(); ++i) want += (i ? ", " : "") + h.labels[i];
            want += "\n";
        }
        CHECK_FALSE(want.empty());
        CHECK(run.out == want);
    }
}

TEST_CASE("blind seams: a file codelex does not read as C++ is refused") {
    CHECK_THROWS_AS(find_seams(repo_file(kSeamFormsFile), kSeamFormsFile, forms()), std::invalid_argument);
    const ExeOutput run = run_precheck_exe({"--repo", sourcetree::root().u8string(), "--seams", kSeamFormsFile});
    CHECK(run.exit_code != 0);
}

TEST_CASE("blind seams: every test type in tests/ that holds a ScopedHook member is named by the wrapper form") {
    const SeamForm* wrapper = nullptr;
    for (const SeamForm& f : forms())
        if (f.label == "seam wrapper object") wrapper = &f;
    REQUIRE(wrapper != nullptr);
    const std::regex member(R"(^\s+(?:std::optional<\s*)?ScopedHook\s*>?\s+\w+\s*;)");
    const std::regex head(R"(^(?:class|struct)\s+(\w+))");
    std::set<std::string> holders;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(sourcetree::root() / "tests")) {
        if (!entry.is_regular_file()) continue;
        const std::string ext = entry.path().extension().string();
        if (ext != ".cpp" && ext != ".h") continue;
        std::string owner;
        for (const std::string& line : split_lines(hydra::read_file_text(entry.path().u8string()))) {
            std::smatch m;
            if (std::regex_search(line, m, head)) owner = m[1].str();
            if (std::regex_search(line, member) && !owner.empty()) holders.insert(owner);
        }
    }
    REQUIRE_FALSE(holders.empty());
    for (const std::string& name : holders) {
        CAPTURE(name);
        CHECK(std::regex_search("    " + name + " gate;", wrapper->regex));
    }
}
