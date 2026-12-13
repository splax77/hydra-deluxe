// One owner per rule, checked where a grep can check it. The rows are data,
// in tests/single_owner/rules/ (select_rule_files in engine.cpp says which
// files), and the baselines are in tests/single_owner/baseline.json; the
// engine's loader (engine.h) is their one reader, and tables() below reads
// them once. Each row names a question, the one place that answers it, and
// a pattern for the text that answers it. A matching line anywhere else
// fails here, unless it calls the owner on that same line, or the baseline
// lists it with the fix that will remove it. A baseline entry that no longer
// matches also fails, so the list only shrinks. Each listed line (baseline
// or owner) covers exactly one line of source, so a word-for-word copy of it
// fails too.
//
// This is the one scan of src/, tools/ and tests/. A row covers src/ and
// tools/ unless it names its own scope; the rows about tests (a test that
// recomputes an engine fact, or walks the source tree itself) cover tests/.
// The long-path rules (ADR 0020) are rows here too, so a new one-place rule
// is a new row, not a new walker. The walk itself, and the repo root, come
// from tests/source_tree.h. The clone scan in clones.cpp (ADR 0025) reads the
// same walk for blocks of code pasted into two places. Whether a line
// answers a row is the engine's (engine.cpp); this file holds the cases.
#include "doctest.h"

#include <algorithm>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../audio_chart_fixtures.h"  // write_text_file
#include "../code_lexer.h"
#include "../precheck_fixture.h"
#include "../source_tree.h"
#include "../temp_util.h"
#include "check_scan.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "engine.h"
#include "json.hpp"
#include "listed.h"
#include "rows.h"

namespace fs = std::filesystem;
using namespace single_owner;

namespace {

using json = nlohmann::json;

const RuleTables& tables() {
    static const RuleTables t = load_tables(sourcetree::root());
    return t;
}

}  // namespace

namespace single_owner {

const std::vector<OwnerRule>& rules() { return tables().rules; }
const std::vector<KnownCopy>& known_copies() { return tables().copies; }
const std::vector<KnownClone>& known_clones() { return tables().clones; }

}  // namespace single_owner

namespace {

// Whether `text` names `symbol` as a whole word outside its comments, as
// codelex splits them. A string literal counts as naming it.
bool names_outside_comments(const std::string& text, const std::string& symbol, codelex::Lang lang) {
    if (symbol.empty()) return false;
    for (const codelex::Piece& p : codelex::split(text, lang)) {
        if (p.kind == codelex::Kind::Comment) continue;
        for (size_t at = text.find(symbol, p.begin); at != std::string::npos && at + symbol.size() <= p.end;
             at = text.find(symbol, at + 1)) {
            const size_t end = at + symbol.size();
            if ((at == 0 || !is_word_byte(text[at - 1])) &&
                (end == text.size() || !is_word_byte(text[end])))
                return true;
        }
    }
    return false;
}

// The owner-gone guard: empty when the row's owner_file exists under `root`
// and names owner_symbol (names_outside_comments), else the failure message.
std::string owner_gone(const OwnerRule& r, const fs::path& root) {
    const std::string gone = r.rules_file + ": \"" + r.question +
                             "\": owner gone: name the new owner or retire the row (" +
                             r.owner_file + ", " + r.owner_symbol + ")";
    const fs::path path = root / fs::u8path(r.owner_file);
    if (!fs::is_regular_file(path)) return gone;
    return names_outside_comments(hydra::read_file_text(path.u8string()), r.owner_symbol,
                                  lexer_language(path))
               ? std::string()
               : gone;
}

std::vector<CompiledRule> compile_rules() {
    std::vector<CompiledRule> out;
    for (const OwnerRule& r : rules()) out.push_back(compile_rule(r));
    return out;
}

// The anchor guard: one message per must_match line or owner line that lacks
// the row's anchor. flags_line skips such a line before the regex runs, so an
// anchor that misses one of the row's own examples could hide a real match.
std::vector<std::string> anchor_misses(const OwnerRule& r) {
    std::vector<std::string> out;
    if (r.anchor.empty()) return out;
    std::vector<std::string> lines = r.must_match;
    for (const OwnerLine& o : r.owner_lines) lines.push_back(o.line_text);
    for (const std::string& line : lines)
        if (line.find(r.anchor) == std::string::npos)
            out.push_back(r.rules_file + ": \"" + r.question + "\": anchor \"" + r.anchor +
                          "\" is not in its own example: " + line);
    return out;
}

// The message for line `t` at `where` (file:line) that answers the row's
// question without its owner. Both scans give it.
std::string answers_message(const OwnerRule& rule, const std::string& where, const std::string& t) {
    return where + ": answers \"" + rule.question + "\", which belongs to " + rule.owner + ": " + t +
           rule_suffix(rule.rules_file);
}

// The message for line `t` at `where` that copies a listed line word for word
// after earlier lines used up every entry that lists it.
std::string used_up_message(const OwnerRule& rule, const std::string& where, const std::string& t) {
    return where + ": a second copy of a listed line (each entry covers one line) answers \"" +
           rule.question + "\": " + t + rule_suffix(rule.rules_file);
}

// Whether any entry of `listed` names this question, file and line text.
bool lists_line(const std::vector<ListedLine>& listed, const std::string& question, const std::string& file,
                const std::string& text) {
    for (const ListedLine& l : listed)
        if (l.question == question && l.file == file && l.line_text == text) return true;
    return false;
}

// What `run` throws, or empty when it throws nothing.
template <typename Run>
std::string thrown_message(Run&& run) {
    try {
        run();
    } catch (const std::exception& e) {
        return e.what();
    }
    return {};
}

// Whether `message` names each of `parts`.
bool names_all(const std::string& message, const std::vector<std::string>& parts) {
    for (const std::string& p : parts)
        if (message.find(p) == std::string::npos) return false;
    return true;
}

// How the scan names a baseline entry in its failures: the baseline file's
// name, then the entry (copy_entry_name or clone_entry_name).
std::string baseline_where(const std::string& entry) {
    return fs::u8path(kBaselineFile).filename().u8string() + ": " + entry;
}

// The engine's scan state plus the failures the cases report.
struct RowScan : ScanState {
    std::vector<std::string> problems;
};

RowScan start_row_scan(const std::vector<CompiledRule>& compiled, const std::vector<ListedLine>& listed) {
    return {start_scan(compiled, listed), {}};
}

// The row scan of one file, with each flagged line no listed line took
// turned into a failure.
void scan_rows(RowScan& s, const std::string& rel, bool py, std::istream& in) {
    scan_file(s, rel, py, in, [&](const RowHit& h) {
        if (h.take == Take::taken) return;
        const OwnerRule& rule = *s.compiled[h.rule_index].rule;
        const std::string where = rel + ":" + std::to_string(h.line);
        if (h.take == Take::used_up)
            s.problems.push_back(used_up_message(rule, where, h.text));
        else
            s.problems.push_back(answers_message(rule, where, h.text));
    });
}

}  // namespace

