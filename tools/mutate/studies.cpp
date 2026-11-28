#include "studies.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"

namespace mutate {

namespace {

// The checkout's one home of test waits (its own header says so).
const char* const kWaitHome = "tests/wait_util.h";

bool word(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_';
}
bool space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

// A text with every line break made "\n", as a file read as text gives it.
std::string newlines(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out += '\n';
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

// The lines of a text, with no empty piece after a closing line break.
std::vector<std::string> text_lines(const std::string& text) {
    std::vector<std::string> out;
    const std::string t = newlines(text);
    size_t start = 0;
    while (start < t.size()) {
        const size_t nl = t.find('\n', start);
        if (nl == std::string::npos) {
            out.push_back(t.substr(start));
            break;
        }
        out.push_back(t.substr(start, nl - start));
        start = nl + 1;
    }
    return out;
}

// A text split at every "\n", empty pieces kept.
std::vector<std::string> split_newlines(const std::string& t) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        const size_t nl = t.find('\n', start);
        if (nl == std::string::npos) {
            out.push_back(t.substr(start));
            return out;
        }
        out.push_back(t.substr(start, nl - start));
        start = nl + 1;
    }
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) out += (i ? sep : "") + parts[i];
    return out;
}

std::string join_numbers(const std::vector<int>& ns, const std::string& sep) {
    std::vector<std::string> parts;
    for (const int n : ns) parts.push_back(std::to_string(n));
    return join(parts, sep);
}

// A path as the map and the checks name it, with forward slashes.
std::string slash(std::string f) {
    std::string single;
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] == '\\' && i + 1 < f.size() && f[i + 1] == '\\') ++i;
        single += f[i];
    }
    std::replace(single.begin(), single.end(), '\\', '/');
    return single;
}

bool all_digits(const std::string& s) {
    return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}

bool says_not_placed(const std::string& raw) {
    return hydra::to_lower_ascii(raw).find("not placed") != std::string::npos;
}

std::string file_path(const std::string& repo, const std::string& rel) { return hydra::join_folder(repo, rel); }

// True when the nearest top-level line at or above `line` opens a TEST_CASE
// or TEST_SUITE. Walking up from the line, the first line that starts at
// column 0 and is not a brace, a blank, a comment or a preprocessor line is
// the definition the line sits in.
bool inside_test_case(const std::string& repo, const std::string& rel, int line, const ReadRunFile& read) {
    const std::string path = file_path(repo, rel);
    const std::optional<std::string> text = read(path);
    if (!text) throw StudyError("first-use: no " + path);
    const std::vector<std::string> src = text_lines(*text);
    if (line < 1 || static_cast<size_t>(line) > src.size())
        throw StudyError("first-use: " + path + " has no line " + std::to_string(line));
    for (int i = line - 1; i >= 0; --i) {
        const std::string& t = src[static_cast<size_t>(i)];
        if (t.empty() || t[0] == ' ' || t[0] == '\t' || t[0] == '}' || hydra::starts_with(t, "//") ||
            hydra::starts_with(t, "#") || hydra::starts_with(t, "/*") || hydra::starts_with(t, "*"))
            continue;
        return hydra::starts_with(t, "TEST_CASE") || hydra::starts_with(t, "TEST_SUITE");
    }
    return false;
}

std::string exact_text(const std::vector<int>& exact, const std::string& none_text) {
    if (exact.empty()) return none_text;
    const std::vector<int> head(exact.begin(), exact.begin() + std::min<size_t>(exact.size(), 8));
    return std::to_string(exact.size()) + " bugs (" + join_numbers(head, ", ") + (exact.size() > 8 ? ", ..." : "") +
           ")";
}

// True when `text` calls `name`: the name at a word's start, then any
// whitespace, then an opening parenthesis.
bool calls(const std::string& name, const std::string& text) {
    for (size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1)) {
        if (at > 0 && word(text[at - 1])) continue;
        size_t i = at + name.size();
        while (i < text.size() && space(text[i])) ++i;
        if (i < text.size() && text[i] == '(') return true;
    }
    return false;
}

