#include "score.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "core/winstr.h"
#include "shared.h"

namespace mutate {

namespace {

namespace fs = std::filesystem;
using ojson = nlohmann::ordered_json;

// The 5 s of the user's "own time plus 5s" (score.h, test_timeout_seconds).
constexpr double kStuckMarginSeconds = 5.0;

// doctest's console reporter prints this before the message of an exception
// it reports as a crash, and never for an exception a test threw
// (ConsoleReporter::test_case_exception in third_party/doctest/doctest.h).
const std::string& crash_tag() {
    static const std::string tag = "test case CRASHED: ";
    return tag;
}

// An NTSTATUS whose two top bits are set has error severity (Microsoft's
// NTSTATUS documentation, [MS-ERREF] 2.3); winnt.h names those bits. A process
// an unhandled exception or a fast fail ends exits with such a code.
constexpr int64_t kNtstatusError = static_cast<int64_t>(ERROR_SEVERITY_ERROR);
// The process was stopped with Ctrl+C, so it did not crash.
constexpr int64_t kNtstatusControlCExit = static_cast<int64_t>(STATUS_CONTROL_C_EXIT);

// The exit code of an abort no handler stops: abort calls _exit(3) when
// Windows error reporting is off (Microsoft's abort documentation, Remarks),
// and doctest turns it off (_set_abort_behavior in FatalConditionHandler,
// third_party/doctest/doctest.h). The C runtime sets SIGABRT back to its
// default before it calls doctest's handler (Microsoft's signal
// documentation, Remarks), so an abort that comes while that handler is on its
// way to exit(EXIT_FAILURE), from another thread or from the shutdown exit
// runs, ends the process with this code after doctest has reported the crash.
// Only doctest's SIGABRT handler runs with SIGABRT at its default, so only its
// message goes with this code.
constexpr int64_t kExitAbort = 3;
// The message doctest's SIGABRT handler reports (the std::signal call in
// FatalConditionHandler, third_party/doctest/doctest.h).
const std::string& sigabrt_message() {
    static const std::string message = "SIGABRT - Abort (abnormal termination) signal";
    return message;
}

double round_ms(double seconds) { return std::round(seconds * 1000.0) / 1000.0; }

std::string trim(const std::string& s) {
    const char* space = " \t\n\r\v\f";
    const size_t first = s.find_first_not_of(space);
    if (first == std::string::npos) return std::string();
    const size_t last = s.find_last_not_of(space);
    return s.substr(first, last - first + 1);
}

// The lines of a console output; a line ends at \r\n, \n or \r.
std::vector<std::string> console_lines(const std::string& text) {
    std::vector<std::string> out;
    std::string line;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\n' || c == '\r') {
            out.push_back(line);
            line.clear();
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            line += c;
        }
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// The messages doctest reported as a crash in a run's console output.
std::vector<std::string> doctest_crash_messages(const std::optional<std::string>& log_text) {
    std::vector<std::string> out;
    if (!log_text) return out;
    for (const std::string& line : console_lines(*log_text)) {
        const size_t at = line.find(crash_tag());
        if (at != std::string::npos) out.push_back(trim(line.substr(at + crash_tag().size())));
    }
    return out;
}

// Does `order` match the first order.size() tests of `expected`?
bool starts_expected(const std::vector<std::string>& order, const std::vector<std::string>& expected) {
    return order.size() <= expected.size() && std::equal(order.begin(), order.end(), expected.begin());
}

bool test_failed(const ListenerFile& parsed, const std::string& tid) {
    const auto it = parsed.tests.find(tid);
    return it != parsed.tests.end() && !it->second.passed;
}

// An exit code as eight upper-case hex digits, as an NTSTATUS is written.
std::string hex_code(int64_t code) {
    char buf[32];
    const unsigned long long magnitude =
        code < 0 ? 0ULL - static_cast<unsigned long long>(code) : static_cast<unsigned long long>(code);
    if (code < 0) {
        std::snprintf(buf, sizeof buf, "-%07llX", magnitude);
    } else {
        std::snprintf(buf, sizeof buf, "%08llX", magnitude);
    }
    return buf;
}

std::vector<std::string> red_in(const ListenerFile& parsed) {
    std::vector<std::string> out;
    for (const std::string& tid : parsed.order) {
        if (test_failed(parsed, tid)) out.push_back(tid);
    }
    return out;
}

ojson files_json(const TestFiles& files) {
    if (!files) return nullptr;
    ojson out = ojson::array();
    for (const std::string& f : *files) out.push_back(f);
    return out;
}

ojson optional_json(const std::optional<std::string>& s) { return s ? ojson(*s) : ojson(nullptr); }

ojson crash_json(const Crash& c) { return ojson{{"test", c.test}, {"how", c.how}}; }

ojson json_or_score_error(const std::string& path, const std::string& text) {
    try {
        return ojson::parse(text);
    } catch (const nlohmann::json::exception& e) {
        throw ScoreError("score: " + path + " is not JSON: " + e.what());
    }
}

TestFiles files_of_json(const ojson& j, const std::string& where) {
    if (j.is_null()) return std::nullopt;
    if (!j.is_array()) throw ScoreError("score: " + where + " is not a list of test files");
    std::vector<std::string> out;
    for (const ojson& f : j) {
        if (!f.is_string()) throw ScoreError("score: " + where + " holds a test file that is not text");
        out.push_back(f.get<std::string>());
    }
    return out;
}

std::string files_json_text(const TestFiles& files) { return files_json(files).dump(); }

// A field the old file must hold, or ScoreError naming the file.
const ojson& field_or_score_error(const ojson& j, const char* key, const std::string& path) {
    if (!j.is_object() || !j.contains(key)) throw ScoreError(std::string("score: ") + path + " has no " + key);
    return j.at(key);
}

}  // namespace

std::string join(const std::vector<std::string>& items, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) out += (i ? sep : std::string()) + items[i];
    return out;
}