TEST_CASE("single-owner listed lines each cover one line of source") {
    // The real rows' listed lines. Some rows list one line twice, because the
    // owner holds it twice; the first entry is listed once more, as a row that
    // names its owner line twice would list it, so a repeat is always there.
    std::vector<ListedLine> listed = listed_lines(rules(), known_copies());
    REQUIRE_FALSE(listed.empty());
    const ListedLine repeated = listed.front();
    listed.push_back(repeated);
    std::vector<bool> used(listed.size(), false);
    // N identical entries cover N identical lines, and no more.
    for (size_t i = 0; i < listed.size(); ++i) {
        if (used[i]) continue;  // taken with an earlier identical entry
        const ListedLine& l = listed[i];
        size_t entries = 0;
        for (const ListedLine& m : listed)
            if (m.question == l.question && m.file == l.file && m.line_text == l.line_text) ++entries;
        INFO(l.question << " in " << l.file << ": " << l.line_text << " (" << entries << " entries)");
        for (size_t k = 0; k < entries; ++k)
            CHECK(take_listed_line(listed, used, l.question, l.file, l.line_text) == Take::taken);
        CHECK(take_listed_line(listed, used, l.question, l.file, l.line_text) == Take::used_up);
    }
    // The same text in another real file, or under another real question, is
    // no entry's line.
    const ListedLine& first = listed.front();
    bool other_file = false, other_question = false;
    for (const ListedLine& l : listed) {
        if (lists_line(listed, first.question, l.file, first.line_text)) continue;
        CHECK(take_listed_line(listed, used, first.question, l.file, first.line_text) == Take::unlisted);
        other_file = true;
        break;
    }
    for (const OwnerRule& r : rules()) {
        if (lists_line(listed, r.question, first.file, first.line_text)) continue;
        CHECK(take_listed_line(listed, used, r.question, first.file, first.line_text) == Take::unlisted);
        other_question = true;
        break;
    }
    CHECK(other_file);
    CHECK(other_question);
}

TEST_CASE("single-owner rules match their own examples") {
    for (const CompiledRule& c : compile_rules()) {
        for (const std::string& miss : anchor_misses(*c.rule)) {
            INFO(miss);
            CHECK(false);
        }
        for (const std::string& line : c.rule->must_match) {
            INFO(c.rule->question << " should flag: " << line);
            CHECK(flags_line(c, line));
        }
        for (const std::string& line : c.rule->must_not_match) {
            INFO(c.rule->question << " should not flag: " << line);
            CHECK_FALSE(flags_line(c, line));
        }
        for (const OwnerLine& o : c.rule->owner_lines) {
            INFO(c.rule->question << " owner line the rule does not flag: " << o.line_text);
            CHECK(flags_line(c, o.line_text));
            CHECK_FALSE(o.why.empty());
        }
    }
    // Every baseline entry names a real rule, and every question is unique.
    std::set<std::string> questions;
    for (const OwnerRule& r : rules()) {
        INFO("question listed twice: " << r.question);
        CHECK(questions.insert(r.question).second);
    }
    for (const KnownCopy& c : known_copies()) {
        INFO("baseline entry names no rule: " << c.question);
        CHECK(questions.count(c.question) == 1);
    }
}

TEST_CASE("single-owner rules hold across src/, tools/ and tests/") {
    const fs::path root = sourcetree::root();
    const std::vector<CompiledRule> compiled = compile_rules();
    const std::vector<ListedLine> listed = listed_lines(rules(), known_copies());
    RowScan scan = start_row_scan(compiled, listed);
    std::vector<std::string> scanned;
    sourcetree::for_each_source_file([&](const fs::path& path, const std::string& rel) {
            const std::optional<codelex::Lang> lang = walk_language(rel);
            if (!lang) return;
            scanned.push_back(rel);
            std::ifstream in(path);
            scan_rows(scan, rel, *lang == codelex::Lang::Python, in);
    });
    // A function-scoped rule found its function exactly once; a renamed or
    // moved function would otherwise leave the rule checking nothing.
    for (size_t ci = 0; ci < compiled.size(); ++ci) {
        const OwnerRule& rule = *compiled[ci].rule;
        if (rule.function.empty()) continue;
        INFO(rule.question << ": \"" << rule.function << "\" in " << rule.function_file
                           << rule_suffix(rule.rules_file));
        CHECK(scan.functions_found[ci] == 1);
    }
    // A rule scoped to single files names files that exist; a renamed one
    // would otherwise leave the rule checking nothing.
    for (const CompiledRule& c : compiled) {
        for (const std::string& s : c.rule->scope) {
            if (s.find('/') == std::string::npos) continue;
            INFO(c.rule->question << ": scoped to " << s << rule_suffix(c.rule->rules_file));
            CHECK(fs::is_regular_file(root / fs::u8path(s)));
        }
    }
    // The scan read every file git lists under each walked folder that is on
    // disk and that walk_language reads, and no other, so a folder or file the
    // walk dropped names itself here.
    std::set<std::string> expected;
    for (const char* sub : sourcetree::kWalkedFolders)
        for (const std::string& rel : sourcetree::git_listed(root, sub))
            if (walk_language(rel) && fs::is_regular_file(root / fs::u8path(rel))) expected.insert(rel);
    const std::set<std::string> read_once(scanned.begin(), scanned.end());
    CHECK(read_once.size() == scanned.size());  // each file read once
    for (const std::string& rel : expected) {
        INFO("the scan never read " << rel);
        CHECK(read_once.count(rel) == 1);
    }
    for (const std::string& rel : read_once) {
        INFO("the scan read a file git does not list under a walked folder: " << rel);
        CHECK(expected.count(rel) == 1);
    }
    check_scan(scan.problems, listed, scan.used);
}

