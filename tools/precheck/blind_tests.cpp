#include "blind_tests.h"

#include <array>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "braces.h"
#include "code_lexer.h"
#include "definitions.h"
#include "views.h"

namespace precheck {

namespace {

// doctest's macros that register a test with a body (doctest.h, "TEST_CASE"
// and "SCENARIO" families). Each is also read with the DOCTEST_ prefix.
constexpr std::array<const char*, 7> kTestMacros = {
    "TEST_CASE",  "TEST_CASE_FIXTURE", "TEST_CASE_TEMPLATE", "TEST_CASE_TEMPLATE_DEFINE",
    "SCENARIO",   "SCENARIO_CLASS",    "SCENARIO_TEMPLATE",
};
constexpr const char* kDoctestPrefix = "DOCTEST_";

bool is_test_macro(const std::string& word) {
    std::string w = word;
    if (w.rfind(kDoctestPrefix, 0) == 0) w = w.substr(std::string(kDoctestPrefix).size());
    for (const char* m : kTestMacros)
        if (w == m) return true;
    return false;
}

size_t skip_space(const std::string& code, size_t at) {
    while (at < code.size() && (code[at] == ' ' || code[at] == '\t' || code[at] == '\r' || code[at] == '\n')) ++at;
    return at;
}

// The offset of the ")" that closes the "(" at `open` in `code`, where
// strings and comments are blanked, or nothing when it never closes.
std::optional<size_t> close_paren(const std::string& code, size_t open) {
    int depth = 0;
    for (size_t i = open; i < code.size(); ++i) {
        if (code[i] == '(') ++depth;
        if (code[i] == ')' && --depth == 0) return i;
    }
    return std::nullopt;
}

}  // namespace

std::vector<TestCaseSpan> test_cases(const std::string& text, const std::string& file) {
    const std::optional<codelex::Lang> lang =
        codelex::language_of_extension(std::filesystem::u8path(file).extension().string());
    if (!lang || *lang != codelex::Lang::Cpp)
        throw std::invalid_argument("the test case reader reads C++ files only, not " + file);
    const View view = make_view(text, codelex::Lang::Cpp);
    const std::string& code = view.code;
    const Braces braces(code);

    std::vector<TestCaseSpan> out;
    size_t i = 0;
    while (i < code.size()) {
        if (!ident_start(code[i]) || (i > 0 && word_char(code[i - 1]))) {
            ++i;
            continue;
        }
        size_t end = i;
        while (end < code.size() && word_char(code[end])) ++end;
        const std::string word = code.substr(i, end - i);
        const size_t start = i;
        i = end;
        if (!is_test_macro(word)) continue;
        const size_t open = skip_space(code, end);
        if (open >= code.size() || code[open] != '(') continue;
        const std::optional<size_t> close = close_paren(code, open);
        if (!close) continue;
        const size_t body = skip_space(code, *close + 1);
        if (body >= code.size() || code[body] != '{' || !braces.is_open(body)) continue;
        const std::optional<size_t> body_end = braces.close(body, code.size());
        if (!body_end) continue;

        TestCaseSpan t;
        // A blanked string keeps its quotes in the code view, and the text
        // between them stays in no_comments. Literals that follow one another
        // with only space between are one string, as the compiler joins them.
        size_t q = code.find('"', open);
        while (q != std::string::npos && q < *close) {
            const size_t q2 = code.find('"', q + 1);
            if (q2 == std::string::npos || q2 >= *close) break;
            t.name += view.no_comments.substr(q + 1, q2 - q - 1);
            q = skip_space(code, q2 + 1);
            if (q >= *close || code[q] != '"') break;
        }
        t.first_line = view.line_of(start);
        t.last_line = view.line_of(*body_end);
        out.push_back(std::move(t));
        i = *body_end + 1;
    }
    return out;
}

}  // namespace precheck