void write_run_file(const std::string& utf8_path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(hydra::os_path(utf8_of(as_path(utf8_path).parent_path())), ec);
    std::FILE* f = hydra::fopen_utf8(utf8_path, L"wb");
    if (f == nullptr) throw ScoreError("score: cannot write " + utf8_path);
    const size_t wrote = text.empty() ? 0 : std::fwrite(text.data(), 1, text.size(), f);
    const bool closed = std::fclose(f) == 0;
    if (wrote != text.size() || !closed) throw ScoreError("score: cannot write all of " + utf8_path);
}

double test_timeout_seconds(double clean) { return clean + kStuckMarginSeconds; }

const std::string& time_limit_rule() {
    static const std::string rule = "each bug run's clean time (clean_seconds) plus 5 s (test_timeout_seconds)";
    return rule;
}

std::vector<std::string> expected_from(const std::vector<std::string>& expected, size_t first) {
    if (first == 0) throw ScoreError("score: a part's starting place counts from 1, and was 0");
    if (first - 1 >= expected.size()) return {};
    return std::vector<std::string>(expected.begin() + static_cast<std::ptrdiff_t>(first - 1), expected.end());
}

double clean_seconds(const TestFiles& files, const TestMap& m, double map_seconds, size_t first) {
    if (!files && first == 1) return map_seconds;
    double sum = 0;
    for (const std::string& tid : expected_from(expected_tests(files, m), first)) {
        const auto it = m.tests.find(tid);
        if (it == m.tests.end() || !it->second.seconds)
            throw ScoreError("score: the mapping run gives no time for " + tid);
        sum += *it->second.seconds;
    }
    return sum;
}

std::optional<Crash> find_crash(const ListenerFile* parsed, std::optional<int64_t> exit_code,
                                const std::optional<std::string>& log_text,
                                const std::vector<std::string>& expected) {
    if (parsed == nullptr || parsed->partial_line || !exit_code) return std::nullopt;
    const std::vector<std::string>& order = parsed->order;
    const int64_t code = *exit_code;
    if ((code == kExitFailed || code == kExitAbort) && parsed->unended.empty() && !order.empty()) {
        const std::string& last = order.back();
        const auto thrown_it = parsed->exceptions.find(last);
        const std::vector<std::string> none;
        const std::vector<std::string>& thrown = thrown_it == parsed->exceptions.end() ? none : thrown_it->second;
        for (const std::string& msg : doctest_crash_messages(log_text)) {
            const bool was_thrown = std::find(thrown.begin(), thrown.end(), msg) != thrown.end();
            const bool fits_code = code == kExitFailed || msg == sigabrt_message();
            if (was_thrown && fits_code) {
                if (test_failed(*parsed, last) && starts_expected(order, expected))
                    return Crash{last, "doctest caught it: " + msg};
                return std::nullopt;
            }
        }
        return std::nullopt;
    }
    if ((code & kNtstatusError) == kNtstatusError && code != kNtstatusControlCExit) {
        const std::optional<std::string>& running = parsed->running_at_end;
        if (running && parsed->unended == std::vector<std::string>{*running}) {
            std::vector<std::string> through = order;
            through.push_back(*running);
            if (starts_expected(through, expected))
                return Crash{*running, "the process ended with exit code 0x" + hex_code(code)};
        }
    }
    return std::nullopt;
}