namespace {

// A real row's owner file, as it is, with the edit a coder might make: a
// word-for-word copy of the row's first owner line, then one of the row's own
// must_match lines, both added at the end.
struct OwnerFileEdit {
    const OwnerRule* rule;
    std::string file;         // the first owner line's file, repo-relative
    bool py;                  // the walk reads it as Python
    std::string owner_line;   // that owner line, trimmed
    std::string answer_line;  // the must_match line, as the row gives it
    std::string text;         // the file as it is, ending in a newline
    int lines;                // the lines `text` holds
};

// The edit for every real row it fits: a row with owner lines and no
// function, whose first owner line sits in a file the walk reads for the
// row and in its scope, and which has a must_match line the scan reads (not a
// skipped comment) that no entry lists for that file.
std::vector<OwnerFileEdit> owner_file_edits(const std::vector<ListedLine>& listed) {
    std::vector<OwnerFileEdit> out;
    for (const OwnerRule& r : rules()) {
        if (r.owner_lines.empty() || !r.function.empty()) continue;
        const std::string& file = r.owner_lines.front().file;
        bool reads_freely = false;
        for (const std::string& o : r.owner_files) reads_freely = reads_freely || o == file;
        for (const Exempt& x : r.exempt) reads_freely = reads_freely || x.file == file;
        if (reads_freely || !walk_reads_for(r, file) || !in_scope(r, file.substr(0, file.find('/')), file))
            continue;
        const codelex::Lang lang = lexer_language(fs::u8path(file));
        const std::string& owner_line = r.owner_lines.front().line_text;
        if (skipped_comment_line(owner_line, lang) && !r.scan_comments) continue;
        std::string answer_line;
        for (const std::string& m : r.must_match) {
            const std::string t = hydra::trim(m);
            if (skipped_comment_line(t, lang) && !r.scan_comments) continue;
            if (lists_line(listed, r.question, file, t)) continue;
            answer_line = m;
            break;
        }
        if (answer_line.empty()) continue;
        std::string text = hydra::read_file_text((sourcetree::root() / fs::u8path(file)).u8string());
        if (!text.empty() && text.back() != '\n') text += '\n';
        int lines = 0;
        for (const char ch : text) lines += ch == '\n' ? 1 : 0;
        out.push_back({&r, file, lang == codelex::Lang::Python, owner_line, answer_line, text, lines});
    }
    return out;
}

}  // namespace

// The hit sink and the row scan's messages, on real owner files: every line
// of the file as it is takes an entry; the copy finds every entry that lists
// it used up; the must_match line is unlisted. With the owner line deleted
// instead, an entry that lists it is left unused, which the scan's end
// (check_scan) reports as stale.
TEST_CASE("single-owner: the row scan flags a copied owner line and a new answer in a real owner file") {
    const std::vector<ListedLine> listed = listed_lines(rules(), known_copies());
    const std::vector<OwnerFileEdit> edits = owner_file_edits(listed);
    CHECK_FALSE(edits.empty());
    for (const OwnerFileEdit& e : edits) {
        const OwnerRule& rule = *e.rule;
        INFO(rule.question << " in " << e.file << rule_suffix(rule.rules_file));
        const std::vector<CompiledRule> compiled = {compile_rule(rule)};
        const std::string edited = e.text + e.owner_line + "\n" + e.answer_line + "\n";
        const std::string answer = hydra::trim(e.answer_line);

        ScanState state = start_scan(compiled, listed);
        std::istringstream in(edited);
        std::vector<RowHit> hits;
        scan_file(state, e.file, e.py, in, [&](const RowHit& h) { hits.push_back(h); });
        CHECK(hits.size() >= 3);  // the owner line itself, the copy, the answer
        if (hits.size() < 3) continue;
        for (size_t i = 0; i + 2 < hits.size(); ++i) {
            const RowHit& h = hits[i];
            INFO("line " << h.line << ": " << h.text);
            CHECK(h.rule_index == 0);
            CHECK(h.line <= e.lines);
            CHECK(h.take == Take::taken);
            CHECK(h.listed_index.has_value());
            if (!h.listed_index.has_value()) continue;
            const ListedLine& l = listed[*h.listed_index];
            CHECK(l.question == rule.question);
            CHECK(l.file == e.file);
            CHECK(l.line_text == h.text);
        }
        const RowHit& copy = hits[hits.size() - 2];
        CHECK(copy.line == e.lines + 1);
        CHECK(copy.text == e.owner_line);
        CHECK(copy.take == Take::used_up);
        CHECK_FALSE(copy.listed_index.has_value());
        const RowHit& added = hits.back();
        CHECK(added.line == e.lines + 2);
        CHECK(added.text == answer);
        CHECK(added.take == Take::unlisted);
        CHECK_FALSE(added.listed_index.has_value());

        // The same edit through the scan's own sink gives exactly two
        // failures, each naming the file and line, the row's question, the
        // line's text and the rules file.
        RowScan scan = start_row_scan(compiled, listed);
        std::istringstream again(edited);
        scan_rows(scan, e.file, e.py, again);
        const std::string copy_at = e.file + ":" + std::to_string(e.lines + 1);
        const std::string answer_at = e.file + ":" + std::to_string(e.lines + 2);
        CHECK(scan.problems == std::vector<std::string>{used_up_message(rule, copy_at, e.owner_line),
                                                        answers_message(rule, answer_at, answer)});
        if (scan.problems.size() == 2) {
            CHECK(names_all(scan.problems[0], {copy_at + ":", rule.question, e.owner_line, rule.rules_file}));
            CHECK(names_all(scan.problems[1], {answer_at + ":", rule.question, answer, rule.rules_file}));
        }

        std::istringstream lines_in(e.text);
        std::string without, line;
        bool dropped = false;
        while (std::getline(lines_in, line)) {
            if (!dropped && hydra::trim(line) == e.owner_line) {
                dropped = true;
                continue;
            }
            without += line + "\n";
        }
        CHECK(dropped);
        if (!dropped) continue;
        ScanState after = start_scan(compiled, listed);
        std::istringstream without_in(without);
        scan_file(after, e.file, e.py, without_in, [](const RowHit&) {});
        int unused = 0;
        for (size_t i = 0; i < listed.size(); ++i) {
            const ListedLine& l = listed[i];
            if (l.question == rule.question && l.file == e.file && l.line_text == e.owner_line && !after.used[i])
            {
                ++unused;
                CHECK(names_all(stale_message(l), {l.stale, e.file, e.owner_line, rule.rules_file}));
            }
        }
        CHECK(unused == 1);
    }
}

