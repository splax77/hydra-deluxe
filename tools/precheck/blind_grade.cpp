#include "blind_grade.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "blind_formats.h"
#include "code_lexer.h"
#include "core/winstr.h"
#include "definitions.h"
#include "views.h"

namespace precheck {

namespace {

constexpr const char* kCodePrefix = "code/";
constexpr const char* kTestsPrefix = "code/tests/";

std::string trim_space(const std::string& s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// The digits `s` is, read as a line number, or nothing when it is empty,
// holds another character or is past long long's range.
std::optional<long long> line_number(const std::string& s) {
    if (s.empty() || s.size() > 18) return std::nullopt;
    for (char c : s)
        if (c < '0' || c > '9') return std::nullopt;
    return std::stoll(s);
}

bool same_path(const std::string& a, const std::string& b) { return cite_path_key(a) == cite_path_key(b); }

// A section's heading with spaces, then quotes, cut from both ends.
std::string heading_name(const std::string& heading) {
    std::string s = trim_space(heading);
    size_t a = 0;
    size_t b = s.size();
    while (a < b && s[a] == '"') ++a;
    while (b > a && s[b - 1] == '"') --b;
    return s.substr(a, b - a);
}

// One top-level definition or declaration of a file, or one #define. A
// namespace's own braces make no unit; what is inside them does.
struct Unit {
    std::string file;
    size_t scope = 0;  // the file's place in the scope file list
    int start = 0;
    int end = 0;
    std::string name;  // empty when the head names nothing
    bool test_case = false;
    bool body = false;  // whether it has a { } block of its own
    std::string head;   // the code from its start to its first "{" or ";"
    std::string code;   // its code (View::code)
    std::set<std::string> words;
};

std::set<std::string> words_of(const std::string& code) {
    std::set<std::string> out;
    for (size_t i = 0; i < code.size();) {
        if (!ident_start(code[i]) || (i > 0 && word_char(code[i - 1]))) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < code.size() && word_char(code[j])) ++j;
        out.insert(code.substr(i, j - i));
        i = j;
    }
    return out;
}

// The name a unit's head gives it: a type's name after struct, class, union
// or enum, or else the first word, not a keyword, that a "(" follows.
std::string head_name(const std::string& head) {
    static const std::regex type_head(
        R"(^\s*(?:template\s*<[^>]*>\s*)?(?:struct|class|union|enum(?:\s+class)?)\s+([A-Za-z_]\w*))");
    static const std::regex call_head(R"(([A-Za-z_]\w*)\s*\()");
    std::smatch m;
    if (std::regex_search(head, m, type_head)) return m[1].str();
    for (std::sregex_iterator it(head.begin(), head.end(), call_head), end; it != end; ++it) {
        const std::string w = (*it)[1].str();
        const size_t at = static_cast<size_t>(it->position(1));
        if (at > 0 && word_char(head[at - 1])) continue;
        if (!is_cpp_keyword(w)) return w;
    }
    return {};
}

bool line_continues(const std::string& line) {
    const std::string t = trim_space(line);
    return !t.empty() && t.back() == '\\';
}

// The top-level units of `view`, the file `file`, in file order. A unit ends
// at a ";" outside any block of its own, or at the "}" that closes its own
// block (and a ";" right after it). A "{" inside the head's parentheses, such
// as a default argument's "{}", is not its block. A preprocessor line between
// units belongs to none.
std::vector<Unit> top_units(const View& view, const std::string& file, size_t scope,
                            const std::vector<TestCaseSpan>& cases) {
    const std::string& code = view.code;
    std::vector<Unit> out;
    std::vector<int> ns;  // the brace depth each open namespace block sits at
    int depth = 0;
    size_t cur = std::string::npos;
    int parens = 0;
    bool opened = false;
    size_t head_end = std::string::npos;
    auto finish = [&](size_t last) {
        Unit u;
        u.file = file;
        u.scope = scope;
        u.start = view.line_of(cur);
        u.end = view.line_of(last);
        u.body = opened;
        u.code = code.substr(cur, last + 1 - cur);
        u.head = code.substr(cur, (head_end == std::string::npos ? last + 1 : head_end) - cur);
        u.words = words_of(u.code);
        u.name = head_name(u.head);
        for (const TestCaseSpan& t : cases)
            if (t.first_line == u.start) {
                u.test_case = true;
                u.name = t.name;
            }
        out.push_back(std::move(u));
        cur = std::string::npos;
    };
    for (size_t i = 0; i < code.size(); ++i) {
        const char c = code[i];
        if (cur == std::string::npos) {
            if (std::isspace(static_cast<unsigned char>(c))) continue;
            if (c == '#') {
                // Skip the directive and each line its "\" carries on to.
                int n = view.line_of(i);
                while (line_continues(view.line(code, n)) && n < view.line_count()) ++n;
                i = n < view.line_count() ? view.line_starts[static_cast<size_t>(n)] - 1 : code.size();
                continue;
            }
            if (c == '}') {
                --depth;
                if (!ns.empty() && depth == ns.back()) ns.pop_back();
                continue;
            }
            cur = i;
            parens = 0;
            opened = false;
            head_end = std::string::npos;
        }
        const int base = static_cast<int>(ns.size());
        if (c == '(') ++parens;
        else if (c == ')') --parens;
        else if (c == '{') {
            if (!opened && parens == 0 && depth == base) {
                head_end = i;
                if (is_namespace_head(code.substr(cur, i - cur))) {
                    ns.push_back(depth);
                    ++depth;
                    cur = std::string::npos;
                    continue;
                }
                opened = true;
            }
            ++depth;
        } else if (c == '}') {
            --depth;
            if (opened && depth == base) {
                size_t last = i;
                size_t j = i + 1;
                while (j < code.size() && (code[j] == ' ' || code[j] == '\t')) ++j;
                if (j < code.size() && code[j] == ';') last = j;
                finish(last);
                i = last;
            } else if (!ns.empty() && depth == ns.back() && !opened) {
                // A namespace closed under a head that never ended.
                ns.pop_back();
                cur = std::string::npos;
            }
        } else if (c == ';' && !opened && parens == 0 && depth == base) {
            if (head_end == std::string::npos) head_end = i;
            finish(i);
        }
    }
    return out;
}

// One unit per "#define NAME", with the lines its "\" carries on to.
std::vector<Unit> macro_units(const View& view, const std::string& file, size_t scope) {
    static const std::regex define(R"(^\s*#\s*define\s+([A-Za-z_]\w*))");
    std::vector<Unit> out;
    for (int n = 1; n <= view.line_count(); ++n) {
        const std::string line = view.line(view.code, n);
        std::smatch m;
        if (!std::regex_search(line, m, define)) continue;
        Unit u;
        u.file = file;
        u.scope = scope;
        u.start = n;
        u.name = m[1].str();
        int end = n;
        while (line_continues(view.line(view.code, end)) && end < view.line_count()) ++end;
        u.end = end;
        for (int k = n; k <= end; ++k) u.code += view.line(view.code, k) + "\n";
        u.head = u.code;
        u.words = words_of(u.code);
        out.push_back(std::move(u));
        n = end;
    }
    return out;
}

// The UI tests among `units`: a unit whose head takes an ImGuiTestContext*
// and that another unit lists in a { "<name>", <function> } entry or a
// register_test(<engine>, "<name>", <function>) call. Read in the code view,
// where a string keeps its quotes and loses its inside, so a name in a
// comment or a string lists nothing. Returns the UI tests' and the listing
// units' indexes.
std::pair<std::set<size_t>, std::set<size_t>> ui_registrations(const std::vector<Unit>& units) {
    static const std::regex takes_context(R"(\(\s*ImGuiTestContext\s*\*\s*\w*\s*\))");
    static const std::regex entry(R"(\{\s*"[^"\n]*"\s*,\s*&?([A-Za-z_]\w*)\s*\})");
    static const std::regex call(R"(\bregister_test\s*\(\s*\w+\s*,\s*"[^"\n]*"\s*,\s*&?([A-Za-z_]\w*)\s*\))");
    std::map<std::string, size_t> runnable;
    for (size_t i = 0; i < units.size(); ++i)
        if (!units[i].name.empty() && std::regex_search(units[i].head, takes_context)) runnable[units[i].name] = i;
    std::set<size_t> registered;
    std::set<size_t> tables;
    for (size_t i = 0; i < units.size(); ++i) {
        bool lists = false;
        for (const std::regex* re : {&entry, &call})
            for (std::sregex_iterator it(units[i].code.begin(), units[i].code.end(), *re), end; it != end; ++it) {
                auto r = runnable.find((*it)[1].str());
                if (r == runnable.end() || r->second == i) continue;
                registered.insert(r->second);
                lists = true;
            }
        if (lists) tables.insert(i);
    }
    return {registered, tables};
}

// The copy path the quoted include `inc` of `file` names under code/tests/,
// tried beside the file, then under code/tests and code, or nothing.
std::optional<std::string> include_in_tests(const std::string& copy, const std::string& file, const std::string& inc) {
    const std::string here = file.substr(0, file.rfind('/') == std::string::npos ? 0 : file.rfind('/'));
    for (const std::string& base : {here, std::string("code/tests"), std::string("code")}) {
        const std::string cand =
            std::filesystem::u8path(base + "/" + inc).lexically_normal().generic_u8string();
        if (cand.rfind(kTestsPrefix, 0) != 0) continue;
        const std::optional<std::string> real = copy_file(copy, cand);
        if (real && hydra::file_exists_utf8(*real)) return cand;
    }
    return std::nullopt;
}

struct ScopeFile {
    std::string path;
    View view;
    std::map<int, std::vector<std::string>> seams;  // line -> labels
};

ScopeFile read_scope_file(const std::string& copy, const std::string& path, const std::vector<SeamForm>& forms) {
    const std::optional<std::string> real = copy_file(copy, path);
    if (!real || !hydra::file_exists_utf8(*real)) throw std::invalid_argument("a slice file is not in the copy: " + path);
    const std::string text = hydra::read_file_text(*real);
    ScopeFile f;
    f.path = path;
    f.view = make_view(text, codelex::Lang::Cpp);
    for (SeamHit& h : find_seams(text, path, forms)) f.seams[h.line] = std::move(h.labels);
    return f;
}

}  // namespace

std::vector<SliceRange> parse_slice_ranges(const std::string& arg) {
    std::vector<SliceRange> out;
    size_t at = 0;
    while (at <= arg.size()) {
        size_t comma = arg.find(',', at);
        if (comma == std::string::npos) comma = arg.size();
        const std::string part = trim_space(arg.substr(at, comma - at));
        at = comma + 1;
        const size_t colon = part.rfind(':');
        const size_t dash = colon == std::string::npos ? std::string::npos : part.find('-', colon);
        std::optional<long long> first;
        std::optional<long long> last;
        if (colon != std::string::npos && colon > 0 && dash != std::string::npos) {
            first = line_number(part.substr(colon + 1, dash - colon - 1));
            last = line_number(part.substr(dash + 1));
        }
        if (!first || !last || *first > *last)
            throw std::invalid_argument("a slice range is <path>:<first>-<last>: " + part);
        SliceRange r;
        r.path = part.substr(0, colon);
        std::replace(r.path.begin(), r.path.end(), '\\', '/');
        if (r.path.rfind(kCodePrefix, 0) != 0) r.path = kCodePrefix + r.path;
        r.first = *first;
        r.last = *last;
        out.push_back(std::move(r));
    }
    return out;
}

GradeResult own_seams(const std::string& copy, const std::vector<SliceRange>& ranges,
                      const std::vector<SeamForm>& forms) {
    // The slice files, each once in the order its first range names it, then
    // the tests/ headers they include, each followed by the .cpp beside it.
    std::vector<ScopeFile> scope;
    std::set<std::string> seen;
    for (const SliceRange& r : ranges)
        if (seen.insert(r.path).second) scope.push_back(read_scope_file(copy, r.path, forms));
    const size_t slice_count = scope.size();
    static const std::regex include(R"(^\s*#\s*include\s+"([^"]+)")");
    for (size_t i = 0; i < slice_count; ++i) {
        std::vector<std::string> found;
        for (int n = 1; n <= scope[i].view.line_count(); ++n) {
            const std::string line = scope[i].view.line(scope[i].view.raw, n);
            std::smatch m;
            if (!std::regex_search(line, m, include)) continue;
            const std::optional<std::string> inc = include_in_tests(copy, scope[i].path, m[1].str());
            if (!inc) continue;
            found.push_back(*inc);
            if (inc->size() > 2 && inc->compare(inc->size() - 2, 2, ".h") == 0) {
                const std::string cpp = inc->substr(0, inc->size() - 2) + ".cpp";
                const std::optional<std::string> real = copy_file(copy, cpp);
                if (real && hydra::file_exists_utf8(*real)) found.push_back(cpp);
            }
        }
        for (const std::string& p : found)
            if (seen.insert(p).second) scope.push_back(read_scope_file(copy, p, forms));
    }

    GradeResult result;
    std::vector<Unit> slice_units;
    std::vector<Unit> outside;
    // Each slice file's seam lines inside its ranges, in slice file order.
    std::vector<GradedHit> in_range;
    for (size_t fi = 0; fi < scope.size(); ++fi) {
        const ScopeFile& f = scope[fi];
        const std::vector<TestCaseSpan> cases = test_cases(f.view.raw, f.path);
        std::vector<Unit> units = top_units(f.view, f.path, fi, cases);
        const bool in_slice = fi < slice_count;
        auto inside = [&](int n) {
            for (const SliceRange& r : ranges)
                if (r.path == f.path && r.first <= n && n <= r.last) return true;
            return false;
        };
        if (in_slice) {
            result.line_counts.emplace_back(f.path, f.view.line_count());
            for (const auto& [line, labels] : f.seams)
                if (inside(line)) {
                    GradedHit h;
                    h.path = f.path;
                    h.line = line;
                    h.labels = labels;
                    in_range.push_back(std::move(h));
                }
        }
        for (Unit& u : units) {
            bool overlaps = false;
            if (in_slice)
                for (const SliceRange& r : ranges)
                    if (r.path == f.path && u.start <= r.last && r.first <= u.end) overlaps = true;
            if (overlaps) slice_units.push_back(std::move(u));
            else if (!u.name.empty() && !u.test_case) outside.push_back(std::move(u));
        }
        for (Unit& u : macro_units(f.view, f.path, fi)) outside.push_back(std::move(u));
    }

    const auto [registered, tables] = ui_registrations(slice_units);
    for (size_t i : registered) slice_units[i].test_case = true;
    std::set<size_t> helpers;
    for (size_t h = 0; h < slice_units.size(); ++h) {
        if (slice_units[h].name.empty() || slice_units[h].test_case) continue;
        for (size_t u = 0; u < slice_units.size(); ++u)
            if (u != h && contains_code(slice_units[u].code, slice_units[h].name)) {
                helpers.insert(h);
                break;
            }
    }

    // The units a test can reach by name: the slice helpers, then the units
    // outside the slice. An index below slice_units.size() is a slice unit.
    std::multimap<std::string, size_t> by_name;
    for (size_t h : helpers) by_name.emplace(slice_units[h].name, h);
    for (size_t o = 0; o < outside.size(); ++o) by_name.emplace(outside[o].name, slice_units.size() + o);
    auto unit_at = [&](size_t k) -> const Unit& {
        return k < slice_units.size() ? slice_units[k] : outside[k - slice_units.size()];
    };
    auto scope_of = [&](const Unit& u) -> const ScopeFile& { return scope[u.scope]; };

    std::set<std::pair<std::string, int>> owned;
    for (size_t ti = 0; ti < slice_units.size(); ++ti) {
        if (helpers.count(ti) || tables.count(ti)) continue;
        const Unit& t = slice_units[ti];
        GradedTest g;
        g.path = t.file;
        g.test.name = t.name;
        g.test.first_line = t.start;
        g.test.last_line = t.end;
        g.listed = t.test_case || (!t.name.empty() && t.body);
        const int test_index = static_cast<int>(result.tests.size());
        result.tests.push_back(std::move(g));

        // What the test reaches: slice helpers lead on to what they name; a
        // unit outside the slice is read one step only.
        std::set<size_t> reached;
        std::vector<size_t> todo{ti};
        while (!todo.empty()) {
            const size_t k = todo.back();
            todo.pop_back();
            for (const std::string& w : unit_at(k).words) {
                auto [a, b] = by_name.equal_range(w);
                for (auto it = a; it != b; ++it) {
                    if (it->second == ti || !reached.insert(it->second).second) continue;
                    if (it->second < slice_units.size()) todo.push_back(it->second);
                }
            }
        }
        std::vector<const Unit*> own{&t};
        for (size_t k : reached) own.push_back(&unit_at(k));

        std::set<std::pair<std::string, int>> mine;
        for (const GradedHit& h : in_range) {
            bool covered = false;
            for (const Unit* u : own)
                if (u->file == h.path && u->start <= h.line && h.line <= u->end) covered = true;
            if (!covered) continue;
            GradedHit row = h;
            row.test = test_index;
            mine.emplace(h.path, h.line);
            result.hits.push_back(std::move(row));
        }
        std::vector<const Unit*> out_of_range(own.begin() + 1, own.end());
        std::sort(out_of_range.begin(), out_of_range.end(), [](const Unit* a, const Unit* b) {
            return std::tie(a->name, a->scope, a->start) < std::tie(b->name, b->scope, b->start);
        });
        for (const Unit* u : out_of_range) {
            const ScopeFile& f = scope_of(*u);
            for (auto it = f.seams.lower_bound(u->start); it != f.seams.end() && it->first <= u->end; ++it) {
                if (!mine.emplace(u->file, it->first).second) continue;
                GradedHit row;
                row.test = test_index;
                row.path = u->file;
                row.line = it->first;
                row.labels = it->second;
                result.hits.push_back(std::move(row));
            }
        }
        owned.insert(mine.begin(), mine.end());
    }
    for (const GradedHit& h : in_range)
        if (!owned.count({h.path, h.line})) result.hits.push_back(h);
    return result;
}

GradeResult grade_seams(const std::string& copy, const std::vector<SliceRange>& ranges, const std::string& facts,
                        const std::vector<SeamForm>& forms) {
    const std::vector<FactsSection> sections = read_facts_lenient(facts);
    GradeResult result = own_seams(copy, ranges, forms);

    // Each test's sections, by index into `sections`.
    std::vector<std::vector<size_t>> mine(result.tests.size());
    for (size_t ti = 0; ti < result.tests.size(); ++ti) {
        const GradedTest& t = result.tests[ti];
        for (size_t si = 0; si < sections.size(); ++si) {
            const FactsSection& s = sections[si];
            const bool by_place = s.location && same_path(s.location->path, t.path) &&
                                  t.test.first_line <= s.location->a && s.location->a <= t.test.last_line;
            const bool by_name = !t.test.name.empty() && heading_name(s.name) == t.test.name &&
                                 (!s.location || same_path(s.location->path, t.path));
            if (by_place || by_name) mine[ti].push_back(si);
        }
        result.tests[ti].has_section = !mine[ti].empty();
    }
    const std::vector<std::string>& seam_words = seam_sources();
    for (GradedHit& h : result.hits) {
        if (h.test < 0) continue;
        for (size_t si : mine[static_cast<size_t>(h.test)])
            for (const FactsInput& in : sections[si].inputs) {
                if (!in.source ||
                    std::find(seam_words.begin(), seam_words.end(), *in.source) == seam_words.end())
                    continue;
                for (const Cite& c : in.trace)
                    if (c.covers(h.path, h.line)) h.found = true;
            }
    }
    return result;
}

std::string grade_report(const GradeResult& result, const std::vector<SliceRange>& ranges) {
    std::string out;
    for (const auto& [path, count] : result.line_counts) {
        std::string spans;
        for (const SliceRange& r : ranges)
            if (r.path == path) {
                if (!spans.empty()) spans += ", ";
                spans += std::to_string(r.first) + "-" + std::to_string(r.last);
            }
        out += "slice file: " + path + " | lines: " + std::to_string(count) + " | range: " + spans + "\n";
    }
    auto label = [&](int test) {
        if (test < 0) return std::string("no test");
        const GradedTest& t = result.tests[static_cast<size_t>(test)];
        return t.test.name.empty() ? t.path + ":" + std::to_string(t.test.first_line) : t.test.name;
    };
    auto joined = [](const std::vector<std::string>& labels) {
        std::string s;
        for (const std::string& l : labels) s += (s.empty() ? "" : ", ") + l;
        return s;
    };
    for (size_t i = 0; i < result.tests.size(); ++i) {
        const GradedTest& t = result.tests[i];
        if (!t.listed) continue;
        out += "test: " + label(static_cast<int>(i)) + " | " + t.path + ":" + std::to_string(t.test.first_line) + "-" +
               std::to_string(t.test.last_line) + " | facts section: " + (t.has_section ? "yes" : "no") + "\n";
    }
    int missed = 0;
    for (const GradedHit& h : result.hits) {
        out += "hit: " + label(h.test) + " | " + h.path + ":" + std::to_string(h.line) + " | " + joined(h.labels) +
               " | " + (h.found ? "found" : "missed") + "\n";
        if (!h.found) ++missed;
    }
    out += "hits: " + std::to_string(result.hits.size()) + "\n";
    out += "found: " + std::to_string(static_cast<int>(result.hits.size()) - missed) + "\n";
    out += "missed: " + std::to_string(missed) + "\n";
    for (const GradedHit& h : result.hits)
        if (!h.found)
            out += "miss: " + label(h.test) + " | " + h.path + ":" + std::to_string(h.line) + " | " +
                   joined(h.labels) + "\n";
    return out;
}

}  // namespace precheck
