// The functions a C++ file defines at namespace level, and its named
// lambdas, each with its body normalised so two copies with renamed
// variables compare equal. Check 1 compares helpers across test files with
// it; check 5 takes the free-function names. The one function-definition
// finder in tools/precheck/, and the home of its one brace-head reader
// (classify below). named_places, built on classify, answers which named
// place (function, lambda, constant or test case) holds a line, and
// declarations which named thing a line declares.
#pragma once

#include <string>
#include <vector>

#include "braces.h"
#include "views.h"

namespace precheck {

// A body with fewer tokens than this matches another by name only, never by
// body: a short body (a getter, a one-line wrapper) is the same in two files
// by accident. The user's decision is D49 in
// docs/audit/2026-10-03-fix-decisions.md.
constexpr int kBodyTokenFloor = 30;

// How far back from a "{" the finder looks for the "namespace" or extern "C"
// head that makes the block a namespace. D49 names it: a parse buffer long
// enough for any namespace head.
constexpr size_t kNamespaceLookBack = 200;

// Is this the text before a "{" (what follows the last ";", "{" or "}") a
// namespace head: "namespace", "inline namespace x" or extern "C"? The one
// reader of that question in tools/precheck/.
bool is_namespace_head(const std::string& head);

// Is this word a C++ keyword (or a fixed-width integer name, which reads as
// one)? The normaliser keeps these instead of renaming them, and a
// definition is never named by one. Case matters.
bool is_cpp_keyword(const std::string& word);

// Is this byte a letter, digit or underscore (word_char), or a letter or
// underscore (ident_start)? std::isalnum and std::isalpha answer, so it is
// ASCII only under the default C locale. word_byte in decisions.h and a local
// ident_start in check_3.cpp also spell "part of a C++ word".
bool word_char(char c);
bool ident_start(char c);

// A head or declaration's tokens: words, numbers, the two-character
// operators a declaration can hold, and any other one character.
std::vector<std::string> head_tokens(const std::string& text);

// Is this token a name: a word that starts like an identifier and is not a
// keyword (is_cpp_keyword)?
bool is_ident(const std::string& tok);

// What a brace head or a declaration declares, and its name. The name is
// empty for an anonymous type and for Namespace or Other. For a Function,
// `qualified` is its name as written: with any Class:: qualifiers before it
// and a destructor's "~" (template arguments of a qualifier dropped).
enum class HeadKind { Namespace, Type, Enum, Function, Constant, Other };
struct Head {
    HeadKind kind = HeadKind::Other;
    std::string name;
    std::string qualified;
};

// What the text before a "{" (head true) or a ";" (head false) declares.
// The one reader of that question in tools/precheck/; changed_names builds
// on it. With `operators`, an operator overload is a Function named as
// written ("operator==", "operator()", "operator bool"); without it, as
// changed_names reads heads, it is Other.
Head classify(const std::string& text, bool head, bool operators = false);

// Does the "}" at `close` end a namespace (or extern "C") block?
bool closes_namespace(const std::string& code, const Braces& braces, size_t close);

// Where the head of the "{" or ";" at `at` starts in `code`: just after the
// last ";", "{" or "}" before it. A braced group the declaration itself
// holds (a "b_{2}" initialiser, a "= {}" default argument, a table's
// "= {...}") is read through: a "}" followed by nothing, a "," or a ")"
// before `at` does not end the head, unless it closes a namespace, which no
// declaration holds. classify reads the text from here to `at`.
size_t head_start(const std::string& code, const Braces& braces, size_t at);

// Is this name a doctest macro that opens a test case? The one list of
// those macros in tools/precheck/.
bool is_test_case_macro(const std::string& name);

// The named places a file defines and the lines each spans, from the first
// line of its head (template and attribute lines included, preprocessor
// lines and access labels not) to the line of its closing "}" or ";".
//  - Function: a function defined at namespace level or in a class body,
//    found by classify with operators. A member is named Class::name (each
//    enclosing class, then any qualifiers written before the name), so an
//    overload in a class body is Class::operator==.
//  - Lambda: a named lambda, found and named as definitions() finds it,
//    anywhere in the file.
//  - Constant: a constant or table classify reads at namespace level or in
//    a class body, named like a member.
//  - TestCase: a block opened by a test case macro (is_test_case_macro),
//    named by its title: the text inside its first string literal.
// A test suite's block is read like a namespace. Nothing inside a function
// or a test case is a place, apart from named lambdas. In file order of the
// head's "{" or ";", functions, constants and test cases first, then
// lambdas.
enum class PlaceKind { Function, Lambda, Constant, TestCase };
struct NamedPlace {
    PlaceKind kind = PlaceKind::Function;
    std::string name;
    int line = 0;       // the line its head starts on
    int last_line = 0;  // the line of its closing "}" or ";"
};
std::vector<NamedPlace> named_places(const View& view, const Braces& braces);
std::vector<NamedPlace> named_places(const View& view);

// The innermost place (the one with the fewest lines) whose lines hold
// line `line`, or nullptr when it is in none. With `kind`, only places of
// that kind count, so a line in a lambda inside a test case can still be
// asked which test case holds it. The one answer to "which named place
// holds this line".
const NamedPlace* place_at(const std::vector<NamedPlace>& places, int line);
const NamedPlace* place_at(const std::vector<NamedPlace>& places, int line, PlaceKind kind);

// The innermost place called `name` whose lines hold line `line`, or nullptr.
// Asks whether one named place holds a line even when a smaller place of
// another kind (a lambda inside the function) holds it too; the single-owner
// scan reads each owner name's place with it.
const NamedPlace* place_named_at(const std::vector<NamedPlace>& places, const std::string& name, int line);

// The names a file declares and the lines each declaration spans: the answer
// to "which named thing does this line declare", beside named_places, which
// answers "which named place holds it". A declaration ends at a ";" in a
// block whose direct contents are declarations (the file's top level, a
// namespace, a class or a test suite), or is a #define line.
//  - a function or member declared but not defined there, named as its
//    definition is in named_places (name, or Class::name);
//  - a friend function declared in a class, named the same way: the class's
//    scope, then the name as written after it;
//  - a plain variable or data member, named the same way, one name for each
//    declarator of a line such as "int a, b;"; the fields of an unnamed
//    "typedef struct { ... } T;" are named T::field;
//  - a #define, named by its macro, over its line and any lines its trailing
//    backslashes join to it.
// Types, enums, using and typedef lines are not read; constants are places
// (named_places). In file order of the declaration's first line.
struct Declaration {
    std::string name;
    int line = 0;       // the line its declaration starts on
    int last_line = 0;  // the line of its ";", or a #define's last line
};
std::vector<Declaration> declarations(const View& view, const Braces& braces);
std::vector<Declaration> declarations(const View& view);

// The first declaration of `name` in the file, when its lines hold line
// `line`; otherwise nullptr. Only the first counts: a later declaration of a
// name the file already declares is a copy, as the single-owner scan's
// copied-line case reads it (tests/single_owner/scan.cpp).
const Declaration* declaration_named_at(const std::vector<Declaration>& decls, const std::string& name, int line);

// The doctest assertion macros (CHECK, REQUIRE or WARN, with or without
// FAST_, with any of doctest.h's suffixes), as an ECMAScript pattern with no
// anchors and no capture groups. Case matters. The one spelling of that
// family in tools/precheck/; checks that look for an assertion call build
// their pattern from it.
extern const char* const kDoctestAssertPattern;

// An assertion call: one of the doctest macros above, or assert*( or
// self.assert*( for C asserts and Python's unittest, up to and including its
// "(". Case matters: CHECK( is one, a helper named check( is not. The one
// pattern checks 2 and 3 read.
const std::string& assert_call_pattern();

// A body with its identifiers renamed in order of first use (v0, v1, ...),
// keywords, members (after "." or "->") and numbers kept, strings read as S
// and char literals as C, and any "name::" qualifier dropped.
struct Normalised {
    std::string key;  // the tokens, each followed by one space
    int tokens = 0;
};
Normalised normalise(const std::string& text);

struct Definition {
    std::string file;
    std::string name;
    int line = 0;       // the line its definition starts on
    int last_line = 0;  // the line of its closing "}"
    std::string key;    // normalise(params + " " + body).key; empty with names_only
    int tokens = 0;
    bool lambda = false;
};

// The free functions (every enclosing block a namespace or extern "C") and
// named lambdas `view` defines, functions first, each list in file order.
// Statement keywords before a name ("return f(x) {"), keywords, main and the
// doctest test and assertion macros are not definitions. names_only skips
// the normalising, which check 5 does not read.
std::vector<Definition> definitions(const View& view, const Braces& braces, const std::string& file,
                                    bool names_only = false);
std::vector<Definition> definitions(const View& view, const std::string& file, bool names_only = false);

}  // namespace precheck