namespace {

// The made-up answer each code file in the walk fixture holds.
const char* const kWalkAnswer = "x = made_up(3)\n";

// Makes a fresh git repo in the temp folder `name` and returns its path. It
// holds a committed code file and markdown file (tools/kept.py,
// notes/kept.md), a new file of each kind nobody has added (tools/new.py,
// notes/new.md), and a file of each kind in a folder git ignores
// (tools/vendor/ignored.py, tools/vendor/ignored.md).
std::string make_walk_fixture(const std::string& name) {
    using namespace precheck_fixture;
    const std::string dir = testtemp::temp_dir(name);
    testtemp::remove_dir(dir);
    fs::create_directories(hydra::os_path(dir));
    fixture_git(dir, {"init", "-q", "-b", "main"});
    write_fixture_file(dir, ".gitignore", "tools/vendor/\n");
    write_fixture_file(dir, "tools/kept.py", kWalkAnswer);
    write_fixture_file(dir, "notes/kept.md", "# Kept\n");
    commit_all(dir, "kept");
    write_fixture_file(dir, "tools/vendor/ignored.py", kWalkAnswer);
    write_fixture_file(dir, "tools/vendor/ignored.md", "# Ignored\n");
    write_fixture_file(dir, "tools/new.py", kWalkAnswer);
    write_fixture_file(dir, "notes/new.md", "# New\n");
    return dir;
}

}  // namespace

TEST_CASE("single-owner: the walk reads committed and new files, never ignored ones") {
    const std::string dir = make_walk_fixture("single_owner_walk_git");

    OwnerRule r;
    r.question = "Is this a made-up question?";
    r.owner = "made_up in src/a.cpp";
    r.rules_file = "rules/made_up.json";
    r.pattern = "made_up\\(";
    r.anchor = "made_up(";
    r.language = "py";
    const std::vector<CompiledRule> compiled = {compile_rule(r)};
    const std::vector<ListedLine> listed;
    RowScan scan = start_row_scan(compiled, listed);
    std::vector<std::string> visited;
    sourcetree::for_each_source_file(fs::path(hydra::os_path(dir)), [&](const fs::path& path,
                                                                         const std::string& rel) {
        visited.push_back(rel);
        const std::optional<codelex::Lang> lang = walk_language(rel);
        if (!lang) return;
        std::ifstream in(path);
        scan_rows(scan, rel, *lang == codelex::Lang::Python, in);
    });
    std::ostringstream seen;
    for (const std::string& rel : visited) seen << "visited " << rel << "\n";
    for (const std::string& p : scan.problems) seen << "flagged " << p << "\n";
    INFO(seen.str());
    CHECK(visited ==std::vector<std::string>{"tools/kept.py", "tools/new.py"});
    // Each visited file's answer is flagged once, in the scan's own words
    // (answers_message), at its file and line.
    const std::string answer = hydra::trim(kWalkAnswer);
    CHECK(scan.problems == std::vector<std::string>{answers_message(r, "tools/kept.py:1", answer),
                                                    answers_message(r, "tools/new.py:1", answer)});
    testtemp::remove_dir(dir);

    // A folder outside any git repo, and a repo with no files to read, fail
    // loudly, naming the folder. The walk passes on its lister's words: git's
    // own failure from git_listed outside a repo, and source_files' refusal
    // of an empty list in a repo where git_listed itself succeeds.
    const std::string plain = testtemp::temp_dir("single_owner_walk_plain");
    const fs::path plain_root = fs::path(hydra::os_path(plain));
    const auto walk_error = [&] {
        return thrown_message(
            [&] { sourcetree::for_each_source_file(plain_root, [](const fs::path&, const std::string&) {}); });
    };
    const std::string outside = walk_error();
    INFO(outside);
    CHECK_FALSE(outside.empty());
    CHECK(outside ==
          thrown_message([&] { (void)sourcetree::git_listed(plain_root, sourcetree::kWalkedFolders[0]); }));
    CHECK(names_all(outside, {plain_root.u8string()}));
    precheck_fixture::fixture_git(plain, {"init", "-q", "-b", "main"});
    std::vector<std::string> listed_in_empty = {"not called"};
    const std::string lister_error = thrown_message(
        [&] { listed_in_empty = sourcetree::git_listed(plain_root, sourcetree::kWalkedFolders[0]); });
    INFO(lister_error);
    CHECK(lister_error.empty());
    CHECK(listed_in_empty.empty());
    const std::string no_files = walk_error();
    INFO(no_files);
    CHECK_FALSE(no_files.empty());
    CHECK(no_files != outside);
    CHECK(no_files == thrown_message([&] { (void)sourcetree::source_files(plain_root); }));
    CHECK(names_all(no_files, {plain_root.u8string()}));
    testtemp::remove_dir(plain);
}

