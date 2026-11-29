// The join of the old audit's records to the tests of a blind copy
// (tools/precheck/blind_match.h). End to end, the records at their commit
// joined to a blind copy of the base the recheck read them against must give
// back the recheck's kept matched.tsv and unmatched.tsv, save the tests the
// earlier tool missed (the end-to-end case says which). The Python reader is
// checked on its own on a short file.
#include "doctest.h"

#include <algorithm>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_match.h"
#include "precheck/blind_records.h"
#include "precheck/blind_strip.h"
#include "precheck/blind_tests.h"
#include "precheck/git_text.h"
#include "precheck/views.h"
#include "source_tree.h"
#include "temp_util.h"

using namespace precheck;
using blind_test::kept;

namespace {

// The blind copy of kKindsBase, the commit the records were joined against,
// made once in a temp folder.
struct MatchCopy {
    std::string dest;
    MatchCopy() : dest(testtemp::temp_dir("blind_match_copy")) {
        testtemp::remove_dir(dest);
        Repo repo(sourcetree::root().u8string());
        make_blind_copy(repo, kKindsBase, dest, std::nullopt, blind_strip());
    }
    ~MatchCopy() { testtemp::remove_dir(dest); }
};

}  // namespace

TEST_CASE("blind match end to end: the records joined to the base's copy are the kept matched.tsv and unmatched.tsv") {
    const MatchCopy copy;
    Repo repo(sourcetree::root().u8string());
    const RecordsRead read = read_records(repo, kRecordsCommit, kRecordsFolder);
    CopyTests tests(copy.dest);
    const std::vector<MatchedRecord> rows =
        match_records(read, tests, repo, repo.resolve_commit(kRecordsCommit), kRecordsFolder);
    // The tool that wrote the kept tables misread some test names: it took a
    // name joined from several string literals for its first piece alone, and
    // it read L'a' as a digit separator. So it called those records' tests
    // missing, though the copy holds them. The kept tables stay as the audit
    // wrote them. A row may differ from them only that way: the kept row
    // found no test, this join finds one, the copy's own test case reader
    // (test_cases) shows that file holds a test case of that full name
    // starting on the lines given, and every other cell is what the found
    // test makes it. Every other row must match the kept one cell for cell.
    const Table got = parse_table(table_text(matched_table(rows)));
    const Table want = parse_table(kept("matched.tsv"));
    REQUIRE(got.columns == want.columns);
    REQUIRE(got.rows.size() == rows.size());
    CHECK(got.rows.size() == want.rows.size());
    auto col = [&](const std::string& name) {
        const std::optional<size_t> c = got.column(name);
        REQUIRE(c.has_value());
        return *c;
    };
    const size_t c_record = col("record"), c_match = col("match"), c_name = col("test name"),
                 c_lines = col(std::string("test lines at ") + kKindsBase), c_state = col("state"),
                 c_newest = col("newest copy"), c_test_state = col("test state");
    // The found test's own cells, which the kept row leaves empty.
    const std::vector<size_t> test_cells = {c_name, c_lines, c_newest, c_test_state};
    // The cells allowed to differ from the kept row: the test's own and the match.
    const std::vector<size_t> found_cells = {c_match, c_name, c_lines, c_newest, c_test_state};
    KindsCopy files(copy.dest);
    // Whether the copy holds a test case in `file` whose full joined name is
    // `name`, starting on exactly the lines `lines`.
    auto copy_holds = [&](const std::string& file, const std::string& name, const std::vector<int>& lines) {
        const KindsFile* f = files.file(file);
        if (!f) return false;
        std::vector<TestCaseSpan> cases;
        try {
            cases = test_cases(f->view.raw, file);
        } catch (const std::invalid_argument&) {
            return false;  // not a C++ file, so it holds no test case
        }
        std::vector<int> starts;
        for (const TestCaseSpan& t : cases)
            if (t.name == name) starts.push_back(t.first_line);
        std::vector<int> given = lines;
        std::sort(starts.begin(), starts.end());
        std::sort(given.begin(), given.end());
        return !starts.empty() && starts == given;
    };
    std::set<std::string> found;  // the record cells of the rows allowed to differ
    for (size_t i = 0; i < std::min(got.rows.size(), want.rows.size()); ++i) {
        if (got.rows[i] == want.rows[i]) continue;
        const MatchedRecord& m = rows[i];
        const std::string record = got.cell(i, c_record);
        CAPTURE(record);
        if (want.cell(i, c_match) != kNoTest || (m.match != kMoved && m.match != kSamePlace)) {
            CHECK(got.rows[i] == want.rows[i]);  // not the one difference allowed
            continue;
        }
        CHECK(copy_holds(m.test_file, m.test_name, m.test_lines));
        // The test is one the record's own title names, not just any test of that file.
        {
            const TitleNames& named = m.record->names;
            const auto has = [&](const std::vector<std::string>& v) {
                return std::find(v.begin(), v.end(), m.test_name) != v.end();
            };
            CHECK((has(named.names) || has(named.tail_names)));
        }
        const bool same = std::find(m.test_lines.begin(), m.test_lines.end(), m.record->place.line) !=
                          m.test_lines.end();
        CHECK(m.match == std::string(same ? kSamePlace : kMoved));
        // The kept row names no test, so it holds none of the found test's cells.
        for (size_t c : test_cells) CHECK(want.cell(i, c).empty());
        // The cells that do not hang on the test found are the kept ones.
        for (size_t c = 0; c < got.columns.size(); ++c) {
            if (std::find(found_cells.begin(), found_cells.end(), c) != found_cells.end()) continue;
            const std::string column = got.columns[c];
            CAPTURE(column);
            CHECK(got.cell(i, c) == want.cell(i, c));
        }
        // The found test's state is the worse flag of its newest copies, the
        // same on every row of that test (blind_records.h, NewestPick).
        bool any_newest = false, flagged = false;
        for (size_t j = 0; j < rows.size(); ++j) {
            if (rows[j].test_file != m.test_file || rows[j].test_name != m.test_name) continue;
            CHECK(got.cell(j, c_test_state) == got.cell(i, c_test_state));
            if (!is_newest_copy(got.cell(j, c_newest))) continue;
            any_newest = true;
            if (got.cell(j, c_state) == flag_word(RecordFlag::Flagged)) flagged = true;
        }
        CHECK(any_newest);
        CHECK(got.cell(i, c_test_state) ==
              std::string(flag_word(flagged ? RecordFlag::Flagged : RecordFlag::SomethingElse)));
        found.insert(record);
    }
    CHECK(!found.empty());
    // unmatched.tsv is the kept one less the rows the join now finds a test for.
    const Table got_un = parse_table(table_text(matched_table(unmatched_rows(rows))));
    const Table want_un = parse_table(kept("unmatched.tsv"));
    CHECK(got_un.columns == want_un.columns);
    std::vector<std::vector<std::string>> want_left;
    size_t dropped = 0;
    for (const std::vector<std::string>& r : want_un.rows) {
        if (!r.empty() && found.count(r[c_record])) ++dropped;
        else want_left.push_back(r);
    }
    CHECK(dropped == found.size());
    CHECK(got_un.rows.size() == want_left.size());
    for (size_t i = 0; i < std::min(got_un.rows.size(), want_left.size()); ++i) {
        if (got_un.rows[i] == want_left[i]) continue;
        const std::string record = got_un.cell(i, c_record);
        CAPTURE(record);
        CHECK(got_un.rows[i] == want_left[i]);
        break;
    }
}