RedTests sort_red_tests(int n, const TestMap& m, const ListenerFile& parsed, const std::optional<std::string>& crashed) {
    std::set<std::string> reachers;
    if (const auto it = m.reach.find(n); it != m.reach.end()) reachers.insert(it->second.begin(), it->second.end());
    const bool via_outside = std::find(m.outside.begin(), m.outside.end(), n) != m.outside.end();
    const std::set<std::string> skip(m.red_with_no_bug.begin(), m.red_with_no_bug.end());
    std::set<size_t> noted_before;
    for (const OutsideNote& note : parsed.outside_at) {
        if (std::find(note.switches.begin(), note.switches.end(), n) != note.switches.end())
            noted_before.insert(note.tests_ended);
    }
    std::vector<std::string> order = parsed.order;
    if (crashed && parsed.tests.count(*crashed) == 0) order.push_back(*crashed);

    RedTests out;
    bool reached_earlier = false;
    for (size_t i = 0; i < order.size(); ++i) {
        const std::string& tid = order[i];
        const auto it = parsed.tests.find(tid);
        // A test with no record is the one the process died inside: red, and
        // it noted no switch the file shows.
        const bool failed = it == parsed.tests.end() || !it->second.passed;
        const std::vector<int> no_switches;
        const std::vector<int>& switches = it == parsed.tests.end() ? no_switches : it->second.switches;
        const bool noted_here = std::find(switches.begin(), switches.end(), n) != switches.end();
        reached_earlier = reached_earlier || noted_before.count(i) > 0;
        if (failed && skip.count(tid) == 0) {
            if (reachers.count(tid) > 0 || via_outside || noted_here) {
                CaughtBy c;
                c.test = tid;
                if (const auto ch = parsed.checks.find(tid); ch != parsed.checks.end()) c.checks = ch->second;
                if (const auto ex = parsed.exceptions.find(tid); ex != parsed.exceptions.end())
                    c.exceptions = ex->second;
                out.caught_by.push_back(std::move(c));
            } else if (reached_earlier) {
                out.caught_through_shared_state.push_back(tid);
            } else {
                out.red_unexplained.push_back(tid);
            }
        }
        reached_earlier = reached_earlier || noted_here;
    }
    return out;
}

