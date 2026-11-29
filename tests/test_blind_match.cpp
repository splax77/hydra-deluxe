// The join of the old audit's records to the tests of a blind copy
// (tools/precheck/blind_match.h). End to end, the records at their commit
// joined to a blind copy of the base the recheck read them against must give
// back the recheck's kept matched.tsv and unmatched.tsv, line for line. The
// Python reader is checked on its own on a short file.
#include "doctest.h"

#include <algorithm>
#include <optional>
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
    // The kept files are checked out with "\r\n" line breaks; split_lines
    // drops the "\r", so each line is compared as the recheck wrote it.
    const std::vector<std::pair<std::string, std::string>> tables = {
        {"matched.tsv", table_text(matched_table(rows))},
        {"unmatched.tsv", table_text(matched_table(unmatched_rows(rows)))}};
    for (const auto& table : tables) {
        const std::string name = table.first;
        const std::vector<std::string> g = split_lines(table.second);
        const std::vector<std::string> w = split_lines(kept(name));
        CAPTURE(name);
        CHECK(g.size() == w.size());
        for (size_t i = 0; i < std::min(g.size(), w.size()); ++i) {
            if (g[i] == w[i]) continue;
            const size_t line = i + 1;
            CAPTURE(line);
            CHECK(g[i] == w[i]);
            break;
        }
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
