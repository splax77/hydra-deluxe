// hydra_precheck's check 1 (tools/precheck/check_1.cpp), test helpers
// defined twice, and the pieces it is built from: the views (views.h), the
// brace matcher (braces.h) and the definition finder and normaliser
// (definitions.h). The check runs as the exe on a tiny git repo in a temp
// folder, with the other checks turned off.
#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "precheck/braces.h"
#include "precheck/check_1_text.h"
#include "precheck/checks.h"
#include "precheck/definitions.h"
#include "precheck/git_text.h"
#include "precheck/items.h"
#include "precheck/views.h"
#include "precheck_fixture.h"
#include "temp_util.h"

#ifndef HYDRA_PRECHECK_EXE
#error "HYDRA_PRECHECK_EXE must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;
using namespace precheck;

using namespace precheck_fixture;

namespace {

// The body the precheck self-test's fixture (tests/test_precheck.cpp) gives sum_values,
// written with the names `total`, `values` and `v` swapped for others.
std::string summing(const std::string& fn, const std::string& list, const std::string& acc,
                    const std::string& item) {
    return "int " + fn + "(const std::vector<int>& " + list + ") {\n"
           "    int " + acc + " = 0;\n"
           "    for (int " + item + " : " + list + ") {\n"
           "        if (" + item + " > 0) " + acc + " += " + item + ";\n"
           "        else " + acc + " -= " + item + ";\n"
           "    }\n"
           "    return " + acc + ";\n"
           "}\n";
}

// A body over the floor that no other fixture file has.
std::string factorial(const std::string& fn, const std::string& n, const std::string& p) {
    return "int " + fn + "(int " + n + ") {\n"
           "    int " + p + " = 1;\n"
           "    for (int i = 1; i <= " + n + "; ++i) {\n"
           "        " + p + " *= i;\n"
           "    }\n"
           "    return " + p + ";\n"
           "}\n";
}

// A comment line between a namespace's name and its "{", as a long note on
// what the namespace holds would sit. The line alone is longer than the
// finder's look-back, so the window before the "{" holds no part of the head.
std::string comment_past_look_back() { return "// " + std::string(kNamespaceLookBack, 'x') + "\n"; }

// main holds sum_values and a short helper; feature adds the copies.
struct Check1Fixture {
    std::string dir = testtemp::temp_dir("precheck_check1");
    Check1Fixture() {
        testtemp::remove_dir(dir);
        fs::create_directories(hydra::os_path(dir));
        fixture_git(dir, {"init", "-q", "-b", "main"});
        write_fixture_file(dir, "tests/helpers_a.cpp",
                   "#include <vector>\n\nnamespace {\n\n// Adds the positive values and subtracts the negative ones.\n" +
                       summing("sum_values", "values", "total", "v") + "\n}  // namespace\n");
        write_fixture_file(dir, "tests/short_a.cpp", "int tiny_a(int q) { return q + 1; }\n");
        commit_all(dir, "main");
        fixture_git(dir, {"checkout", "-q", "-b", "feature"});
        // The same helper with its names changed: printed.
        write_fixture_file(dir, "tests/helpers_b.cpp",
                   "#include <vector>\n\nnamespace {\n\n" + summing("add_up", "xs", "acc", "x") +
                       "\n}  // namespace\n");
        // A member function with that body: not a helper.
        write_fixture_file(dir, "tests/members.cpp",
                   "#include <vector>\n\nstruct Totals {\n" + summing("total_of", "ys", "t", "y") + "};\n");
        // A namespace whose head is longer than the look-back: not seen as a
        // namespace, so its function is not a helper.
        write_fixture_file(dir, "tests/far_ns.cpp",
                   "#include <vector>\n\nnamespace far\n" + comment_past_look_back() + "{\n" +
                       summing("far_sum", "zs", "s", "z") + "}\n");
        // Two copies inside one file: not two files.
        write_fixture_file(dir, "tests/one_file.cpp", factorial("first_copy", "n", "p") + factorial("second_copy", "m", "q"));
        // A short body under another name matches by name only: not printed.
        write_fixture_file(dir, "tests/short_b.cpp", "int tiny_b(int r) { return r + 1; }\n");
        // A short helper under the same name: printed, bodies differ.
        write_fixture_file(dir, "tests/short_c.cpp", "int tiny_a(int z) { return z * 2; }\n");
        // Test cases with one body in two files: not helpers.
        write_fixture_file(dir, "tests/test_one.cpp", "TEST_CASE(\"one\") {\n    int k = 0;\n    CHECK(k == 0);\n}\n");
        write_fixture_file(dir, "tests/test_two.cpp", "TEST_CASE(\"two\") {\n    int k = 0;\n    CHECK(k == 0);\n}\n");
        // A MIDI varlen delta typed by hand: printed outside its owner.
        write_fixture_file(dir, "tests/varlen.cpp", "void put(int d) {\n    out.push_back(0x80 | (d >> 7));\n}\n");
        write_fixture_file(dir, "tests/midi_util.h", "inline void put_varlen(int d) {\n    out.push_back(0x80 | (d >> 7));\n}\n");
        commit_all(dir, "feature");
    }
    ~Check1Fixture() { testtemp::remove_dir(dir); }
};


int count_matching(const std::vector<std::string>& lines, const std::string& pattern) {
    const std::regex rx(pattern);
    int n = 0;
    for (const std::string& l : lines)
        if (std::regex_search(l, rx)) ++n;
    return n;
}

// The what and why of each printed item of `kind` at file:line. The line is
// split by the form item_line() prints, read from item_line() itself.
struct WhatWhy {
    std::string what;
    std::string why;
};
std::vector<WhatWhy> items_at(const std::vector<std::string>& lines, const std::string& kind,
                              const std::string& file, int line) {
    Item marks;
    marks.kind = kind;
    marks.file = file;
    marks.line = line;
    marks.what = "\x01";
    marks.why = "\x02";
    const std::string form = item_line(marks);
    const size_t what_at = form.find('\x01');
    const size_t why_at = form.find('\x02');
    REQUIRE(what_at != std::string::npos);
    REQUIRE(why_at != std::string::npos);
    const std::string head = form.substr(0, what_at);
    const std::string between = form.substr(what_at + 1, why_at - what_at - 1);
    std::vector<WhatWhy> out;
    for (const std::string& l : lines) {
        if (l.rfind(head, 0) != 0) continue;
        const size_t sep = l.find(between, head.size());
        if (sep == std::string::npos) continue;
        WhatWhy item;
        item.what = l.substr(head.size(), sep - head.size());
        item.why = l.substr(sep + between.size());
        out.push_back(item);
    }
    return out;
}

std::vector<std::string> names_of(const std::vector<Definition>& defs) {
    std::vector<std::string> out;
    for (const Definition& d : defs) out.push_back(d.name);
    return out;
}

}  // namespace

