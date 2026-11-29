// hydra_precheck --find-seams' tables, made from the blind copy of the base
// the script-first recheck read. The kept tables were written by an older
// Python reader that misread some C++, and they stay as the audit wrote them.
// So seams.tsv and file_kinds.tsv must come back as the kept ones save the
// differences that reader's misreads make, each one checked by a rule on the
// copy (the cases below say which). coverage.tsv must come back line for
// line. A file kind the seam finder does not read (seam_finder_reads) comes
// back as a skipped row with the same file count.
#include "doctest.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <optional>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "blind_test_util.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "precheck/blind_find.h"
#include "precheck/blind_grade.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_seams.h"
#include "precheck/git_text.h"
#include "precheck/views.h"

using namespace precheck;
using blind_test::base_copy;
using blind_test::kept;
using blind_test::repo_file;

namespace {

// This checkout's forms file, and the tables of the base copy found with it,
// each made once.
struct BaseSeams {
    std::vector<SeamForm> forms = parse_seam_forms(repo_file(kSeamFormsFile));
    FoundSeams found = find_copy_seams(base_copy().dest, forms);
};
const BaseSeams& base_seams() {
    static const BaseSeams b;
    return b;
}
const FoundSeams& found() { return base_seams().found; }

// The old reader's misreads, each a unit one table lists and the other does
// not.
enum Misread {
    kExternHead,      // an extern "C" function: only the C++ lists it
    kHiddenByQuote,   // a unit a misread quote hides: only the C++ lists it
    kBracedDefault,   // a declaration whose "{" is in its parentheses: only the kept table lists it
    kNamedInLiteral,  // a unit named from inside a string literal: only the kept table lists it
    kMisreadCount
};

// The raw text of unit `u` of `v`, its whole lines, and where it starts.
size_t unit_begin(const View& v, const Unit& u) { return v.line_starts[static_cast<size_t>(u.start) - 1]; }
std::string unit_raw(const View& v, const Unit& u) {
    const size_t a = unit_begin(v, u);
    const size_t b =
        static_cast<size_t>(u.end) < v.line_starts.size() ? v.line_starts[static_cast<size_t>(u.end)] : v.raw.size();
    return v.raw.substr(a, b - a);
}

// The first character literal of `v` whose opening quote has a letter or
// digit on both sides, such as L'a': the old reader took that quote for a
// digit separator, so it read the literal's closing quote as an opening one
// and lost the rest of the file. The quote is code, and what follows it is
// the literal's blanked inside (views.h).
std::optional<size_t> misread_quote(const View& v) {
    const auto alnum = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
    for (size_t i = 1; i + 1 < v.raw.size(); ++i)
        if (v.code[i] == '\'' && alnum(v.raw[i - 1]) && alnum(v.raw[i + 1]) && v.code[i - 1] == v.raw[i - 1] &&
            v.code[i + 1] != v.raw[i + 1])
            return i;
    return std::nullopt;
}

// Whether the old reader named unit `u` from inside a string literal. It
// named a unit by the first word a "(" follows in its raw text up to the
// first "{", then up to the first ";", so a literal there could name it; it
// listed a named unit whose raw text holds a "{". Inside a literal is where
// the code view blanks a character the comment-free view keeps.
bool named_in_literal(const View& v, const Unit& u) {
    static const std::regex call_head(R"(([A-Za-z_]\w*)\s*\()");
    const std::string raw = unit_raw(v, u);
    if (raw.find('{') == std::string::npos) return false;
    std::string head = raw.substr(0, raw.find('{'));
    head = head.substr(0, head.find(';'));
    std::smatch m;
    if (!std::regex_search(head, m, call_head)) return false;
    const size_t at = unit_begin(v, u) + static_cast<size_t>(m.position(1));
    return v.code[at] != v.raw[at] && v.no_comments[at] == v.raw[at];
}

// One file the seam finder reads, graded alone with the whole file as the
// slice, as find_copy_seams grades it.
struct FileTally {
    std::string path;  // repo path
    long long listed = 0;  // the tests own_seams lists
    long long kept = 0;    // the tests the kept table lists, by the misread rules
    // The first line of the first unit a misread quote hides, when one does.
    std::optional<int> hidden_from;
};

struct Tallies {
    std::vector<FileTally> files;
    std::array<int, kMisreadCount> per_misread{};
};

const Tallies& tallies() {
    static const Tallies all = [] {
        Tallies t;
        KindsCopy copy(base_copy().dest);
        for (const char* folder : {"tests", "tools"})
            for (const std::string& path : copy_files_under(base_copy().dest, folder)) {
                if (!seam_finder_reads(path)) continue;
                const KindsFile* f = copy.file(path);
                REQUIRE(f != nullptr);
                const View& v = f->view;
                const GradeResult result = own_seams(
                    base_copy().dest, {SliceRange{"code/" + path, 1, std::max(1, v.line_count())}}, base_seams().forms);
                const std::optional<size_t> quote = misread_quote(v);
                FileTally ft;
                ft.path = path;
                for (const GradedTest& g : result.tests) {
                    const auto u = std::find_if(f->units.begin(), f->units.end(),
                                                [&](const Unit& x) { return x.start == g.test.first_line; });
                    INFO("unit: " << path << ":" << g.test.first_line);
                    REQUIRE(u != f->units.end());
                    // Units are matched to own_seams' tests by start line, so no
                    // two units may start on one line.
                    CHECK(std::count_if(f->units.begin(), f->units.end(),
                                        [&](const Unit& x) { return x.start == g.test.first_line; }) == 1);
                    static const std::regex extern_c(R"re(^\s*extern\s+"C")re");
                    const bool hidden = quote && u->end >= v.line_of(*quote);
                    if (g.listed) {
                        ++ft.listed;
                        if (std::regex_search(unit_raw(v, *u), extern_c)) {
                            ++t.per_misread[kExternHead];
                        } else if (hidden) {
                            ++t.per_misread[kHiddenByQuote];
                            if (!ft.hidden_from) ft.hidden_from = u->start;
                        } else {
                            ++ft.kept;
                        }
                        continue;
                    }
                    // A named unit with no block of its own whose code holds
                    // a "{": top_units reads that "{" as inside its
                    // parentheses, a default argument's. A misread quote
                    // hid it from the old reader too.
                    if (hidden) continue;
                    if (!u->name.empty() && !u->body && u->code.find('{') != std::string::npos) {
                        ++t.per_misread[kBracedDefault];
                        ++ft.kept;
                    } else if (named_in_literal(v, *u)) {
                        ++t.per_misread[kNamedInLiteral];
                        ++ft.kept;
                    }
                }
                t.files.push_back(std::move(ft));
            }
        return t;
    }();
    return all;
}

}  // namespace

