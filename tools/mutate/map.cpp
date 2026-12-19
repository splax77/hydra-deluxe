#include "map.h"

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

#include "gate.h"
#include "shared.h"

namespace mutate {

namespace {

// The record kinds and how many fields follow each kind (listener.cpp's
// header).
const std::map<std::string, size_t>& record_fields() {
    static const std::map<std::string, size_t> fields = {
        {"start", 3}, {"test", 5}, {"check", 3}, {"exception", 2}, {"outside", 2},
    };
    return fields;
}

// The two <when> values of an outside record (listener.cpp's header).
bool known_when(const std::string& when) {
    return when == "before any test" || when == "outside any test";
}

// A whole number of zero or more, or MapError naming `what`.
int whole_number(const std::string& text, const std::string& what) {
    int value = 0;
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (!all_digits(text) || ec != std::errc() || ptr != end)
        throw MapError("map: " + what + " \"" + text + "\" is not a whole number");
    return value;
}

// A switch list as the listener writes it: numbers split by commas, empty
// for none.
std::vector<int> switch_list(const std::string& field) {
    std::vector<int> out;
    if (field.empty()) return out;
    size_t from = 0;
    while (true) {
        const size_t comma = field.find(',', from);
        out.push_back(whole_number(field.substr(from, comma == std::string::npos ? std::string::npos : comma - from),
                                   "a switch number"));
        if (comma == std::string::npos) break;
        from = comma + 1;
    }
    return out;
}

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out;
    size_t from = 0;
    while (true) {
        const size_t tab = line.find('\t', from);
        out.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
        if (tab == std::string::npos) break;
        from = tab + 1;
    }
    return out;
}

// The file's lines, each without its line break. A last line with no line
// break after it is left out and reported through `partial`.
std::vector<std::string> whole_lines(const std::string& text, bool& partial) {
    std::vector<std::string> out;
    size_t from = 0;
    while (from < text.size()) {
        const size_t nl = text.find('\n', from);
        if (nl == std::string::npos) {
            partial = true;
            break;
        }
        out.push_back(text.substr(from, nl - from));
        from = nl + 1;
    }
    return out;
}

std::string sorted_list(std::vector<std::string> items) {
    std::sort(items.begin(), items.end());
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += ", ";
        out += items[i];
    }
    return out;
}

// A console line that heads a test (file_line_to_stream in doctest.h, with
// its default "(" and "):"): the file and line, or none.
std::optional<std::pair<std::string, int>> header_of(const std::string& line) {
    if (line.size() < 4 || line.compare(line.size() - 2, 2, "):") != 0) return std::nullopt;
    const size_t open = line.rfind('(', line.size() - 3);
    if (open == std::string::npos || open == 0) return std::nullopt;
    const std::string digits = line.substr(open + 1, line.size() - 2 - open - 1);
    if (!all_digits(digits)) return std::nullopt;
    return std::make_pair(line.substr(0, open), whole_number(digits, "a test header's line"));
}

// A console line that gives a test's time (test_case_end in doctest.h,
// "<seconds> s: <name>" with the seconds in fixed notation): the seconds and
// the name, or none.
std::optional<std::pair<double, std::string>> time_of(const std::string& line) {
    static const std::string kMark = " s: ";
    const size_t mark = line.find(kMark);
    if (mark == std::string::npos) return std::nullopt;
    const std::string number = line.substr(0, mark);
    const size_t dot = number.find('.');
    if (dot == std::string::npos || !all_digits(number.substr(0, dot)) || !all_digits(number.substr(dot + 1)))
        return std::nullopt;
    double seconds = 0;
    const char* end = number.data() + number.size();
    const auto [ptr, ec] = std::from_chars(number.data(), end, seconds, std::chars_format::fixed);
    if (ec != std::errc() || ptr != end) return std::nullopt;
    return std::make_pair(seconds, line.substr(mark + kMark.size()));
}

}  // namespace

std::string unescape_field(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c != '\\') {
            out += c;
            continue;
        }
        if (i + 1 == text.size()) throw MapError("map: a listener field ends in a lone backslash: " + text);
        const char next = text[++i];
        switch (next) {
            case '\\': out += '\\'; break;
            case 't': out += '\t'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            default:
                throw MapError(std::string("map: a listener field holds the escape \\") + next +
                               ", which listener.cpp never writes: " + text);
        }
    }
    return out;
}

std::string test_id(const std::string& name, const std::string& file, int line) {
    return file + ":" + std::to_string(line) + " " + name;
}