namespace {

// One part's verdict on its own, in a BugResult's first-part fields. `expected`
// is the tests the part had to report (expected_from).
BugResult score_part(int n, const TestMap& m, const TestFiles& files, const std::vector<std::string>& expected,
                     const PartRun& part) {
    const ListenerFile* parsed = part.parsed ? &*part.parsed : nullptr;
    const std::optional<int64_t>& exit_code = part.exit_code;
    const std::optional<std::string>& log_text = part.log_text;
    const std::optional<std::string>& parse_error = part.parse_error;
    BugResult out;
    out.number = n;
    out.files = files;
    out.exit_code = exit_code;
    out.seconds = round_ms(part.seconds);
    out.timed_out = part.timed_out;
    out.clean_seconds = part.clean_seconds;
    out.time_limit_seconds = part.time_limit_seconds;
    if (part.timed_out) {
        out.state = "timed_out";
        if (parsed != nullptr) {
            out.red_in_file = red_in(*parsed);
            out.has_running_at_limit = true;
            out.running_at_limit = parsed->running_at_end;
        }
        return out;
    }
    if (!parse_error) {
        if (std::optional<Crash> crash = find_crash(parsed, exit_code, log_text, expected)) {
            out.state = "crashed";
            out.red = sort_red_tests(n, m, *parsed, crash->test);
            out.crash = std::move(crash);
            return out;
        }
    }
    std::vector<std::string> why;
    if (parse_error) {
        why.push_back(*parse_error);
    } else if (parsed == nullptr) {
        why.push_back("the run wrote no result file");
    } else {
        if (parsed->partial_line) why.push_back("the result file ends part way through a line");
        if (!parsed->unended.empty())
            why.push_back("tests started and never ended: " + join(parsed->unended, ", "));
        std::vector<std::string> missing;
        for (const std::string& t : expected) {
            if (parsed->tests.count(t) == 0) missing.push_back(t);
        }
        const std::set<std::string> expected_set(expected.begin(), expected.end());
        std::vector<std::string> extra;
        for (const std::string& t : parsed->order) {
            if (expected_set.count(t) == 0) extra.push_back(t);
        }
        if (!missing.empty())
            why.push_back(std::to_string(missing.size()) + " tests the map runs in these files have no result, first " +
                          missing.front());
        if (!extra.empty())
            why.push_back(std::to_string(extra.size()) + " tests the map does not hold ran, first " + extra.front());
        const bool any_red = !red_in(*parsed).empty();
        if (!exit_code) {
            why.push_back("no exit code, which is not doctest's own");
        } else if (*exit_code != kExitPassed && *exit_code != kExitFailed) {
            why.push_back("exit code " + std::to_string(*exit_code) + ", which is not doctest's own");
        } else if ((*exit_code == kExitFailed) != any_red) {
            why.push_back("exit code " + std::to_string(*exit_code) + " does not match the file, which has " +
                          (any_red ? "a" : "no") + " failed test");
        }
    }
    if (!why.empty()) {
        out.state = "incomplete";
        out.why = std::move(why);
        if (parsed != nullptr) out.red_in_file = red_in(*parsed);
        return out;
    }
    out.red = sort_red_tests(n, m, *parsed);
    const bool found = !out.red.caught_by.empty() || !out.red.caught_through_shared_state.empty();
    out.state = found ? "caught" : "survived";
    return out;
}

// The tests a part started: every test its file shows starting, ended or not.
// None for a part whose files the scorer could not read.
std::set<std::string> started_tests(const PartRun& part) {
    std::set<std::string> out;
    if (part.parse_error || !part.parsed) return out;
    out.insert(part.parsed->order.begin(), part.parsed->order.end());
    out.insert(part.parsed->unended.begin(), part.parsed->unended.end());
    return out;
}

void append(std::vector<std::string>& to, const std::vector<std::string>& from) {
    to.insert(to.end(), from.begin(), from.end());
}

ojson part_json(const LaterPart& p) {
    ojson j;
    j["first"] = p.first;
    j["first_test"] = p.first_test;
    j["exit_code"] = p.exit_code ? ojson(*p.exit_code) : ojson(nullptr);
    j["seconds"] = p.seconds;
    j["timed_out"] = p.timed_out;
    j["state"] = p.state;
    j["why"] = p.why;
    j["crash"] = p.crash ? crash_json(*p.crash) : ojson(nullptr);
    if (p.red_in_file) j["red_in_file"] = *p.red_in_file;
    if (p.has_running_at_limit) j["running_at_limit"] = optional_json(p.running_at_limit);
    if (p.clean_seconds) j["clean_seconds"] = *p.clean_seconds;
    if (p.time_limit_seconds) j["time_limit_seconds"] = *p.time_limit_seconds;
    return j;
}

}  // namespace

std::optional<size_t> next_part_start(const PartRun& part, const std::vector<std::string>& expected) {
    if (part.first == 0 || part.parse_error || !part.parsed) return std::nullopt;
    const ListenerFile& parsed = *part.parsed;
    const std::vector<std::string> left = expected_from(expected, part.first);
    // The tests the part started, in the order it started them: the ones that
    // ended, then the one it stopped inside, if any.
    std::vector<std::string> started = parsed.order;
    if (part.timed_out) {
        if (parsed.running_at_end) {
            if (parsed.unended != std::vector<std::string>{*parsed.running_at_end}) return std::nullopt;
            started.push_back(*parsed.running_at_end);
        } else if (!parsed.unended.empty()) {
            return std::nullopt;
        }
    } else {
        const std::optional<Crash> crash = find_crash(&parsed, part.exit_code, part.log_text, left);
        if (!crash) return std::nullopt;
        if (parsed.tests.count(crash->test) == 0) started.push_back(crash->test);
    }
    if (started.empty() || !starts_expected(started, left) || started.size() >= left.size()) return std::nullopt;
    return part.first + started.size();
}