TEST_CASE("blind match: a Python file defines its top-level functions and classes and its classes' own methods") {
    const std::string text =
        "import os\n"                          // 1
        "\n"                                   // 2
        "@decorator\n"                         // 3
        "def first(a,\n"                       // 4
        "          b):\n"                      // 5
        "    def inner():\n"                   // 6
        "        pass\n"                       // 7
        "\n"                                   // 8
        "class Tests(Base,\n"                  // 9
        "def_not_a_def):\n"                    // 10
        "    \"\"\"A docstring\n"              // 11
        "def in_the_docstring():\n"            // 12
        "\"\"\"\n"                             // 13
        "    async def method(self):\n"        // 14
        "        x = (\n"                      // 15
        "1)\n"                                 // 16
        "    if True:\n"                       // 17
        "        def under_if(self):\n"        // 18
        "            pass\n"                   // 19
        "    class Nested:\n"                  // 20
        "        def nested_method(self):\n"   // 21
        "            pass\n"                   // 22
        "# def in_a_comment():\n"              // 23
        "    def second_method(self):\n"       // 24
        "        s = 'def in_a_string():'\n"   // 25
        "if __name__ == '__main__':\n"         // 26
        "    def under_main():\n"              // 27
        "        pass\n"                       // 28
        "data = (r\"\"\"[{\n"                  // 29
        "}]\"\"\", 1)\n"                       // 30
        "def after_data():\n"                  // 31
        "    pass\n"                           // 32
        "async def last():\n"                  // 33
        "    pass\n";                          // 34
    const View view = make_view(text, codelex::Lang::Python);
    // Line 30's ")" closes line 29's "(": a string over two lines does not
    // hide what follows it, so after_data is at the top level.
    const std::vector<std::pair<std::string, int>> want = {
        {"first", 4}, {"Tests", 9}, {"method", 14}, {"second_method", 24}, {"after_data", 31}, {"last", 33}};
    CHECK(python_defs(view) == want);
}
