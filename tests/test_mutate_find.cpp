// The mutation tool's spot finder (tools/mutate/find.h) on the repo's own
// engine sources. Every check states a property each spot must have; none
// pins a count or a spot list from one run.

#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "code_lexer.h"
#include "core/winstr.h"
#include "mutate/find.h"
#include "mutate_source_file.h"
#include "source_tree.h"

using mutatetest::SourceFile;

namespace {

// The C++ files git lists under src/core, read as they are on disk.
const std::vector<SourceFile>& core_files() {
    static const std::vector<SourceFile> files = [] {
        std::vector<SourceFile> out;
        const std::filesystem::path root = sourcetree::root();
        for (const std::string& rel : sourcetree::git_listed(root, "src/core")) {
            const std::string path = (root / std::filesystem::u8path(rel)).u8string();
            if (!mutate::reads_as_cpp(path) || !hydra::file_exists_utf8(path)) continue;
            out.push_back({rel, path, hydra::read_file_text(path)});
        }
        return out;
    }();
    return files;
}

bool blank(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

bool same_spot(const mutate::Spot& a, const mutate::Spot& b) {
    return a.number == b.number && a.line == b.line && a.offset == b.offset && a.length == b.length &&
           a.kind == b.kind && a.original == b.original && a.replacement == b.replacement && a.change == b.change &&
           a.expr_start == b.expr_start && a.expr_end == b.expr_end && a.lhs_start == b.lhs_start &&
           a.lhs_end == b.lhs_end && a.rhs_start == b.rhs_start && a.rhs_end == b.rhs_end && a.skip == b.skip;
}

const mutate::BugKind* kind_named(const std::string& key) {
    for (const mutate::BugKind& k : mutate::kinds())
        if (k.key == key) return &k;
    return nullptr;
}

// Whether [b, e) of text is a span that starts and ends on a non-blank byte.
bool tight(const std::string& text, size_t b, size_t e) {
    return b < e && e <= text.size() && !blank(text[b]) && !blank(text[e - 1]);
}

// The first non-blank byte of the line holding `offset`.
char line_lead(const std::string& text, size_t offset) {
    size_t at = text.rfind('\n', offset == 0 ? 0 : offset - 1);
    at = at == std::string::npos || offset == 0 ? 0 : at + 1;
    while (at < offset && (text[at] == ' ' || text[at] == '\t')) ++at;
    return text[at];
}

// Whether the code just before `offset`, past blanks, is the word "operator".
bool after_operator_word(const std::string& text, size_t offset) {
    size_t e = offset;
    while (e > 0 && blank(text[e - 1])) --e;
    const std::string word = "operator";
    if (e < word.size() || text.compare(e - word.size(), word.size(), word) != 0) return false;
    const size_t b = e - word.size();
    return b == 0 || !(std::isalnum(static_cast<unsigned char>(text[b - 1])) || text[b - 1] == '_');
}

}  // namespace

TEST_CASE("mutate find: the walk reads real engine files") {
    REQUIRE_FALSE(core_files().empty());
}

TEST_CASE("mutate find: the same file always gives the same numbered list") {
    for (const SourceFile& f : core_files()) {
        CAPTURE(f.rel);
        const std::vector<mutate::Spot> a = mutate::find_spots(f.path);
        const std::vector<mutate::Spot> b = mutate::spots_in(f.text);
        CHECK(a.size() == b.size());
        if (a.size() != b.size()) continue;
        for (size_t i = 0; i < a.size(); ++i) CHECK(same_spot(a[i], b[i]));
    }
}

TEST_CASE("mutate find: every spot is the file's own code, numbered in file order") {
    std::set<std::string> reasons;
    for (const auto& r : mutate::skip_reasons()) reasons.insert(r.first);
    for (const SourceFile& f : core_files()) {
        CAPTURE(f.rel);
        const std::vector<codelex::Piece> pieces = codelex::split(f.text, codelex::Lang::Cpp);
        const std::vector<mutate::Spot> spots = mutate::spots_in(f.text);
        for (size_t i = 0; i < spots.size(); ++i) {
            const mutate::Spot& s = spots[i];
            CAPTURE(s.line);
            CAPTURE(s.original);
            CHECK(s.number == static_cast<int>(i) + 1);
            if (i > 0) CHECK(s.offset > spots[i - 1].offset);
            CHECK(s.offset + s.length <= f.text.size());
            if (s.offset + s.length > f.text.size()) continue;
            CHECK(f.text.compare(s.offset, s.length, s.original) == 0);
            // The spot's token is one the kind matches, and it changes to that
            // kind's swap.
            const mutate::BugKind* k = kind_named(s.kind);
            CHECK(k != nullptr);
            if (k == nullptr) continue;
            bool swaps = false;
            for (const auto& p : k->swap) swaps = swaps || (p.first == s.original && p.second == s.replacement);
            CHECK(swaps);
            // codelex says the spot is code, not a comment or a literal.
            bool in_code = false;
            for (const codelex::Piece& p : pieces)
                if (p.begin <= s.offset && s.offset + s.length <= p.end) in_code = p.kind == codelex::Kind::Code;
            CHECK(in_code);
            if (s.skip) CHECK(reasons.count(*s.skip) == 1);
        }
    }
}

TEST_CASE("mutate find: a planted spot carries tight bounds that hold it") {
    for (const SourceFile& f : core_files()) {
        CAPTURE(f.rel);
        for (const mutate::Spot& s : mutate::spots_in(f.text)) {
            CAPTURE(s.line);
            CAPTURE(s.original);
            if (s.skip) {
                CHECK_FALSE(s.expr_start.has_value());
                CHECK_FALSE(s.expr_end.has_value());
                CHECK_FALSE(s.lhs_start.has_value());
                continue;
            }
            CHECK(s.expr_start.has_value());
            CHECK(s.expr_end.has_value());
            if (!s.expr_start.has_value() || !s.expr_end.has_value()) continue;
            CHECK(*s.expr_start <= s.offset);
            CHECK(s.offset + s.length <= *s.expr_end);
            CHECK(tight(f.text, *s.expr_start, *s.expr_end));
            if (s.kind != "compare") {
                CHECK_FALSE(s.lhs_start.has_value());
                CHECK_FALSE(s.rhs_start.has_value());
                continue;
            }
            CHECK(s.lhs_start.has_value());
            CHECK(s.lhs_end.has_value());
            CHECK(s.rhs_start.has_value());
            CHECK(s.rhs_end.has_value());
            if (!s.lhs_start.has_value() || !s.lhs_end.has_value() || !s.rhs_start.has_value() ||
                !s.rhs_end.has_value())
                continue;
            // Left operand, then the operator, then the right operand, all
            // inside the expression.
            CHECK(*s.expr_start <= *s.lhs_start);
            CHECK(*s.lhs_end <= s.offset);
            CHECK(s.offset + s.length <= *s.rhs_start);
            CHECK(*s.rhs_end <= *s.expr_end);
            CHECK(tight(f.text, *s.lhs_start, *s.lhs_end));
            CHECK(tight(f.text, *s.rhs_start, *s.rhs_end));
        }
    }
}

TEST_CASE("mutate find: spots the context rules out are skipped with their reason") {
    for (const SourceFile& f : core_files()) {
        CAPTURE(f.rel);
        for (const mutate::Spot& s : mutate::spots_in(f.text)) {
            CAPTURE(s.line);
            CAPTURE(s.original);
            // A spot on a line that starts a preprocessor directive is never
            // planted.
            if (line_lead(f.text, s.offset) == '#') CHECK(s.skip == std::optional<std::string>("preprocessor"));
            // The name of an overloaded operator is never planted.
            if (after_operator_word(f.text, s.offset) && s.skip != std::optional<std::string>("preprocessor"))
                CHECK(s.skip == std::optional<std::string>("operator_name"));
            // An angle bracket glued to a name on either side may be a
            // template's, so it is never planted.
            if (s.kind == "compare" && (s.original == "<" || s.original == ">")) {
                const char before = s.offset > 0 ? f.text[s.offset - 1] : ' ';
                const char after = s.offset + s.length < f.text.size() ? f.text[s.offset + s.length] : ' ';
                const bool glued = std::isalnum(static_cast<unsigned char>(before)) || before == '_' ||
                                   std::isalnum(static_cast<unsigned char>(after)) || after == '_';
                if (glued) CHECK(s.skip.has_value());
            }
            // && or || glued to a name may be a reference declarator.
            if (s.kind == "and_or" && s.offset > 0 &&
                (std::isalnum(static_cast<unsigned char>(f.text[s.offset - 1])) || f.text[s.offset - 1] == '_'))
                CHECK(s.skip.has_value());
        }
    }
}

TEST_CASE("mutate find: the engine files hold a planted spot of every kind") {
    // Without this, every property above could pass on a finder that plants
    // nothing.
    std::map<std::string, bool> planted;
    for (const mutate::BugKind& k : mutate::kinds()) planted[k.key] = false;
    for (const SourceFile& f : core_files())
        for (const mutate::Spot& s : mutate::spots_in(f.text))
            if (!s.skip) planted[s.kind] = true;
    for (const auto& [key, found] : planted) {
        CAPTURE(key);
        CHECK(found);
    }
}

TEST_CASE("mutate find: character offsets count what Windows decodes") {
    for (const SourceFile& f : core_files()) {
        CAPTURE(f.rel);
        // Windows' own UTF-8 decode gives UTF-16 units; a character outside
        // the Basic Multilingual Plane takes two of them (a surrogate pair).
        // The characters before each spot are counted a piece at a time, from
        // one spot to the next, then to the end of the file.
        std::vector<size_t> ends;
        for (const mutate::Spot& s : mutate::spots_in(f.text)) ends.push_back(s.offset);
        ends.push_back(f.text.size());
        size_t from = 0;
        size_t chars = 0;
        for (const size_t to : ends) {
            const std::wstring wide = hydra::utf8_to_wide(f.text.substr(from, to - from));
            for (const wchar_t w : wide)
                if (!IS_HIGH_SURROGATE(w)) ++chars;  // a pair counts once, at its second unit
            CHECK(mutate::char_offset(f.text, to) == chars);
            from = to;
        }
    }
}

TEST_CASE("mutate find: only files codelex reads as C++ are read") {
    const std::filesystem::path root = sourcetree::root();
    const std::string cmake = (root / "CMakeLists.txt").u8string();
    const std::string script = (root / "build_cpp.ps1").u8string();
    const std::string header = (root / "tools" / "mutate" / "find.h").u8string();
    CHECK_FALSE(mutate::reads_as_cpp(cmake));
    CHECK_FALSE(mutate::reads_as_cpp(script));
    CHECK(mutate::reads_as_cpp(header));
    CHECK_THROWS_AS(mutate::find_spots(cmake), mutate::FindError);
}
