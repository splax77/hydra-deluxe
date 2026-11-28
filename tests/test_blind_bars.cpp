// The blind recheck's pass bar (tools/precheck/blind_bars.h) and the answers
// rule it shares with the kinds sorter (tools/precheck/blind_kinds.h). Every
// case reads the recheck's kept files in
// docs/audit/2026-11-20-script-first-recheck/, the real output of its run on
// commit 539c6de0. A case that needs a bar to fail copies those files to a
// temp folder and breaks one real row or line there.
#include "doctest.h"

#include <filesystem>
#include <string>
#include <vector>

#include "blind_test_util.h"
#include "core/winstr.h"
#include "precheck/blind_bars.h"
#include "precheck/blind_kinds.h"
#include "precheck/git_text.h"
#include "source_tree.h"
#include "temp_util.h"

using namespace precheck;
using blind_test::file_lines;
using blind_test::repo_file;

namespace {

const char* const kKept = "docs/audit/2026-11-20-script-first-recheck";

const std::string& repo_root() {
    static const std::string root = sourcetree::root().u8string();
    return root;
}

std::string kept_folder() { return hydra::join_folder(repo_root(), kKept); }

std::string kept(const std::string& name) { return repo_file(std::string(kKept) + "/" + name); }

const char* const kFiles[] = {"seams.tsv",   "coverage.tsv",  "hits.tsv",     "joined.tsv", "kinds.md",
                              "matched.tsv", "unmatched.tsv", "questions.md", "answers.tsv"};

void write_text(const std::string& path, const std::string& text) {
    testtemp::write_bytes(path, std::vector<uint8_t>(text.begin(), text.end()));
}

// The kept files copied into a fresh temp folder, which goes when the case ends.
struct KeptCopy {
    std::string dir;
    explicit KeptCopy(const std::string& tag) : dir(testtemp::temp_dir("blind_bars_" + tag)) {
        testtemp::remove_dir(dir);
        std::filesystem::create_directories(hydra::os_path(dir));
        for (const char* name : kFiles) write_text(hydra::join_folder(dir, name), kept(name));
    }
    ~KeptCopy() { testtemp::remove_dir(dir); }

    std::string path(const std::string& name) const { return hydra::join_folder(dir, name); }

    // Replaces the first `from` in the file `name` with `to`; the case fails
    // when `from` is not there.
    void replace(const std::string& name, const std::string& from, const std::string& to) const {
        std::string text = hydra::read_file_text(path(name));
        const size_t at = text.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, name << " holds no \"" << from << "\"");
        text.replace(at, from.size(), to);
        write_text(path(name), text);
    }

    // Sets the cell in column `column` of the first row of `name` whose
    // first cell is `first` to `value`.
    void set_cell(const std::string& name, const std::string& first, const std::string& column,
                  const std::string& value) const {
        const Table t = parse_table(hydra::read_file_text(path(name)));
        const auto col = t.column(column);
        REQUIRE(col.has_value());
        std::vector<std::string> lines = file_lines(hydra::read_file_text(path(name)));
        for (size_t i = 1; i < lines.size(); ++i) {
            if (lines[i].rfind(first + "\t", 0) != 0) continue;
            std::vector<std::string> cells = t.rows[i - 1];
            REQUIRE(*col < cells.size());
            cells[*col] = value;
            std::string joined;
            for (size_t c = 0; c < cells.size(); ++c) joined += (c ? "\t" : "") + cells[c];
            lines[i] = joined;
            std::string text;
            for (const std::string& l : lines) text += l + "\n";
            write_text(path(name), text);
            return;
        }
        FAIL(name << " has no row whose first cell is " << first);
    }

    BarVerdict check(const std::string& bar) const {
        Repo repo(repo_root());
        const std::vector<BarVerdict> got = check_bars(bar_files_in(dir), {bar}, &repo);
        REQUIRE(got.size() == 1);
        return got[0];
    }
};

