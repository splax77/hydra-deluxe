// hydra_precheck: the derive-once precheck. It reads a git range and lists
// what a reviewer should look at; see docs/agents/derive-once-review.md.
//
//   hydra_precheck [--repo <folder>] [--range <A...B | A..B | commit>]
//                  [--whole-tree] [--rules-at <commit>] [--disable <N[,N...]>]
//   hydra_precheck --list-checks
//   hydra_precheck --code-mask <file>
//   hydra_precheck [--repo <folder>] --tests [range]
//   hydra_precheck [--repo <folder>] --changed-tests [range]
//   hydra_precheck [--repo <folder>] --added-lines [range]
//   hydra_precheck [--repo <folder>] --blind-copy <commit> <dest> [--preamble <file>]
//   hydra_precheck [--repo <folder>] --seams <file>
//   hydra_precheck [--repo <folder>] --grade-seams <copy> <slice ranges> <facts>
//   hydra_precheck [--repo <folder>] --check-bars <folder> [--bars <B1,B2,...>] [--copy <copy>]
//   hydra_precheck [--repo <folder>] --kinds <copy> <seams> <coverage> <matched> <out>
//                  [--answers <file>] [--at <commit>]
//   hydra_precheck [--repo <folder>] --find-seams <copy> <out>
//   hydra_precheck [--repo <folder>] --match-records <copy> <out> [--records-commit <commit>]
//   hydra_precheck --check-facts <copy> <facts>
//   hydra_precheck --check-traces <copy> <kinds.md> <trace file> [<trace file> ...]
//   hydra_precheck --check-traces --format
//   hydra_precheck --facts-format
//   hydra_precheck --check-compare <comparison file> <facts file> <main root>
//   hydra_precheck --made-up-inputs <facts file> <grader output> [<out file>]
//
// --range defaults to main...HEAD and --repo to the current folder. A single
// bare argument is read as the range. It never writes to the repository.
// --tests runs the merge-test picker (test_pick.h) instead of the checks.
// --changed-tests prints, one per line in byte order, each file the range
// touches that test_file and is_cpp (range.h) both accept. A file the range
// deletes is not printed.
// --added-lines prints, one line per file the range's diff touches under
// code_folders() and in byte order, "<file>\t<line>,<line>,..." with the
// lines AddedLines (range.h) reads from the diff, the list empty when the
// range added none to the file. hydra_mutate's gate reads it. It takes no
// --whole-tree, where every line counts and no diff is read.
// --blind-copy writes the blind auditor's copy of a commit (blind_copy.h).
// --seams prints each line of a C++ file, a path under --repo, that a seam
// form finds, as "<line> | <label>, <label>" (blind_seams.h).
// --grade-seams grades a blind auditor's facts file against the seams the
// tests of its slice own, in the copy whose root is <copy>; <slice ranges> is
// one or more <path>:<first>-<last> joined by "," (blind_grade.h). The forms
// are read from --repo.
// --check-bars checks the blind recheck's pass bar on the files in <folder>
// (blind_bars.h) and prints "<bar> pass: <line>" or "<bar> FAIL: <line>" for
// each of --bars, all eight when it is not given. B4 reads its quoted lines
// from the copy whose root is --copy, or else with git in --repo. It exits 1
// when a bar fails.
// --kinds sorts each seam hit of the copy whose root is <copy> into its kind
// of flaw (blind_kinds.h), from the seams, coverage and matched tables, and
// writes hits.tsv, joined.tsv and kinds.md into the folder <out>. It prints
// the kinds summary, and the results line when --answers gives the user's
// answers. With --at, the joined table says which test files changed between
// the base its records were read at and that commit, in --repo.
// --find-seams lists every seam hit of the copy whose root is <copy>
// (blind_find.h) and writes seams.tsv, coverage.tsv and file_kinds.tsv into
// the folder <out>. The forms are read from --repo.
// --match-records joins each old audit record, read in --repo at
// --records-commit (blind_records.h's commit when not given), to its test in
// the copy whose root is <copy>, and writes matched.tsv and unmatched.tsv
// into the folder <out> (blind_match.h).
// --check-facts, --check-traces, --facts-format, --check-compare and
// --made-up-inputs check what a blind auditor wrote, print a format or write
// the made-up-input list (blind_checks.h). Each takes every
// argument after it as its own and exits 2 on a usage error.

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "precheck/blind_bars.h"
#include "precheck/blind_checks.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_find.h"
#include "precheck/blind_grade.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_match.h"
#include "precheck/blind_records.h"
#include "precheck/blind_seams.h"
#include "precheck/blind_strip.h"
#include "precheck/check_rows.h"
#include "precheck/checks.h"
#include "precheck/code_mask.h"
#include "precheck/git_text.h"
#include "precheck/items.h"
#include "precheck/range.h"
#include "precheck/test_pick.h"

