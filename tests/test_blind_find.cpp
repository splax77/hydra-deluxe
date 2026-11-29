// hydra_precheck --find-seams' tables, made from the blind copy of the base
// the script-first recheck read. seams.tsv and coverage.tsv must come back as
// the recheck's kept ones, line for line. file_kinds.tsv must too, but for
// the file kinds the seam finder does not read (seam_finder_reads): those
// come back as skipped rows with the same file count. The kept table graded
// those files with a reader of its own; the C++ mode leaves them unread.
#include "doctest.h"

#include <algorithm>
#include <string>
#include <vector>

#include "blind_test_util.h"
#include "precheck/blind_find.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_seams.h"
#include "precheck/git_text.h"

using namespace precheck;
using blind_test::base_copy;
using blind_test::kept;
using blind_test::repo_file;

namespace {

// The tables of the base copy, found once with this checkout's forms file.
const FoundSeams& found() {
    static const FoundSeams f = find_copy_seams(base_copy().dest, parse_seam_forms(repo_file(kSeamFormsFile)));
    return f;
}

// `got` and `want` hold the same lines; the first line that differs is
// reported with its number.
void check_same_lines(const std::vector<std::string>& got, const std::vector<std::string>& want) {
    CHECK(got.size() == want.size());
    for (size_t i = 0; i < std::min(got.size(), want.size()); ++i) {
        if (got[i] == want[i]) continue;
        INFO("line " << i + 1);
        CHECK(got[i] == want[i]);
        return;
    }
}

}  // namespace

TEST_CASE("blind find: the copy at the base gives back the kept seams.tsv") {
    check_same_lines(split_lines(table_text(found().seams)), split_lines(kept("seams.tsv")));
}

TEST_CASE("blind find: the copy at the base gives back the kept coverage.tsv") {
    check_same_lines(split_lines(table_text(found().coverage)), split_lines(kept("coverage.tsv")));
}

TEST_CASE("blind find: file_kinds.tsv is the kept one, but a kind the seam finder does not read is skipped") {
    const Table want = parse_table(kept("file_kinds.tsv"));
    const Table got = parse_table(table_text(found().file_kinds));
    REQUIRE(got.columns == want.columns);
    REQUIRE(got.rows.size() == want.rows.size());
    const size_t c_kind = *want.column("file_kind");
    const size_t c_state = *want.column("state");
    const size_t c_files = *want.column("files");
    for (size_t r = 0; r < want.rows.size(); ++r) {
        const std::string& kind = want.cell(r, c_kind);
        INFO("file kind: " << kind);
        CHECK(got.cell(r, c_kind) == kind);
        // A kind is "<folder> <suffix>"; the seam finder judges a file by its
        // suffix, so any name with that suffix stands for the kind's files.
        const std::string suffix = kind.substr(kind.rfind(' ') + 1);
        if (seam_finder_reads("file" + suffix)) {
            for (size_t c = 0; c < want.columns.size(); ++c) {
                INFO("column: " << want.columns[c]);
                CHECK(got.cell(r, c) == want.cell(r, c));
            }
            continue;
        }
        CHECK(got.cell(r, c_state) == kSkippedState);
        CHECK(got.cell(r, c_files) == want.cell(r, c_files));
        for (const char* empty : {"no_test", "tests", "hits"}) {
            INFO("column: " << empty);
            CHECK(got.cell(r, *got.column(empty)).empty());
        }
    }
}