// The row of joined.tsv for the test named `test`.
std::vector<std::string> joined_row(const Table& joined, const std::string& test) {
    const size_t col = *joined.column("test");
    for (const auto& row : joined.rows)
        if (row.size() > col && row[col] == test) return row;
    FAIL("joined.tsv has no row for " << test);
    return {};
}

}  // namespace

TEST_CASE("blind bars: the kept recheck files pass every bar with the lines the recheck printed") {
    // ls4-output.txt is the recheck's own last run of the bar on these files.
    std::vector<std::string> printed;
    for (const std::string& line : file_lines(kept("ls4-output.txt")))
        if (!line.empty()) printed.push_back(line);
    Repo repo(repo_root());
    const std::vector<BarVerdict> got = check_bars(bar_files_in(kept_folder()), bar_names(), &repo);
    REQUIRE(got.size() == bar_names().size());
    REQUIRE(printed.size() == got.size());
    for (size_t i = 0; i < got.size(); ++i) {
        CHECK(got[i].passed);
        CHECK(got[i].bar + (got[i].passed ? " pass: " : " FAIL: ") + got[i].line == printed[i]);
    }
}

TEST_CASE("blind bars: a bar that is not one of the eight is refused") {
    Repo repo(repo_root());
    CHECK_THROWS_AS(check_bars(bar_files_in(kept_folder()), {"B9"}, &repo), std::invalid_argument);
}

TEST_CASE("blind bars: a missing file fails its bar with a line that names it") {
    KeptCopy c("missing");
    std::filesystem::remove(hydra::os_path(c.path("joined.tsv")));
    const BarVerdict v = c.check("B1");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("no file") != std::string::npos);
}

TEST_CASE("blind bars: B1 fails when a test with a hit loses its joined row") {
    KeptCopy c("b1");
    const Table joined = parse_table(kept("joined.tsv"));
    const std::string first = joined.rows.at(0).at(0);
    const std::vector<std::string> lines = file_lines(kept("joined.tsv"));
    std::string text;
    for (size_t i = 0; i < lines.size(); ++i)
        if (i != 1) text += lines[i] + "\n";
    write_text(c.path("joined.tsv"), text);
    const BarVerdict v = c.check("B1");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find(first + " (") != std::string::npos);
    CHECK(v.line.find("has 0 rows") != std::string::npos);
}

TEST_CASE("blind bars: B2 fails when one of the seven update tests is not flagged") {
    KeptCopy c("b2");
    c.set_cell("matched.tsv", "C13.md:551", "test state", "says something else");
    const BarVerdict v = c.check("B2");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("every start of the installed exe checks, and a copy never does is says something else") !=
          std::string::npos);
}

TEST_CASE("blind bars: B3 fails on an outcome that is not one of the six, and on a split kind") {
    const Table hits = parse_table(kept("hits.tsv"));
    const std::string hit = hits.rows.at(0).at(0);
    {
        KeptCopy c("b3");
        c.set_cell("hits.tsv", hit, "outcome", "fake server");
        const BarVerdict v = c.check("B3");
        CHECK_FALSE(v.passed);
        CHECK(v.line.find(hit + " has the outcome \"fake server\", which is not one of the six") != std::string::npos);
    }
    {
        KeptCopy c("b3split");
        c.replace("kinds.md", "## fake data", "## fake data from the fetcher");
        const BarVerdict v = c.check("B3");
        CHECK_FALSE(v.passed);
        CHECK(v.line.find("splits or renames a kind") != std::string::npos);
    }
}

TEST_CASE("blind bars: B4 fails when a quote is not at the line it cites") {
    KeptCopy c("b4");
    c.replace("questions.md", "example code: tests/test_update_state.cpp:100 |",
              "example code: tests/test_update_state.cpp:101 |");
    const BarVerdict v = c.check("B4");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("is not at tests/test_update_state.cpp:101") != std::string::npos);
}

TEST_CASE("blind bars: B5 fails on a status that is not open, and names a claim word") {
    KeptCopy c("b5");
    const Table hits = parse_table(kept("hits.tsv"));
    c.set_cell("hits.tsv", hits.rows.at(0).at(0), "status", "kept");
    const BarVerdict v = c.check("B5");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("hits.tsv has the status \"kept\", a claim word (kept)") != std::string::npos);
}

