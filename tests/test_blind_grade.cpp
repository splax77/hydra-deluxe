// The seam grader (tools/precheck/blind_grade.h): its slice ranges, read from
// the ranges the kept pilot grade, tools/blind_copy/fixtures/pilot2/ls4-grade.txt,
// was run on.
#include "doctest.h"

#include <stdexcept>
#include <string>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_grade.h"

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

TEST_CASE("blind grade: a range with no lines, or its lines the wrong way round, is refused") {
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp"), std::invalid_argument);
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp:396-50"), std::invalid_argument);
    CHECK_THROWS_AS(parse_slice_ranges("tests/test_update_state.cpp:50-396,"), std::invalid_argument);
}