BugResult bug_result(int n, const TestMap& m, const TestFiles& files, const std::vector<PartRun>& parts) {
    const std::string bug = "score: bug " + std::to_string(n);
    if (parts.empty()) throw ScoreError(bug + " has no part to score");
    if (parts.front().first != 1)
        throw ScoreError(bug + "'s first part starts at place " + std::to_string(parts.front().first) + ", not 1");
    const std::vector<std::string> expected = expected_tests(files, m);
    for (size_t i = 1; i < parts.size(); ++i) {
        const std::optional<size_t> next = next_part_start(parts[i - 1], expected);
        if (next != parts[i].first)
            throw ScoreError(bug + "'s part " + std::to_string(i + 1) + " starts at place " +
                             std::to_string(parts[i].first) + ", but the part before it gives " +
                             (next ? "place " + std::to_string(*next) : std::string("no next part")) +
                             "; its parts are not a run the current rules give");
    }

    BugResult out = score_part(n, m, files, expected, parts.front());
    std::set<std::string> started = started_tests(parts.front());
    for (size_t i = 1; i < parts.size(); ++i) {
        const PartRun& part = parts[i];
        const BugResult scored = score_part(n, m, files, expected_from(expected, part.first), part);
        LaterPart later;
        later.first = part.first;
        later.first_test = expected.at(part.first - 1);
        later.exit_code = scored.exit_code;
        later.seconds = scored.seconds;
        later.timed_out = scored.timed_out;
        later.state = scored.state;
        later.why = scored.why;
        later.crash = scored.crash;
        later.red_in_file = scored.red_in_file;
        later.has_running_at_limit = scored.has_running_at_limit;
        later.running_at_limit = scored.running_at_limit;
        later.clean_seconds = scored.clean_seconds;
        later.time_limit_seconds = scored.time_limit_seconds;
        out.later_parts.push_back(std::move(later));
        out.red.caught_by.insert(out.red.caught_by.end(), scored.red.caught_by.begin(), scored.red.caught_by.end());
        append(out.red.caught_through_shared_state, scored.red.caught_through_shared_state);
        append(out.red.red_unexplained, scored.red.red_unexplained);
        // A part scored incomplete is not counted, as a bug whose first part is
        // incomplete is not (state_words in report.cpp), so its tests count as
        // not run.
        if (scored.state != "incomplete") {
            const std::set<std::string> here = started_tests(part);
            started.insert(here.begin(), here.end());
        }
    }
    for (const std::string& t : expected)
        if (started.count(t) == 0) out.never_ran.push_back(t);    return out;
}

BugResult bug_result(int n, const TestMap& m, const TestFiles& files, const ListenerFile* parsed,
                     std::optional<int64_t> exit_code, double seconds, bool timed_out,
                     const std::optional<std::string>& log_text, const std::optional<std::string>& parse_error) {
    PartRun part;
    if (parsed != nullptr) part.parsed = *parsed;
    part.log_text = log_text;
    part.parse_error = parse_error;
    part.exit_code = exit_code;
    part.seconds = seconds;
    part.timed_out = timed_out;
    return bug_result(n, m, files, std::vector<PartRun>{std::move(part)});
}

std::string part_file_stem(int n, size_t k) {
    if (k == 0) throw ScoreError("score: parts count from 1, and part 0 was asked for");
    return k == 1 ? std::to_string(n) : std::to_string(n) + ".p" + std::to_string(k);
}

PartFiles part_paths(const std::string& bugs_dir, int n, size_t k, size_t first) {
    const std::string stem = part_file_stem(n, k);
    PartFiles part;
    part.first = first;
    part.out_path = utf8_of(as_path(bugs_dir) / (stem + ".out"));
    part.log_path = utf8_of(as_path(bugs_dir) / (stem + ".log"));
    return part;
}