namespace {

struct Options {
    std::string repo = ".";
    std::string range = "main...HEAD";
    bool range_given = false;
    bool whole_tree = false;
    std::string rules_at;
    std::vector<std::string> disable;
    std::string code_mask_file;
    bool list_checks = false;
    bool tests = false;
    bool changed_tests = false;
    bool added_lines = false;
    std::vector<std::string> blind_copy;  // the commit and the destination, when given
    std::optional<std::string> preamble;
    std::string seams_file;
    std::vector<std::string> grade_seams;  // the copy, the slice ranges and the facts file, when given
    std::string check_bars;                // the folder of the recheck's files, when given
    std::optional<std::string> bars;       // --bars, "," joined
    std::optional<std::string> copy;       // --copy
    std::vector<std::string> kinds;        // the copy, seams, coverage, matched and out folder, when given
    std::optional<std::string> answers;    // --answers
    std::optional<std::string> at;         // --at
    std::vector<std::string> find_seams;   // the copy and the out folder, when given
    std::vector<std::string> match_records;     // the copy and the out folder, when given
    std::optional<std::string> records_commit;  // --records-commit
    std::string blind_check;               // a blind_checks.h mode's flag, when given
    std::vector<std::string> blind_args;   // every argument after it
    bool help = false;
};

const char* const kUsage =
    "usage: hydra_precheck [--repo <folder>] [--range <A...B | A..B | commit>] [--whole-tree]\n"
    "                      [--rules-at <commit>] [--disable <N[,N...]>]\n"
    "       hydra_precheck --list-checks\n"
    "       hydra_precheck --code-mask <file>\n"
    "       hydra_precheck [--repo <folder>] --tests [range]\n"
    "       hydra_precheck [--repo <folder>] --changed-tests [range]\n"
    "       hydra_precheck [--repo <folder>] --added-lines [range]\n"
    "       hydra_precheck [--repo <folder>] --blind-copy <commit> <dest> [--preamble <file>]\n"
    "       hydra_precheck [--repo <folder>] --seams <file>\n"
    "       hydra_precheck [--repo <folder>] --grade-seams <copy> <slice ranges> <facts>\n"
    "       hydra_precheck [--repo <folder>] --check-bars <folder> [--bars <B1,B2,...>] [--copy <copy>]\n"
    "       hydra_precheck [--repo <folder>] --kinds <copy> <seams> <coverage> <matched> <out>\n"
    "                      [--answers <file>] [--at <commit>]\n"
    "       hydra_precheck [--repo <folder>] --find-seams <copy> <out>\n"
    "       hydra_precheck [--repo <folder>] --match-records <copy> <out> [--records-commit <commit>]\n"
    "       hydra_precheck --check-facts <copy> <facts>\n"
    "       hydra_precheck --check-traces <copy> <kinds.md> <trace file> [<trace file> ...]\n"
    "       hydra_precheck --check-traces --format\n"
    "       hydra_precheck --facts-format\n"
    "       hydra_precheck --check-compare <comparison file> <facts file> <main root>\n"
    "       hydra_precheck --made-up-inputs <facts file> <grader output> [<out file>]\n";

Options parse_options(const std::vector<std::string>& args) {
    Options o;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= args.size()) throw std::invalid_argument(a + " needs a value");
            return args[++i];
        };
        if (precheck::is_blind_check_flag(a)) {
            o.blind_check = a;
            o.blind_args.assign(args.begin() + static_cast<std::ptrdiff_t>(i) + 1, args.end());
            break;
        }
        if (a == "--repo") o.repo = value();
        else if (a == "--range") {
            o.range = value();
            o.range_given = true;
        } else if (a == "--whole-tree") o.whole_tree = true;
        else if (a == "--rules-at") o.rules_at = value();
        else if (a == "--disable") o.disable.push_back(value());
        else if (a == "--code-mask") o.code_mask_file = value();
        else if (a == "--list-checks") o.list_checks = true;
        else if (a == "--tests") o.tests = true;
        else if (a == "--changed-tests") o.changed_tests = true;
        else if (a == "--added-lines") o.added_lines = true;
        else if (a == "--blind-copy") {
            o.blind_copy.push_back(value());
            o.blind_copy.push_back(value());
        } else if (a == "--preamble") o.preamble = value();
        else if (a == "--seams") o.seams_file = value();
        else if (a == "--grade-seams") {
            o.grade_seams.push_back(value());
            o.grade_seams.push_back(value());
            o.grade_seams.push_back(value());
        } else if (a == "--check-bars") o.check_bars = value();
        else if (a == "--bars") o.bars = value();
        else if (a == "--copy") o.copy = value();
        else if (a == "--kinds") {
            for (const char* what : {"copy", "seams", "coverage", "matched", "out"}) {
                (void)what;
                o.kinds.push_back(value());
            }
        } else if (a == "--find-seams") {
            o.find_seams.push_back(value());
            o.find_seams.push_back(value());
        } else if (a == "--answers") o.answers = value();
        else if (a == "--at") o.at = value();
        else if (a == "--match-records") {
            o.match_records.push_back(value());
            o.match_records.push_back(value());
        } else if (a == "--records-commit") o.records_commit = value();
        else if (a == "--help" || a == "-h") o.help = true;
        else if (!a.empty() && a[0] == '-') throw std::invalid_argument(hydra::unknown_option_line(a));
        else if (!o.range_given) {
            o.range = a;
            o.range_given = true;
        } else throw std::invalid_argument("one range only, not also '" + a + "'");
    }
    if (int(o.tests) + int(o.changed_tests) + int(o.added_lines) > 1)
        throw std::invalid_argument("--tests, --changed-tests and --added-lines are three modes; give one");
    if (o.added_lines && o.whole_tree)
        throw std::invalid_argument("--added-lines reads a range's diff; it takes no --whole-tree");
    const bool range_mode = o.tests || o.changed_tests || o.added_lines;
    if (o.preamble && o.blind_copy.empty()) throw std::invalid_argument("--preamble goes with --blind-copy");
    if (!o.blind_copy.empty() && (range_mode || o.range_given || o.whole_tree))
        throw std::invalid_argument("--blind-copy takes a commit and a destination, not a range or another mode");
    if (!o.seams_file.empty() &&
        (range_mode || o.range_given || o.whole_tree || !o.blind_copy.empty()))
        throw std::invalid_argument("--seams takes one file, not a range or another mode");
    if (!o.grade_seams.empty() && (range_mode || o.range_given || o.whole_tree ||
                                   !o.blind_copy.empty() || !o.seams_file.empty()))
        throw std::invalid_argument("--grade-seams takes a copy, slice ranges and a facts file, not a range or another mode");
    if ((o.bars || o.copy) && o.check_bars.empty()) throw std::invalid_argument("--bars and --copy go with --check-bars");
    if (!o.check_bars.empty() && (range_mode || o.range_given || o.whole_tree ||
                                  !o.blind_copy.empty() || !o.seams_file.empty() || !o.grade_seams.empty()))
        throw std::invalid_argument("--check-bars takes a folder, not a range or another mode");
    if ((o.answers || o.at) && o.kinds.empty()) throw std::invalid_argument("--answers and --at go with --kinds");
    if (!o.kinds.empty() && (range_mode || o.range_given || o.whole_tree || !o.blind_copy.empty() ||
                             !o.seams_file.empty() || !o.grade_seams.empty() || !o.check_bars.empty()))
        throw std::invalid_argument("--kinds takes a copy, three tables and a folder, not a range or another mode");
    if (!o.find_seams.empty() && (range_mode || o.range_given || o.whole_tree || !o.blind_copy.empty() ||
                                  !o.seams_file.empty() || !o.grade_seams.empty() || !o.check_bars.empty() ||
                                  !o.kinds.empty() || !o.match_records.empty() || !o.blind_check.empty()))
        throw std::invalid_argument("--find-seams takes a copy and a folder, not a range or another mode");
    if (o.records_commit && o.match_records.empty())
        throw std::invalid_argument("--records-commit goes with --match-records");
    if (!o.match_records.empty() && (range_mode || o.range_given || o.whole_tree || !o.blind_copy.empty() ||
                                     !o.seams_file.empty() || !o.grade_seams.empty() || !o.check_bars.empty() ||
                                     !o.kinds.empty() || !o.blind_check.empty() || !o.find_seams.empty()))
        throw std::invalid_argument("--match-records takes a copy and a folder, not a range or another mode");
    if (!o.blind_check.empty() && (range_mode || o.range_given || o.whole_tree || !o.blind_copy.empty() ||
                                   !o.seams_file.empty() || !o.grade_seams.empty() || !o.check_bars.empty() ||
                                   !o.kinds.empty() || !o.match_records.empty() || !o.find_seams.empty()))
        throw std::invalid_argument(o.blind_check + " takes its own arguments, not a range or another mode");
    return o;
}