ListenerFile parse_listener(const std::string& text) {
    ListenerFile out;
    std::set<std::string> started;
    std::optional<std::string> current;
    std::optional<std::string> current_name;
    for (const std::string& raw : whole_lines(text, out.partial_line)) {
        if (raw.empty()) continue;
        std::vector<std::string> fields = split_tabs(raw);
        for (std::string& f : fields) f = unescape_field(f);
        const std::string kind = fields.front();
        const std::vector<std::string> rest(fields.begin() + 1, fields.end());
        const auto known = record_fields().find(kind);
        if (known == record_fields().end() || known->second != rest.size())
            throw MapError("map: a listener line this reader cannot read: " + raw);
        if (kind == "start") {
            current = test_id(rest[0], rest[1], whole_number(rest[2], "a test's line"));
            current_name = rest[0];
            started.insert(*current);
        } else if (kind == "test") {
            TestRecord t;
            t.name = rest[0];
            t.file = rest[1];
            t.line = whole_number(rest[2], "a test's line");
            const std::string id = test_id(t.name, t.file, t.line);
            if (out.tests.count(id) != 0) throw MapError("map: the listener wrote test " + id + " twice");
            if (rest[3] != "passed" && rest[3] != "failed")
                throw MapError("map: test " + id + " has the verdict \"" + rest[3] + "\"");
            t.passed = rest[3] == "passed";
            t.switches = switch_list(rest[4]);
            out.tests.emplace(id, std::move(t));
            out.order.push_back(id);
            started.erase(id);
            current.reset();
            current_name.reset();
        } else if (kind == "check" || kind == "exception") {
            if (!current || rest[0] != *current_name)
                throw MapError("map: a " + kind + " record outside the test it names: " + raw);
            if (kind == "check")
                out.checks[*current].push_back({rest[1], whole_number(rest[2], "a check's line")});
            else
                out.exceptions[*current].push_back(rest[1]);
        } else {  // outside
            if (!known_when(rest[0])) throw MapError("map: an outside record with the time \"" + rest[0] + "\"");
            const std::vector<int> switches = switch_list(rest[1]);
            std::vector<int>& by_when = out.outside[rest[0]];
            by_when.insert(by_when.end(), switches.begin(), switches.end());
            out.outside_at.push_back({out.order.size(), switches});
        }
    }
    out.unended.assign(started.begin(), started.end());
    out.running_at_end = current;
    return out;
}

TestMap build_map(const ListenerFile& parsed, const std::set<int>& listed) {
    TestMap m;
    m.tests = parsed.tests;
    m.order = parsed.order;
    for (const std::string& id : parsed.order) {
        const TestRecord& t = parsed.tests.at(id);
        for (const int n : t.switches) m.reach[n].push_back(id);
        if (!t.passed) m.red_with_no_bug.push_back(id);
    }
    std::set<int> outside;
    for (const auto& by_when : parsed.outside) outside.insert(by_when.second.begin(), by_when.second.end());
    m.outside.assign(outside.begin(), outside.end());
    std::set<int> unknown;
    for (const auto& reached : m.reach)
        if (listed.count(reached.first) == 0) unknown.insert(reached.first);
    for (const int n : outside)
        if (listed.count(n) == 0) unknown.insert(n);
    if (!unknown.empty()) {
        std::string names;
        for (const int n : unknown) names += (names.empty() ? "" : ", ") + std::to_string(n);
        throw MapError("map: the mapping run reached switches mutants.json does not list (" + names +
                       "); the build is not of these copies");
    }
    return m;
}

std::vector<int> reached_switches(const TestMap& m) {
    std::set<int> all(m.outside.begin(), m.outside.end());
    for (const auto& reached : m.reach) all.insert(reached.first);
    return {all.begin(), all.end()};
}

TestFiles files_for(int n, const TestMap& m, const TestFiles& test_files) {
    if (std::binary_search(m.outside.begin(), m.outside.end(), n)) {
        if (!test_files) return std::nullopt;
        const std::set<std::string> named(test_files->begin(), test_files->end());
        return std::vector<std::string>(named.begin(), named.end());
    }
    std::set<std::string> holding;  // the test files that hold a reaching test
    const auto reached = m.reach.find(n);
    if (reached != m.reach.end())
        for (const std::string& id : reached->second) holding.insert(m.tests.at(id).file);
    return std::vector<std::string>(holding.begin(), holding.end());
}

namespace {

// The filter text for `files`. With `any_slash`, each slash of either kind
// becomes doctest's one-character wildcard, so the name selects the file whichever
// slash doctest registered it with; a name the caller typed with a wildcard is
// still refused, so no wildcard in the filter is one the user wrote.
std::vector<std::string> filter_text(const TestFiles& files, bool any_slash) {
    if (!files) return {};
    if (files->empty()) throw MapError("map: a run with no test file to run");
    std::string arg = "-sf=";
    for (size_t i = 0; i < files->size(); ++i) {
        const std::string& f = (*files)[i];
        if (f.find_first_of("*?") != std::string::npos)
            throw MapError("map: the test file " + f + " holds a doctest wildcard, so no filter names it alone");
        if (i > 0) arg += ',';
        for (const char c : f) {
            if (any_slash && (c == '/' || c == '\\')) {
                arg += '?';
                continue;
            }
            if (c == '\\' || c == ',') arg += '\\';
            arg += c;
        }
    }
    return {arg};
}

}  // namespace

std::vector<std::string> filter_arg(const TestFiles& files) { return filter_text(files, false); }

