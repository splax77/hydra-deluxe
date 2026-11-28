// The seam grader (tools/precheck/blind_grade.h): its slice ranges, read from
// the ranges the kept pilot grade, tools/blind_copy/fixtures/pilot2/ls4-grade.txt,
// was run on.
#include "doctest.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_grade.h"
#include "precheck/blind_strip.h"
#include "precheck/git_text.h"
#include "source_tree.h"
#include "temp_util.h"

using namespace precheck;

namespace {

constexpr const char* kKeptGrade = "tools/blind_copy/fixtures/pilot2/ls4-grade.txt";
const std::string kSliceHead = "slice file: ";
const std::string kRangeField = " | range: ";

// The kept grade's slice ranges, written back as the grader's argument: each
// "slice file: <path> | lines: <n> | range: <a>-<b>" line gives <path>:<a>-<b>.
std::string kept_ranges_argument() {
    std::string arg;
    for (const std::string& l : blind_test::file_lines(blind_test::repo_file(kKeptGrade))) {
        if (l.rfind(kSliceHead, 0) != 0) continue;
        const std::string path = l.substr(kSliceHead.size(), l.find(" | ") - kSliceHead.size());
        const std::string span = l.substr(l.find(kRangeField) + kRangeField.size());
        if (!arg.empty()) arg += ",";
        arg += path + ":" + span;
    }
    return arg;
}

}  // namespace

TEST_CASE("blind grade: the kept grade's slice ranges read back, with and without code/") {
    const std::string arg = kept_ranges_argument();
    CAPTURE(arg);
    const std::vector<SliceRange> got = parse_slice_ranges(arg);
    REQUIRE(got.size() == 2);
    CHECK(got[0].path == "code/tests/test_update_state.cpp");
    CHECK(got[0].first == 50);
    CHECK(got[0].last == 396);
    CHECK(got[1].path == "code/tests/ui/uitest_details.cpp");
    CHECK(got[1].first == 1079);
    CHECK(got[1].last == 1095);

    // The same ranges with code/ cut and Windows slashes read the same.
    const std::vector<SliceRange> bare =
        parse_slice_ranges("tests\\test_update_state.cpp:50-396, tests/ui/uitest_details.cpp:1079-1095");
    REQUIRE(bare.size() == 2);
    CHECK(bare[0].path == got[0].path);
    CHECK(bare[1].path == got[1].path);
}

namespace {

// The commit the kept grade was run on. It is the one commit whose files give
// every line the kept grade names: its slice files have the kept line counts
// (557 and 1388 lines), and the kept grade's harness lines
// (uitest_harness.h:196, uitest_harness.cpp:206, 213 and 353) are its seams.
// The commit before it has the harness's seams at other lines, and the one
// after it has a shorter uitest_details.cpp.
const char* const kGradedCommit = "ebcae5eeff43d2d2aaeebf2bb76fe517b05770e7";

// The blind copy of kGradedCommit, made once in a temp folder and shared.
struct GradedCopy {
    std::string dest;
    GradedCopy() : dest(testtemp::temp_dir("blind_grade_copy")) {
        testtemp::remove_dir(dest);
        Repo repo(sourcetree::root().u8string());
        make_blind_copy(repo, kGradedCommit, dest, std::nullopt, blind_strip());
    }
    ~GradedCopy() { testtemp::remove_dir(dest); }
};

const GradedCopy& graded_copy() {
    static const GradedCopy copy;
    return copy;
}

// The kept grade's "test:" and "hit:" lines, each cut before its last " | "
// field: the facts-section and found fields, the only ones the facts decide.
// Also its "hits:" line.
std::vector<std::string> owner_lines(const std::string& report) {
    std::vector<std::string> out;
    for (const std::string& l : blind_test::file_lines(report)) {
        if (l.rfind("test: ", 0) == 0 || l.rfind("hit: ", 0) == 0) out.push_back(l.substr(0, l.rfind(" | ")));
        else if (l.rfind("hits: ", 0) == 0) out.push_back(l);
    }
    return out;
}

}  // namespace

TEST_CASE("blind grade: on the kept grade's copy and slice, every test and seam line comes out the same") {
    const std::string kept = blind_test::repo_file(kKeptGrade);
    const std::vector<SliceRange> ranges = parse_slice_ranges(kept_ranges_argument());
    const std::vector<SeamForm> forms = parse_seam_forms(blind_test::repo_file(kSeamFormsFile));
    const GradeResult got = own_seams(graded_copy().dest, ranges, forms);
    const std::vector<std::string> want = owner_lines(kept);
    const std::vector<std::string> have = owner_lines(grade_report(got, ranges));
    REQUIRE(want.size() == 75);  // 8 tests, 66 hits and the count line
    for (size_t i = 0; i < want.size() || i < have.size(); ++i) {
        CAPTURE(i);
        CHECK((i < have.size() ? have[i] : std::string("<none>")) == (i < want.size() ? want[i] : std::string("<none>")));
    }
    // With no facts read, nothing is found and no test has a section.
    for (const GradedHit& h : got.hits) CHECK_FALSE(h.found);
    for (const GradedTest& t : got.tests) CHECK_FALSE(t.has_section);
}

TEST_CASE("blind grade: a range with no lines, or its lines the wrong way round, is refused") {
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp"), std::invalid_argument);
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp:396-50"), std::invalid_argument);
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp:50-396,"), std::invalid_argument);
}