TEST_CASE("precheck views: comments blanked, string text blanked, line breaks kept") {
    const std::string text = "int a = 1; // note\nconst char* s = \"a{b\";\n/* x\ny */ char c = '}';\n";
    const View v = make_view(text, codelex::Lang::Cpp);
    CHECK(v.raw == text);
    CHECK(v.no_comments == "int a = 1;        \nconst char* s = \"a{b\";\n    \n     char c = '}';\n");
    CHECK(v.code == "int a = 1;        \nconst char* s = \"   \";\n    \n     char c = ' ';\n");
    CHECK(v.line_count() == 5);
    CHECK(v.line_of(0) == 1);
    CHECK(v.line_of(text.find('\n')) == 1);
    CHECK(v.line_of(text.find("const")) == 2);
    CHECK(v.line_of(text.find("char c")) == 4);
    CHECK(v.line(v.raw, 2) == "const char* s = \"a{b\";");

    const View py = make_view("x = '#'  # note\n", view_lang("tools/a.py"));
    CHECK(py.no_comments == "x = '#'        \n");
    CHECK(py.code == "x = ' '        \n");
}

TEST_CASE("precheck braces: each close, parent and children") {
    //                  0123456789
    const Braces b(std::string("a{b{}c{}}{"));
    CHECK(b.close(1, 100) == std::optional<size_t>(8));
    CHECK(b.close(1, 8) == std::nullopt);  // closes at the limit
    CHECK(b.close(3, 100) == std::optional<size_t>(4));
    CHECK(b.close(9, 100) == std::nullopt);  // never closes
    CHECK(b.parent(3) == 1);
    CHECK(b.parent(1) == Braces::kTop);
    CHECK(b.children(1) == std::vector<size_t>{3, 6});
    CHECK(b.children(Braces::kTop) == std::vector<size_t>{1, 9});
}

