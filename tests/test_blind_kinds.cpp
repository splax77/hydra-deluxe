// The kinds step's tables, read from the recheck's kept files: the joined
// table, kinds.md and the printed summary, built from the kept hits.tsv,
// seams.tsv, matched.tsv and answers.tsv, must equal the kept files the
// script-first recheck wrote from those same inputs. The end-to-end case
// sorts a blind copy of the base commit itself and needs the kept hits.tsv,
// joined.tsv and kinds.md back.
#include "doctest.h"

#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_strip.h"
#include "precheck/code_mask.h"
#include "precheck/git_text.h"
#include "source_tree.h"
#include "temp_util.h"

using namespace precheck;
using blind_test::file_lines;
using blind_test::kept;

namespace {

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

namespace {

// The masked code of `path` at the base commit the kept hits were read at.
std::string masked_at_base(Repo& repo, const std::string& path) {
    const auto code = code_mask(repo.files().text(kKindsBase, path), path);
    REQUIRE(code.has_value());
    return *code;
}

std::string masked_line(Repo& repo, const std::string& path, size_t line) {
    const std::vector<std::string> lines = file_lines(masked_at_base(repo, path));
    REQUIRE(line <= lines.size());
    return lines[line - 1];
}

// The hits.tsv "declared type" cell the kept file gives the hook `hook`, on a
// row that read the hook through its declaration.
std::set<std::string> kept_declared(const std::string& hook) {
    const Table hits = parse_table(kept("hits.tsv"));
    const size_t h = *hits.column("hook");
    const size_t d = *hits.column("declared type");
    std::set<std::string> out;
    for (size_t r = 0; r < hits.rows.size(); ++r)
        if (hits.cell(r, h) == hook) out.insert(hits.cell(r, d));
    return out;
}

}  // namespace

TEST_CASE("blind kinds step 1: the hook word on a real hit line, and none on a line without one") {
    Repo repo(sourcetree::root().u8string());
    // tests/app_state_fixtures.h:166 is a kept hit whose hook is set_view_analyzer_for_test.
    const auto word = hook_word_in(masked_line(repo, "tests/app_state_fixtures.h", 166));
    REQUIRE(word.has_value());
    CHECK(word->second == "set_view_analyzer_for_test");
    CHECK(!hook_word_in("    const int count = 3;").has_value());
    CHECK(!is_hook_word("set_"));
    CHECK(!is_hook_word("_for_test"));
    CHECK(is_hook_word("set_fetcher"));
}

TEST_CASE("blind kinds step 1: the declared type text of real hooks is the kept hits.tsv's") {
    Repo repo(sourcetree::root().u8string());

    // save_under_build_for_test, declared at src/store/record_store.h:701.
    const std::string line = masked_line(repo, "src/store/record_store.h", 701);
    const size_t open = line.find('(', line.find("save_under_build_for_test"));
    const auto close = close_bracket(line, open);
    REQUIRE(close.has_value());
    const std::string first = split_top(line.substr(open + 1, *close - open - 1), ',', true)[0];
    CHECK(param_type_text(first) == "const PreparedRecord&");
    const auto record = declared_type_text(param_type_text(first), {});
    CHECK(!record.first);
    CHECK(kept_declared("save_under_build_for_test").count(record.second) == 1);

    // set_downloader takes a Downloader, a using alias in src/net/http.h.
    const auto aliases = using_aliases(masked_at_base(repo, "src/net/http.h"));
    const auto downloader = declared_type_text("Downloader", aliases);
    CHECK(downloader.first);
    CHECK(kept_declared("set_downloader").count(downloader.second) == 1);

    // A type with nothing to take out is itself; a std::function is a function type.
    CHECK(declared_type_text("int", {}) == std::make_pair(false, std::string("int")));
    CHECK(declared_type_text("std::function<void()>", {}) == std::make_pair(true, std::string("std::function<void()>")));
    CHECK(param_type_text("int") == "int");
    CHECK(param_type_text("const Foo") == "const Foo");
    CHECK(param_type_text("std::optional<bool> installed = {}") == "std::optional<bool>");
}

namespace {

// The blind copy of kKindsBase, the commit the kept hits were read at, made
// once in a temp folder and shared.
struct BaseCopy {
    std::string dest;
    BaseCopy() : dest(testtemp::temp_dir("blind_kinds_copy")) {
        testtemp::remove_dir(dest);
        Repo repo(sourcetree::root().u8string());
        make_blind_copy(repo, kKindsBase, dest, std::nullopt, blind_strip());
    }
    ~BaseCopy() { testtemp::remove_dir(dest); }
};

const BaseCopy& base_copy() {
    static const BaseCopy copy;
    return copy;
}

// The kept coverage.tsv's hooks, each name to its declared_at cell.
std::map<std::string, std::string> kept_declared_at() {
    const Table coverage = parse_table(kept("coverage.tsv"));
    const size_t name = *coverage.column("name");
    const size_t at = *coverage.column("declared_at");
    std::map<std::string, std::string> out;
    for (size_t r = 0; r < coverage.rows.size(); ++r) out[coverage.cell(r, name)] = coverage.cell(r, at);
    return out;
}

// The kept hits.tsv's rows whose hit is `hit`, in file order, as table rows.
std::vector<std::vector<std::string>> kept_rows_of(const std::string& hit) {
    const Table hits = parse_table(kept("hits.tsv"));
    const size_t h = *hits.column("hit");
    std::vector<std::vector<std::string>> out;
    for (size_t r = 0; r < hits.rows.size(); ++r)
        if (hits.cell(r, h) == hit) out.push_back(hits.rows[r]);
    return out;
}

// The hit lines of the kept seams.tsv.
HitLines kept_hit_lines() {
    const Table seams = parse_table(kept("seams.tsv"));
    const size_t file = *seams.column("hit_file");
    const size_t line = *seams.column("hit_line");
    HitLines out;
    for (size_t r = 0; r < seams.rows.size(); ++r) out.emplace(seams.cell(r, file), std::stoi(seams.cell(r, line)));
    return out;
}

// The rows sort_hit_line gives the hit line `path`:`line` of the base copy,
// as hits.tsv's table rows.
std::vector<std::vector<std::string>> sorted_rows_of(const std::string& path, int line) {
    KindsCopy copy(base_copy().dest);
    return hits_table(sort_hit_line(copy, kept_declared_at(), kept_hit_lines(), path, line)).rows;
}

}  // namespace

TEST_CASE("blind kinds step 4: a selected-> assignment is fake data with no hook, as the kept rows say") {
    // tests/test_app_click.cpp:1044 assigns through selected-> and names no hook word.
    const std::vector<std::vector<std::string>> want = kept_rows_of("tests/test_app_click.cpp:1044");
    REQUIRE(want.size() == 1);
    const std::vector<std::vector<std::string>> got = sorted_rows_of("tests/test_app_click.cpp", 1044);
    CHECK(got == want);
    const Table hits = parse_table(kept("hits.tsv"));
    CHECK(want[0][*hits.column("outcome")] == outcome_name(HitOutcome::FakeData));
}

TEST_CASE("blind kinds step 4: a ScopedHook line whose hook word is on a later line takes that line's rows") {
    // tests/app_state_fixtures.h:165 opens a ScopedHook statement whose hook
    // word, set_view_analyzer_for_test, is on line 166.
    const std::vector<std::vector<std::string>> want = kept_rows_of("tests/app_state_fixtures.h:165");
    REQUIRE(!want.empty());
    const std::vector<std::vector<std::string>> got = sorted_rows_of("tests/app_state_fixtures.h", 165);
    CHECK(got == want);
    const Table hits = parse_table(kept("hits.tsv"));
    for (const auto& r : got) CHECK(r[*hits.column("via")] == "tests/app_state_fixtures.h:166");
}

TEST_CASE("blind kinds steps 4 and 5: members, helpers and wrappers take the rows of the line they belong to") {
    // The recheck plan's own examples: a member and its initialiser in the
    // same struct, a member whose initialiser is in the class's .cpp
    // constructor, a std::optional<ScopedHook> set by .emplace, a function
    // header whose helper returns ScopedHook(<hook>, ...), and a ViewGate
    // wrapper line. Each is followed to the line the kept row's via cell names.
    const std::vector<std::pair<std::string, int>> lines{
        {"tests/test_update_state.cpp", 88},  {"tests/ui/uitest_harness.h", 176}, {"tests/ui/uitest_library.cpp", 1821},
        {"tests/test_app_click.cpp", 785},     {"tests/ui/uitest_details.cpp", 1084}};
    const Table hits = parse_table(kept("hits.tsv"));
    const size_t via = *hits.column("via");
    for (const auto& [path, line] : lines) {
        const std::string hit = path + ":" + std::to_string(line);
        INFO(hit);
        const std::vector<std::vector<std::string>> want = kept_rows_of(hit);
        REQUIRE(!want.empty());
        const std::vector<std::vector<std::string>> got = sorted_rows_of(path, line);
        CHECK(got == want);
        for (const auto& r : got) CHECK(r[via] != hit);
    }
}

TEST_CASE("blind kinds end to end: the copy at the base sorts into the kept hits.tsv, joined.tsv and kinds.md") {
    const Table seams = parse_table(kept("seams.tsv"));
    KindsCopy copy(base_copy().dest);
    size_t hit_lines = 0;
    const std::vector<HitRow> rows = sort_seam_hits(copy, seams, parse_table(kept("coverage.tsv")), hit_lines);
    CHECK(hit_lines == seam_hit_lines(seams));

    // hits.tsv, row for row.
    const Table want_hits = parse_table(kept("hits.tsv"));
    const Table got_hits = parse_table(table_text(hits_table(rows)));
    CHECK(got_hits.columns == want_hits.columns);
    for (size_t r = 0; r < want_hits.rows.size() && r < got_hits.rows.size(); ++r) {
        INFO("hits row " << r + 1 << ": " << want_hits.cell(r, 0));
        CHECK(got_hits.rows[r] == want_hits.rows[r]);
    }
    REQUIRE(got_hits.rows.size() == want_hits.rows.size());

    // joined.tsv, from the sorted rows, with the kept answers and changed cells.
    const Table want_joined = parse_table(kept("joined.tsv"));
    const KindAnswers answers = read_answers(parse_table(kept("answers.tsv")));
    const Table joined = join_tests(seams, rows, parse_table(kept("matched.tsv")), changed_in(want_joined), &answers);
    CHECK(joined.columns == want_joined.columns);
    REQUIRE(joined.rows.size() == want_joined.rows.size());
    for (size_t r = 0; r < want_joined.rows.size(); ++r) {
        INFO("joined row " << r + 1 << ": " << want_joined.cell(r, 0));
        CHECK(joined.rows[r] == want_joined.rows[r]);
    }

    // kinds.md and the printed lines.
    CHECK(file_lines(kinds_markdown(rows, joined)) == file_lines(kept("kinds.md")));
    CHECK(file_lines(kinds_summary(hit_lines, rows) + results_line(joined)) == file_lines(kept("ls3-output.txt")));
}

TEST_CASE("blind kinds: a hits table missing a column is refused") {
    Table t = parse_table(kept("hits.tsv"));
    t.columns[5] = "kind";
    CHECK_THROWS_AS(read_hit_rows(t), std::invalid_argument);
}
