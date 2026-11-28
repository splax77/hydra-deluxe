#include "blind_grade.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "blind_formats.h"
#include "code_lexer.h"
#include "core/winstr.h"
#include "views.h"

namespace precheck {

namespace {

constexpr const char* kCodePrefix = "code/";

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

GradeResult grade_seams(const std::string& copy, const std::vector<SliceRange>& ranges, const std::string& facts,
                        const std::vector<SeamForm>& forms) {
    const std::vector<FactsSection> sections = read_facts_lenient(facts);
    // Each slice file once, in the order its first range names it.
    std::vector<std::string> files;
    std::set<std::string> seen;
    for (const SliceRange& r : ranges)
        if (seen.insert(r.path).second) files.push_back(r.path);

    GradeResult result;
    for (const std::string& path : files) {
        const std::optional<std::string> real = copy_file(copy, path);
        if (!real || !hydra::file_exists_utf8(*real))
            throw std::invalid_argument("a slice file is not in the copy: " + path);
        const std::string text = hydra::read_file_text(*real);
        result.line_counts.emplace_back(path, make_view(text, codelex::Lang::Cpp).line_count());
        auto inside = [&](long long n) {
            for (const SliceRange& r : ranges)
                if (r.path == path && r.first <= n && n <= r.last) return true;
            return false;
        };

        const size_t first_test = result.tests.size();
        for (const TestCaseSpan& t : test_cases(text, path)) {
            if (!inside(t.first_line)) continue;
            GradedTest g;
            g.path = path;
            g.test = t;
            result.tests.push_back(std::move(g));
        }
        for (const SeamHit& h : find_seams(text, path, forms)) {
            if (!inside(h.line)) continue;
            GradedHit g;
            g.path = path;
            g.line = h.line;
            g.labels = h.labels;
            for (size_t i = first_test; i < result.tests.size(); ++i) {
                const TestCaseSpan& t = result.tests[i].test;
                if (t.first_line <= h.line && h.line <= t.last_line) g.test = static_cast<int>(i);
            }
            result.hits.push_back(std::move(g));
        }
    }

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
