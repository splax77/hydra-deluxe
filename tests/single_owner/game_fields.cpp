// The never-set test. A field of the game rules table that no screen reads,
// or a search switch that only a test ever sets, is a difference between the
// two games that the code Hydra runs never makes. The all-0 switch was one:
// its only writers were tests. A row in tests/single_owner/rules/ reads one
// line, and this question needs a struct's whole field list, so it is its own
// case, the way special.cpp is.
//
// It reads source text and runs no engine. Only a file under src/ counts as
// the code Hydra runs; files under tests/ and tools/ never do. So it cannot
// see a field read only in a function nothing calls, or a switch set only on
// a branch the app never takes.
//
// The walk and the repo root come from tests/source_tree.h. A struct's fields
// come from the precheck's record-field reader (tools/precheck/records.h),
// and the split of a file into code and comments from its views
// (tools/precheck/views.h).
#include "doctest.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../source_tree.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "listed.h"
#include "precheck/braces.h"
#include "precheck/records.h"
#include "precheck/views.h"

namespace fs = std::filesystem;

namespace {

// One source file the checks read: its repo-relative path (forward slashes)
// and its text.
struct SourceText {
    std::string rel;
    std::string text;
};

// One data member of a struct, and the line (1-based) it is declared on.
struct Field {
    std::string name;
    int line = 0;
};

// Whether a file is part of the code Hydra runs: the app, the batch tool and
// the Path Builder all live under src/.
bool runs_in_hydra(const std::string& rel) { return hydra::starts_with(rel, "src/"); }

// The data members of `struct name` in `text`, in declaration order. Empty
// when the text defines no such struct.
std::vector<Field> struct_fields(const std::string& text, const std::string& name) {
    const precheck::View v = precheck::make_view(text, codelex::Lang::Cpp);
    const precheck::Braces braces(v.code);
    for (const precheck::TypeDefinition& d : precheck::type_definitions(v.code)) {
        if (d.kind != "struct" || d.name != name) continue;
        const std::optional<size_t> close = braces.close(d.open, v.code.size());
        if (!close) return {};
        std::vector<Field> out;
        for (const precheck::RecordField& f : precheck::record_fields(v.code, braces, d.open, *close))
            out.push_back({f.name, v.line_of(f.at)});
        return out;
    }
    return {};
}

// The members a set of files names after "." or "->", split into those the
// code assigns with a plain "=" and those it uses any other way.
struct MemberUses {
    std::set<std::string> read;
    std::set<std::string> assigned;
};

void add_member_uses(const std::string& text, MemberUses& uses) {
    const std::string code = precheck::make_view(text, codelex::Lang::Cpp).code;
    static const std::regex access(R"((?:\.|->)\s*([A-Za-z_]\w*))");
    for (std::sregex_iterator it(code.begin(), code.end(), access), end; it != end; ++it) {
        size_t after = static_cast<size_t>(it->position(0) + it->length(0));
        while (after < code.size() && hydra::is_ascii_space(code[after])) ++after;
        const bool assigns =
            after < code.size() && code[after] == '=' && (after + 1 >= code.size() || code[after + 1] != '=');
        (assigns ? uses.assigned : uses.read).insert((*it)[1].str());
    }
}

// The member uses in the files under src/, leaving out the files in `skip`.
MemberUses hydra_member_uses(const std::vector<SourceText>& files, const std::set<std::string>& skip) {
    MemberUses uses;
    for (const SourceText& f : files)
        if (runs_in_hydra(f.rel) && skip.count(f.rel) == 0) add_member_uses(f.text, uses);
    return uses;
}

// Check 1: each field is read in at least one file under src/ other than the
// files in `own_files` (the struct's own header and tables).
std::vector<std::string> unread_fields(const std::string& type, const std::vector<Field>& fields,
                                       const std::vector<SourceText>& files,
                                       const std::set<std::string>& own_files) {
    const MemberUses uses = hydra_member_uses(files, own_files);
    std::vector<std::string> problems;
    for (const Field& f : fields)
        if (uses.read.count(f.name) == 0)
            problems.push_back(type + "::" + f.name + " (declared on line " + std::to_string(f.line) +
                               ") is read by no file under src/ outside its own files");
    return problems;
}

// Check 3: each field is assigned in at least one file under src/. A default
// in the declaration is not an assignment.
std::vector<std::string> unset_fields(const std::string& type, const std::vector<Field>& fields,
                                      const std::vector<SourceText>& files) {
    const MemberUses uses = hydra_member_uses(files, {});
    std::vector<std::string> problems;
    for (const Field& f : fields)
        if (uses.assigned.count(f.name) == 0)
            problems.push_back(type + "::" + f.name + " (declared on line " + std::to_string(f.line) +
                               ") is assigned by no file under src/: a switch the code Hydra runs never sets");
    return problems;
}

// How many values the braced list that opens at `open` gives at its top
// level. A comma inside a call, a nested list or a string does not split a
// value (strings are blanked in `code`), and a trailing comma adds none.
size_t top_level_values(const std::string& code, size_t open, size_t close) {
    size_t count = 0;
    bool any = false;
    int depth = 0;
    for (size_t i = open + 1; i < close; ++i) {
        const char c = code[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        if (c == ')' || c == ']' || c == '}') --depth;
        if (c == ',' && depth == 0) {
            if (any) ++count;
            any = false;
        } else if (!hydra::is_ascii_space(c)) {
            any = true;
        }
    }
    return count + (any ? 1 : 0);
}

// Check 2: every table `header` declares as `extern const <type> name;` is
// defined in `source` as `<type> name{...}` with one value per field. The
// tables are positional, so a value too few or too many is a field the table
// does not set.
std::vector<std::string> short_tables(const std::string& type, size_t field_count, const std::string& header,
                                      const std::string& source) {
    std::vector<std::string> problems;
    const std::string header_code = precheck::make_view(header, codelex::Lang::Cpp).code;
    const std::regex declared("extern\\s+const\\s+" + type + "\\s+([A-Za-z_]\\w*)\\s*;");
    std::vector<std::string> names;
    for (std::sregex_iterator it(header_code.begin(), header_code.end(), declared), end; it != end; ++it)
        names.push_back((*it)[1].str());
    if (names.empty()) problems.push_back("the header declares no " + type + " table");

    const std::string code = precheck::make_view(source, codelex::Lang::Cpp).code;
    const precheck::Braces braces(code);
    for (const std::string& name : names) {
        std::smatch m;
        if (!std::regex_search(code, m, std::regex("\\b" + type + "\\s+" + name + "\\s*\\{"))) {
            problems.push_back(name + " has no definition");
            continue;
        }
        const size_t open = static_cast<size_t>(m.position(0) + m.length(0)) - 1;
        const std::optional<size_t> close = braces.close(open, code.size());
        if (!close) {
            problems.push_back(name + "'s list never closes");
            continue;
        }
        const size_t values = top_level_values(code, open, *close);
        if (values != field_count)
            problems.push_back(name + " gives " + std::to_string(values) + " values for " +
                               std::to_string(field_count) + " fields of " + type);
    }
    return problems;
}

// Check 4: each field has a comment directly above it, and one line of that
// comment holds "Rests on:", which names the decision the field rests on.
std::vector<std::string> unsourced_fields(const std::string& type, const std::vector<Field>& fields,
                                          const std::string& header) {
    const precheck::View v = precheck::make_view(header, codelex::Lang::Cpp);
    std::vector<std::string> problems;
    for (const Field& f : fields) {
        bool rests_on = false;
        for (int n = f.line - 1; n >= 1 && !rests_on; --n) {
            const std::string line = v.line(v.raw, n);
            const std::string_view trimmed = hydra::trim_view(line);
            if (!single_owner::is_line_comment(trimmed)) break;
            rests_on = trimmed.find("Rests on:") != std::string_view::npos;
        }
        if (!rests_on)
            problems.push_back(type + "::" + f.name + " (declared on line " + std::to_string(f.line) +
                               ") has no \"Rests on:\" line in the comment directly above it");
    }
    return problems;
}

void fail_each(const std::vector<std::string>& problems) {
    for (const std::string& p : problems) FAIL_CHECK(p);
}

const std::string& walked_file_text(const std::vector<SourceText>& files, const std::string& rel) {
    for (const SourceText& f : files)
        if (f.rel == rel) return f.text;
    FAIL("the source walk did not find " << rel);
    static const std::string none;
    return none;
}

// Whether exactly one problem was found and it names `name`.
bool one_problem_naming(const std::vector<std::string>& problems, const std::string& name) {
    return problems.size() == 1 && problems[0].find(name) != std::string::npos;
}

}  // namespace

TEST_CASE("single-owner: every game rules field is read, and every search switch is set, by the code Hydra runs") {
    std::vector<SourceText> files;
    sourcetree::for_each_source_file([&](const fs::path& path, const std::string& rel) {
        if (single_owner::is_cpp_source(path)) files.push_back({rel, hydra::read_file_text(path.u8string())});
    });

    const std::string rules_h = "src/core/game_rules.h";
    const std::string rules_cpp = "src/core/game_rules.cpp";
    const std::string& rules_header = walked_file_text(files, rules_h);
    const std::vector<Field> rules = struct_fields(rules_header, "GameRules");
    REQUIRE_MESSAGE(!rules.empty(), "no field of struct GameRules was read from " << rules_h);
    const std::vector<Field> search = struct_fields(walked_file_text(files, "src/search/pather.h"), "SearchSettings");
    REQUIRE_MESSAGE(!search.empty(), "no field of struct SearchSettings was read from src/search/pather.h");

    fail_each(unread_fields("GameRules", rules, files, {rules_h, rules_cpp}));
    fail_each(short_tables("GameRules", rules.size(), rules_header, walked_file_text(files, rules_cpp)));
    fail_each(unset_fields("SearchSettings", search, files));
    fail_each(unsourced_fields("GameRules", rules, rules_header));
}

TEST_CASE("single-owner: the never-set checks fail on made-up sources") {
    const std::string switches =
        "struct Switches {\n"
        "    bool kept = true;\n"
        "    bool never_set = true;\n"
        "};\n";
    REQUIRE(struct_fields(switches, "Switches").size() == 2);

    // A switch declared and read but never assigned, as the all-0 switch was.
    // A comparison and a comment are not assignments.
    std::vector<SourceText> files = {
        {"src/search/switches.h", switches},
        {"src/app/config.cpp", "void fill(Switches& s) {\n    s.kept = false;\n    // s.never_set = false;\n}\n"},
        {"src/search/run.cpp", "bool run(const Switches& s) { return s.never_set == s.kept; }\n"},
    };
    const std::vector<Field> fields = struct_fields(switches, "Switches");
    CHECK(one_problem_naming(unset_fields("Switches", fields, files), "never_set"));

    // A switch assigned only in a file under tests/ or tools/ fails the same way.
    files.push_back({"tests/test_run.cpp", "void t(Switches& s) { s.never_set = false; }\n"});
    files.push_back({"tools/probe/probe.cpp", "void p(Switches* s) { s->never_set = false; }\n"});
    CHECK(one_problem_naming(unset_fields("Switches", fields, files), "never_set"));

    // Once a file under src/ assigns it, nothing is left.
    files.push_back({"src/app/stagetour_song.cpp", "void st(Switches* s) { s->never_set = false; }\n"});
    CHECK(unset_fields("Switches", fields, files).empty());

    // A switch whose default is a call is a field like any other, as
    // SearchSettings::rules is, so one that only a test assigns fails by name.
    // A method's default argument is not a switch.
    const std::string called =
        "struct Called {\n"
        "    bool kept = true;\n"
        "    core::Rules rules = core::default_rules();\n"
        "    void reset(int to = 0);\n"
        "};\n";
    const std::vector<Field> called_fields = struct_fields(called, "Called");
    REQUIRE(called_fields.size() == 2);
    const std::vector<SourceText> called_files = {
        {"src/search/called.h", called},
        {"src/app/config.cpp", "void fill(Called& c) {\n    c.kept = false;\n    c.reset(1);\n}\n"},
        {"src/search/run.cpp", "bool run(const Called& c) { return c.rules.on; }\n"},
        {"tests/test_called.cpp", "void t(Called& c) { c.rules = {}; }\n"},
    };
    CHECK(one_problem_naming(unset_fields("Called", called_fields, called_files), "Called::rules "));

    const std::string table =
        "struct Table {\n"
        "    // Rests on: a.\n"
        "    int a;\n"
        "    // What b is, and\n"
        "    // Rests on: b.\n"
        "    const char* b;\n"
        "    // Rests on: c.\n"
        "    int c;\n"
        "};\n"
        "extern const Table kOne;\n"
        "extern const Table kTwo;\n";
    const std::vector<Field> table_fields = struct_fields(table, "Table");
    REQUIRE(table_fields.size() == 3);
    CHECK(unsourced_fields("Table", table_fields, table).empty());

    // A table with one value too few. A comma in a comment, a string or a
    // call does not split a value, and a trailing comma adds none.
    const std::string tables =
        "const Table kOne{\n"
        "    1,  // a, with a comma\n"
        "    \"x, y\",\n"
        "    f(2, 3),\n"
        "};\n"
        "const Table kTwo{\n"
        "    1,\n"
        "    \"z\",\n"
        "};\n";
    CHECK(one_problem_naming(short_tables("Table", table_fields.size(), table, tables), "kTwo"));

    // A field read only in its own files is read by nothing.
    const std::vector<SourceText> readers = {
        {"src/core/table.cpp", "int own(const Table& t) { return t.b != nullptr; }\n"},
        {"src/ui/panel.cpp", "int show(const Table* t) { return t->a + t->c; }\n"},
        {"tests/test_table.cpp", "int t(const Table& t) { return t.b != nullptr; }\n"},
    };
    CHECK(one_problem_naming(unread_fields("Table", table_fields, readers, {"src/core/table.cpp"}), "Table::b "));

    // A field whose comment has no "Rests on:" line, and one with no comment
    // directly above it.
    const std::string unsourced =
        "struct Table {\n"
        "    // Rests on: a.\n"
        "    int a;\n"
        "    // Only says what b is.\n"
        "    int b;\n"
        "    int c;\n"
        "};\n";
    const std::vector<std::string> problems =
        unsourced_fields("Table", struct_fields(unsourced, "Table"), unsourced);
    REQUIRE(problems.size() == 2);
    CHECK(problems[0].find("Table::b ") != std::string::npos);
    CHECK(problems[1].find("Table::c ") != std::string::npos);
}