TEST_CASE("blind find: the copy at the base gives back the kept seams.tsv, save the names the old reader cut short") {
    // The old reader took a test case whose name is several adjacent string
    // literals by its first literal alone. A row may differ from the kept one
    // only that way: its test is a test case starting on that line, its name
    // starts with the kept name and is longer, the kept name is that test
    // case's first literal, a second literal follows it, and every other cell
    // is the kept one.
    //
    // Rows are compared one test at a time: a test is a run of rows with the
    // same test, test_file, test_line and test_case cells. The tests must come
    // in the same order with the same cells, and each test's rows must be the
    // same rows, the same number of times, in any order.
    const Table got = parse_table(table_text(found().seams));
    const Table want = parse_table(kept("seams.tsv"));
    REQUIRE(got.columns == want.columns);
    CHECK(got.rows.size() == want.rows.size());
    const size_t c_test = *got.column("test"), c_file = *got.column("test_file"), c_line = *got.column("test_line"),
                 c_case = *got.column("test_case");
    using Row = std::vector<std::string>;
    // Each test's rows, as [first, past-the-end) row indexes.
    const auto tests_of = [&](const Table& t) {
        std::vector<std::pair<size_t, size_t>> runs;
        for (size_t r = 0; r < t.rows.size(); ++r) {
            const bool same = !runs.empty() && t.cell(r, c_test) == t.cell(r - 1, c_test) &&
                              t.cell(r, c_file) == t.cell(r - 1, c_file) &&
                              t.cell(r, c_line) == t.cell(r - 1, c_line) &&
                              t.cell(r, c_case) == t.cell(r - 1, c_case);
            if (same)
                runs.back().second = r + 1;
            else
                runs.push_back({r, r + 1});
        }
        return runs;
    };
    const auto joined = [](const Row& row) {
        std::string s;
        for (size_t c = 0; c < row.size(); ++c) s += (c ? "\t" : "") + row[c];
        return s;
    };
    const std::vector<std::pair<size_t, size_t>> got_tests = tests_of(got), want_tests = tests_of(want);
    CHECK(got_tests.size() == want_tests.size());
    KindsCopy copy(base_copy().dest);
    static const std::regex joined_name(R"re(TEST_CASE\w*\s*\(\s*"((?:[^"\\]|\\.)*)"\s*")re");
    int cut_short = 0;
    for (size_t k = 0; k < std::min(got_tests.size(), want_tests.size()); ++k) {
        const size_t gi = got_tests[k].first, wi = want_tests[k].first;
        INFO("kept seams.tsv line " << wi + 2 << ", test " << want.cell(wi, c_test));
        for (const size_t c : {c_file, c_line, c_case}) {
            INFO("column: " << got.columns[c]);
            CHECK(got.cell(gi, c) == want.cell(wi, c));
        }
        const std::string& name = got.cell(gi, c_test);
        const std::string& cut = want.cell(wi, c_test);
        if (name != cut) {
            CHECK(got.cell(gi, c_case) == std::string(kTestCaseWord));
            CHECK(cut.size() < name.size());
            CHECK(hydra::starts_with(name, cut));
            const KindsFile* f = copy.file(got.cell(gi, c_file));
            REQUIRE(f != nullptr);
            const int line = std::stoi(got.cell(gi, c_line));
            const auto u =
                std::find_if(f->units.begin(), f->units.end(), [&](const Unit& x) { return x.start == line; });
            REQUIRE(u != f->units.end());
            CHECK(u->test_case);
            CHECK(u->name == name);
            const std::string raw = unit_raw(f->view, *u);
            std::smatch m;
            REQUIRE(std::regex_search(raw, m, joined_name));
            CHECK(m[1].str() == cut);
            ++cut_short;
        }
        // The old reader's order within a test came from a set's iteration order.
        const auto rows_of = [&](const Table& t, std::pair<size_t, size_t> run) {
            std::vector<Row> rows(t.rows.begin() + static_cast<std::ptrdiff_t>(run.first),
                                  t.rows.begin() + static_cast<std::ptrdiff_t>(run.second));
            for (Row& row : rows) {
                // A short row's missing cells read as empty, as Table::cell
                // reads them. The test cell was checked above, so both sides
                // carry the kept name.
                if (row.size() < t.columns.size()) row.resize(t.columns.size());
                row[c_test] = cut;
            }
            std::sort(rows.begin(), rows.end());
            return rows;
        };
        const std::vector<Row> got_rows = rows_of(got, got_tests[k]), want_rows = rows_of(want, want_tests[k]);
        if (got_rows == want_rows) continue;
        std::vector<Row> only_got, only_want;
        std::set_difference(got_rows.begin(), got_rows.end(), want_rows.begin(), want_rows.end(),
                            std::back_inserter(only_got));
        std::set_difference(want_rows.begin(), want_rows.end(), got_rows.begin(), got_rows.end(),
                            std::back_inserter(only_want));
        for (const Row& row : only_want) FAIL_CHECK("a kept row the C++ did not write: " << joined(row));
        for (const Row& row : only_got) FAIL_CHECK("a row the C++ wrote that the kept table lacks: " << joined(row));
    }
    CHECK(cut_short > 0);
}

TEST_CASE("blind find: the copy at the base gives back the kept coverage.tsv") {
    const std::vector<std::string> got = split_lines(table_text(found().coverage));
    const std::vector<std::string> want = split_lines(kept("coverage.tsv"));
    CHECK(got.size() == want.size());
    for (size_t i = 0; i < std::min(got.size(), want.size()); ++i) {
        if (got[i] == want[i]) continue;
        INFO("line " << i + 1);
        CHECK(got[i] == want[i]);
        break;
    }
}

TEST_CASE("blind find: file_kinds.tsv is the kept one, save the tests the old reader misread, and an unread kind is skipped") {
    // A read kind's tests and no_test cells may differ from the kept ones
    // only by the units the old reader misread (Misread), file by file; every
    // other cell is the kept one. A file's units are own_seams' (blind_grade.h)
    // and top_units', the readers find_copy_seams uses:
    //   an extern "C" function head the C++ lists; the old reader took its
    //   "{" for a namespace's, so the kept table lists none;
    //   a listed unit that holds or follows a misread quote (misread_quote)
    //   the C++ lists; the kept table lists no test of that file from there on;
    //   a named unit with no block whose code holds a "{" the kept table
    //   lists, as a test with a body; the C++ reads that "{" as inside its
    //   parentheses and lists it not;
    //   an unlisted unit the old reader named from inside a string literal
    //   (named_in_literal) the kept table lists.
    const Tallies& t = tallies();
    for (int r = 0; r < kMisreadCount; ++r) {
        INFO("misread " << r);
        CHECK(t.per_misread[static_cast<size_t>(r)] > 0);
    }
    const Table want = parse_table(kept("file_kinds.tsv"));
    const Table got = parse_table(table_text(found().file_kinds));
    REQUIRE(got.columns == want.columns);
    REQUIRE(got.rows.size() == want.rows.size());
    const size_t c_kind = *want.column("file_kind");
    const size_t c_state = *want.column("state");
    const size_t c_files = *want.column("files");
    const size_t c_no_test = *want.column("no_test");
    const size_t c_tests = *want.column("tests");
    std::vector<int> placed(t.files.size(), 0);  // how many kind rows each read file falls in
    for (size_t r = 0; r < want.rows.size(); ++r) {
        const std::string& kind = want.cell(r, c_kind);
        INFO("file kind: " << kind);
        CHECK(got.cell(r, c_kind) == kind);
        // A kind is "<folder> <suffix>"; the seam finder judges a file by its
        // suffix, so any name with that suffix stands for the kind's files.
        const std::string folder = kind.substr(0, kind.rfind(' '));
        const std::string suffix = kind.substr(kind.rfind(' ') + 1);
        if (!seam_finder_reads("file" + suffix)) {
            CHECK(got.cell(r, c_state) == kSkippedState);
            CHECK(got.cell(r, c_files) == want.cell(r, c_files));
            for (const char* empty : {"no_test", "tests", "hits"}) {
                INFO("column: " << empty);
                CHECK(got.cell(r, *got.column(empty)).empty());
            }
            continue;
        }
        // The kind's files: those of its folder whose extension, in lower
        // case, is its suffix.
        long long files = 0, listed = 0, kept_tests = 0, listed_none = 0, kept_none = 0;
        for (size_t i = 0; i < t.files.size(); ++i) {
            const FileTally& ft = t.files[i];
            if (hydra::parent_folder(ft.path) != folder ||
                hydra::to_lower_ascii(std::filesystem::u8path(ft.path).extension().string()) != suffix)
                continue;
            ++placed[i];
            ++files;
            listed += ft.listed;
            kept_tests += ft.kept;
            if (ft.listed == 0) ++listed_none;
            if (ft.kept == 0) ++kept_none;
        }
        for (size_t c = 0; c < want.columns.size(); ++c) {
            if (c == c_tests || c == c_no_test) continue;
            INFO("column: " << want.columns[c]);
            CHECK(got.cell(r, c) == want.cell(r, c));
        }
        CHECK(got.cell(r, c_files) == std::to_string(files));
        CHECK(got.cell(r, c_tests) == std::to_string(listed));
        CHECK(got.cell(r, c_no_test) == std::to_string(listed_none));
        CHECK(want.cell(r, c_tests) == std::to_string(kept_tests));
        CHECK(want.cell(r, c_no_test) == std::to_string(kept_none));
    }
    for (size_t i = 0; i < t.files.size(); ++i) {
        INFO("file: " << t.files[i].path);
        CHECK(placed[i] == 1);
    }
    // A misread quote hides every later test of its file from the kept table.
    const Table seams = parse_table(kept("seams.tsv"));
    const size_t c_file = *seams.column("test_file"), c_line = *seams.column("test_line");
    for (const FileTally& ft : t.files) {
        if (!ft.hidden_from) continue;
        for (size_t r = 0; r < seams.rows.size(); ++r) {
            if (seams.cell(r, c_file) != ft.path) continue;
            INFO("kept seams.tsv line " << r + 2);
            CHECK(std::stoi(seams.cell(r, c_line)) < *ft.hidden_from);
        }
    }
}