TEST_CASE("single-owner: the walk lists a staged file with the committed and new ones") {
    const std::string dir = make_walk_fixture("source_tree_staged");
    // A file added to git's index but not yet committed.
    precheck_fixture::write_fixture_file(dir, "tools/staged.py", kWalkAnswer);
    precheck_fixture::fixture_git(dir, {"add", "--", "tools/staged.py"});
    const fs::path root = fs::path(hydra::os_path(dir));
    CHECK(sourcetree::source_files(root) ==
          std::vector<std::string>{"tools/kept.py", "tools/new.py", "tools/staged.py"});
    CHECK(sourcetree::git_listed(root, "notes") == std::vector<std::string>{"notes/kept.md", "notes/new.md"});
    testtemp::remove_dir(dir);
}

TEST_CASE("single-owner: select_rule_files picks the rules files from a path list") {
    // An area file, a file one folder down, a .txt and a file two folders
    // down, given out of order; the names come back in byte order, so an
    // upper-case name sorts first.
    const std::vector<std::string> paths = {"ui.json",          "app/topic.json", "app/notes.txt",
                                            "app/deep/row.json", "app.json",       "Area.json"};
    CHECK(select_rule_files(paths) == std::vector<std::string>{"rules/Area.json", "rules/app.json",
                                                               "rules/app/topic.json",
                                                               "rules/ui.json"});
    CHECK(select_rule_files({}).empty());
}

namespace {

// The row scan of one single file the walk does not read for this row: `rel`
// names it, and its extension picks the language its comments are read in
// (lexer_language); `in` reads its text. No listed line covers such a file,
// so each flagged line is a problem. Comment lines are skipped as the walk
// skips them, unless the row sets scan_comments.
void scan_single_file(const CompiledRule& c, const std::string& rel, std::istream& in,
                      std::vector<std::string>& problems) {
    const codelex::Lang lang = lexer_language(fs::u8path(rel));
    std::string line;
    int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        const std::string t = hydra::trim(line);
        if (t.empty()) continue;
        if (skipped_comment_line(t, lang) && !c.rule->scan_comments) continue;
        if (flags_line(c, line))
            problems.push_back(answers_message(*c.rule, rel + ":" + std::to_string(lineno), t));
    }
}

}  // namespace

// A row scoped to a single file the walk does not read for it (a workflow, the
// installer script, a .ps1 under tools/) is checked here, with the same
// verdict.
TEST_CASE("single-owner rules hold in the single files outside the walk") {
    std::vector<std::string> problems;
    int files_read = 0;
    for (const CompiledRule& c : compile_rules()) {
        for (const std::string& s : c.rule->scope) {
            if (s.find('/') == std::string::npos || walk_reads_for(*c.rule, s)) continue;
            std::ifstream in(sourcetree::root() / fs::u8path(s));
            INFO(c.rule->question << ": scoped to " << s << rule_suffix(c.rule->rules_file));
            CHECK(in.good());
            if (!in.good()) continue;
            scan_single_file(c, s, in, problems);
            ++files_read;
        }
    }
    // Real rows name such files (the installer script and the workflows in
    // rules/root.json, the fuzz scripts in rules/parse.json), so a case that
    // read none checked nothing: the rows lost those scopes, or the walk now
    // claims files it never reads.
    INFO("no row's single file outside the walk was read");
    CHECK(files_read > 0);
    std::ostringstream report;
    for (const std::string& p : problems) report << p << "\n";
    INFO(report.str());
    CHECK(problems.empty());
}