std::vector<PartFiles> stored_part_files(const std::string& bugs_dir, int n, const ojson& stored,
                                         const std::string& path) {
    // Part 1's facts sit at the json's top level; each later part's in its
    // entry of later_parts.
    std::vector<const ojson*> held = {&stored};
    if (stored.contains("later_parts")) {
        const ojson& later = stored.at("later_parts");
        if (!later.is_array()) throw ScoreError("score: " + path + " later_parts is not a list");
        for (const ojson& p : later) held.push_back(&p);
    }
    std::vector<PartFiles> parts;
    for (size_t i = 0; i < held.size(); ++i) {
        const ojson& p = *held[i];
        const std::string where = i == 0 ? path : path + " later_parts";
        PartFiles part =
            part_paths(bugs_dir, n, i + 1, i == 0 ? 1 : field_or_score_error(p, "first", where).get<size_t>());
        const ojson& code = field_or_score_error(p, "exit_code", where);
        part.exit_code = code.is_null() ? std::nullopt : std::optional<int64_t>(code.get<int64_t>());
        part.seconds = field_or_score_error(p, "seconds", where).get<double>();
        part.timed_out = field_or_score_error(p, "timed_out", where).get<bool>();
        if (p.contains("clean_seconds")) part.clean_seconds = p.at("clean_seconds").get<double>();
        if (p.contains("time_limit_seconds")) part.time_limit_seconds = p.at("time_limit_seconds").get<double>();
        parts.push_back(std::move(part));
    }
    return parts;
}

PartRun part_from_files(const PartFiles& files, const ReadRunFile& read) {
    PartRun part;
    part.first = files.first;
    part.exit_code = files.exit_code;
    part.seconds = files.seconds;
    part.timed_out = files.timed_out;
    part.clean_seconds = files.clean_seconds;
    part.time_limit_seconds = files.time_limit_seconds;
    try {
        if (std::optional<std::string> text = read(files.out_path)) part.parsed = parse_listener(*text);
    } catch (const std::exception& e) {
        part.parsed.reset();
        part.parse_error = e.what();
    }
    try {
        part.log_text = read(files.log_path);
    } catch (const std::exception& e) {
        part.log_text.reset();
        if (!part.parse_error) part.parse_error = e.what();
    }
    return part;
}

BugResult result_from_files(int n, const TestMap& m, const TestFiles& files, const std::vector<PartFiles>& parts,
                            const ReadRunFile& read) {
    std::vector<PartRun> runs;
    for (const PartFiles& p : parts) runs.push_back(part_from_files(p, read));
    return bug_result(n, m, files, runs);
}

BugResult result_from_files(int n, const TestMap& m, const TestFiles& files, const std::string& out_path,
                            const std::string& log_path, std::optional<int64_t> exit_code, double seconds,
                            bool timed_out, const ReadRunFile& read) {
    PartFiles part;
    part.out_path = out_path;
    part.log_path = log_path;
    part.exit_code = exit_code;
    part.seconds = seconds;
    part.timed_out = timed_out;
    return result_from_files(n, m, files, std::vector<PartFiles>{part}, read);
}

ojson to_json(const BugResult& r) {
    ojson caught = ojson::array();
    for (const CaughtBy& c : r.red.caught_by) {
        ojson checks = ojson::array();
        for (const CheckAt& at : c.checks) checks.push_back(ojson::array({at.file, at.line}));
        caught.push_back(ojson{{"test", c.test}, {"checks", checks}, {"exceptions", c.exceptions}});
    }
    ojson j;
    j["number"] = r.number;
    j["files"] = files_json(r.files);
    j["exit_code"] = r.exit_code ? ojson(*r.exit_code) : ojson(nullptr);
    j["seconds"] = r.seconds;
    j["timed_out"] = r.timed_out;
    j["state"] = r.state;
    j["why"] = r.why;
    j["crash"] = r.crash ? crash_json(*r.crash) : ojson(nullptr);
    j["caught_by"] = caught;
    j["caught_through_shared_state"] = r.red.caught_through_shared_state;
    j["red_unexplained"] = r.red.red_unexplained;
    if (r.red_in_file) j["red_in_file"] = *r.red_in_file;
    if (r.has_running_at_limit) j["running_at_limit"] = optional_json(r.running_at_limit);
    if (r.clean_seconds) j["clean_seconds"] = *r.clean_seconds;
    if (r.time_limit_seconds) j["time_limit_seconds"] = *r.time_limit_seconds;
    // Each list is written only when it holds something, so a bug whose one
    // part ran every test is stored with the fields above alone.
    if (!r.later_parts.empty()) {
        ojson parts = ojson::array();
        for (const LaterPart& p : r.later_parts) parts.push_back(part_json(p));
        j["later_parts"] = parts;
    }
    if (!r.never_ran.empty()) j["never_ran"] = r.never_ran;
    return j;
}