TEST_CASE("blind bars: B6 fails when an unsorted hit is named in no question") {
    KeptCopy c("b6");
    c.replace("questions.md", "unsorted: tests/test_app_click.cpp:494\n", "");
    const BarVerdict v = c.check("B6");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("the unsorted hit tests/test_app_click.cpp:494 is named in 0 questions, not one") !=
          std::string::npos);
}

TEST_CASE("blind bars: B7 fails when an unmatched record is in neither file") {
    KeptCopy c("b7");
    const Table un = parse_table(kept("unmatched.tsv"));
    const std::string record = un.rows.at(0).at(0);
    const std::vector<std::string> lines = file_lines(kept("unmatched.tsv"));
    std::string text;
    for (size_t i = 0; i < lines.size(); ++i)
        if (i != 1) text += lines[i] + "\n";
    write_text(c.path("unmatched.tsv"), text);
    const BarVerdict v = c.check("B7");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find(record + " is in neither file") != std::string::npos);
}

TEST_CASE("blind bars: B8 fails when a test is contradicted with no answer behind it") {
    KeptCopy c("b8");
    write_text(c.path("answers.tsv"), "kind\tanswer\texceptions\n");
    const BarVerdict v = c.check("B8");
    CHECK_FALSE(v.passed);
    CHECK(v.line.find("is contradicted with no answer that makes it so") != std::string::npos);
}

TEST_CASE("blind kinds answers: a flagged test is contradicted only through an answer for one of its kinds") {
    const Table joined = parse_table(kept("joined.tsv"));
    const size_t kinds = *joined.column("kinds");
    const size_t state = *joined.column("state");
    KindAnswers fake_only;
    fake_only["fake data"].answer = kContradicted;

    // Its hits are the harness fetcher and downloader, which are forced
    // failures, and its ViewGate, which waits: no fake data.
    const std::vector<std::string> close = joined_row(joined, "test_panel_close_cancels");
    CHECK(close[state] == "flagged");
    CHECK(answered_result(close[state], split_list(close[kinds]), "test_panel_close_cancels", fake_only) !=
          kContradicted);

    // The first C13 update test hands over a canned reply: fake data.
    const std::string update = "every start of the installed exe checks, and a copy never does";
    const std::vector<std::string> first = joined_row(joined, update);
    CHECK(first[state] == "flagged");
    CHECK(answered_result(first[state], split_list(first[kinds]), update, fake_only) == kContradicted);

    // With no answer the flagged test stays flagged.
    CHECK(answered_result(first[state], split_list(first[kinds]), update, KindAnswers{}) == "flagged");
}

TEST_CASE("blind kinds answers: a test the user named takes the other answer") {
    const KindAnswers answers = read_answers(parse_table(kept("answers.tsv")));
    const std::string named = "charts_with_result counts a Ready record and not a Stale or sibling-profile one";
    REQUIRE(answers.at("fake data").answer == kContradicted);
    REQUIRE(answers.at("fake data").exceptions.count(named) == 1);
    CHECK(answer_for("fake data", named, answers) == kTheRecordStands);
    const Table joined = parse_table(kept("joined.tsv"));
    const std::vector<std::string> row = joined_row(joined, named);
    CHECK(answered_result(row[*joined.column("state")], split_list(row[*joined.column("kinds")]), named, answers) ==
          kStandInFoundRecordStands);
    CHECK(row[*joined.column("result")] == kStandInFoundRecordStands);
}

TEST_CASE("blind kinds answers: an answers file naming a kind that is not one of the four is refused") {
    std::string text = kept("answers.tsv");
    const size_t at = text.find("forced wait\t");
    REQUIRE(at != std::string::npos);
    text.replace(at, 11, "replaces nothing");
    CHECK_THROWS_AS(read_answers(parse_table(text)), std::invalid_argument);
}