TEST_CASE("single-owner: a row scoped to a file the walk does not read is read here") {
    // Every file git lists in the repo, against the walk's own list
    // (source_files), for the first real C++ row. A file the walk reads is
    // one the walk visits, in the language its extension names
    // (lexer_language), and the C++ rows read it exactly when that language
    // is C++. A file the walk does not read is read for no row, so only the
    // single-files case reads it.
    const OwnerRule* cpp_row = nullptr;
    for (const OwnerRule& r : rules())
        if (r.language.empty() && cpp_row == nullptr) cpp_row = &r;
    REQUIRE(cpp_row != nullptr);
    const fs::path root = sourcetree::root();
    const std::vector<std::string> walked_list = sourcetree::source_files(root);
    const std::set<std::string> walked(walked_list.begin(), walked_list.end());
    std::ostringstream wrong;
    bool cpp_read = false, not_read = false;
    for (const std::string& f : sourcetree::git_listed(root, ".")) {
        const std::optional<codelex::Lang> lang = walk_language(f);
        const bool for_cpp = walk_reads_for(*cpp_row, f);
        if (!lang) {
            not_read = true;
            if (for_cpp) wrong << f << ": the walk does not read it, but a row is read there\n";
            continue;
        }
        cpp_read = cpp_read || for_cpp;
        if (walked.count(f) == 0) wrong << f << ": read for a row, but the walk never visits it\n";
        if (*lang != lexer_language(fs::u8path(f))) wrong << f << ": read in another language than its own\n";
        if (for_cpp != (*lang == codelex::Lang::Cpp)) wrong << f << ": read for rows of the wrong language\n";
    }
    INFO(wrong.str());
    CHECK(wrong.str().empty());
    // The repo holds both kinds: C++ under src/, and files the walk skips,
    // such as the workflows under .github/.
    CHECK(cpp_read);
    CHECK(not_read);

    // C++ (and a file codelex does not know) skips "//" lines only; the other
    // languages skip what codelex calls a comment.
    CHECK(skipped_comment_line("// x", codelex::Lang::Cpp));
    CHECK_FALSE(skipped_comment_line("/* x */", codelex::Lang::Cpp));
    CHECK(skipped_comment_line("# x", codelex::Lang::PowerShell));
    CHECK_FALSE(skipped_comment_line("x # y", codelex::Lang::Yaml));

    // Each real row scoped to a real file outside the walk, on that file as
    // it is with two lines added at the end: one of the row's must_match lines
    // as code, then the same line behind the file's comment mark. Only the
    // code line is a new failure, unless the row reads comments too; then
    // both are.
    int edited = 0;
    for (const OwnerRule& r : rules()) {
        for (const std::string& s : r.scope) {
            // A row that already reads comments has no comment-blind verdict to check.
            if (s.find('/') == std::string::npos || walk_reads_for(r, s) || r.scan_comments) continue;
            const codelex::Lang lang = lexer_language(fs::u8path(s));
            const std::string mark = lang == codelex::Lang::Cpp ? "// " : "# ";
            OwnerRule with_comments = r;
            with_comments.scan_comments = true;
            const CompiledRule plain = compile_rule(r), comments = compile_rule(with_comments);
            std::string code_line;
            for (const std::string& m : r.must_match) {
                const std::string t = hydra::trim(m);
                if (skipped_comment_line(t, lang) || !flags_line(plain, mark + t)) continue;
                code_line = m;
                break;
            }
            if (code_line.empty()) continue;
            const std::string code = hydra::trim(code_line), commented = mark + code;
            INFO(r.question << ": scoped to " << s << rule_suffix(r.rules_file) << ", adding: " << code);
            CHECK(skipped_comment_line(commented, lang));
            if (!skipped_comment_line(commented, lang)) continue;
            std::string text = hydra::read_file_text((sourcetree::root() / fs::u8path(s)).u8string());
            if (!text.empty() && text.back() != '\n') text += '\n';
            int lines = 0;
            for (const char ch : text) lines += ch == '\n' ? 1 : 0;
            const std::string added = text + code_line + "\n" + commented + "\n";
            const auto problems_in = [&](const CompiledRule& c, const std::string& body) {
                std::vector<std::string> problems;
                std::istringstream in(body);
                scan_single_file(c, s, in, problems);
                return problems;
            };
            std::vector<std::string> expected = problems_in(plain, text);
            expected.push_back(answers_message(r, s + ":" + std::to_string(lines + 1), code));
            CHECK(problems_in(plain, added) == expected);
            expected = problems_in(comments, text);
            expected.push_back(answers_message(r, s + ":" + std::to_string(lines + 1), code));
            expected.push_back(answers_message(r, s + ":" + std::to_string(lines + 2), commented));
            CHECK(problems_in(comments, added) == expected);
            ++edited;
        }
    }
    CHECK(edited > 0);
}

TEST_CASE("single-owner: every row's owner is still where the row says") {
    // The loader read every rules file git lists in the rules folder, each
    // with all of its rows, so a file or row it dropped names itself here.
    const fs::path root = sourcetree::root();
    const std::vector<std::pair<std::string, fs::path>> files = rule_files(root / fs::u8path(kRulesDir));
    std::set<std::string> loaded_files;
    for (const auto& f : files) loaded_files.insert(f.first);
    const std::string rules_prefix = std::string(kRulesDir) + "/";
    const std::vector<std::string> listed_rules = sourcetree::git_listed(root, kRulesDir);
    REQUIRE_FALSE(listed_rules.empty());
    for (const std::string& rel : listed_rules) {
        INFO("a file in the rules folder the loader does not read: " << rel);
        CHECK(rel.rfind(rules_prefix, 0) == 0);
        if (rel.rfind(rules_prefix, 0) != 0) continue;
        CHECK(loaded_files.count("rules/" + rel.substr(rules_prefix.size())) == 1);
    }
    for (const auto& f : files) {
        const json doc = json::parse(hydra::read_file_text(f.second.u8string()));
        size_t loaded = 0;
        for (const OwnerRule& r : rules()) loaded += r.rules_file == f.first ? 1 : 0;
        INFO(f.first << ": rows in the file against rows loaded");
        CHECK(loaded == doc.at("rules").size());
    }
    for (const OwnerRule& r : rules()) {
        INFO(r.question << " comes from a file the loader does not list: " << r.rules_file);
        CHECK(loaded_files.count(r.rules_file) == 1);
    }
    std::ostringstream gone;
    for (const OwnerRule& r : rules()) {
        const std::string message = owner_gone(r, sourcetree::root());
        if (!message.empty()) gone << message << "\n";
    }
    INFO(gone.str());
    CHECK(gone.str().empty());
}

TEST_CASE("single-owner: the owner-gone guard fails when a real owner file loses its name") {
    // The first real row whose owner file is read in each language
    // (lexer_language), its owner file copied into a scratch checkout. Only
    // the file as it is keeps the owner; the same file with every line
    // commented out, or with the name only part of a longer word, and a
    // checkout without the file, each fail naming the row and its owner.
    const std::string dir = testtemp::temp_dir("single_owner_owner_gone");
    testtemp::remove_dir(dir);
    const fs::path scratch_root = fs::path(hydra::os_path(dir));
    std::map<codelex::Lang, const OwnerRule*> first_of;
    for (const OwnerRule& r : rules())
        if (!r.owner_symbol.empty()) first_of.emplace(lexer_language(fs::u8path(r.owner_file)), &r);
    // Most owners are C++ files under src/, so a case without one checked
    // the guard on none of them.
    REQUIRE(first_of.count(codelex::Lang::Cpp) == 1);
    for (const auto& entry : first_of) {
        const codelex::Lang lang = entry.first;
        const OwnerRule& r = *entry.second;
        INFO(r.question << rule_suffix(r.rules_file) << ": " << r.owner_file << ", " << r.owner_symbol);
        const std::string text = hydra::read_file_text((sourcetree::root() / fs::u8path(r.owner_file)).u8string());
        CHECK(owner_gone(r, sourcetree::root()).empty());
        CHECK(names_outside_comments(text, r.owner_symbol, lang));

        // The line comment mark of the owner file's language.
        const std::string mark =
            lang == codelex::Lang::Cpp || lang == codelex::Lang::TypeScript ? "// " : "# ";
        std::string commented, line;
        std::istringstream in(text);
        while (std::getline(in, line)) commented += mark + line + "\n";
        const std::vector<std::string> without_name = {
            commented, hydra::replace_all(text, r.owner_symbol, r.owner_symbol + "_x"),
            hydra::replace_all(text, r.owner_symbol, "x_" + r.owner_symbol)};

        const fs::path copied = scratch_root / fs::u8path(r.owner_file);
        fs::create_directories(copied.parent_path());
        const std::string copied_utf8 = dir + "\\" + r.owner_file;
        audiochart::write_text_file(copied_utf8, text);
        CHECK(owner_gone(r, scratch_root).empty());
        const std::vector<std::string> names = {r.rules_file, r.question, r.owner_file, r.owner_symbol};
        for (const std::string& edited : without_name) {
            CHECK_FALSE(names_outside_comments(edited, r.owner_symbol, lang));
            audiochart::write_text_file(copied_utf8, edited);
            const std::string gone = owner_gone(r, scratch_root);
            INFO(gone);
            CHECK(names_all(gone, names));
        }
        fs::remove(copied);
        const std::string gone = owner_gone(r, scratch_root);
        INFO(gone);
        CHECK(names_all(gone, names));
    }
    testtemp::remove_dir(dir);
}