bool calls_any(const std::vector<std::string>& names, const std::string& text) {
    for (const std::string& n : names)
        if (calls(n, text)) return true;
    return false;
}

// Words the definition scan would read as a function name but which open a
// statement block.
bool not_a_function(const std::string& name) {
    static const std::set<std::string> words = {"if",     "for",    "while",     "switch",  "catch", "return",
                                                "sizeof", "SUBCASE", "TEST_CASE", "CHECK",   "REQUIRE"};
    return words.count(name) > 0;
}

void skip_space(const std::string& t, size_t& i) {
    while (i < t.size() && space(t[i])) ++i;
}

bool take_word(const std::string& t, size_t& i, const std::string& w) {
    if (t.compare(i, w.size(), w) != 0) return false;
    i += w.size();
    return true;
}

// The end of a function-shaped head that starts with a name at `start`, just
// past its opening brace, or none. The head is a name, its parentheses (one
// level of nesting inside), an optional const, noexcept and trailing return
// type, then the brace.
std::optional<size_t> function_head(const std::string& t, size_t start, std::string& name) {
    size_t i = start;
    while (i < t.size() && word(t[i])) ++i;
    name = t.substr(start, i - start);
    skip_space(t, i);
    if (i >= t.size() || t[i] != '(') return std::nullopt;
    ++i;
    for (;;) {
        while (i < t.size() && t[i] != ';' && t[i] != '{' && t[i] != '}' && t[i] != '(' && t[i] != ')') ++i;
        if (i >= t.size()) return std::nullopt;
        if (t[i] == ')') {
            ++i;
            break;
        }
        if (t[i] != '(') return std::nullopt;
        ++i;
        while (i < t.size() && t[i] != '(' && t[i] != ')') ++i;
        if (i >= t.size() || t[i] != ')') return std::nullopt;
        ++i;
    }
    skip_space(t, i);
    {
        size_t j = i;
        if (take_word(t, j, "const")) {
            skip_space(t, j);
            i = j;
        }
    }
    {
        size_t j = i;
        if (take_word(t, j, "noexcept")) {
            skip_space(t, j);
            i = j;
        }
    }
    {
        size_t j = i;
        if (take_word(t, j, "->")) {
            skip_space(t, j);
            const size_t type_start = j;
            while (j < t.size() && (word(t[j]) || t[j] == ':' || t[j] == '<' || t[j] == '>')) ++j;
            if (j > type_start) {
                skip_space(t, j);
                i = j;
            }
        }
    }
    if (i >= t.size() || t[i] != '{') return std::nullopt;
    return i + 1;
}

// Each function-shaped block in a text: name -> the bodies of that name, each
// from just past its opening brace to just past the brace that closes it. A
// head may start only where the character before is not a word character, a
// dot or '>', and the scan goes on just past each head's brace, so blocks
// inside blocks are read too.
std::map<std::string, std::vector<std::string>> function_bodies(const std::string& t) {
    std::map<std::string, std::vector<std::string>> out;
    size_t i = 0;
    while (i < t.size()) {
        if (!word(t[i]) || (i > 0 && (word(t[i - 1]) || t[i - 1] == '.' || t[i - 1] == '>'))) {
            ++i;
            continue;
        }
        std::string name;
        const std::optional<size_t> end = function_head(t, i, name);
        if (!end) {
            while (i < t.size() && word(t[i])) ++i;
            continue;
        }
        if (!not_a_function(name)) {
            size_t k = *end;
            int depth = 1;
            while (k < t.size() && depth) {
                if (t[k] == '{') ++depth;
                if (t[k] == '}') --depth;
                ++k;
            }
            out[name].push_back(t.substr(*end, k - *end));
        }
        i = *end;
    }
    return out;
}

// Names whose body calls a target, or calls a name that does, to any depth ->
// the file of the body that showed it.
std::map<std::string, std::string> reaching(const std::map<std::string, std::vector<std::pair<std::string, std::string>>>& bodies,
                                            const std::set<std::string>& targets) {
    std::map<std::string, std::string> hit;
    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& [name, bs] : bodies) {
            if (hit.count(name)) continue;
            std::vector<std::string> now(targets.begin(), targets.end());
            for (const auto& h : hit) now.push_back(h.first);
            for (const auto& [f, b] : bs) {
                if (calls_any(now, b)) {
                    hit[name] = f;
                    changed = true;
                    break;
                }
            }
        }
    }
    return hit;
}

