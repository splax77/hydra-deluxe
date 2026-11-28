// The test case reader (tools/precheck/blind_tests.h): each case reads real
// test files of this checkout.
#include "doctest.h"

#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "corpus_util.h"
#include "precheck/blind_tests.h"
#include "source_tree.h"

using namespace precheck;

namespace {

// The bytes of a file of this checkout, by its repo path.
std::string repo_file(const std::string& path) {
    return corpus::read_bytes(hydra::join_folder(sourcetree::root().u8string(), path));
}

// Each line of `text`, without its line break or a carriage return before it.
std::vector<std::string> file_lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        out.push_back(l);
    }
    return out;
}

// A second reading of the same file, by lines: a test case starts on a line
// that begins TEST_CASE( and ends on the next line that is "}" alone. It
// holds for the files below, whose test cases all sit at column 0.
struct LineSpan {
    int first = 0;
    int last = 0;
};
std::vector<LineSpan> line_spans(const std::vector<std::string>& lines) {
    std::vector<LineSpan> out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].rfind("TEST_CASE(", 0) != 0) continue;
        LineSpan s;
        s.first = static_cast<int>(i) + 1;
        for (size_t j = i + 1; j < lines.size(); ++j)
            if (lines[j] == "}") {
                s.last = static_cast<int>(j) + 1;
                break;
            }
        out.push_back(s);
    }
    return out;
}

void check_against_lines(const std::string& path) {
    CAPTURE(path);
    const std::string text = repo_file(path);
    const std::vector<TestCaseSpan> got = test_cases(text, path);
    const std::vector<LineSpan> want = line_spans(file_lines(text));
    REQUIRE_FALSE(want.empty());
    REQUIRE(got.size() == want.size());
    for (size_t i = 0; i < got.size(); ++i) {
        CAPTURE(got[i].name);
        CHECK(got[i].first_line == want[i].first);
        CHECK(got[i].last_line == want[i].last);
        CHECK_FALSE(got[i].name.empty());
    }
}

}  // namespace

TEST_CASE("blind tests: a file's test cases and their lines, and none from a TEST_CASE inside a string") {
    // test_precheck_check1.cpp writes TEST_CASE( inside string literals on
    // its lines 100, 101 and 207; none of those starts a test case.
    check_against_lines("tests/test_precheck_check1.cpp");
    for (const TestCaseSpan& t : test_cases(repo_file("tests/test_precheck_check1.cpp"), "tests/test_precheck_check1.cpp")) {
        CHECK(t.first_line != 100);
        CHECK(t.first_line != 101);
        CHECK(t.first_line != 207);
    }
    check_against_lines("tests/test_blind_seams.cpp");
}

TEST_CASE("blind tests: a name written as two joined literals reads as one string") {
    const std::string path = "tests/test_activation_rows.cpp";
    const std::string text = repo_file(path);
    const std::vector<std::string> lines = file_lines(text);
    // The case at the line that starts with its first literal.
    int start = 0;
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i] == "TEST_CASE(\"build_activations: the backend limit hides far rows but never \"") {
            start = static_cast<int>(i) + 1;
            break;
        }
    REQUIRE(start > 0);
    bool seen = false;
    for (const TestCaseSpan& t : test_cases(text, path))
        if (t.first_line == start) {
            seen = true;
            CHECK(t.name == "build_activations: the backend limit hides far rows but never squeezed-out ones");
        }
    CHECK(seen);
    check_against_lines(path);
}

TEST_CASE("blind tests: a file that is not C++ is refused") {
    CHECK_THROWS_AS(test_cases(repo_file("tools/blind_copy/seam_patterns.txt"), "tools/blind_copy/seam_patterns.txt"),
                    std::invalid_argument);
}