TEST_CASE("single-owner: the loader refuses a real row with a field missing, misspelled or wrong") {
    // The first row of the first real rules file, then the same row with one
    // edit each. Each failure names the rules file, the row and the field.
    const std::vector<std::pair<std::string, fs::path>> files =
        rule_files(sourcetree::root() / fs::u8path(kRulesDir));
    REQUIRE_FALSE(files.empty());
    const std::string& name = files.front().first;
    const json doc = json::parse(hydra::read_file_text(files.front().second.u8string()));
    REQUIRE_FALSE(doc.at("rules").empty());
    const json& row = doc.at("rules").at(0);
    const std::string question = row.at("question").get<std::string>();
    INFO(name << ": " << question);
    CHECK(parse_rule(row, name, 0).question == question);

    json missing = row;
    missing.erase("date");
    CHECK(names_all(thrown_message([&] { parse_rule(missing, name, 0); }), {name, question, "\"date\""}));
    json typo = row;
    typo["must_macth"] = json::array();
    CHECK(names_all(thrown_message([&] { parse_rule(typo, name, 0); }), {name, question, "\"must_macth\""}));
    json language = row;
    language["language"] = "rb";
    CHECK(names_all(thrown_message([&] { parse_rule(language, name, 0); }), {name, question, "\"rb\""}));
    // A row with no question is named by its place in the file, counted from 1.
    json no_question = row;
    no_question.erase("question");
    CHECK(names_all(thrown_message([&] { parse_rule(no_question, name, 2); }),
                    {name, "row 3", "\"question\""}));
}

TEST_CASE("single-owner: a row in an area's folder is loaded and named by its path") {
    // A real area file (rules/<area>.json) and a real topic file
    // (rules/<area>/<topic>.json), copied to the same places in a scratch
    // rules folder.
    const std::vector<std::pair<std::string, fs::path>> files =
        rule_files(sourcetree::root() / fs::u8path(kRulesDir));
    const std::pair<std::string, fs::path>* area = nullptr;
    const std::pair<std::string, fs::path>* topic = nullptr;
    for (const auto& f : files) {
        const auto slashes = std::count(f.first.begin(), f.first.end(), '/');
        if (slashes == 1 && area == nullptr) area = &f;
        if (slashes == 2 && topic == nullptr) topic = &f;
    }
    REQUIRE(area != nullptr);
    REQUIRE(topic != nullptr);
    const std::string prefix = "rules/";
    REQUIRE(area->first.rfind(prefix, 0) == 0);
    REQUIRE(topic->first.rfind(prefix, 0) == 0);
    const std::string dir = testtemp::temp_dir("single_owner_rules");
    testtemp::remove_dir(dir);
    // Each copied file's rows, by question, in the order the loader gives
    // them: by name, so the two files come back in byte order.
    std::vector<std::pair<std::string, std::string>> expected;  // rules file, question
    const std::string topic_rel = topic->first.substr(prefix.size());
    json topic_doc;
    for (const auto* f : {area, topic}) {
        const std::string rel = f->first.substr(prefix.size());
        const std::string text = hydra::read_file_text(f->second.u8string());
        fs::create_directories((fs::path(hydra::os_path(dir)) / fs::u8path(rel)).parent_path());
        audiochart::write_text_file(dir + "\\" + rel, text);
        const json doc = json::parse(text);
        if (f == topic) topic_doc = doc;
        for (const json& row : doc.at("rules"))
            expected.emplace_back(f->first, row.at("question").get<std::string>());
    }
    std::stable_sort(expected.begin(), expected.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });

    const std::vector<OwnerRule> rows = load_rules(hydra::os_path(dir));
    REQUIRE(rows.size() == expected.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        CHECK(rows[i].rules_file == expected[i].first);
        CHECK(rows[i].question == expected[i].second);
    }

    // The topic file with its first row's date taken out fails, naming the
    // topic file by its path, the row and the field.
    REQUIRE_FALSE(topic_doc.at("rules").empty());
    const std::string question = topic_doc.at("rules").at(0).at("question").get<std::string>();
    topic_doc.at("rules").at(0).erase("date");
    audiochart::write_text_file(dir + "\\" + topic_rel, topic_doc.dump(2));
    CHECK(names_all(thrown_message([&] { load_rules(hydra::os_path(dir)); }),
                    {topic->first, question, "\"date\""}));
    testtemp::remove_dir(dir);
}

