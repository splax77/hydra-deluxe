// The spot finder: where in a C++ file the mutation tool can plant a bug.
//
// A spot is one place where one small change makes a planted bug, such as `<`
// becoming `<=`. The finder asks codelex (tests/code_lexer.h, the repo's one
// lexer) which bytes of a file are code, splits that code into tokens and
// applies the fixed kinds that kinds() lists. No judgment picks a spot: the
// same file always gives the same numbered list.
//
// Each spot is either planted or skipped. A planted spot carries the bounds of
// the smallest whole expression around it, so the copy writer can wrap that
// expression in HYDRA_MUT(n, <original>, <changed>) (tools/mutate/hydra_mutant.h)
// without changing what binds to what. A spot the walk cannot bound safely is
// skipped, never guessed, with a reason key from skip_reasons().
//
// This file is the one home of the kinds, the skip reasons and the walk that
// bounds a spot; it decides nothing about the game and reads no chart.
#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mutate {

// The version of the spot list's shape, which the copy writer checks.
inline constexpr int kFindFormat = 1;

// One kind of planted bug: its key, its words for the report, and each token
// it matches beside the token that token becomes.
struct BugKind {
    std::string key;
    std::string words;
    std::vector<std::pair<std::string, std::string>> swap;
};

// Every kind, in a fixed order.
const std::vector<BugKind>& kinds();

// Why a spot was skipped: each reason's key beside its words, in a fixed order.
const std::vector<std::pair<std::string, std::string>>& skip_reasons();

// One spot. Every offset counts bytes of the file as it is on disk (no
// newline translation); char_offset turns one into a count of characters.
struct Spot {
    int number = 0;           // 1, 2, 3 ... in file order, planted and skipped alike
    int line = 0;             // 1-based line of the spot's first byte
    size_t offset = 0;        // where the changed text starts
    size_t length = 0;        // how many bytes the changed text covers
    std::string kind;         // a BugKind key
    std::string original;     // the file's text at [offset, offset + length)
    std::string replacement;  // the text that replaces it when the bug is on
    std::string change;       // the change in words, for the report
    // The enclosing whole expression, [expr_start, expr_end); the spot lies
    // inside it and it never starts or ends in whitespace. Empty when skipped.
    std::optional<size_t> expr_start;
    std::optional<size_t> expr_end;
    // For a planted compare spot, its two operands, [lhs_start, lhs_end) and
    // [rhs_start, rhs_end), inside the expression and never starting or
    // ending in whitespace. The copy writer calls a compare helper of
    // hydra_mutant.h on them, because a type may define == but not !=. Empty
    // for every other spot.
    std::optional<size_t> lhs_start;
    std::optional<size_t> lhs_end;
    std::optional<size_t> rhs_start;
    std::optional<size_t> rhs_end;
    // Empty for a planted spot, otherwise a skip_reasons() key.
    std::optional<std::string> skip;
};

// A file the finder cannot read as C++, or cannot read at all.
class FindError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Whether the finder reads the file at `path`: codelex reads it as C++
// (codelex::language_of_extension is the one owner of that answer).
bool reads_as_cpp(const std::string& path);

// The numbered spots of C++ source text.
std::vector<Spot> spots_in(const std::string& text);

// The numbered spots of the C++ file at `utf8_path`. Throws FindError when
// reads_as_cpp refuses it or the file cannot be read.
std::vector<Spot> find_spots(const std::string& utf8_path);

// How many characters (Unicode code points, as the file decodes from UTF-8)
// come before byte `byte_offset` of `text`. A spot list written for a reader
// that counts characters gives its offsets through this.
size_t char_offset(const std::string& text, size_t byte_offset);

}  // namespace mutate
