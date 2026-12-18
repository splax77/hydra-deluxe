// The two mutation studies (tools/mutate/studies.h) on the folder a real
// mutation run left, testdata/mutate_runs/20261126-162444. Every check states
// a property the study must have against what the report, the bug files and
// map.json already hold. None pins a count or a line from that run.

#include "doctest.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "mutate/report.h"
#include "mutate/score.h"
#include "mutate/studies.h"
#include "source_tree.h"
#include "temp_util.h"

namespace {

namespace fs = std::filesystem;

fs::path studies_run_folder() { return sourcetree::root() / "testdata" / "mutate_runs" / "20261126-162444"; }

std::optional<std::string> studies_read(const std::string& utf8_path) {
    if (!hydra::file_exists_utf8(utf8_path)) return std::nullopt;
    return hydra::read_file_text(utf8_path);
}

const mutate::ReadRunFile& studies_reader() {
    static const mutate::ReadRunFile read = studies_read;
    return read;
}

const mutate::Report& studies_report() {
    static const mutate::Report r = mutate::build_report(
        studies_run_folder().u8string(), (studies_run_folder() / "mutants.json").u8string(), studies_reader());
    return r;
}

std::string forward(std::string f) {
    std::replace(f.begin(), f.end(), '\\', '/');
    return f;
}

void studies_write(const std::string& utf8_path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(hydra::os_path(fs::u8path(utf8_path).parent_path().u8string()), ec);
    std::FILE* f = hydra::fopen_utf8(utf8_path, L"wb");
    REQUIRE(f != nullptr);
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

// A checkout holding each test file of the kept run's map, with each test's
// TEST_CASE opening on its registered line and closing on the line before
// the next test's (on its own line when the next test follows at once), and
// blanks between. The last test closes below the file's last failed-check
// line, and below that sits a helper function, whose opening line `helpers`
// gets by file. The map's lines then stand in the file the way doctest
// registered them, and every block closes, as in a file that compiles.
std::string studies_tree(const mutate::Report& r, std::map<std::string, int>* helpers = nullptr) {
    const std::string dir = testtemp::temp_dir("mutate_studies_tree");
    std::map<std::string, std::vector<int>> tests;
    std::map<std::string, int> last;
    for (const std::string& tid : r.map.order) {
        const mutate::TestRecord& t = r.map.tests.at(tid);
        tests[forward(t.file)].push_back(t.line);
        last[forward(t.file)] = std::max(last[forward(t.file)], t.line);
    }
    for (const auto& [n, cs] : r.catches)
        for (const mutate::Catch& c : cs)
            for (const mutate::CheckAt& at : c.checks)
                if (last.count(forward(at.file))) last[forward(at.file)] = std::max(last[forward(at.file)], at.line);
    for (auto& [file, ls] : tests) {
        std::sort(ls.begin(), ls.end());
        ls.erase(std::unique(ls.begin(), ls.end()), ls.end());
        const int helper = last[file] + 2;
        std::vector<std::string> text(static_cast<size_t>(helper + 2), "");
        for (size_t i = 0; i < ls.size(); ++i) {
            const int close = i + 1 < ls.size() ? ls[i + 1] - 1 : helper - 1;
            if (close > ls[i]) {
                text[static_cast<size_t>(ls[i] - 1)] = "TEST_CASE(\"t\") {";
                text[static_cast<size_t>(close - 1)] = "}";
            } else {
                text[static_cast<size_t>(ls[i] - 1)] = "TEST_CASE(\"t\") {}";
            }
        }
        text[static_cast<size_t>(helper - 1)] = "void helper() {";
        text[static_cast<size_t>(helper + 1)] = "}";
        std::string joined;
        for (const std::string& t : text) joined += t + "\n";
        studies_write((fs::u8path(dir) / fs::u8path(file)).u8string(), joined);
        if (helpers) (*helpers)[file] = helper;
    }
    return dir;
}

}  // namespace

TEST_CASE("mutate studies: first_use_lines.txt reads whole, each entry on a numbered line of a forward-slash file") {
    const std::string path = (sourcetree::root() / "tools" / "mutate" / "first_use_lines.txt").u8string();
    const mutate::FirstUseLines lines = mutate::read_first_use_lines(hydra::read_file_text(path));
    REQUIRE_FALSE(lines.entries.empty());
    for (const mutate::FirstUseEntry& e : lines.entries) {
        CAPTURE(e.file);
        CHECK(e.line > 0);
        CHECK(e.file.find('\\') == std::string::npos);
        CHECK_FALSE(e.slice.empty());
    }
}

TEST_CASE("mutate studies: a row that is not an entry before the not-placed rows is refused") {
    CHECK_THROWS_AS(mutate::read_first_use_lines("A3\t10\ttests/x.cpp\tnot a line\n"), mutate::StudyError);
    const mutate::FirstUseLines l =
        mutate::read_first_use_lines("A3\t10\ttests/x.cpp\t5\tsource\n# not placed: slice, line, reason\nWN3\t7\tno line\n");
    REQUIRE(l.entries.size() == 1);
    CHECK(l.entries[0].line == 5);
    REQUIRE(l.not_placed.size() == 1);
    CHECK(l.not_placed[0] == "WN3\t7\tno line");
}

TEST_CASE("mutate studies: first-use names each line's test with the report's own reach and catch for it") {
    const mutate::Report& r = studies_report();
    REQUIRE_FALSE(r.map.order.empty());
    const std::string repo = studies_tree(r);
    std::vector<mutate::FirstUseEntry> entries;
    for (const std::string& tid : r.map.order) {
        const mutate::TestRecord& t = r.map.tests.at(tid);
        entries.push_back({"S", "1", forward(t.file), t.line});
    }
    const std::vector<mutate::FirstUseRow> rows = mutate::first_use_rows(entries, r, repo, studies_reader());
    REQUIRE(rows.size() == entries.size());
    bool some_caught = false;
    for (size_t i = 0; i < rows.size(); ++i) {
        const std::string& tid = r.map.order[i];
        CAPTURE(tid);
        const mutate::FirstUseRow& row = rows[i];
        CHECK(row.test_id.has_value());
        if (!row.test_id.has_value()) continue;
        CHECK(*row.test_id == tid);
        CHECK(*row.test == r.map.tests.at(tid).name);
        const mutate::ReportTest& rec = r.tests.at(tid);
        CHECK(row.reaches == rec.reaches.size());
        std::vector<int> caught = rec.caught;
        std::sort(caught.begin(), caught.end());
        CHECK(row.caught == caught);
        some_caught = some_caught || !row.caught.empty();
        // The shared part is caught bugs whose catch for this test went
        // through shared state, and every such catch is in it.
        for (const int n : row.shared) {
            CHECK(std::binary_search(caught.begin(), caught.end(), n));
            bool through = false;
            for (const mutate::Catch& c : r.catches.at(n)) through = through || (c.test == tid && c.through_shared_state);
            CHECK(through);
        }
        for (const auto& [n, cs] : r.catches)
            for (const mutate::Catch& c : cs)
                if (c.test == tid && c.through_shared_state)
                    CHECK(std::find(row.shared.begin(), row.shared.end(), n) != row.shared.end());
    }
    CHECK(some_caught);
}

TEST_CASE("mutate studies: a failed check's own line names the bug that failed it, in or outside a test") {
    const mutate::Report& r = studies_report();
    std::map<std::string, int> helpers;
    const std::string repo = studies_tree(r, &helpers);
    // The failed checks in the map's own test files; a check in a header the
    // tree does not hold is left out.
    std::vector<mutate::FirstUseEntry> entries;
    for (const auto& [n, cs] : r.catches)
        for (const mutate::Catch& c : cs)
            for (const mutate::CheckAt& at : c.checks)
                if (helpers.count(forward(at.file))) entries.push_back({"S", "1", forward(at.file), at.line});
    REQUIRE_FALSE(entries.empty());
    const std::vector<mutate::FirstUseRow> rows = mutate::first_use_rows(entries, r, repo, studies_reader());
    for (const mutate::FirstUseRow& row : rows) {
        CAPTURE(row.entry.line);
        CHECK_FALSE(row.exact.empty());
        for (const int n : row.exact) {
            bool on_line = false;
            for (const mutate::Catch& c : r.catches.at(n))
                for (const mutate::CheckAt& at : c.checks)
                    on_line = on_line || (forward(at.file) == row.entry.file && at.line == row.entry.line);
            CHECK(on_line);
        }
    }
}

TEST_CASE("mutate studies: a line in a helper function below every test gets no test") {
    const mutate::Report& r = studies_report();
    std::map<std::string, int> helpers;
    const std::string repo = studies_tree(r, &helpers);
    const std::string file = forward(r.map.tests.at(r.map.order.front()).file);
    const std::vector<mutate::FirstUseRow> rows =
        mutate::first_use_rows({{"S", "1", file, helpers.at(file) + 1}}, r, repo, studies_reader());
    REQUIRE(rows.size() == 1);
    CHECK_FALSE(rows[0].test.has_value());
    const std::string table = mutate::first_use_table(rows, {}, r.run);
    CHECK(table.find("| outside every test case |") != std::string::npos);
}

TEST_CASE("mutate studies: the table has one line per row, each with the row's own figures") {
    const mutate::Report& r = studies_report();
    const std::string repo = studies_tree(r);
    std::vector<mutate::FirstUseEntry> entries;
    for (const std::string& tid : r.map.order)
        entries.push_back({"S", "1", forward(r.map.tests.at(tid).file), r.map.tests.at(tid).line});
    const std::vector<mutate::FirstUseRow> rows = mutate::first_use_rows(entries, r, repo, studies_reader());
    const std::string table = mutate::first_use_table(rows, {"WN3\t7\tno line"}, r.run);
    CHECK(table.find(r.run) != std::string::npos);
    CHECK(table.find("- WN3\t7\tno line\n") != std::string::npos);
    for (const mutate::FirstUseRow& row : rows) {
        const std::string head = "| S | 1 | " + row.entry.file + ":" + std::to_string(row.entry.line) + " | " +
                                 *row.test + " | " + std::to_string(row.reaches) + " | " +
                                 std::to_string(row.caught.size());
        CAPTURE(head);
        CHECK(table.find(head) != std::string::npos);
    }
    size_t caught = 0;
    for (const mutate::FirstUseRow& row : rows) caught += row.caught.empty() ? 0 : 1;
    CHECK(mutate::first_use_summary(rows, 1).find("test caught something: " + std::to_string(caught)) !=
          std::string::npos);
}

TEST_CASE("mutate studies: timeout-split counts exactly the bugs whose file stores a time-out") {
    const std::string dir = studies_run_folder().u8string();
    const std::map<int, mutate::BugResult> bugs = mutate::load_bugs(dir, studies_reader());
    REQUIRE_FALSE(bugs.empty());
    const std::vector<const mutate::BugResult*> timed_out = mutate::timed_out_bugs(bugs);
    size_t stored = 0;
    for (const auto& [n, b] : bugs) stored += b.state == "timed_out" ? 1 : 0;
    CHECK(timed_out.size() == stored);
    for (const mutate::BugResult* b : timed_out) CHECK(b->state == "timed_out");
    const std::map<std::string, mutate::StoredMapTest> tests = mutate::stored_map_tests(dir, studies_reader());
    for (const std::string& tid : studies_report().map.order) CHECK(tests.count(tid) == 1);
    const mutate::TimeoutGroups g = mutate::split_groups(timed_out, tests, 1.0);
    CHECK(g.red_already.size() + g.fast.size() + g.slow.size() + g.between.size() + g.no_result.size() == stored);
    mutate::WaitSources src(sourcetree::root().u8string(), studies_reader());
    const mutate::WaitSplit w = mutate::wait_split(timed_out, tests, src);
    const std::string text = mutate::split_text(g, w, 1.0);
    // The text's first line counts the bugs the groups hold.
    const size_t grouped = g.red_already.size() + g.fast.size() + g.slow.size() + g.between.size() + g.no_result.size();
    CHECK(hydra::starts_with(text, "Timed-out bugs: " + std::to_string(grouped) + ".\n"));
}

TEST_CASE("mutate studies: every wait is a function tests/wait_util.h defines") {
    mutate::WaitSources src(sourcetree::root().u8string(), studies_reader());
    REQUIRE_FALSE(src.waits().empty());
    const std::string home = hydra::read_file_text((sourcetree::root() / "tests" / "wait_util.h").u8string());
    for (const std::string& w : src.waits()) {
        CAPTURE(w);
        CHECK(home.find(w + "(") != std::string::npos);
    }
}

TEST_CASE("mutate studies: a test case's body runs to the next real test case, not to one written inside a string") {
    const mutate::WaitSources real(sourcetree::root().u8string(), studies_reader());
    REQUIRE_FALSE(real.waits().empty());
    const std::string wait = *real.waits().begin();
    const std::string rel = "tests/body_end_fixture.cpp";
    // Line 1 opens the first test, whose raw string holds a test case head on
    // line 3; the next real head is on line 7.
    const std::string fixture = std::string("TEST_CASE(\"first\") {\n") + "    const char* s = R\"fx(\n" +
                                "TEST_CASE(\"inside a string\") {\n" + ")fx\";\n" + "    " + wait + "(1);\n" +
                                "}\n" + "TEST_CASE(\"second\") {\n" + "    int x = 1;\n" + "}\n";
    const mutate::ReadRunFile read = [&](const std::string& path) -> std::optional<std::string> {
        if (hydra::ends_with(forward(path), rel)) return fixture;
        return studies_read(path);
    };
    mutate::WaitSources src(sourcetree::root().u8string(), read);
    CHECK(src.reaches_wait(rel, 1).first);
    CHECK_FALSE(src.reaches_wait(rel, 7).first);
}

TEST_CASE("mutate studies: the line's figure prints as Python's repr writes it, at both ends of the plain range") {
    CHECK(mutate::python_float_text(2.0) == "2.0");
    CHECK(mutate::python_float_text(0.5) == "0.5");
    CHECK(mutate::python_float_text(1.25) == "1.25");
    CHECK(mutate::python_float_text(30.0) == "30.0");
    CHECK(mutate::python_float_text(0.0001) == "0.0001");
    CHECK(mutate::python_float_text(1e-05) == "1e-05");
    CHECK(mutate::python_float_text(1e15) == "1000000000000000.0");
    CHECK(mutate::python_float_text(1e16) == "1e+16");
}

TEST_CASE("mutate studies: the line's figure prints as text that reads back to it") {
    for (const double v : {2.0, 0.5, 1.25, 30.0, 0.001, 1e-05, 1e16, 123456.789}) {
        CAPTURE(v);
        const std::string t = mutate::python_float_text(v);
        CHECK(std::stod(t) == v);
        CHECK(t.find_first_of(".e") != std::string::npos);
    }
}