std::string json_file_text(const ojson& j) { return j.dump(1, ' ', true) + "\n"; }

ojson time_limit_record(const std::vector<double>& limits) {
    ojson j;
    j["rule"] = time_limit_rule();
    if (limits.empty()) {
        j["lowest_seconds"] = nullptr;
        j["highest_seconds"] = nullptr;
    } else {
        j["lowest_seconds"] = round_ms(*std::min_element(limits.begin(), limits.end()));
        j["highest_seconds"] = round_ms(*std::max_element(limits.begin(), limits.end()));
    }
    return j;
}

ojson summarize(const ListingCounts& listing, const TestMap& m, double map_seconds, int64_t map_exit, int processes,
                const std::vector<BugResult>& results, double wall_seconds, const ojson& time_limit) {
    const std::vector<int> reached = reached_switches(m);
    const std::set<int> reached_set(reached.begin(), reached.end());
    std::set<int> not_reached;
    for (int n : listing.numbers) {
        if (reached_set.count(n) == 0) not_reached.insert(n);
    }
    // In the order each state first appears among the results.
    ojson states = ojson::object();
    for (const BugResult& r : results) {
        if (!states.contains(r.state)) states[r.state] = 0;
        states[r.state] = states[r.state].get<int>() + 1;
    }
    ojson crashed = ojson::array(), incomplete = ojson::array(), timed_out = ojson::array();
    ojson only_shared = ojson::array(), shared = ojson::array(), unexplained = ojson::array();
    int found = 0;
    double run_seconds = 0;
    for (const BugResult& r : results) {
        // Caught, crashed and timed out each mean the tests found the bug
        // (D82 item 3 for timed out); BugResult::state says each state.
        if (r.state == "caught" || r.state == "crashed" || r.state == "timed_out") ++found;
        if (r.state == "crashed" && r.crash) {
            ojson c = crash_json(*r.crash);
            c["number"] = r.number;
            crashed.push_back(c);
        }
        if (r.state == "incomplete") incomplete.push_back(r.number);
        if (r.state == "timed_out") timed_out.push_back(r.number);
        if (r.state == "caught" && r.red.caught_by.empty()) only_shared.push_back(r.number);
        for (const std::string& t : r.red.caught_through_shared_state)
            shared.push_back(ojson{{"number", r.number}, {"test", t}});
        for (const std::string& t : r.red.red_unexplained)
            unexplained.push_back(ojson{{"number", r.number}, {"test", t}});
        run_seconds += r.seconds;
        for (const LaterPart& p : r.later_parts) run_seconds += p.seconds;
    }
    ojson j;
    j["switches_listed"] = listing.numbers.size();
    j["spots_skipped"] = listing.skipped;
    j["switches_reached"] = reached.size();
    j["switches_reached_by_no_test"] = not_reached;
    j["switches_noted_outside_any_test"] = m.outside;
    j["tests_in_mapping_run"] = m.order.size();
    j["red_with_no_bug"] = m.red_with_no_bug.size();
    j["mapping_run_seconds"] = round_ms(map_seconds);
    j["mapping_run_exit_code"] = map_exit;
    j["time_limit"] = time_limit;
    j["processes"] = processes;
    j["bug_runs"] = results.size();
    j["bug_runs_by_state"] = states;
    j["bugs_found"] = found;
    j["bug_runs_crashed"] = crashed;
    j["bug_runs_incomplete"] = incomplete;
    j["bug_runs_timed_out"] = timed_out;
    j["bugs_caught_only_through_shared_state"] = only_shared;
    j["caught_through_shared_state"] = shared;
    j["errors_red_unexplained"] = unexplained;
    j["bug_run_seconds_total"] = round_ms(run_seconds);
    j["bug_phase_wall_seconds"] = round_ms(wall_seconds);
    return j;
}

TestFiles stored_test_files(const std::string& run_dir, const ReadRunFile& read) {
    const std::string path = utf8_of(as_path(run_dir) / "map.json");
    const std::optional<std::string> text = read(path);
    if (!text) return std::nullopt;
    const ojson j = json_or_score_error(path, *text);
    if (!j.is_object() || !j.contains("test_files")) return std::nullopt;
    return files_of_json(j.at("test_files"), path + " test_files");
}