// The text of a line that opens a test case, after its indent.
bool opens_test_case(const std::string& line) {
    const std::string_view t = hydra::trim_view(line);
    for (const char* w : {"TEST_CASE_FIXTURE", "DOCTEST_TEST_CASE", "TEST_CASE", "SCENARIO"}) {
        const std::string_view k(w);
        if (t.substr(0, k.size()) == k && (t.size() == k.size() || !word(t[k.size()]))) return true;
    }
    return false;
}

// The quoted includes of a text, in order.
std::vector<std::string> quoted_includes(const std::string& text) {
    std::vector<std::string> out;
    for (const std::string& line : split_newlines(text)) {
        const std::string_view t = hydra::trim_view(line);
        if (t.substr(0, 8) != "#include") continue;
        size_t i = 8;
        if (i >= t.size() || !space(t[i])) continue;
        while (i < t.size() && space(t[i])) ++i;
        if (i >= t.size() || t[i] != '"') continue;
        const size_t close = t.find('"', i + 1);
        if (close == std::string_view::npos || close == i + 1) continue;
        out.emplace_back(t.substr(i + 1, close - i - 1));
    }
    return out;
}

// `inc` beside the file `f`, with forward slashes.
std::string beside(const std::string& f, const std::string& inc) {
    const size_t slash_at = f.rfind('/');
    std::string p = slash_at == std::string::npos ? inc : f.substr(0, slash_at) + "/" + inc;
    for (size_t at = p.find("/./"); at != std::string::npos; at = p.find("/./")) p.erase(at, 2);
    if (hydra::starts_with(p, "./")) p.erase(0, 2);
    return p;
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0;
}

}  // namespace

// ---- first-use ----

