#include "gate.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include "core/strutil.h"

namespace mutate {

namespace {

// The bugs a test reaches whose run counted for it: one with a stored result
// that is not "incomplete", the one state score.h says is not counted, and
// with the test not among the tests no part of its run started
// (BugResult::never_ran). `unrun` counts the bugs left out for that alone.
std::vector<int> counted_bugs(const Report& r, const ReportTest& t, const std::string& id, size_t& unrun) {
    std::vector<int> out;
    unrun = 0;
    for (const int n : t.reaches) {
        const auto it = r.bugs.find(n);
        if (it == r.bugs.end() || it->second.state == "incomplete") continue;
        const std::vector<std::string>& never = it->second.never_ran;
        if (std::find(never.begin(), never.end(), id) != never.end()) {
            ++unrun;
            continue;
        }
        out.push_back(n);
    }
    return out;
}

// The gate's words for bugs left out because no part of their run started
// the test, or nothing when there were none.
std::string unrun_words(size_t unrun) {
    if (unrun == 0) return std::string();
    return "; " + std::to_string(unrun) + " more left out, because no part of their run started it";
}

std::string test_words(const TestRecord& t) {
    return gate_path(t.file) + ":" + std::to_string(t.line) + " \"" + t.name + "\"";
}


}  // namespace

std::string gate_path(const std::string& path) { return hydra::replace_all(path, "\\", "/"); }

AddedByFile parse_added_lines(const std::string& text) {
    AddedByFile out;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0)
            throw GateError("gate: an added-lines line has no file and tab: " + line);
        const std::string file = line.substr(0, tab);
        if (out.count(file)) throw GateError("gate: the added lines name " + file + " twice");
        std::set<int>& lines = out[file];
        const std::string list = line.substr(tab + 1);
        size_t at = 0;
        while (at < list.size()) {
            size_t comma = list.find(',', at);
            if (comma == std::string::npos) comma = list.size();
            const std::string number = list.substr(at, comma - at);
            // Digits only, and few enough that the number fits an int.
            const bool digits = !number.empty() && number.size() <= 9 &&
                                number.find_first_not_of("0123456789") == std::string::npos;
            const std::optional<double> v = digits ? hydra::parse_finite_number(number) : std::nullopt;
            if (!v || *v < 1)
                throw GateError("gate: " + file + " has an added line that is not a line number: " + number);
            lines.insert(static_cast<int>(*v));
            at = comma + 1;
        }
    }
    return out;
}

GateResult judge(const Report& r, const AddedByFile& added, const std::vector<std::string>& files) {
    GateResult g;
    std::set<std::string> named;
    for (const std::string& raw : files) {
        const std::string file = gate_path(raw);
        if (!named.insert(file).second) throw GateError("gate: --files names " + file + " twice");

        // The file's tests, by line.
        std::vector<std::pair<int, std::string>> tests;
        for (const auto& [id, t] : r.map.tests)
            if (gate_path(t.file) == file) tests.emplace_back(t.line, id);
        std::sort(tests.begin(), tests.end());
        if (tests.empty()) {
            g.file_lines.push_back("not judged: " + file + ": the run holds no test from the file");
            ++g.not_judged;
            continue;
        }

        const auto touched = added.find(file);
        bool any_judged = false;
        for (size_t i = 0; i < tests.size(); ++i) {
            const int first = tests[i].first;
            const bool last = i + 1 == tests.size();
            const int next = last ? 0 : tests[i + 1].first;
            bool inside = false;
            if (touched != added.end())
                for (const int l : touched->second)
                    if (l >= first && (last || l < next)) inside = true;
            if (!inside) continue;
            any_judged = true;

            const std::string& id = tests[i].second;
            const TestRecord& rec = r.map.tests.at(id);
            const std::string words = test_words(rec);
            const bool red = std::find(r.map.red_with_no_bug.begin(), r.map.red_with_no_bug.end(), id) !=
                             r.map.red_with_no_bug.end();
            const auto it = r.tests.find(id);
            const ReportTest none;
            const ReportTest& t = it == r.tests.end() ? none : it->second;
            if (red) {
                g.test_lines.push_back("not judged: " + words + ": it was red with no bug in the mapping run");
                ++g.not_judged;
                continue;
            }
            if (t.reaches.empty()) {
                g.test_lines.push_back("not judged: " + words + ": it reaches no planted bug");
                ++g.not_judged;
                continue;
            }
            size_t unrun = 0;
            const std::vector<int> counted = counted_bugs(r, t, id, unrun);
            if (!t.caught.empty()) {
                g.test_lines.push_back("passed: " + words + ": planted bugs caught " +
                                       std::to_string(t.caught.size()) + ", reached " +
                                       std::to_string(t.reaches.size()));
                ++g.passed;
                continue;
            }
            if (counted.empty()) {
                g.test_lines.push_back("not judged: " + words + ": planted bugs reached " +
                                       std::to_string(t.reaches.size()) + ", none with a run that counted and ran it" +
                                       unrun_words(unrun));
                ++g.not_judged;
                continue;
            }
            RefusedTest refused;
            refused.line = "refused: " + words + ": planted bugs with a counted run that ran it reached " +
                           std::to_string(counted.size()) + ", caught none" + unrun_words(unrun) +
                           "; gate.txt lists them";
            refused.bugs = counted;
            g.test_lines.push_back(refused.line);
            g.refused.push_back(std::move(refused));
        }
        if (!any_judged)
            g.file_lines.push_back("unchanged: " + file + ": the range added no line inside any of its tests");
    }
    return g;
}

std::string gate_text(const GateResult& g) {
    std::string out;
    for (const std::string& l : g.test_lines) out += l + "\n";
    for (const std::string& l : g.file_lines) out += l + "\n";
    out += "gate: " + std::to_string(g.refused.size()) + " refused, " + std::to_string(g.passed) + " passed, " +
           std::to_string(g.not_judged) + " not judged.\n";
    return out;
}

std::string gate_file_text(const GateResult& g, const Report& r) {
    std::string out;
    for (const RefusedTest& t : g.refused) {
        out += t.line + "\n";
        for (const int n : t.bugs) {
            const auto m = r.mutant_by_number.find(n);
            const auto b = r.bugs.find(n);
            out += "  bug " + std::to_string(n) + ": ";
            if (m != r.mutant_by_number.end())
                out += m->second.file + ":" + std::to_string(m->second.line) + "  " + m->second.change;
            out += "  " + (b == r.bugs.end() ? std::string("no run") : b->second.state) + "\n";
        }
    }
    return out;
}

}  // namespace mutate