std::map<std::string, StoredMapTest> stored_map_tests(const std::string& run_dir, const ReadRunFile& read) {
    const std::string path = utf8_of(as_path(run_dir) / "map.json");
    const std::optional<std::string> text = read(path);
    if (!text) throw ScoreError("score: no " + path + "; " + run_dir + " is not a run folder");
    const ojson j = json_or_score_error(path, *text);
    const ojson& tests = field_or_score_error(j, "tests", path);
    if (!tests.is_array()) throw ScoreError("score: " + path + " tests is not a list");
    std::map<std::string, StoredMapTest> out;
    for (const ojson& t : tests) {
        StoredMapTest s;
        s.id = field_or_score_error(t, "id", path).get<std::string>();
        s.file = field_or_score_error(t, "file", path).get<std::string>();
        s.line = field_or_score_error(t, "line", path).get<int>();
        if (t.contains("seconds")) s.seconds = t.at("seconds").get<double>();
        out[s.id] = s;
    }
    return out;
}

std::vector<BugResult> rescore(const std::string& run_dir, const ListingCounts& listing, const ReadRunFile& read) {
    const fs::path dir = as_path(run_dir);
    const std::string map_out = utf8_of(dir / "map.out");
    const std::optional<std::string> map_text = read(map_out);
    if (!map_text) throw ScoreError("score: no " + map_out + "; " + run_dir + " is not a run folder");
    const std::set<int> listed(listing.numbers.begin(), listing.numbers.end());
    const TestMap m = build_map(parse_listener(*map_text), listed);
    const TestFiles test_files = stored_test_files(run_dir, read);

    const fs::path bugs = dir / "bugs";
    std::vector<std::pair<int, ojson>> olds;
    for (const hydra::DirEntry& e : hydra::list_dir(utf8_of(bugs))) {
        if (e.is_dir || as_path(e.name).extension() != ".json") continue;
        const std::string path = utf8_of(bugs / as_path(e.name));
        const std::optional<std::string> text = read(path);
        if (!text) throw ScoreError("score: " + path + " was listed and cannot be found");
        ojson old = json_or_score_error(path, *text);
        const ojson& number = field_or_score_error(old, "number", path);
        if (!number.is_number_integer()) throw ScoreError("score: " + path + " has a number that is not whole");
        const int n = number.get<int>();
        if (utf8_of(as_path(e.name).stem()) != std::to_string(n))
            throw ScoreError("score: " + path + " holds bug " + std::to_string(n));
        const TestFiles stored = files_of_json(field_or_score_error(old, "files", path), path + " files");
        const TestFiles now = files_for(n, m, test_files);
        if (stored != now)
            throw ScoreError("score: bug " + std::to_string(n) + " was run on " + files_json_text(stored) +
                             ", but the map now gives " + files_json_text(now) + "; its run cannot be scored again");
        olds.emplace_back(n, std::move(old));
    }
    std::sort(olds.begin(), olds.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    std::vector<BugResult> results;
    for (const auto& [n, old] : olds) {
        const std::string path = utf8_of(bugs / (std::to_string(n) + ".json"));
        const TestFiles files = files_of_json(old.at("files"), path + " files");
        BugResult r = result_from_files(n, m, files, stored_part_files(utf8_of(bugs), n, old, path), read);
        write_run_file(path, json_file_text(to_json(r)));
        results.push_back(std::move(r));
    }

    const std::string summary_path = utf8_of(dir / "summary.json");
    if (const std::optional<std::string> text = read(summary_path)) {
        const ojson old = json_or_score_error(summary_path, *text);
        ojson time_limit = old.contains("time_limit") ? old.at("time_limit") : ojson(nullptr);
        if (time_limit.is_null()) {
            // A summary with no time_limit record holds the one limit every
            // bug run of it had.
            time_limit = ojson::object();
            time_limit["every_bug_run_seconds"] =
                old.contains("time_limit_seconds") ? old.at("time_limit_seconds") : ojson(nullptr);
        }
        const ojson summary = summarize(listing, m, field_or_score_error(old, "mapping_run_seconds", summary_path).get<double>(),
                                        field_or_score_error(old, "mapping_run_exit_code", summary_path).get<int64_t>(),
                                        field_or_score_error(old, "processes", summary_path).get<int>(), results,
                                        field_or_score_error(old, "bug_phase_wall_seconds", summary_path).get<double>(),
                                        time_limit);
        write_run_file(summary_path, json_file_text(summary));
    }
    return results;
}

}  // namespace mutate