FirstUseLines read_first_use_lines(const std::string& text) {
    FirstUseLines out;
    bool not_placed = false;
    for (const std::string& raw : text_lines(text)) {
        if (hydra::trim(raw).empty() || hydra::starts_with(raw, "#")) {
            if (says_not_placed(raw)) not_placed = true;
            continue;
        }
        if (not_placed) {
            out.not_placed.push_back(raw);
            continue;
        }
        std::vector<std::string> parts;
        size_t start = 0;
        for (size_t tab = raw.find('\t'); ; tab = raw.find('\t', start)) {
            parts.push_back(raw.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
            if (tab == std::string::npos) break;
            start = tab + 1;
        }
        if (parts.size() < 4 || !all_digits(hydra::trim(parts[3]))) {
            if (says_not_placed(raw)) {
                not_placed = true;
                continue;
            }
            throw StudyError("first-use: cannot read entry: " + raw);
        }
        FirstUseEntry e;
        e.slice = parts[0];
        e.md = parts[1];
        e.file = hydra::trim(parts[2]);
        std::replace(e.file.begin(), e.file.end(), '\\', '/');
        e.line = std::atoi(hydra::trim(parts[3]).c_str());
        out.entries.push_back(std::move(e));
    }
    return out;
}

std::vector<FirstUseRow> first_use_rows(const std::vector<FirstUseEntry>& entries, const Report& r,
                                        const std::string& repo, const ReadRunFile& read) {
    struct Placed {
        int line;
        std::string id, name;
        bool operator<(const Placed& o) const {
            return std::tie(line, id, name) < std::tie(o.line, o.id, o.name);
        }
    };
    std::map<std::string, std::vector<Placed>> tests_by_file;
    for (const std::string& tid : r.map.order) {
        const TestRecord& t = r.map.tests.at(tid);
        tests_by_file[slash(t.file)].push_back({t.line, tid, t.name});
    }
    for (auto& entry : tests_by_file) std::sort(entry.second.begin(), entry.second.end());

    // (file, line) -> the bugs whose catch listed a failed check on that line,
    // and test id -> the bugs it caught through shared state.
    std::map<std::pair<std::string, int>, std::set<int>> line_failed;
    std::map<std::string, std::set<int>> shared;
    for (const auto& [n, cs] : r.catches)
        for (const Catch& c : cs) {
            for (const CheckAt& at : c.checks) line_failed[{slash(at.file), at.line}].insert(n);
            if (c.through_shared_state) shared[c.test].insert(n);
        }

    std::vector<FirstUseRow> rows;
    for (const FirstUseEntry& e : entries) {
        FirstUseRow row;
        row.entry = e;
        const auto lf = line_failed.find({e.file, e.line});
        if (lf != line_failed.end()) row.exact.assign(lf->second.begin(), lf->second.end());
        const Placed* nearest = nullptr;
        const auto tf = tests_by_file.find(e.file);
        if (tf != tests_by_file.end())
            for (const Placed& p : tf->second)
                if (p.line <= e.line) nearest = &p;
        if (!nearest || !inside_test_case(repo, e.file, e.line, read)) {
            rows.push_back(std::move(row));
            continue;
        }
        row.test = nearest->name;
        row.test_id = nearest->id;
        const ReportTest& rec = r.tests.at(nearest->id);
        row.reaches = rec.reaches.size();
        row.caught = rec.caught;
        std::sort(row.caught.begin(), row.caught.end());
        const auto sh = shared.find(nearest->id);
        if (sh != shared.end()) row.shared.assign(sh->second.begin(), sh->second.end());
        rows.push_back(std::move(row));
    }
    return rows;
}

std::string first_use_table(const std::vector<FirstUseRow>& rows, const std::vector<std::string>& not_placed,
                            const std::string& run_name) {
    std::vector<std::string> out = {
        "# F1: the 62 disputed rows against the full mutation run " + run_name,
        "",
        "The tool plants its own kinds of bug. It does not plant the change a row names. "
        "So a row whose test caught nothing is \"not shown to fail by this run\". That is all it says. "
        "No row holds an agent's verdict.",
        "",
        "One re-read row can name several lines, so the table has one line per named line "
        "(75 lines from 61 rows). The 62nd row names no line and is listed at the end.",
        "",
        "\"Bugs it reaches\" is how many planted bugs sit in code that test runs. "
        "\"Bugs it caught\" is how many bugs made the test fail, the same count as the run's tests.txt. "
        "It counts a bug the test reaches, and also a bug the test does not reach but an earlier test in the "
        "same run did (or the run noted the bug's switch between tests before it), so the bug could reach it "
        "through state the run keeps between tests. "
        "The part in brackets is how many of the caught bugs were of that second kind. "
        "\"This line failed in\" counts the bugs where the check on that exact line was one of the failed checks. "
        "A line with no check of its own (a comment, a closing brace, or a message string inside a check) can never "
        "match, so it reads none.",
        "",
        "\"Outside every test case\" means the line sits in a helper function, not in a test. "
        "No test is named for it. The table still says whether a check on that line failed.",
        "",
        "| Slice | Re-read line | Test line | Test | Bugs it reaches | Bugs it caught | This line failed in |",
        "|---|---|---|---|---|---|---|"};
    for (const FirstUseRow& r : rows) {
        const std::string head =
            "| " + r.entry.slice + " | " + r.entry.md + " | " + r.entry.file + ":" + std::to_string(r.entry.line) + " | ";
        if (!r.test) {
            out.push_back(head + "outside every test case | | | " +
                          exact_text(r.exact, "none: not shown to fail by this run") + " |");
            continue;
        }
        std::string caught_txt;
        if (r.caught.empty())
            caught_txt = "0: not shown to fail by this run";
        else if (!r.shared.empty())
            caught_txt = std::to_string(r.caught.size()) + " (" + std::to_string(r.shared.size()) +
                         " through shared state)";
        else
            caught_txt = std::to_string(r.caught.size());
        out.push_back(head + *r.test + " | " + std::to_string(r.reaches) + " | " + caught_txt + " | " +
                      exact_text(r.exact, "none") + " |");
    }
    if (!not_placed.empty()) {
        out.insert(out.end(), {"", "Rows the copy could not place on a line, as the copy gave them:", ""});
        for (const std::string& x : not_placed) out.push_back("- " + x);
    }
    return join(out, "\n") + "\n";
}

std::string first_use_summary(const std::vector<FirstUseRow>& rows, size_t not_placed) {
    size_t caught = 0, exact = 0;
    for (const FirstUseRow& r : rows) {
        caught += r.caught.empty() ? 0 : 1;
        exact += r.exact.empty() ? 0 : 1;
    }
    return "entries " + std::to_string(rows.size()) + " | test caught something: " + std::to_string(caught) +
           " | exact line failed: " + std::to_string(exact) + " | not placed: " + std::to_string(not_placed) + "\n";
}

// ---- timeout-split ----

WaitSources::WaitSources(std::string repo, ReadRunFile read) : repo_(std::move(repo)), read_(std::move(read)) {
    const auto& d = defs(kWaitHome);
    if (d.empty())
        throw StudyError("timeout-split: no functions read from " + file_path(repo_, kWaitHome));
    std::set<std::string> sleepers;
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> bodies;
    for (const auto& [name, bs] : d) {
        for (const std::string& b : bs) {
            bodies[name].push_back({kWaitHome, b});
            if (calls_any({"sleep_for", "sleep_until", "yield"}, b)) sleepers.insert(name);
        }
    }
    waits_ = sleepers;
    for (const auto& h : reaching(bodies, sleepers)) waits_.insert(h.first);
    // A looping function that is no wait waits some way this does not read:
    // fail rather than miss it.
    std::vector<std::string> odd;
    for (const auto& [name, bs] : d) {
        if (waits_.count(name)) continue;
        for (const std::string& b : bs)
            if (calls_any({"for", "while"}, b)) {
                odd.push_back(name);
                break;
            }
    }
    if (!odd.empty())
        throw StudyError(std::string("timeout-split: ") + kWaitHome +
                         " has looping functions that sleep nowhere the study reads: " + join(odd, ", "));
}

const std::optional<std::string>& WaitSources::text(const std::string& rel) {
    auto it = texts_.find(rel);
    if (it == texts_.end()) {
        std::optional<std::string> t = read_(file_path(repo_, rel));
        if (t) t = newlines(*t);
        it = texts_.emplace(rel, std::move(t)).first;
    }
    return it->second;
}

const std::map<std::string, std::vector<std::string>>& WaitSources::defs(const std::string& rel) {
    auto it = defs_.find(rel);
    if (it == defs_.end()) it = defs_.emplace(rel, function_bodies(text(rel).value_or(""))).first;
    return it->second;
}

std::vector<std::string> WaitSources::closure(const std::string& rel) {
    std::vector<std::string> seen;
    std::vector<std::string> stack;
    // Depth first, in include order, the way the includes are read.
    std::function<void(const std::string&)> visit = [&](const std::string& f) {
        if (std::find(seen.begin(), seen.end(), f) != seen.end() || f == kWaitHome || !text(f)) return;
        seen.push_back(f);
        for (const std::string& inc : quoted_includes(*text(f))) {
            for (const std::string& cand : {beside(f, inc), std::string("tests/") + inc}) {
                if (text(cand)) {
                    visit(cand);
                    break;
                }
            }
        }
    };
    visit(rel);
    return seen;
}

const std::map<std::string, std::string>& WaitSources::helpers(const std::string& rel) {
    auto it = helpers_.find(rel);
    if (it == helpers_.end()) {
        std::map<std::string, std::vector<std::pair<std::string, std::string>>> bodies;
        for (const std::string& f : closure(rel))
            for (const auto& [name, bs] : defs(f))
                for (const std::string& b : bs) bodies[name].push_back({f, b});
        it = helpers_.emplace(rel, reaching(bodies, waits_)).first;
    }
    return it->second;
}

std::string WaitSources::body(const std::string& rel, int line) {
    const std::optional<std::string>& t = text(rel);
    if (!t) throw StudyError("timeout-split: no " + file_path(repo_, rel));
    const std::vector<std::string> lines = split_newlines(*t);
    size_t end = lines.size();
    for (size_t i = static_cast<size_t>(std::max(line, 0)); i < lines.size(); ++i)
        if (opens_test_case(lines[i])) {
            end = i;
            break;
        }
    std::vector<std::string> part;
    for (size_t i = static_cast<size_t>(std::max(line - 1, 0)); i < end; ++i) part.push_back(lines[i]);
    return join(part, "\n");
}

std::pair<bool, std::vector<std::string>> WaitSources::reaches_wait(const std::string& rel, int line) {
    const std::string b = body(rel, line);
    const bool direct = calls_any(std::vector<std::string>(waits_.begin(), waits_.end()), b);
    std::vector<std::string> used;
    for (const auto& h : helpers(rel))
        if (calls(h.first, b)) used.push_back(h.first);
    return {direct, used};
}

std::vector<const BugResult*> timed_out_bugs(const std::map<int, BugResult>& bugs) {
    std::vector<const BugResult*> out;
    for (const auto& [n, b] : bugs)
        if (b.state == "timed_out") out.push_back(&b);
    return out;
}

TimeoutGroups split_groups(const std::vector<const BugResult*>& bugs,
                           const std::map<std::string, StoredMapTest>& tests, double fast_below) {
    TimeoutGroups g;
    std::vector<double> slow_cleans;
    for (const BugResult* b : bugs) {
        if (!b->has_running_at_limit) {
            g.no_result.push_back(b->number);
            continue;
        }
        if (b->red_in_file && !b->red_in_file->empty()) {
            g.red_already.push_back(b->number);
        } else if (!b->running_at_limit) {
            g.between.push_back(b->number);
        } else {
            const auto t = tests.find(*b->running_at_limit);
            if (t == tests.end() || !t->second.seconds)
                throw StudyError("timeout-split: bug " + std::to_string(b->number) + " stopped in " +
                                 *b->running_at_limit + ", which map.json gives no clean time");
            const double clean = *t->second.seconds;
            if (clean < fast_below) {
                g.fast.push_back(b->number);
            } else {
                g.slow.push_back(b->number);
                slow_cleans.push_back(clean);
            }
        }
    }
    if (!slow_cleans.empty()) g.slow_median_clean = median(slow_cleans);
    return g;
}

WaitSplit wait_split(const std::vector<const BugResult*>& bugs, const std::map<std::string, StoredMapTest>& tests,
                     WaitSources& src) {
    std::vector<std::string> order;
    std::map<std::string, std::vector<const BugResult*>> by_test;
    for (const BugResult* b : bugs) {
        if (!b->running_at_limit) continue;
        if (!by_test.count(*b->running_at_limit)) order.push_back(*b->running_at_limit);
        by_test[*b->running_at_limit].push_back(b);
    }
    WaitSplit w;
    for (const std::string& tid : order) {
        const auto t = tests.find(tid);
        if (t == tests.end()) throw StudyError("timeout-split: " + tid + " is not in map.json");
        WaitRow row;
        row.test = tid;
        row.file = t->second.file;
        std::replace(row.file.begin(), row.file.end(), '\\', '/');
        row.line = t->second.line;
        std::tie(row.direct, row.helpers) = src.reaches_wait(row.file, row.line);
        row.waits = row.direct || !row.helpers.empty();
        for (const BugResult* b : by_test[tid]) {
            row.bugs.push_back(b->number);
            if (!(b->red_in_file && !b->red_in_file->empty())) row.no_red.push_back(b->number);
        }
        size_t* totals = row.waits ? w.totals_waits : w.totals_no_wait;
        totals[0] += 1;
        totals[1] += row.bugs.size();
        totals[2] += row.no_red.size();
        w.rows.push_back(std::move(row));
    }
    std::stable_sort(w.rows.begin(), w.rows.end(), [](const WaitRow& a, const WaitRow& b) {
        return std::make_tuple(!a.waits, a.file, a.line) < std::make_tuple(!b.waits, b.file, b.line);
    });
    return w;
}

std::string python_float_text(double v) {
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::scientific);
    std::string sci(buf, res.ptr);
    if (sci == "inf") return "inf";
    if (sci == "-inf") return "-inf";
    if (sci.find("nan") != std::string::npos) return "nan";
    const bool neg = !sci.empty() && sci[0] == '-';
    if (neg) sci.erase(0, 1);
    const size_t e = sci.find('e');
    std::string digits = sci.substr(0, e);
    digits.erase(std::remove(digits.begin(), digits.end(), '.'), digits.end());
    const int exp = std::atoi(sci.c_str() + e + 1);
    // Python's repr writes a float in plain digits from 1e-4 up to below 1e16
    // and with an exponent outside that (format_float_short in CPython's
    // Python/pystrtod.c, with float_repr_style "short"). These two exponents
    // are that rule's own, not a figure of this tool.
    constexpr int kPlainFromExponent = -4;
    constexpr int kPlainBelowExponent = 16;
    std::string out;
    if (exp >= kPlainFromExponent && exp < kPlainBelowExponent) {
        if (exp >= 0) {
            std::string whole = digits.substr(0, std::min<size_t>(digits.size(), static_cast<size_t>(exp) + 1));
            while (whole.size() < static_cast<size_t>(exp) + 1) whole += '0';
            std::string frac = digits.size() > static_cast<size_t>(exp) + 1 ? digits.substr(exp + 1) : "0";
            out = whole + "." + frac;
        } else {
            out = "0." + std::string(static_cast<size_t>(-exp - 1), '0') + digits;
        }
    } else {
        // The exponent has at least two digits, as C's printf writes it.
        std::string exp_digits = std::to_string(std::abs(exp));
        if (exp_digits.size() == 1) exp_digits.insert(0, "0");
        out = digits.substr(0, 1) + (digits.size() > 1 ? "." + digits.substr(1) : "") + "e" + (exp < 0 ? "-" : "+") +
              exp_digits;
    }
    return (neg ? "-" : "") + out;
}

