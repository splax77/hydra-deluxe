// Which test cases a C++ test file holds, each with its name and its lines.
// The seam grader and the kinds sorter read it to say which test owns a line.
// The one reader of that question in tools/precheck/: definitions.h leaves
// the doctest macros out on purpose, because a test case is no function a
// caller can name.
#pragma once

#include <string>
#include <vector>

namespace precheck {

// One test case: the name its macro gives it, as the code writes it between
// the quotes of its first string literal and of any literal joined to it,
// and the lines from the macro's own line to the line of its body's closing
// "}", both from 1.
struct TestCaseSpan {
    std::string name;
    int first_line = 0;
    int last_line = 0;
};

// The test cases of `text`, the source of the C++ file `file`, in file order.
// A test case is one of doctest's macros that register a test with a body
// (TEST_CASE, TEST_CASE_FIXTURE, TEST_CASE_TEMPLATE, TEST_CASE_TEMPLATE_DEFINE,
// SCENARIO, SCENARIO_CLASS and SCENARIO_TEMPLATE, each also with doctest's
// DOCTEST_ prefix), written as a whole word and followed by its argument list
// and then a "{". A macro word with no "{" after its arguments, such as one in
// a #define, holds no body and is not a test case. The words are searched in
// the code with comments and the inside of strings blanked (views.h), so a
// macro's name in a comment or a string is not a test case. A test case whose
// arguments hold no string literal has an empty name. Throws
// std::invalid_argument when `file` is not a C++ file by its extension.
std::vector<TestCaseSpan> test_cases(const std::string& text, const std::string& file);

}  // namespace precheck
