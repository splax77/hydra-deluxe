// The hydra_precheck modes that check a blind auditor's facts and traces
// files, and print their formats (tools/precheck/blind_checks.h). Every case
// runs the mode on real files: the recheck's kept kinds file and trace brief
// in docs/audit/2026-11-20-script-first-recheck/, and a copy that holds this
// checkout's tests/test_update_state.cpp, the file the kept pilot graded.
#include "doctest.h"

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "audio_chart_fixtures.h"
#include "blind_test_util.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "precheck/blind_checks.h"
#include "precheck/blind_formats.h"
#include "precheck/git_text.h"
#include "temp_util.h"

using namespace precheck;
using audiochart::write_text_file;

namespace {

constexpr const char* kTestFile = "tests/test_update_state.cpp";
constexpr const char* kCopyFile = "code/tests/test_update_state.cpp";
constexpr const char* kTestName = "every start of the installed exe checks, and a copy never does";

// What one run of a mode printed and returned.
struct Run {
    int code = 0;
    std::string out;
    std::string err;
};

Run run_mode(const std::string& flag, const std::vector<std::string>& args) {
    std::ostringstream out;
    std::ostringstream err;
    Run r;
    r.code = run_blind_check(flag, args, out, err);
    r.out = out.str();
    r.err = err.str();
    return r;
}

// A blind copy's root in a fresh temp folder, holding the real test file at
// its copy path, and room for the auditor's files beside it.
struct Copy {
    std::string dir;
    std::string root;
    explicit Copy(const std::string& tag) : dir(testtemp::temp_dir("blind_checks_" + tag)) {
        testtemp::remove_dir(dir);
        root = hydra::join_folder(dir, "copy");
        std::filesystem::create_directories(hydra::os_path(hydra::join_folder(root, "code/tests")));
        write_text_file(hydra::join_folder(root, kCopyFile), blind_test::repo_file(kTestFile));
    }
    ~Copy() { testtemp::remove_dir(dir); }

    std::string write(const std::string& name, const std::string& text) const {
        const std::string path = hydra::join_folder(dir, name);
        write_text_file(path, text);
        return path;
    }
};

// The 1-based line of the real test file that first holds `needle`.
int line_number_of(const std::string& needle) {
    const std::vector<std::string> lines = split_lines(blind_test::repo_file(kTestFile));
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].find(needle) != std::string::npos) return static_cast<int>(i + 1);
    FAIL("tests/test_update_state.cpp holds no \"" << needle << "\"");
    return 0;
}

std::string cite_at(int line) { return std::string(kCopyFile) + ":" + std::to_string(line); }

// One facts section on the real test: its location, one check and one input,
// each cite read from the file's own lines.
std::string facts_section(const std::string& location) {
    return std::string("## ") + kTestName + "\n" + "location: " + location + "\n" +
           "check: status.text | hydra::ui::kCheckingForUpdatesText | left made at: " +
           cite_at(line_number_of("const VersionBarStatus status = app->version_bar_status();")) +
           " | right made at: " + cite_at(line_number_of("CHECK(status.text == hydra::ui::kCheckingForUpdatesText);")) +
           " | same function: cannot tell\n" +
           "input: starts | source: a value the test builds in code | trace: " +
           cite_at(line_number_of("const int starts = 2;")) + "\n";
}

std::string test_case_cite() { return cite_at(line_number_of(std::string("TEST_CASE(\"") + kTestName)); }

// The kind headings of the kept kinds file, as check_traces reads them.
std::vector<std::string> kept_kinds() {
    std::vector<std::string> kinds;
    for (const std::string& l : split_lines(blind_test::kept("kinds.md")))
        if (l.rfind("## ", 0) == 0) kinds.push_back(hydra::trim(l.substr(3)));
    return kinds;
}

// A trace file that marks every kept kind but the last `skip` not traced.
std::string not_traced_file(size_t skip) {
    const std::vector<std::string> kinds = kept_kinds();
    std::string t;
    for (size_t i = 0; i + skip < kinds.size(); ++i) t += "## " + kinds[i] + "\nnot traced: reached my limit\n\n";
    return t;
}

}  // namespace

TEST_CASE("blind checks: a facts section on the real test file passes, with its counts") {
    const Copy c("facts_ok");
    const std::string facts = c.write("facts.md", facts_section(test_case_cite()));
    const Run r = run_mode("--check-facts", {c.root, facts});
    CHECK(r.out == "ok: 1 tests, 1 checks, 1 inputs, 1 cannot tell fields\n");
    CHECK(r.code == 0);
}