std::string split_text(const TimeoutGroups& g, const WaitSplit& w, double fast_below) {
    const size_t total =
        g.red_already.size() + g.fast.size() + g.slow.size() + g.between.size() + g.no_result.size();
    const std::string line_words = " (line: " + python_float_text(fast_below) + " s).";
    std::vector<std::string> out = {"Timed-out bugs: " + std::to_string(total) + "."};
    out.push_back(std::to_string(g.red_already.size()) + " already had a failing test.");
    out.push_back(std::to_string(g.fast.size()) + " had none and were stopped in a test faster than the line clean" +
                  line_words);
    out.push_back(std::to_string(g.slow.size()) +
                  " had none and were stopped in a test at or above the line clean" + line_words);
    out.push_back(std::to_string(g.between.size()) + " had none and were stopped between tests.");
    if (!g.no_result.empty())
        out.push_back(std::to_string(g.no_result.size()) + " left no result file, so no test is named: " +
                      join_numbers(g.no_result, ", "));
    if (g.slow_median_clean) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.2f", *g.slow_median_clean);
        out.push_back(std::string("Median clean time of the slow group's tests, per bug: ") + buf + " s.");
    }
    out.push_back("");
    for (const bool waits : {true, false}) {
        const size_t* t = waits ? w.totals_waits : w.totals_no_wait;
        out.push_back(std::to_string(t[0]) + " tests " + (waits ? "reach a wait" : "reach no wait") + ". They hold " +
                      std::to_string(t[1]) + " timed-out bugs, " + std::to_string(t[2]) +
                      " of them with no failing test.");
    }
    out.push_back("");
    out.push_back("side | bugs | with no failing test | test | how it reaches a wait | bug numbers");
    for (const WaitRow& r : w.rows) {
        std::vector<std::string> how;
        if (r.direct) how.push_back("named in the test");
        how.insert(how.end(), r.helpers.begin(), r.helpers.end());
        out.push_back(std::string(r.waits ? "waits" : "no wait") + " | " + std::to_string(r.bugs.size()) + " | " +
                      std::to_string(r.no_red.size()) + " | " + r.test + " | " + (how.empty() ? "-" : join(how, ", ")) +
                      " | " + join_numbers(r.bugs, ", "));
    }
    return join(out, "\n") + "\n";
}

}  // namespace mutate
