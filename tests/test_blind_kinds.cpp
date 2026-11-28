// The kinds step's tables, read from the recheck's kept files: the joined
// table, kinds.md and the printed summary, built from the kept hits.tsv,
// seams.tsv, matched.tsv and answers.tsv, must equal the kept files the
// script-first recheck wrote from those same inputs.
#include "doctest.h"

#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_kinds.h"

using namespace precheck;
using blind_test::file_lines;
using blind_test::repo_file;

namespace {

const char* const kKept = "docs/audit/2026-11-20-script-first-recheck";

std::string kept(const std::string& name) { return repo_file(std::string(kKept) + "/" + name); }

// The kept joined.tsv's own "file changed since" cells: the recheck's run
// read them with git between the base and a commit it did not record, so the
// test hands the join the files those cells say changed.
std::set<std::string> changed_in(const Table& joined) {
    const size_t file = *joined.column("test file");
    const size_t changed = *joined.column(joined_columns()[11]);
    std::set<std::string> out;
    for (size_t r = 0; r < joined.rows.size(); ++r)
        if (joined.cell(r, changed) == "yes") out.insert(joined.cell(r, file));
    return out;
}

// The count of distinct hit lines the kept seams.tsv names.
size_t seam_hit_lines(const Table& seams) {
    const size_t file = *seams.column("hit_file");
    const size_t line = *seams.column("hit_line");
    std::set<std::pair<std::string, std::string>> lines;
    for (size_t r = 0; r < seams.rows.size(); ++r) lines.insert({seams.cell(r, file), seams.cell(r, line)});
    return lines.size();
}

}  // namespace

TEST_CASE("blind kinds: the kept hits read back into hits.tsv as the recheck wrote it") {
    const Table hits = parse_table(kept("hits.tsv"));
    const Table again = parse_table(table_text(hits_table(read_hit_rows(hits))));
    CHECK(again.columns == hits.columns);
    REQUIRE(again.rows.size() == hits.rows.size());
    for (size_t r = 0; r < hits.rows.size(); ++r) CHECK(again.rows[r] == hits.rows[r]);
}

TEST_CASE("blind kinds: the join of the kept inputs is the kept joined.tsv, row for row") {
    const Table joined = parse_table(kept("joined.tsv"));
    const KindAnswers answers = read_answers(parse_table(kept("answers.tsv")));
    const Table got = join_tests(parse_table(kept("seams.tsv")), read_hit_rows(parse_table(kept("hits.tsv"))),
                                 parse_table(kept("matched.tsv")), changed_in(joined), &answers);
    CHECK(got.columns == joined.columns);
    REQUIRE(got.rows.size() == joined.rows.size());
    for (size_t r = 0; r < joined.rows.size(); ++r) {
        INFO("joined row " << r + 1 << ": " << joined.cell(r, 0));
        CHECK(got.rows[r] == joined.rows[r]);
    }
}

TEST_CASE("blind kinds: with no answers a test keeps its state, and with no changed set the cell is empty") {
    const Table got = join_tests(parse_table(kept("seams.tsv")), read_hit_rows(parse_table(kept("hits.tsv"))),
                                 parse_table(kept("matched.tsv")), std::nullopt, nullptr);
    const size_t state = *got.column("state");
    const size_t result = *got.column("result");
    const size_t changed = *got.column(joined_columns()[11]);
    REQUIRE(!got.rows.empty());
    for (size_t r = 0; r < got.rows.size(); ++r) {
        CHECK(got.cell(r, result) == got.cell(r, state));
        CHECK(got.cell(r, changed).empty());
    }
}

TEST_CASE("blind kinds: kinds.md from the kept hits and joined table is the kept kinds.md") {
    const std::string got = kinds_markdown(read_hit_rows(parse_table(kept("hits.tsv"))),
                                           parse_table(kept("joined.tsv")));
    const std::vector<std::string> want = file_lines(kept("kinds.md"));
    const std::vector<std::string> lines = file_lines(got);
    REQUIRE(lines.size() == want.size());
    for (size_t i = 0; i < want.size(); ++i) {
        INFO("kinds.md line " << i + 1);
        CHECK(lines[i] == want[i]);
    }
    CHECK(got.back() == '\n');
    CHECK(got.substr(got.size() - 2) != "\n\n");
}

TEST_CASE("blind kinds: the summary and results lines are the ones the recheck's last run printed") {
    const std::vector<HitRow> rows = read_hit_rows(parse_table(kept("hits.tsv")));
    const std::string printed = kinds_summary(seam_hit_lines(parse_table(kept("seams.tsv"))), rows) +
                                results_line(parse_table(kept("joined.tsv")));
    CHECK(file_lines(printed) == file_lines(kept("ls3-output.txt")));
}

TEST_CASE("blind kinds: a hits table missing a column is refused") {
    Table t = parse_table(kept("hits.tsv"));
    t.columns[5] = "kind";
    CHECK_THROWS_AS(read_hit_rows(t), std::invalid_argument);
}