TEST_CASE("blind checks: a location past the real file's end is rejected, and so is the section it leaves") {
    const Copy c("facts_bad");
    const size_t lines = split_lines(blind_test::repo_file(kTestFile)).size();
    const std::string past = std::string(kCopyFile) + ":" + std::to_string(lines + 1);
    const std::string facts = c.write("facts.md", facts_section(past));
    const Run r = run_mode("--check-facts", {c.root, facts});
    CHECK(r.out == "line 1: test section has no location line\n"
                   "line 2: location: line of '" + past + "' is not in the file, which has " +
                       std::to_string(lines) + " lines\n"
                   "rejected: 2 problems; 1 tests, 1 checks, 1 inputs, 1 cannot tell fields\n");
    CHECK(r.code == 1);
}

TEST_CASE("blind checks: --check-facts takes exactly a copy and a facts file") {
    const Run r = run_mode("--check-facts", {"copy"});
    CHECK(r.code == 2);
    CHECK(r.out.empty());
    CHECK_FALSE(r.err.empty());
    // Three arguments are as wrong as one.
    CHECK(run_mode("--check-facts", {"copy", "facts", "more"}).code == 2);
}

TEST_CASE("blind checks: every kept kind marked not traced passes") {
    const Copy c("traces_ok");
    const std::string kinds = hydra::join_folder(c.dir, "kinds.md");
    write_text_file(kinds, blind_test::kept("kinds.md"));
    const std::string trace = c.write("trace.md", not_traced_file(0));
    const Run r = run_mode("--check-traces", {c.root, kinds, trace});
    REQUIRE(kept_kinds().size() == 6);
    CHECK(r.out == "OK: 6 kinds, each traced or marked not traced once; every cite is in the copy\n");
    CHECK(r.code == 0);
}

TEST_CASE("blind checks: a traced case cites the real test file; a kept kind left out fails") {
    const Copy c("traces_bad");
    const std::string kinds = hydra::join_folder(c.dir, "kinds.md");
    write_text_file(kinds, blind_test::kept("kinds.md"));
    const std::vector<std::string> all = kept_kinds();
    REQUIRE(all.size() == 6);
    const std::string hook = cite_at(line_number_of("const ScopedHook installed(hydra::app::set_installed_for_test"));
    // The first kind gets one real case; the last kind is left out.
    std::string text = not_traced_file(1);
    text = text.substr(text.find("\n\n") + 2);
    text = "## " + all[0] + "\n" + "returns: true, so the app counts as installed | cites: " + hook + "\n" +
           "read from: none | cites: " + hook + "\n" + "changes before use: nothing | cites: " + hook + "\n\n" + text;
    const std::string trace = c.write("trace.md", text);
    const Run r = run_mode("--check-traces", {c.root, kinds, trace});
    CHECK(r.out == "kinds.md: the kind '" + all[5] + "' has no trace and no \"not traced\" line\n"
                   "FAIL: 1 problems; 6 kinds, 5 traced or marked not traced\n");
    CHECK(r.code == 1);
}

TEST_CASE("blind checks: --check-traces refuses a folder with no code, a missing file and no trace file") {
    const Copy c("traces_usage");
    const std::string kinds = hydra::join_folder(c.dir, "kinds.md");
    write_text_file(kinds, blind_test::kept("kinds.md"));
    const std::string trace = c.write("trace.md", not_traced_file(0));

    const Run no_code = run_mode("--check-traces", {c.dir, kinds, trace});
    CHECK(no_code.code == 2);
    CHECK(no_code.err == c.dir + " holds no code folder, so it is not the copy's root\n");

    const std::string gone = hydra::join_folder(c.dir, "gone.md");
    const Run missing = run_mode("--check-traces", {c.root, kinds, gone});
    CHECK(missing.code == 2);
    CHECK(missing.err == "no such file: " + gone + "\n");

    const Run short_args = run_mode("--check-traces", {c.root, kinds});
    CHECK(short_args.code == 2);
    CHECK(short_args.out.empty());
}

TEST_CASE("blind checks: --check-traces --format prints the format the kept trace brief carries word for word") {
    const Run r = run_mode("--check-traces", {"--format"});
    CHECK(r.code == 0);
    CHECK(r.out == traces_format_text());
    // The brief read line by line, so a checkout with \r\n endings reads the same.
    std::string brief;
    for (const std::string& l : split_lines(blind_test::kept("trace-brief.md"))) brief += l + "\n";
    CHECK(brief.find(r.out) != std::string::npos);
}

TEST_CASE("blind checks: --facts-format prints the facts format, which names every source and stand-in word") {
    const Run r = run_mode("--facts-format", {});
    CHECK(r.code == 0);
    CHECK(r.out == facts_format_text());
    for (const std::string& w : source_words()) CHECK_MESSAGE(r.out.find(w) != std::string::npos, w);
    for (const std::string& w : stand_in_words()) CHECK_MESSAGE(r.out.find(w) != std::string::npos, w);
    CHECK(run_mode("--facts-format", {"extra"}).code == 2);
}