TEST_CASE("precheck normaliser: names renamed by first use, keywords, members and literals kept") {
    const Normalised a = normalise("int a = b + 1;");
    CHECK(a.key == "int v0 = v1 + 1 ; ");
    CHECK(a.tokens == 7);
    const Normalised b = normalise("x.size() + y->size() + std::max(x, y)");
    CHECK(b.key == "v0 . size ( ) + v1 -> size ( ) + v2 ( v0 , v1 ) ");
    CHECK(b.tokens == 18);
    // The code view leaves a string as its quotes around spaces.
    const Normalised c = normalise("f(\"  \", ' ', 1'000)");
    CHECK(c.key == "v0 ( S , C , 1'000 ) ");
    CHECK(c.tokens == 8);
}

TEST_CASE("precheck definitions: free functions and named lambdas, not keywords or test macros") {
    const std::string text =
        "void TEST_CASE(int a) {\n}\n"
        "int main() {\n}\n"
        "void CHECK_EQ(int a) {\n}\n"
        "else g(int y) {\n}\n"
        "static int keep(int a) {\n    auto twice = [&](int b) { return b * 2; };\n}\n"
        "struct S {\n    int member(int a) {\n    }\n};\n";
    const std::vector<Definition> defs = definitions(make_view(text, codelex::Lang::Cpp), "tests/x.cpp");
    CHECK(names_of(defs) == std::vector<std::string>{"keep", "twice"});
    REQUIRE(defs.size() == 2);
    CHECK(defs[0].line == 9);
    CHECK(defs[0].last_line == 11);
    CHECK_FALSE(defs[0].lambda);
    CHECK(defs[1].lambda);
    CHECK(defs[1].line == 10);
}

TEST_CASE("precheck definitions: a namespace head is found only within the look-back") {
    const std::string body = summing("f", "a", "b", "c");
    // ("near" and "far" are Windows macros.)
    const std::string close_head = "namespace n\n// short\n{\n" + body + "}\n";
    const std::string distant_head = "namespace n\n" + comment_past_look_back() + "{\n" + body + "}\n";
    const std::vector<Definition> found = definitions(make_view(close_head, codelex::Lang::Cpp), "tests/x.cpp");
    CHECK(names_of(found) == std::vector<std::string>{"f"});
    CHECK(definitions(make_view(distant_head, codelex::Lang::Cpp), "tests/x.cpp").empty());
    // The summing body is over the floor, so it can match by body.
    REQUIRE(found.size() == 1);
    CHECK(found[0].tokens >= kBodyTokenFloor);
}