std::string read_whole(const std::string& file) {
    std::ifstream in(hydra::os_path(file), std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + file);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// One line per line of `file` (a path under `repo`) that a seam form finds.
int print_seams(const std::string& repo, const std::string& file) {
    const std::vector<precheck::SeamForm> forms =
        precheck::parse_seam_forms(read_whole(hydra::join_folder(repo, precheck::kSeamFormsFile)));
    for (const precheck::SeamHit& h : precheck::find_seams(read_whole(hydra::join_folder(repo, file)), file, forms)) {
        std::cout << h.line << " | ";
        for (size_t i = 0; i < h.labels.size(); ++i) std::cout << (i ? ", " : "") << h.labels[i];
        std::cout << "\n";
    }
    return 0;
}

// The seam grader's report on the facts file `facts`, written for the copy
// whose root is `copy` and the slice `ranges`.
int print_seam_grade(const std::string& repo, const std::string& copy, const std::string& ranges,
                     const std::string& facts) {
    const std::vector<precheck::SeamForm> forms =
        precheck::parse_seam_forms(read_whole(hydra::join_folder(repo, precheck::kSeamFormsFile)));
    const std::vector<precheck::SliceRange> slice = precheck::parse_slice_ranges(ranges);
    std::cout << precheck::grade_report(precheck::grade_seams(copy, slice, facts, forms), slice);
    return 0;
}

// One line per bar of the pass bar, checked on the recheck's files in
// `folder`; 1 when a bar fails.
int print_bars(const Options& o) {
    std::vector<std::string> bars;
    if (o.bars) {
        std::string part;
        for (const char c : *o.bars + ",") {
            if (c != ',') {
                part += c;
                continue;
            }
            if (const std::string name = hydra::trim(part); !name.empty()) bars.push_back(name);
            part.clear();
        }
    } else {
        bars = precheck::bar_names();
    }
    precheck::BarFiles files = precheck::bar_files_in(o.check_bars);
    if (o.copy) files.copy = *o.copy;
    precheck::Repo repo(o.repo);
    bool all = true;
    for (const precheck::BarVerdict& v : precheck::check_bars(files, bars, &repo)) {
        std::cout << v.bar << (v.passed ? " pass: " : " FAIL: ") << v.line << "\n";
        all = all && v.passed;
    }
    return all ? 0 : 1;
}

void write_whole(const std::string& file, const std::string& text) {
    std::ofstream out(hydra::os_path(file), std::ios::binary);
    if (!out) throw std::runtime_error("cannot write " + file);
    out << text;
    if (!out) throw std::runtime_error("cannot write " + file);
}

// The kinds step on the copy and tables `o.kinds` names: the three files in
// its out folder, the summary and, with answers, the results line.
int print_kinds(const Options& o) {
    using namespace precheck;
    const std::string& copy_root = o.kinds[0];
    const std::string& out = o.kinds[4];
    const Table seams = parse_table(read_whole(o.kinds[1]));
    const Table coverage = parse_table(read_whole(o.kinds[2]));
    const Table matched = parse_table(read_whole(o.kinds[3]));
    KindsCopy copy(copy_root);
    size_t hit_lines = 0;
    const std::vector<HitRow> rows = sort_seam_hits(copy, seams, coverage, hit_lines);
    std::optional<KindAnswers> answers;
    if (o.answers) answers = read_answers(parse_table(read_whole(*o.answers)));
    std::optional<std::set<std::string>> changed;
    if (o.at) {
        Repo repo(o.repo);
        changed = changed_since_base(repo, *o.at);
    }
    const Table joined = join_tests(seams, rows, matched, changed, answers ? &*answers : nullptr);
    std::filesystem::create_directories(hydra::os_path(out));
    write_whole(hydra::join_folder(out, "hits.tsv"), table_text(hits_table(rows)));
    write_whole(hydra::join_folder(out, "joined.tsv"), table_text(joined));
    write_whole(hydra::join_folder(out, "kinds.md"), kinds_markdown(rows, joined));
    std::cout << kinds_summary(hit_lines, rows);
    if (answers) std::cout << results_line(joined);
    return 0;
}

// The seam tables of the copy `copy`, written into the folder `out`, and a
// line of what was written.
int print_found_seams(const std::string& repo, const std::string& copy, const std::string& out) {
    using namespace precheck;
    const std::vector<SeamForm> forms = parse_seam_forms(read_whole(hydra::join_folder(repo, kSeamFormsFile)));
    const FoundSeams found = find_copy_seams(copy, forms);
    std::filesystem::create_directories(hydra::os_path(out));
    write_whole(hydra::join_folder(out, "seams.tsv"), table_text(found.seams));
    write_whole(hydra::join_folder(out, "coverage.tsv"), table_text(found.coverage));
    write_whole(hydra::join_folder(out, "file_kinds.tsv"), table_text(found.file_kinds));
    std::cout << "find seams: " << found.seams.rows.size() << " seam rows, " << found.coverage.rows.size()
              << " seam names, " << found.file_kinds.rows.size() << " file kinds\n";
    return 0;
}

// The join of the old audit's records to the copy's tests: matched.tsv and
// unmatched.tsv in the out folder, and a line saying how many rows each holds.
int print_match_records(const Options& o) {
    using namespace precheck;
    Repo repo(o.repo);
    const std::string commit = o.records_commit.value_or(kRecordsCommit);
    const RecordsRead read = read_records(repo, commit, kRecordsFolder);
    CopyTests tests(o.match_records[0]);
    const std::vector<MatchedRecord> rows = match_records(read, tests, repo, repo.resolve_commit(commit), kRecordsFolder);
    const std::vector<MatchedRecord> unmatched = unmatched_rows(rows);
    const std::string& out = o.match_records[1];
    std::filesystem::create_directories(hydra::os_path(out));
    write_whole(hydra::join_folder(out, "matched.tsv"), table_text(matched_table(rows)));
    write_whole(hydra::join_folder(out, "unmatched.tsv"), table_text(matched_table(unmatched)));
    std::cout << "wrote matched.tsv (" << rows.size() << " rows) and unmatched.tsv (" << unmatched.size()
              << " rows) to " << out << "\n";
    return 0;
}

int print_code_mask(const std::string& file) {
    const std::string text = read_whole(file);
    const std::optional<std::string> masked = precheck::code_mask(text, file);
    if (!masked) throw std::runtime_error("--code-mask reads C++ and Python files only, not " + file);
    std::cout << *masked;
    return 0;
}

// The lines the range adds: every line of `files` for a whole-tree run, else
// the diff's.
precheck::AddedLines range_added(const precheck::Repo& repo, const precheck::Range& range,
                                 const std::vector<std::string>& files) {
    return range.whole_tree ? precheck::AddedLines::whole(files)
                            : precheck::AddedLines::from_diff(repo, range.base, range.tip);
}

// The C++ test files the range touches, in AddedLines::files' order.
int print_changed_tests(const precheck::Repo& repo, const precheck::Range& range) {
    const precheck::AddedLines added = range_added(repo, range, precheck::all_files(repo, range.tip));
    for (const std::string& file : added.files())
        if (precheck::test_file(file) && precheck::is_cpp(file)) std::cout << file << "\n";
    return 0;
}

// The lines the range's diff adds, as AddedLines::listing_text gives them.
// parse_options refuses --whole-tree here, so every file has its list.
int print_added_lines(const precheck::Repo& repo, const precheck::Range& range) {
    std::cout << precheck::AddedLines::from_diff(repo, range.base, range.tip).listing_text();
    return 0;
}

int run(const Options& o) {
    using namespace precheck;
    if (o.help) {
        std::cout << kUsage;
        return 0;
    }
    if (o.list_checks) {
        for (size_t i = 0; i < kChecks.size(); ++i) std::cout << (i + 1) << " " << kChecks[i].name << "\n";
        return 0;
    }
    if (!o.code_mask_file.empty()) return print_code_mask(o.code_mask_file);
    if (!o.seams_file.empty()) return print_seams(o.repo, o.seams_file);
    if (!o.grade_seams.empty())
        return print_seam_grade(o.repo, o.grade_seams[0], o.grade_seams[1], o.grade_seams[2]);
    if (!o.check_bars.empty()) return print_bars(o);
    if (!o.kinds.empty()) return print_kinds(o);
    if (!o.find_seams.empty()) return print_found_seams(o.repo, o.find_seams[0], o.find_seams[1]);
    if (!o.match_records.empty()) return print_match_records(o);
    if (!o.blind_check.empty()) return run_blind_check(o.blind_check, o.blind_args, std::cout, std::cerr);

    const std::set<int> disabled = parse_disable(o.disable);
    Repo repo(o.repo);
    if (!o.blind_copy.empty()) {
        const BlindCopyCounts c = make_blind_copy(repo, o.blind_copy[0], o.blind_copy[1], o.preamble, blind_strip());
        std::cout << "blind copy: stripped " << c.stripped << ", copied " << c.copied << ", left out " << c.left_out
                  << "\n";
        return 0;
    }
    const Range range = resolve_range(repo, o.range, o.whole_tree, o.rules_at);
    if (o.tests) {
        for (const std::string& line : pick_lines(pick_tests(repo, range))) std::cout << line << "\n";
        return 0;
    }
    if (o.changed_tests) return print_changed_tests(repo, range);
    if (o.added_lines) return print_added_lines(repo, range);
    const std::vector<std::string> files = all_files(repo, range.tip);
    const AddedLines added = range_added(repo, range, files);

    Items items;
    Context ctx{repo, range, added, files, items, std::cout};
    for (size_t n = 1; n <= kChecks.size(); ++n)
        if (!disabled.count(static_cast<int>(n))) kChecks[n - 1].run(ctx);
    print_rule_warnings(ctx);

    const std::vector<Item> sorted = items.sorted();
    for (const Item& i : sorted) std::cout << item_line(i) << "\n";
    if (!range.whole_tree) {
        const RangeSize size = range_size(repo, range.base, range.tip);
        std::cout << size_line(size) << "\n";
        if (const std::optional<std::string> big = large_range_line(size)) std::cout << *big << "\n";
    }
    std::cout << summary_line(sorted, range) << "\n";
    return 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    hydra::binary_stdio();  // core/winstr.h
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.push_back(hydra::wide_to_utf8(argv[i]));
    try {
        const int code = run(parse_options(args));
        std::cout.flush();
        return code;
    } catch (const std::exception& e) {
        std::cout.flush();
        std::cerr << e.what() << "\n";
        return 1;
    }
}
