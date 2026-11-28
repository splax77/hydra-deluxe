#include "blind_bars.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blind_kinds.h"
#include "blind_records.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "git_text.h"

namespace precheck {

namespace {

// A bar that cannot be checked: a file not there, or a column it lacks.
struct CannotCheck : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The plan's B2: the seven update tests of records/C13.md lines 551-664.
constexpr const char* kB2File = "C13.md";
constexpr int kB2First = 551;
constexpr int kB2Last = 664;
constexpr size_t kB2Count = 7;

// The two match states of the old records' join (the recheck plan's T2) in
// which a record is joined to a test. The others leave it unmatched.
constexpr const char* kSamePlace = "same test, same place";
constexpr const char* kMoved = "same test, moved";

// The claim words B5 names in a status that is not "open".
constexpr const char* kClaimWords[] = {"by design", "on purpose", "deliberately", "kept"};

// seams.tsv's test_case word for a row whose owner is a test case.
constexpr const char* kTestCaseWord = "yes";

// Whether `cell`, a matched.tsv "newest copy" cell (blind_records.h,
// NewestPick::newest), names a test's newest record: one of its newest
// copies, alone or in a tie.
bool newest_copy(const std::string& cell) {
    static const std::set<std::string> kNewestWords = {"yes", "tie"};
    return kNewestWords.count(cell) != 0;
}

// How many of a bar's problems its line names before it counts the rest.
constexpr size_t kNamed = 10;

std::string file_text(const std::string& path) {
    if (path.empty() || !hydra::file_exists_utf8(path)) throw CannotCheck("no file " + path);
    return hydra::read_file_text(path);
}

std::string base_name(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// A table and the columns a bar reads from it, by name.
struct Read {
    Table table;
    std::map<std::string, size_t> col;
    const std::string& at(size_t row, const std::string& name) const { return table.cell(row, col.at(name)); }
    size_t size() const { return table.rows.size(); }
};

Read table(const std::string& path, const std::vector<std::string>& need) {
    Read r;
    r.table = parse_table(file_text(path));
    std::string missing;
    for (const std::string& name : need) {
        if (const auto c = r.table.column(name))
            r.col[name] = *c;
        else
            missing += (missing.empty() ? "" : ", ") + name;
    }
    if (!missing.empty()) throw CannotCheck(base_name(path) + " has no column " + missing);
    return r;
}

std::vector<std::string> text_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t from = 0;
    for (;;) {
        const size_t nl = text.find('\n', from);
        std::string line = text.substr(from, nl == std::string::npos ? std::string::npos : nl - from);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(std::move(line));
        if (nl == std::string::npos) return out;
        from = nl + 1;
    }
}

// The "## " sections of a markdown file, in order, each with its lines.
using Sections = std::vector<std::pair<std::string, std::vector<std::string>>>;

Sections sections(const std::vector<std::string>& lines) {
    Sections out;
    for (const std::string& line : lines) {
        if (hydra::starts_with(line, "## "))
            out.emplace_back(hydra::trim(std::string_view(line).substr(3)), std::vector<std::string>{});
        else if (!out.empty())
            out.back().second.push_back(line);
    }
    return out;
}

// The value of each line of `lines` that opens "<label>:", trimmed.
std::vector<std::string> field(const std::vector<std::string>& lines, const std::string& label) {
    std::vector<std::string> out;
    const std::string open = label + ":";
    for (const std::string& line : lines)
        if (hydra::starts_with(line, open)) out.push_back(hydra::trim(std::string_view(line).substr(open.size())));
    return out;
}

std::string summed(const std::vector<std::string>& bad) {
    std::string out;
    for (size_t i = 0; i < bad.size() && i < kNamed; ++i) out += (i ? "; " : "") + bad[i];
    if (bad.size() > kNamed) out += "; and " + std::to_string(bad.size() - kNamed) + " more";
    return out;
}

BarVerdict verdict(const std::vector<std::string>& bad, const std::string& good) {
    BarVerdict v;
    v.passed = bad.empty();
    v.line = bad.empty() ? good : summed(bad);
    return v;
}

using TestKey = std::pair<std::string, std::string>;  // test name, test file

std::string without_code_prefix(const std::string& path) {
    return hydra::starts_with(path, "code/") ? path.substr(5) : path;
}

std::set<TestKey> tests_with_hits(const Read& seams) {
    std::set<TestKey> out;
    for (size_t r = 0; r < seams.size(); ++r)
        if (seams.at(r, "test_case") == kTestCaseWord) out.emplace(seams.at(r, "test"), seams.at(r, "test_file"));
    return out;
}

std::vector<std::string> outcome_names() {
    std::vector<std::string> out;
    for (const HitOutcome o : {HitOutcome::FakeData, HitOutcome::ForcedWait, HitOutcome::ForcedFailure,
                               HitOutcome::MidStep, HitOutcome::ReplacesNothing, HitOutcome::Unsorted})
        out.push_back(outcome_name(o));
    return out;
}

std::vector<std::string> kind_names() {
    std::vector<std::string> out = outcome_names();
    out.resize(4);
    return out;
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

bool all_digits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

std::string squash(const std::string& s) {
    std::string out;
    bool space = false;
    for (const char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            space = true;
            continue;
        }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += c;
    }
    return out;
}

BarVerdict b1(const BarFiles& f) {
    const Read seams = table(f.seams, {"test", "test_file", "test_case"});
    const Read joined = table(f.joined, {"test", "test file", "state"});
    std::map<TestKey, int> count;
    for (size_t r = 0; r < joined.size(); ++r) ++count[{joined.at(r, "test"), joined.at(r, "test file")}];
    const std::set<TestKey> hit = tests_with_hits(seams);
    std::vector<std::string> bad;
    for (const TestKey& t : hit)
        if (count[t] != 1) bad.push_back(t.first + " (" + t.second + ") has " + std::to_string(count[t]) + " rows");
    const std::vector<std::string> states = {flag_word(RecordFlag::Flagged), flag_word(RecordFlag::SomethingElse),
                                             kNoRecord};
    for (size_t r = 0; r < joined.size(); ++r)
        if (!contains(states, joined.at(r, "state")))
            bad.push_back(joined.at(r, "test") + " is in the state \"" + joined.at(r, "state") + "\"");
    return verdict(bad, std::to_string(hit.size()) + " tests with a hit, one row each");
}

BarVerdict b2(const BarFiles& f) {
    const Read matched = table(f.matched, {"record", "test name", "test file", "newest copy", "test state"});
    const Read joined = table(f.joined, {"test", "test file", "state"});
    std::vector<TestKey> seven;
    for (size_t r = 0; r < matched.size(); ++r) {
        const std::string& record = matched.at(r, "record");
        const size_t colon = record.rfind(':');
        if (colon == std::string::npos || matched.at(r, "test name").empty()) continue;
        const std::string line = record.substr(colon + 1);
        if (base_name(record.substr(0, colon)) != kB2File || !all_digits(line) || line.size() > 9) continue;
        const int n = std::stoi(line);
        if (n < kB2First || n > kB2Last) continue;
        const TestKey t{matched.at(r, "test name"), without_code_prefix(matched.at(r, "test file"))};
        if (std::find(seven.begin(), seven.end(), t) == seven.end()) seven.push_back(t);
    }
    const std::string range = std::string(kB2File) + " lines " + std::to_string(kB2First) + "-" +
                              std::to_string(kB2Last);
    if (seven.size() != kB2Count) {
        BarVerdict v;
        v.line = range + " name " + std::to_string(seven.size()) + " tests, not " + std::to_string(kB2Count);
        return v;
    }
    // A test's state is its newest record's; a test with no hit has no row in
    // joined.tsv, so the state is read from matched.tsv, and a row joined.tsv
    // does hold must agree with it.
    std::map<TestKey, std::string> state;
    for (size_t r = 0; r < matched.size(); ++r) {
        if (newest_copy(matched.at(r, "newest copy")))
            state.emplace(TestKey{matched.at(r, "test name"), without_code_prefix(matched.at(r, "test file"))},
                          matched.at(r, "test state"));
    }
    const std::string flagged = flag_word(RecordFlag::Flagged);
    std::vector<std::string> bad;
    for (const TestKey& t : seven) {
        const auto it = state.find(t);
        if (it == state.end())
            bad.push_back(t.first + " is not matched");
        else if (it->second != flagged)
            bad.push_back(t.first + " is " + it->second);
    }
    for (size_t r = 0; r < joined.size(); ++r) {
        const TestKey t{joined.at(r, "test"), joined.at(r, "test file")};
        if (std::find(seven.begin(), seven.end(), t) == seven.end()) continue;
        const auto it = state.find(t);
        const std::string there = it == state.end() ? "not matched" : it->second;
        if (joined.at(r, "state") != there)
            bad.push_back(t.first + " is " + joined.at(r, "state") + " in joined.tsv but " + there + " in matched.tsv");
    }
    return verdict(bad, "all " + std::to_string(kB2Count) + " update tests are flagged");
}

BarVerdict b3(const BarFiles& f) {
    const Read seams = table(f.seams, {"hit_file", "hit_line"});
    const Read hits = table(f.hits, {"hit", "via", "outcome"});
    const std::vector<std::string> outcomes = outcome_names();
    std::vector<std::string> bad;
    std::map<std::pair<std::string, std::string>, int> keys;
    std::vector<std::pair<std::string, std::string>> order;
    for (size_t r = 0; r < hits.size(); ++r) {
        const auto key = std::make_pair(hits.at(r, "hit"), hits.at(r, "via"));
        if (keys[key]++ == 0) order.push_back(key);
    }
    for (const auto& key : order)
        if (keys[key] > 1)
            bad.push_back(key.first + " via " + (key.second.empty() ? "nothing" : key.second) + " has " +
                          std::to_string(keys[key]) + " outcomes");
    std::map<std::string, int> counts;
    for (size_t r = 0; r < hits.size(); ++r) {
        const std::string& o = hits.at(r, "outcome");
        if (contains(outcomes, o))
            ++counts[o];
        else
            bad.push_back(hits.at(r, "hit") + " has the outcome \"" + o + "\", which is not one of the six");
    }
    std::set<std::string> have;
    for (size_t r = 0; r < hits.size(); ++r) have.insert(hits.at(r, "hit"));
    std::set<std::string> lines;
    for (size_t r = 0; r < seams.size(); ++r) lines.insert(seams.at(r, "hit_file") + ":" + seams.at(r, "hit_line"));
    for (const std::string& h : lines)
        if (!have.count(h)) bad.push_back(h + " has no outcome");
    for (const std::string& h : have)
        if (!lines.count(h)) bad.push_back(h + " has an outcome but is not a hit line of seams.tsv");
    size_t total = 0;
    for (const auto& [o, n] : counts) total += static_cast<size_t>(n);
    if (total != hits.size())
        bad.push_back("the six counts add up to " + std::to_string(total) + ", not the " +
                      std::to_string(hits.size()) + " rows");
    // No kind is split by hook, file or kind of data: kinds.md's sections
    // are the six outcomes and nothing else, each once.
    if (!f.kinds_md.empty() && hydra::file_exists_utf8(f.kinds_md)) {
        std::set<std::string> seen;
        for (const auto& [head, body] : sections(text_lines(file_text(f.kinds_md)))) {
            if (!contains(outcomes, head))
                bad.push_back("kinds.md has a section \"" + head + "\", which splits or renames a kind");
            else if (!seen.insert(head).second)
                bad.push_back("kinds.md has the section \"" + head + "\" twice");
        }
    }
    std::string good = std::to_string(lines.size()) + " hit lines in " + std::to_string(hits.size()) + " rows: ";
    for (size_t i = 0; i < outcomes.size(); ++i)
        good += (i ? ", " : "") + outcomes[i] + " " + std::to_string(counts[outcomes[i]]);
    return verdict(bad, good);
}

// The lines B4 reads an example's quote from: a code file from the copy or
// from git at the code commit, a record from git at the records commit.
class QuotedLines {
public:
    QuotedLines(const BarFiles& f, Repo* repo) : f_(f), repo_(repo) {}