namespace {

// A file with one of each named place, a comment and blank lines between
// them, and an if block whose "}" sits alone at the start of a line inside
// Box::outside.
const char* const kPlacesText =
    "#include <vector>\n"
    "\n"
    "namespace {\n"
    "\n"
    "int free_fn(int a) {\n"
    "    auto twice = [](int b) {\n"
    "        return b * 2;\n"
    "    };\n"
    "    return twice(a) + 1;\n"
    "}\n"
    "\n"
    "// Between two places.\n"
    "struct Box {\n"
    "    static constexpr int kLimit = 4;\n"
    "    int inside(int a) const {\n"
    "        return a * kLimit;\n"
    "    }\n"
    "    int outside(int a);\n"
    "};\n"
    "\n"
    "int Box::outside(int a) {\n"
    "    if (a > 0) {\n"
    "        a = 1;\n"
    "}\n"
    "    return a - 1;\n"
    "}\n"
    "\n"
    "const int kTable[] = {\n"
    "    1, 2,\n"
    "    3,\n"
    "};\n"
    "\n"
    "constexpr double kScale =\n"
    "    2.0;\n"
    "\n"
    "}  // namespace\n"
    "\n"
    "TEST_CASE(\"boxes add up\") {\n"
    "    const auto check_one = [](int v) {\n"
    "        CHECK(free_fn(v) > 0);\n"
    "    };\n"
    "    check_one(1);\n"
    "}\n";

// The line (1-based) of kPlacesText whose text starts with `start`, so the
// checks below name a line by what it holds.
int places_line(const std::string& start) {
    const std::string text = kPlacesText;
    int n = 1;
    for (size_t at = 0; at < text.size(); ++n) {
        if (text.compare(at, start.size(), start) == 0) return n;
        const size_t nl = text.find('\n', at);
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    CHECK_MESSAGE(false, "no line of kPlacesText starts with " << start);
    return 0;
}

// The name of the place place_at reports for the line starting `start`, or
// "(none)".
std::string place_name(const std::vector<NamedPlace>& places, const std::string& start) {
    const NamedPlace* p = place_at(places, places_line(start));
    return p ? p->name : "(none)";
}

}  // namespace

TEST_CASE("precheck named places: a line is reported under the function, member, constant or test case holding it") {
    const std::vector<NamedPlace> places = named_places(make_view(kPlacesText, codelex::Lang::Cpp));
    // A free function, a member defined in its class and one defined outside
    // it, each member named Class::name.
    CHECK(place_name(places, "    return twice(a) + 1;") == "free_fn");
    CHECK(place_name(places, "        return a * kLimit;") == "Box::inside");
    CHECK(place_name(places, "    return a - 1;") == "Box::outside");
    // Named constants: a class member, a table's initialiser, and one whose
    // initialiser runs to a ";" on a later line.
    CHECK(place_name(places, "    static constexpr int kLimit") == "Box::kLimit");
    CHECK(place_name(places, "    3,") == "kTable");
    CHECK(place_name(places, "    2.0;") == "kScale");
    // A test case, named by its title, and told apart from a function by its
    // kind.
    const NamedPlace* test = place_at(places, places_line("    check_one(1);"));
    REQUIRE(test != nullptr);
    CHECK(test->name == "boxes add up");
    CHECK(test->kind == PlaceKind::TestCase);
    const NamedPlace* fn = place_at(places, places_line("    return twice(a) + 1;"));
    REQUIRE(fn != nullptr);
    CHECK(fn->kind == PlaceKind::Function);
    const NamedPlace* table = place_at(places, places_line("    3,"));
    REQUIRE(table != nullptr);
    CHECK(table->kind == PlaceKind::Constant);
}

TEST_CASE("precheck named places: a line in a named lambda is in the lambda, and still in the place around it by kind") {
    const std::vector<NamedPlace> places = named_places(make_view(kPlacesText, codelex::Lang::Cpp));
    const int in_twice = places_line("        return b * 2;");
    const NamedPlace* lambda = place_at(places, in_twice);
    REQUIRE(lambda != nullptr);
    CHECK(lambda->name == "twice");
    CHECK(lambda->kind == PlaceKind::Lambda);
    const NamedPlace* around = place_at(places, in_twice, PlaceKind::Function);
    REQUIRE(around != nullptr);
    CHECK(around->name == "free_fn");
    const int in_check_one = places_line("        CHECK(free_fn(v) > 0);");
    CHECK(place_name(places, "        CHECK(free_fn(v) > 0);") == "check_one");
    const NamedPlace* test = place_at(places, in_check_one, PlaceKind::TestCase);
    REQUIRE(test != nullptr);
    CHECK(test->name == "boxes add up");
}

TEST_CASE("precheck named places: a name is asked on its own, whatever smaller place also holds the line") {
    const std::vector<NamedPlace> places = named_places(make_view(kPlacesText, codelex::Lang::Cpp));
    const int in_twice = places_line("        return b * 2;");
    // The lambda is the innermost place here, and the function around it
    // still holds the line.
    const NamedPlace* around = place_named_at(places, "free_fn", in_twice);
    REQUIRE(around != nullptr);
    CHECK(around->kind == PlaceKind::Function);
    CHECK(place_named_at(places, "twice", in_twice) != nullptr);
    CHECK(place_named_at(places, "check_one", in_twice) == nullptr);
    CHECK(place_named_at(places, "no such place", in_twice) == nullptr);
}

TEST_CASE("precheck named places: a line between two named places is in none") {
    const std::vector<NamedPlace> places = named_places(make_view(kPlacesText, codelex::Lang::Cpp));
    CHECK(place_name(places, "// Between two places.") == "(none)");
    CHECK(place_at(places, places_line("// Between two places.") - 1) == nullptr);  // the blank line above it
    CHECK(place_name(places, "}  // namespace") == "(none)");
    // A member declared but not defined in its class is no place.
    CHECK(place_name(places, "    int outside(int a);") == "(none)");
}

TEST_CASE("precheck named places: a lone closing brace inside a function does not end it") {
    const std::vector<NamedPlace> places = named_places(make_view(kPlacesText, codelex::Lang::Cpp));
    // The if block's "}" is the line after "a = 1;", alone at the line start.
    const int lone_brace = places_line("        a = 1;") + 1;
    const NamedPlace* at_brace = place_at(places, lone_brace);
    REQUIRE(at_brace != nullptr);
    CHECK(at_brace->name == "Box::outside");
    // The function ends at its own "}", the line after its return.
    const NamedPlace* fn = place_at(places, places_line("    return a - 1;"));
    REQUIRE(fn != nullptr);
    CHECK(fn->name == "Box::outside");
    CHECK(fn->line == places_line("int Box::outside(int a) {"));
    CHECK(fn->last_line == places_line("    return a - 1;") + 1);
}

namespace {

// A file with one of each kind of declaration, a declaration repeated at its
// end, and a function body holding a local variable and a call.
const char* const kDeclText =
    "#define kLimitMacro 511\n"
    "#define kJoined(a) \\\n"
    "    ((a) + 1)\n"
    "namespace {\n"
    "int free_fn(int a);\n"
    "std::atomic<int> g_mode{0};\n"
    "}  // namespace\n"
    "struct Box {\n"
    "    int outside(int a) const;\n"
    "    int count = 0;\n"
    "    int a_field, b_field[4];\n"
    "private:\n"
    "    void hidden();\n"
    "};\n"
    "typedef struct\n"
    "{\n"
    "    int reserv, reserv_buf[511];\n"
    "} Plain;\n"
    "int free_fn(int a) {\n"
    "    int local = 2;\n"
    "    return free_fn(a - local);\n"
    "}\n"
    "int free_fn(int a);\n";

// The line (1-based) of kDeclText that starts with `start`, the `nth` such
// line counting from 1.
int decl_line(const std::string& start, int nth = 1) {
    const std::string text = kDeclText;
    int n = 1;
    for (size_t at = 0; at < text.size(); ++n) {
        if (text.compare(at, start.size(), start) == 0 && --nth == 0) return n;
        const size_t nl = text.find('\n', at);
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    CHECK_MESSAGE(false, "no such line of kDeclText starts with " << start);
    return 0;
}

// Does the first declaration of `name` span the line of kDeclText starting
// with `start` (its `nth` such line)?
bool declares(const std::vector<Declaration>& decls, const std::string& name, const std::string& start,
              int nth = 1) {
    return declaration_named_at(decls, name, decl_line(start, nth)) != nullptr;
}

}  // namespace

TEST_CASE("precheck declarations: a line is reported under each name it declares") {
    const std::vector<Declaration> decls = declarations(make_view(kDeclText, codelex::Lang::Cpp));
    // A #define, over the line a trailing backslash joins to it.
    CHECK(declares(decls, "kLimitMacro", "#define kLimitMacro"));
    CHECK(declares(decls, "kJoined", "    ((a) + 1)"));
    // A free function declared, not defined, and a variable with a braced
    // initialiser, inside a namespace (not part of the name).
    CHECK(declares(decls, "free_fn", "int free_fn(int a);"));
    CHECK(declares(decls, "g_mode", "std::atomic<int> g_mode{0};"));
    // Members, named Class::name: a function, a data member with a default,
    // each declarator of a two-name line, and a declaration after an access
    // label.
    CHECK(declares(decls, "Box::outside", "    int outside(int a) const;"));
    CHECK(declares(decls, "Box::count", "    int count = 0;"));
    CHECK(declares(decls, "Box::a_field", "    int a_field, b_field[4];"));
    CHECK(declares(decls, "Box::b_field", "    int a_field, b_field[4];"));
    CHECK(declares(decls, "Box::hidden", "    void hidden();"));
    // A field of an unnamed struct a typedef names.
    CHECK(declares(decls, "Plain::reserv_buf", "    int reserv, reserv_buf[511];"));
    // A name is asked on its own: the line declares no other name.
    CHECK_FALSE(declares(decls, "Box::count", "    int outside(int a) const;"));
}

TEST_CASE("precheck declarations: nothing inside a function body is a declaration, and only a name's first declaration counts") {
    const std::vector<Declaration> decls = declarations(make_view(kDeclText, codelex::Lang::Cpp));
    // A local variable and a call inside free_fn's body declare nothing.
    const int local = decl_line("    int local = 2;");
    const int call = decl_line("    return free_fn(a - local);");
    for (const Declaration& d : decls) {
        INFO(d.name << " at " << d.line << "-" << d.last_line);
        CHECK_FALSE((d.line <= local && local <= d.last_line));
        CHECK_FALSE((d.line <= call && call <= d.last_line));
    }
    // free_fn is declared again on the file's last line: that copy is not
    // the name's declaration.
    CHECK(declares(decls, "free_fn", "int free_fn(int a);", 1));
    CHECK_FALSE(declares(decls, "free_fn", "int free_fn(int a);", 2));
}

TEST_CASE("precheck declarations: named_places still finds no place on a declared line") {
    // declarations() sits beside named_places: the member declared but not
    // defined is a declaration, and still in no place.
    const View view = make_view(kDeclText, codelex::Lang::Cpp);
    const std::vector<NamedPlace> places = named_places(view);
    const int line = decl_line("    int outside(int a) const;");
    CHECK(place_at(places, line) == nullptr);
    CHECK(declaration_named_at(declarations(view), "Box::outside", line) != nullptr);
}

TEST_CASE("precheck named places: an operator overload is a place, named as written") {
    const std::string text =
        "struct Opts {\n"                                                 // 1
        "    int pro = 0;\n"                                              // 2
        "    friend bool operator==(const Opts& a, const Opts& b) {\n"    // 3
        "        return a.pro == b.pro;\n"                                // 4
        "    }\n"                                                         // 5
        "    int operator()(int x) const {\n"                             // 6
        "        return x + pro;\n"                                       // 7
        "    }\n"                                                         // 8
        "    explicit operator bool() const {\n"                          // 9
        "        return pro != 0;\n"                                      // 10
        "    }\n"                                                         // 11
        "    bool operator<(const Opts& o) const;\n"                      // 12
        "};\n";
    const View view = make_view(text, codelex::Lang::Cpp);
    const std::vector<NamedPlace> places = named_places(view);
    const NamedPlace* eq = place_named_at(places, "Opts::operator==", 4);
    REQUIRE(eq != nullptr);
    CHECK(eq->kind == PlaceKind::Function);
    CHECK(eq->line == 3);
    CHECK(eq->last_line == 5);
    CHECK(place_named_at(places, "Opts::operator()", 7) != nullptr);
    CHECK(place_named_at(places, "Opts::operator bool", 10) != nullptr);
    // Declared, not defined: a declaration under the same kind of name.
    CHECK(declaration_named_at(declarations(view), "Opts::operator<", 12) != nullptr);
}

TEST_CASE("precheck declarations: a friend function declaration declares that function, a friend struct does not") {
    const std::string text =
        "namespace app {\n"                                       // 1
        "struct Pal;\n"                                           // 2
        "int qualified_fn(const Pal& p);\n"                       // 3
        "}\n"                                                     // 4
        "struct Pal {\n"                                          // 5
        "    int value = 0;\n"                                    // 6
        "    friend int app::qualified_fn(const Pal& p);\n"       // 7
        "    friend int plain_fn(const Pal& p);\n"                // 8
        "    friend Pal\n"                                        // 9
        "    split_fn(int v);\n"                                  // 10
        "    friend struct Helper;\n"                             // 11
        "    friend bool operator==(const Pal& a, const Pal& b);\n"  // 12
        "};\n";                                                   // 13
    const std::vector<Declaration> decls = declarations(make_view(text, codelex::Lang::Cpp));
    INFO([&] {
        std::string all;
        for (const Declaration& d : decls) all += d.name + " " + std::to_string(d.line) + "-" +
                                                  std::to_string(d.last_line) + "\n";
        return all;
    }());
    auto named = [&](const std::string& name) -> const Declaration* {
        for (const Declaration& d : decls)
            if (d.name == name) return &d;
        return nullptr;
    };
    // A qualified name keeps its written qualifier after the class's scope;
    // the free declaration on line 3 is a different name and does not hold
    // line 7.
    const Declaration* qualified = named("Pal::app::qualified_fn");
    REQUIRE(qualified != nullptr);
    CHECK(qualified->line == 7);
    CHECK(qualified->last_line == 7);
    CHECK(declaration_named_at(decls, "qualified_fn", 7) == nullptr);
    // A plain name, after the class's scope.
    const Declaration* plain = named("Pal::plain_fn");
    REQUIRE(plain != nullptr);
    CHECK(plain->line == 8);
    CHECK(plain->last_line == 8);
    // A declaration split across two lines spans both.
    const Declaration* split = named("Pal::split_fn");
    REQUIRE(split != nullptr);
    CHECK(split->line == 9);
    CHECK(split->last_line == 10);
    CHECK(declaration_named_at(decls, "Pal::split_fn", 10) != nullptr);
    // A friend operator is a friend function too, named as written.
    const Declaration* eq = named("Pal::operator==");
    REQUIRE(eq != nullptr);
    CHECK(eq->line == 12);
    CHECK(eq->last_line == 12);
    // A friend struct names a type and declares nothing.
    for (const Declaration& d : decls) CHECK_FALSE((d.line <= 11 && 11 <= d.last_line));
}

TEST_CASE("precheck named places: a braced line after a namespace's close leaves the namespace's places") {
    const std::string text =
        "namespace made_up {\n"                       // 1
        "int compute(int x) {\n"                      // 2
        "    return x + 1;\n"                         // 3
        "}\n"                                         // 4
        "}\n"                                         // 5
        "{\"color\", true}, {\"size\", true},\n"      // 6
        "static const char* kWord = \"color\";\n";    // 7
    const std::vector<NamedPlace> places = named_places(make_view(text, codelex::Lang::Cpp));
    const NamedPlace* fn = place_named_at(places, "compute", 3);
    REQUIRE(fn != nullptr);
    CHECK(fn->line == 2);
    CHECK(fn->last_line == 4);
    // The constant's head starts after the namespace, never inside it.
    const NamedPlace* word = place_named_at(places, "kWord", 7);
    REQUIRE(word != nullptr);
    CHECK(word->line == 6);
}

TEST_CASE("precheck named places: definitions() still lists only free functions and named lambdas") {
    // named_places finds members, constants and test cases too; definitions()
    // reads none of them.
    const std::vector<Definition> defs = definitions(make_view(kPlacesText, codelex::Lang::Cpp), "tests/x.cpp");
    CHECK(names_of(defs) == std::vector<std::string>{"free_fn", "twice", "check_one"});
}

TEST_CASE("precheck check 1: a helper copied under new names prints C, the near misses do not") {
    Check1Fixture fx;
    const std::vector<std::string> lines = exe_item_lines(fx.dir, "2,3,4,5");
    INFO([&] {
        std::string all;
        for (const std::string& l : lines) all += l + "\n";
        return all;
    }());
    const std::vector<WhatWhy> copied = items_at(lines, "C", "tests/helpers_b.cpp", 5);
    const std::vector<WhatWhy> same_name = items_at(lines, "C", "tests/short_c.cpp", 1);
    const std::vector<WhatWhy> varlen = items_at(lines, "C", "tests/varlen.cpp", 2);
    REQUIRE(copied.size() == 1);
    REQUIRE(same_name.size() == 1);
    REQUIRE(varlen.size() == 1);
    // The renamed copy names itself, and the helper it copies with its place.
    CHECK(copied[0].what.find("add_up") != std::string::npos);
    CHECK(copied[0].what.find("sum_values") != std::string::npos);
    CHECK(copied[0].what.find("tests/helpers_a.cpp:6") != std::string::npos);
    // The same name with another body names the first definition's place.
    CHECK(same_name[0].what.find("tiny_a") != std::string::npos);
    CHECK(same_name[0].what.find("tests/short_a.cpp:1") != std::string::npos);
    // Both helper items give check 1's helper reason; no fixture line is a
    // known copy, so no note follows it.
    CHECK(copied[0].why == kHelperWhy);
    CHECK(same_name[0].why == kHelperWhy);
    // The hand-typed delta gives the varlen spelling's description and
    // reason, quotes its line, read from the fixture file, and names the
    // header that owns it.
    CHECK(varlen[0].why == kVarlenWhy);
    CHECK(varlen[0].what.rfind(std::string(kVarlenWhat) + ": ", 0) == 0);
    const View varlen_file = make_view(hydra::read_file_text(fx.dir + "/tests/varlen.cpp"), codelex::Lang::Cpp);
    const std::string varlen_line = varlen_file.line(varlen_file.raw, 2);
    const std::string quoted =
        varlen_line.substr((std::min)(varlen_line.find_first_not_of(' '), varlen_line.size()));
    REQUIRE_FALSE(quoted.empty());
    CHECK(varlen[0].what.find(quoted) != std::string::npos);
    CHECK(varlen[0].why.find(kVarlenOwner) != std::string::npos);
    CHECK(count_matching(lines, "total_of|far_sum|first_copy|second_copy|tiny_b|TEST_CASE|midi_util\\.h:") == 0);
    CHECK(count_matching(lines, "^C tests/helpers_a\\.cpp:") == 0);
    CHECK(lines.size() == 3);
}