void check_test_files(const TestFiles& test_files, const TestMap& m) {
    if (!test_files) return;
    // Both sides go through gate_path, the one owner of the slash rule.
    std::set<std::string> named;
    for (const std::string& f : *test_files) named.insert(gate_path(f));
    std::set<std::string> recorded;
    for (const std::string& id : m.order) recorded.insert(gate_path(m.tests.at(id).file));
    std::vector<std::string> empty;
    for (const std::string& f : named)
        if (recorded.count(f) == 0) empty.push_back(f);
    if (!empty.empty())
        throw MapError("map: the mapping run recorded no test from " + sorted_list(empty) +
                       "; give each file as a test header in map.log prints it, with either slash");
    std::vector<std::string> unnamed;
    for (const std::string& f : recorded)
        if (named.count(f) == 0) unnamed.push_back(f);
    if (!unnamed.empty())
        throw MapError("map: the mapping run recorded tests from " + sorted_list(unnamed) +
                       ", which --test-files does not name");
}

TestFiles recorded_test_files(const TestFiles& test_files, const TestMap& m) {
    if (!test_files) return std::nullopt;
    std::set<std::string> named;
    for (const std::string& f : *test_files) named.insert(gate_path(f));
    std::set<std::string> recorded;
    for (const std::string& id : m.order) {
        const std::string& file = m.tests.at(id).file;
        if (named.count(gate_path(file)) != 0) recorded.insert(file);
    }
    return std::vector<std::string>(recorded.begin(), recorded.end());
}

const std::string& duration_arg() {
    static const std::string arg = "--duration=true";
    return arg;
}

std::vector<std::string> run_args(std::optional<int> n, const TestMap& m, const TestFiles& test_files,
                                  size_t first) {
    if (first == 0) throw MapError("map: a part's starting place counts from 1, and was 0");
    if (!n) {
        if (first != 1)
            throw MapError("map: the mapping run has no parts, so it starts at place 1, not " + std::to_string(first));
        std::vector<std::string> args = {duration_arg()};
        TestFiles named;
        if (test_files) {
            const std::set<std::string> unique(test_files->begin(), test_files->end());
            named = std::vector<std::string>(unique.begin(), unique.end());
        }
        // The listener's paths come from this build, which may record either
        // slash; the bug runs name the recorded paths, this run cannot.
        const std::vector<std::string> filter = filter_text(named, true);
        args.insert(args.end(), filter.begin(), filter.end());
        return args;
    }
    std::vector<std::string> args = filter_arg(files_for(*n, m, test_files));
    if (first != 1) args.push_back("--first=" + std::to_string(first));
    return args;
}

TestFiles given_test_files(const TestFiles& names) {
    if (!names) return std::nullopt;
    std::vector<std::string> out;
    for (const std::string& name : *names) out.push_back(gate_path(name));
    return out;
}

std::vector<std::string> expected_tests(const TestFiles& files, const TestMap& m) {
    if (!files) return m.order;
    const std::set<std::string> wanted(files->begin(), files->end());
    std::vector<std::string> out;
    for (const std::string& id : m.order)
        if (wanted.count(m.tests.at(id).file) != 0) out.push_back(id);
    return out;
}

std::map<std::string, double> parse_durations(const std::string& log_text, const TestMap& m) {
    std::map<std::string, std::vector<std::string>> by_name;
    for (const std::string& id : m.order) by_name[m.tests.at(id).name].push_back(id);
    std::map<std::string, double> out;
    std::optional<std::pair<std::string, int>> header;
    size_t from = 0;
    while (from < log_text.size()) {
        size_t nl = log_text.find('\n', from);
        if (nl == std::string::npos) nl = log_text.size();
        std::string line = log_text.substr(from, nl - from);
        from = nl + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (const auto h = header_of(line)) {
            header = h;
            continue;
        }
        const auto timed = time_of(line);
        if (!timed) continue;
        const std::string& name = timed->second;
        const auto found = by_name.find(name);
        if (found == by_name.end())
            throw MapError("map: the test time \"" + line + "\" in the console output names no test the listener "
                           "recorded");
        std::vector<std::string> named = found->second;
        if (named.size() > 1) {
            std::vector<std::string> told;
            for (const std::string& id : named)
                if (header && id == test_id(name, header->first, header->second)) told.push_back(id);
            if (told.size() != 1)
                throw MapError("map: the test time \"" + line + "\" in the console output names " +
                               std::to_string(named.size()) + " tests, and no header just before it says which");
            named = told;
        }
        const std::string& id = named.front();
        if (out.count(id) != 0) throw MapError("map: the console output gives test " + id + " two times");
        out[id] = timed->first;
        // A header belongs to one test's time; the next time needs its own.
        header.reset();
    }
    return out;
}

void add_test_seconds(TestMap& m, const std::map<std::string, double>& durations) {
    std::vector<std::string> missing;
    for (const std::string& id : m.order)
        if (durations.count(id) == 0) missing.push_back(id);
    if (!missing.empty())
        throw MapError("map: the mapping run's console output gives no time for " + std::to_string(missing.size()) +
                       " tests, first " + missing.front());
    for (const std::string& id : m.order) m.tests.at(id).seconds = durations.at(id);
}

}  // namespace mutate