TEST_CASE("single-owner: no baseline entry is past its remove_by date") {
    const std::string today = today_iso();
    std::ostringstream due;
    for (const KnownCopy& k : known_copies()) {
        const std::string m = baseline_due(baseline_where(copy_entry_name(k)), k.dates, today);
        if (!m.empty()) due << m << "\n";
    }
    for (const KnownClone& k : known_clones()) {
        const std::string m = baseline_due(baseline_where(clone_entry_name(k)), k.dates, today);
        if (!m.empty()) due << m << "\n";
    }
    INFO(due.str());
    CHECK(due.str().empty());
}

TEST_CASE("single-owner: the baseline dates fail on a real owner line parked past its date") {
    CHECK(iso_plus_days("2026-10-05", 14) == "2026-10-19");
    CHECK(iso_plus_days("2026-12-25", 14) == "2027-01-08");
    CHECK(iso_plus_days("2026-02-30", 0) == "2026-03-02");  // not a real date
    CHECK(iso_plus_days("2026-1-05", 0).empty());

    // A baseline entry that parks a real row's first owner line, as a session
    // that copied the line would add it: the row's own date and author, the
    // row's decision as the fix, and the latest remove_by the cap allows.
    const OwnerRule* row = nullptr;
    for (const OwnerRule& r : rules())
        if (!r.owner_lines.empty()) {
            row = &r;
            break;
        }
    REQUIRE(row != nullptr);
    const std::string cap = iso_plus_days(row->date, kBaselineMaxDays);
    INFO(row->question << rule_suffix(row->rules_file) << ", dated " << row->date);
    REQUIRE_FALSE(cap.empty());
    json entry = json::object();
    entry["question"] = row->question;
    entry["file"] = row->owner_lines.front().file;
    entry["line_text"] = row->owner_lines.front().line_text;
    entry["removed_by"] = row->decision;
    entry["date"] = row->date;
    entry["added_by"] = row->added_by;
    entry["remove_by"] = cap;
    const auto baseline_with = [](const json& e) {
        json doc = json::object();
        doc["known_copies"] = json::array();
        doc["known_copies"].push_back(e);
        doc["known_clones"] = json::array();
        return doc.dump(2);
    };
    const RuleTables parsed = parse_baseline(baseline_with(entry));
    REQUIRE(parsed.copies.size() == 1);
    const KnownCopy& copy = parsed.copies.front();
    CHECK(copy.dates.date == row->date);
    CHECK(copy.dates.added_by == row->added_by);
    CHECK(copy.dates.remove_by == cap);

    // It may stay through its remove_by day, and fails the day after, naming
    // the entry and its dates.
    const std::string where = baseline_where(copy_entry_name(copy));
    CHECK(baseline_due(where, copy.dates, cap).empty());
    const std::string due = baseline_due(where, copy.dates, iso_plus_days(cap, 1));
    INFO(due);
    CHECK(due.rfind(where + ": ", 0) == 0);
    CHECK(names_all(due, {cap, row->date, row->added_by}));

    // The loader refuses a remove_by past the cap, one that is not a date, and
    // none at all, each time naming the entry and what is wrong.
    json late = entry;
    const std::string past_cap = iso_plus_days(row->date, kBaselineMaxDays + 1);
    late["remove_by"] = past_cap;
    const std::string late_error = thrown_message([&] { parse_baseline(baseline_with(late)); });
    INFO(late_error);
    CHECK(late_error.rfind(where + ": ", 0) == 0);
    CHECK(names_all(late_error, {past_cap, row->date, cap, std::to_string(kBaselineMaxDays)}));
    json not_a_date = entry;
    const std::string month_13 = row->date.substr(0, 5) + "13" + row->date.substr(7);
    not_a_date["remove_by"] = month_13;
    const std::string date_error = thrown_message([&] { parse_baseline(baseline_with(not_a_date)); });
    INFO(date_error);
    CHECK(date_error.rfind(where + ": ", 0) == 0);
    CHECK(names_all(date_error, {"\"" + month_13 + "\""}));
    json no_remove_by = entry;
    no_remove_by.erase("remove_by");
    const std::string missing_error = thrown_message([&] { parse_baseline(baseline_with(no_remove_by)); });
    INFO(missing_error);
    CHECK(missing_error.rfind(where + ": ", 0) == 0);
    CHECK(names_all(missing_error, {"\"remove_by\""}));
}

TEST_CASE("single-owner: the anchor guard fails when a real row's example loses its anchor") {
    // Each real row with an anchor, as it is and then with one more must_match
    // line and one more owner line: its first of each with the anchor taken
    // out. The scan skips such a line before the regex runs (flags_line), so
    // the guard must name each added line, with the row's rules file,
    // question and anchor.
    int rows_checked = 0;
    for (const OwnerRule& real : rules()) {
        if (real.anchor.empty() || real.must_match.empty()) continue;
        INFO(real.question << rule_suffix(real.rules_file) << ", anchor " << real.anchor);
        CHECK(anchor_misses(real).empty());
        OwnerRule r = real;
        std::vector<std::string> added;
        const std::string example = hydra::replace_all(real.must_match.front(), real.anchor, "");
        if (example.find(real.anchor) != std::string::npos) continue;
        r.must_match.push_back(example);
        added.push_back(example);
        if (!real.owner_lines.empty()) {
            OwnerLine o = real.owner_lines.front();
            o.line_text = hydra::replace_all(o.line_text, real.anchor, "");
            if (o.line_text.find(real.anchor) == std::string::npos) {
                r.owner_lines.push_back(o);
                added.push_back(o.line_text);
            }
        }
        const CompiledRule compiled = compile_rule(r);
        const std::vector<std::string> misses = anchor_misses(r);
        CHECK(misses.size() == added.size());
        if (misses.size() != added.size()) continue;
        for (size_t i = 0; i < added.size(); ++i) {
            INFO("added: " << added[i]);
            CHECK_FALSE(flags_line(compiled, added[i]));
            CHECK(names_all(misses[i], {real.rules_file, real.question, "\"" + real.anchor + "\"", added[i]}));
        }
        ++rows_checked;
    }
    // The real rows hold anchors (a row's "anchor" field in its rules file).
    CHECK(rows_checked > 0);
}