    std::optional<std::string> get(const std::string& path, int line) {
        auto it = cache_.find(path);
        if (it == cache_.end()) it = cache_.emplace(path, read(path)).first;
        if (!it->second || line < 1 || static_cast<size_t>(line) > it->second->size()) return std::nullopt;
        return (*it->second)[static_cast<size_t>(line) - 1];
    }

private:
    std::optional<std::vector<std::string>> read(const std::string& path) {
        const bool record = hydra::starts_with(path, "records/");
        if (!record && !f_.copy.empty()) {
            const std::string real = hydra::join_folder(hydra::join_folder(f_.copy, "code"), without_code_prefix(path));
            if (!hydra::file_exists_utf8(real)) return std::nullopt;
            return text_lines(hydra::read_file_text(real));
        }
        if (!repo_) return std::nullopt;
        const std::string rev = record ? kRecordsCommit : f_.code_commit;
        const std::string in_repo = record ? std::string(kRecordsFolder) + base_name(path) : without_code_prefix(path);
        const auto raw = repo_->files().raw(rev, in_repo);
        if (!raw) return std::nullopt;
        return text_lines(tip_text_form(*raw));
    }

    const BarFiles& f_;
    Repo* repo_;
    std::map<std::string, std::optional<std::vector<std::string>>> cache_;
};

BarVerdict b4(const BarFiles& f, Repo* repo) {
    const Sections q = sections(text_lines(file_text(f.questions)));
    Sections km;
    if (!f.kinds_md.empty() && hydra::file_exists_utf8(f.kinds_md)) km = sections(text_lines(file_text(f.kinds_md)));
    const std::vector<std::string> kinds = kind_names();
    std::vector<std::string> bad;
    std::vector<std::string> heads;
    for (const auto& s : q) heads.push_back(s.first);
    std::vector<std::string> sorted_heads = heads;
    std::sort(sorted_heads.begin(), sorted_heads.end());
    std::vector<std::string> sorted_kinds = kinds;
    std::sort(sorted_kinds.begin(), sorted_kinds.end());
    if (sorted_heads != sorted_kinds) {
        std::string list;
        for (const std::string& h : heads) list += (list.empty() ? "" : ", ") + ("\"" + h + "\"");
        bad.push_back("the questions are [" + list + "], not one per kind of flaw, four in all");
    }
    QuotedLines lines(f, repo);
    for (const auto& [name, body] : q) {
        if (!contains(kinds, name)) continue;
        const std::vector<std::string>* in_kinds = nullptr;
        for (const auto& s : km)
            if (s.first == name) in_kinds = &s.second;
        for (const std::string label : {"tests", "flagged records"}) {
            const std::vector<std::string> got = field(body, label);
            if (got.size() != 1 || !all_digits(got[0])) {
                bad.push_back(name + " gives no single count of " + label);
                continue;
            }
            if (!in_kinds) continue;
            const std::vector<std::string> there = field(*in_kinds, label);
            if (!there.empty() && there[0] != got[0])
                bad.push_back(name + " gives " + label + " " + got[0] + ", but kinds.md gives " + there[0]);
        }
        const std::vector<std::string> code = field(body, "example code");
        const std::vector<std::string> rec = field(body, "example record");
        if (code.size() < 2 || code.size() > 3 || rec.size() != code.size())
            bad.push_back(name + " has " + std::to_string(code.size()) + " code examples and " +
                          std::to_string(rec.size()) + " record examples, not two or three of each");
        std::vector<std::string> examples = code;
        examples.insert(examples.end(), rec.begin(), rec.end());
        for (const std::string& ex : examples) {
            const size_t bar = ex.find('|');
            const std::string where = hydra::trim(std::string_view(ex).substr(0, bar));
            const std::string quote = bar == std::string::npos ? "" : hydra::trim(std::string_view(ex).substr(bar + 1));
            const size_t colon = where.rfind(':');
            std::optional<std::string> got;
            if (colon != std::string::npos) {
                const std::string ln = where.substr(colon + 1);
                if (all_digits(ln) && ln.size() <= 9) got = lines.get(where.substr(0, colon), std::stoi(ln));
            }
            if (!got || quote.empty() || squash(*got).find(squash(quote)) == std::string::npos)
                bad.push_back(name + ": the quote \"" + quote.substr(0, 60) + "\" is not at " + where);
        }
    }
    return verdict(bad, "four questions, each with its counts and quoted examples");
}

BarVerdict b5(const BarFiles& f) {
    std::vector<std::string> bad;
    for (const auto& [path, name] : {std::make_pair(f.hits, "hits.tsv"), std::make_pair(f.joined, "joined.tsv")}) {
        const Read t = table(path, {"status"});
        for (size_t r = 0; r < t.size(); ++r) {
            const std::string s = hydra::trim(t.at(r, "status"));
            if (s == kOpenStatus) continue;
            std::string line = std::string(name) + " has the status \"" + s + "\"";
            const std::string low = hydra::to_lower_ascii(s);
            for (const char* word : kClaimWords)
                if (low.find(word) != std::string::npos) {
                    line += std::string(", a claim word (") + word + ")";
                    break;
                }
            bad.push_back(line);
        }
    }
    for (const auto& [path, name] : {std::make_pair(f.kinds_md, "kinds.md"), std::make_pair(f.questions, "questions.md")}) {
        if (path.empty() || !hydra::file_exists_utf8(path)) continue;
        const std::vector<std::string> lines = text_lines(file_text(path));
        for (size_t i = 0; i < lines.size(); ++i) {
            if (!hydra::starts_with_ci(lines[i], "status:")) continue;
            const std::string s = hydra::trim(std::string_view(lines[i]).substr(7));
            if (s != kOpenStatus)
                bad.push_back(std::string(name) + ":" + std::to_string(i + 1) + " has the status \"" + s + "\"");
        }
    }
    return verdict(bad, "every row is open");
}

BarVerdict b6(const BarFiles& f) {
    const Read cov = table(f.coverage, {"name", "state"});
    const Read hits = table(f.hits, {"hit", "outcome"});
    const std::vector<std::string> md = text_lines(file_text(f.questions));
    const std::vector<std::string> listed_v = field(md, "uncovered");
    const std::set<std::string> listed(listed_v.begin(), listed_v.end());
    std::vector<std::string> bad;
    for (size_t r = 0; r < cov.size(); ++r)
        if (cov.at(r, "state") == "uncovered" && !listed.count(cov.at(r, "name")))
            bad.push_back("the uncovered seam name " + cov.at(r, "name") + " is not listed");
    std::map<std::string, int> per;
    for (const auto& [name, body] : sections(md)) {
        const std::vector<std::string> named = field(body, "unsorted");
        for (const std::string& h : std::set<std::string>(named.begin(), named.end())) ++per[h];
    }
    std::set<std::string> unsorted;
    for (size_t r = 0; r < hits.size(); ++r)
        if (hits.at(r, "outcome") == outcome_name(HitOutcome::Unsorted)) unsorted.insert(hits.at(r, "hit"));
    for (const std::string& h : unsorted)
        if (per[h] != 1)
            bad.push_back("the unsorted hit " + h + " is named in " + std::to_string(per[h]) + " questions, not one");
    return verdict(bad, "every uncovered name and unsorted hit is named");
}

BarVerdict b7(const BarFiles& f) {
    const Read matched = table(f.matched, {"record", "match"});
    const Read unmatched = table(f.unmatched, {"record", "match"});
    const auto joined_state = [](const std::string& m) { return m == kSamePlace || m == kMoved; };
    std::map<std::string, int> un;
    for (size_t r = 0; r < unmatched.size(); ++r) ++un[unmatched.at(r, "record")];
    std::vector<std::string> bad;
    size_t joined = 0;
    for (size_t r = 0; r < matched.size(); ++r) {
        const std::string& rec = matched.at(r, "record");
        const bool j = joined_state(matched.at(r, "match"));
        if (j) ++joined;
        if (j && un[rec]) bad.push_back(rec + " is both joined and unmatched");
        if (!j && un[rec] != 1) bad.push_back(rec + " is in neither file");
    }
    for (size_t r = 0; r < unmatched.size(); ++r)
        if (unmatched.at(r, "match").empty()) bad.push_back(unmatched.at(r, "record") + " is unmatched with no state");
    if (joined + unmatched.size() != matched.size())
        bad.push_back(std::to_string(joined) + " joined and " + std::to_string(unmatched.size()) +
                      " unmatched do not add up to " + std::to_string(matched.size()) + " records");
    // A joined record that is its test's newest copy, of a test with a hit,
    // is also one of the records of that test's row in joined.tsv.
    if (!f.seams.empty() && hydra::file_exists_utf8(f.seams) && !f.joined.empty() && hydra::file_exists_utf8(f.joined)) {
        const std::set<TestKey> hit = tests_with_hits(table(f.seams, {"test", "test_file", "test_case"}));
        const Read rows = table(f.joined, {"test", "test file", "records"});
        std::map<TestKey, std::vector<std::string>> records;
        for (size_t r = 0; r < rows.size(); ++r)
            records[{rows.at(r, "test"), rows.at(r, "test file")}] = split_list(rows.at(r, "records"));
        const Read m = table(f.matched, {"record", "match", "test name", "test file", "newest copy"});
        for (size_t r = 0; r < m.size(); ++r) {
            const TestKey key{m.at(r, "test name"), without_code_prefix(m.at(r, "test file"))};
            if (!joined_state(m.at(r, "match")) || !newest_copy(m.at(r, "newest copy")) || !hit.count(key)) continue;
            if (!contains(records[key], m.at(r, "record")))
                bad.push_back(m.at(r, "record") + " is joined to " + key.first + " but is not in its row of joined.tsv");
        }
    }
    return verdict(bad, std::to_string(joined) + " joined and " + std::to_string(unmatched.size()) + " unmatched make " +
                            std::to_string(matched.size()) + " records");
}

BarVerdict b8(const BarFiles& f) {
    const Read joined = table(f.joined, {"test", "state", "result", "kinds"});
    KindAnswers answers;
    if (!f.answers.empty() && hydra::file_exists_utf8(f.answers))
        answers = read_answers(parse_table(file_text(f.answers)));
    std::vector<std::string> bad;
    size_t contradicted = 0;
    for (size_t r = 0; r < joined.size(); ++r) {
        const std::string& test = joined.at(r, "test");
        const std::string& got = joined.at(r, "result");
        const std::string want = answered_result(joined.at(r, "state"), split_list(joined.at(r, "kinds")), test, answers);
        if (got == kContradicted) ++contradicted;
        if (got == kContradicted && want != kContradicted)
            bad.push_back(test + " is contradicted with no answer that makes it so");
        else if (want == kContradicted && got != kContradicted)
            bad.push_back(test + " is " + got + ", but its answers make it contradicted");
    }
    return verdict(bad, std::to_string(contradicted) + " contradicted, each through an answer");
}

}  // namespace

BarFiles bar_files_in(const std::string& folder) {
    BarFiles f;
    f.seams = hydra::join_folder(folder, "seams.tsv");
    f.coverage = hydra::join_folder(folder, "coverage.tsv");
    f.hits = hydra::join_folder(folder, "hits.tsv");
    f.joined = hydra::join_folder(folder, "joined.tsv");
    f.kinds_md = hydra::join_folder(folder, "kinds.md");
    f.matched = hydra::join_folder(folder, "matched.tsv");
    f.unmatched = hydra::join_folder(folder, "unmatched.tsv");
    f.questions = hydra::join_folder(folder, "questions.md");
    f.answers = hydra::join_folder(folder, "answers.tsv");
    return f;
}

const std::vector<std::string>& bar_names() {
    static const std::vector<std::string> names = {"B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8"};
    return names;
}

std::vector<BarVerdict> check_bars(const BarFiles& files, const std::vector<std::string>& bars, Repo* repo) {
    for (const std::string& b : bars)
        if (!contains(bar_names(), b)) throw std::invalid_argument("no bar " + b + "; the bars are B1 to B8");
    std::vector<BarVerdict> out;
    for (const std::string& b : bars) {
        BarVerdict v;
        try {
            if (b == "B1") v = b1(files);
            else if (b == "B2") v = b2(files);
            else if (b == "B3") v = b3(files);
            else if (b == "B4") v = b4(files, repo);
            else if (b == "B5") v = b5(files);
            else if (b == "B6") v = b6(files);
            else if (b == "B7") v = b7(files);
            else v = b8(files);
        } catch (const std::exception& e) {
            v = BarVerdict{};
            v.line = e.what();
        }
        v.bar = b;
        out.push_back(std::move(v));
    }
    return out;
}

}  // namespace precheck
