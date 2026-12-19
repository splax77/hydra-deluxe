#include "report.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <set>

#include "core/winstr.h"
#include "json.hpp"
#include "runner.h"
#include "shared.h"

namespace mutate {

namespace {

namespace fs = std::filesystem;
using ojson = nlohmann::ordered_json;

ojson json_or_report_error(const std::string& path, const std::string& text) {
    try {
        return ojson::parse(text);
    } catch (const nlohmann::json::exception& e) {
        throw ReportError("report: " + path + " is not JSON: " + e.what());
    }
}

const ojson& field_or_report_error(const ojson& j, const char* key, const std::string& path) {
    if (!j.is_object() || !j.contains(key)) throw ReportError(std::string("report: ") + path + " has no " + key);
    return j.at(key);
}

template <class T>
T field_as(const ojson& j, const char* key, const std::string& path) {
    try {
        return field_or_report_error(j, key, path).get<T>();
    } catch (const nlohmann::json::exception&) {
        throw ReportError(std::string("report: ") + path + " has a " + key + " of the wrong kind");
    }
}

std::vector<std::string> strings_of(const ojson& j, const char* key, const std::string& path) {
    return field_as<std::vector<std::string>>(j, key, path);
}

// A state's key with its underscores read as spaces, as the counts name it.
std::string spaced(std::string s) {
    std::replace(s.begin(), s.end(), '_', ' ');
    return s;
}

// A number of seconds as the bug's json holds it: the shortest text that
// reads back as the same double.
std::string seconds_text(double s) { return ojson(s).dump(); }

const std::string& words_for(const std::string& state) {
    for (const auto& [key, words] : state_words())
        if (key == state) return words;
    throw ReportError("report: no words for state " + state);
}

// The lists of report.txt, in order: each title and the state its bugs hold.
const std::vector<std::pair<std::string, std::string>>& state_lists() {
    static const std::vector<std::pair<std::string, std::string>> lists = {
        {"Survivors: bugs reached but caught by no test", "survived"},
        {"Timed-out bugs, counted as caught but listed apart", "timed_out"},
        {"Crashed bugs", "crashed"},
        {"Incomplete runs, not counted", "incomplete"},
        {"Caught bugs", "caught"},
    };
    return lists;
}

// What report.txt says before its counts: what the report cannot show.
const std::vector<std::string>& opening() {
    static const std::vector<std::string> lines = {
        "Limits of this report.",
        "A test that caught nothing has shown no way to fail against these bugs. That is a question to look at, "
        "not proof the test is empty.",
        "A check that sits after an earlier failing REQUIRE in the same test may never have run.",
        "Each verdict comes from one run of its bug, so it reads \"caught in its run\" or \"survived its run\". "
        "A bug in threaded code, or one that reads past the end of memory, may land either way in another run.",
        "No tool can say whether a survivor is an equivalent bug, one that changes nothing a user could see.",
        "A bug the tests found by crashing the test program counts as found; the test that was running is "
        "named on the bug's line, and is credited as a catch only if the scoring's sort_red_tests sorted it so.",
        "A test that went red in the mapping run, with every switch off, is red with no bug and is left out "
        "of every bug.",
    };
    return lines;
}

// How bugs.txt names each kind of catch, before the test's name.
const char* catch_how(const Catch& c) {
    return c.through_shared_state ? "red through state an earlier test left" : "red";
}

std::string where(const ReportMutant& m) { return m.file + " line " + std::to_string(m.line) + ", " + m.change; }

std::string bug_line(int n, const Report& r) { return "bug " + std::to_string(n) + ": " + where(r.mutant_by_number.at(n)); }

std::string crash_words(const Crash& c) { return c.how + ", while " + c.test + " ran"; }

// mutants.json's switches and skipped spots, after read_listing has checked
// its format.
void read_mutants(const std::string& path, const std::string& text, Report& r) {
    const ojson j = json_or_report_error(path, text);
    const ojson& mutants = field_or_report_error(j, "mutants", path);
    if (!mutants.is_array()) throw ReportError("report: " + path + " mutants is not a list");
    for (const ojson& x : mutants) {
        ReportMutant m;
        m.number = field_as<int>(x, "number", path + " mutants");
        m.file = field_as<std::string>(x, "file", path + " mutants");
        m.line = field_as<int>(x, "line", path + " mutants");
        m.change = field_as<std::string>(x, "change", path + " mutants");
        r.mutant_by_number[m.number] = m;
        r.mutants.push_back(std::move(m));
    }
    const ojson& skipped = field_or_report_error(j, "skipped", path);
    if (!skipped.is_array()) throw ReportError("report: " + path + " skipped is not a list");
    for (const ojson& x : skipped) {
        ReportSkip s;
        s.file = field_as<std::string>(x, "file", path + " skipped");
        s.line = field_as<int>(x, "line", path + " skipped");
        s.change = field_as<std::string>(x, "change", path + " skipped");
        s.reason = field_as<std::string>(x, "reason", path + " skipped");
        r.skipped.push_back(std::move(s));
    }
    if (j.contains("skip_reasons"))
        r.skip_reason_words = field_as<std::map<std::string, std::string>>(j, "skip_reasons", path);
}

// A stored crash, or none when the field is null.
std::optional<Crash> stored_crash(const ojson& j, const std::string& path) {
    const ojson& crash = field_or_report_error(j, "crash", path);
    if (crash.is_null()) return std::nullopt;
    return Crash{field_as<std::string>(crash, "test", path + " crash"), field_as<std::string>(crash, "how", path + " crash")};
}

// One entry of a bug json's later_parts, every field score.cpp's to_json
// writes for it.
LaterPart stored_part(const ojson& j, const std::string& path) {
    LaterPart p;
    p.first = field_as<size_t>(j, "first", path);
    p.first_test = field_as<std::string>(j, "first_test", path);
    const ojson& code = field_or_report_error(j, "exit_code", path);
    if (!code.is_null()) p.exit_code = field_as<int64_t>(j, "exit_code", path);
    p.seconds = field_as<double>(j, "seconds", path);
    p.timed_out = field_as<bool>(j, "timed_out", path);
    p.state = field_as<std::string>(j, "state", path);
    p.why = strings_of(j, "why", path);
    p.crash = stored_crash(j, path);
    if (j.contains("red_in_file")) p.red_in_file = strings_of(j, "red_in_file", path);
    if (j.contains("running_at_limit")) {
        p.has_running_at_limit = true;
        if (!j.at("running_at_limit").is_null()) p.running_at_limit = field_as<std::string>(j, "running_at_limit", path);
    }
    if (j.contains("clean_seconds")) p.clean_seconds = field_as<double>(j, "clean_seconds", path);
    if (j.contains("time_limit_seconds")) p.time_limit_seconds = field_as<double>(j, "time_limit_seconds", path);
    return p;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) out.push_back(std::move(line));
        at = end + 1;
    }
    return out;
}

}  // namespace

const std::vector<std::pair<std::string, std::string>>& state_words() {
    // The user's answer of session 872cc6f3 ("One run, say so",
    // docs/sessions/2026-11-16-872cc6f3.md) chose one run per verdict, with
    // the report saying so.
    static const std::vector<std::pair<std::string, std::string>> words = {
        {"caught", "caught in its run"},
        {"survived", "survived its run"},
        {"crashed", "crashed in its run"},
        {"timed_out", "timed out in its run (counted as caught)"},
        {"incomplete", "incomplete: its run is not counted"},
    };
    return words;
}

BugResult stored_result(const ojson& j, const std::string& path) {
    BugResult r;
    r.number = field_as<int>(j, "number", path);
    r.state = field_as<std::string>(j, "state", path);
    bool known = false;
    for (const auto& entry : state_words()) known = known || entry.first == r.state;
    if (!known)
        throw ReportError("report: bug " + std::to_string(r.number) + " has state " + r.state +
                          ", which this report has no words for; score the run again with rescore");
    const ojson& files = field_or_report_error(j, "files", path);
    if (!files.is_null()) r.files = strings_of(j, "files", path);
    const ojson& code = field_or_report_error(j, "exit_code", path);
    if (!code.is_null()) r.exit_code = field_as<int64_t>(j, "exit_code", path);
    r.seconds = field_as<double>(j, "seconds", path);
    r.timed_out = field_as<bool>(j, "timed_out", path);
    r.why = strings_of(j, "why", path);
    r.crash = stored_crash(j, path);
    const ojson& caught = field_or_report_error(j, "caught_by", path);
    if (!caught.is_array()) throw ReportError("report: " + path + " caught_by is not a list");
    for (const ojson& c : caught) {
        CaughtBy by;
        by.test = field_as<std::string>(c, "test", path + " caught_by");
        const ojson& checks = field_or_report_error(c, "checks", path + " caught_by");
        if (!checks.is_array()) throw ReportError("report: " + path + " has checks that are not a list");
        for (const ojson& at : checks) {
            if (!at.is_array() || at.size() != 2 || !at[0].is_string() || !at[1].is_number_integer())
                throw ReportError("report: " + path + " has a check that is not a file and a line");
            by.checks.push_back(CheckAt{at[0].get<std::string>(), at[1].get<int>()});
        }
        by.exceptions = strings_of(c, "exceptions", path + " caught_by");
        r.red.caught_by.push_back(std::move(by));
    }
    r.red.caught_through_shared_state = strings_of(j, "caught_through_shared_state", path);
    r.red.red_unexplained = strings_of(j, "red_unexplained", path);
    if (j.contains("red_in_file")) r.red_in_file = strings_of(j, "red_in_file", path);
    if (j.contains("running_at_limit")) {
        r.has_running_at_limit = true;
        const ojson& running = j.at("running_at_limit");
        if (!running.is_null()) r.running_at_limit = field_as<std::string>(j, "running_at_limit", path);
    }
    if (j.contains("clean_seconds")) r.clean_seconds = field_as<double>(j, "clean_seconds", path);
    if (j.contains("time_limit_seconds")) r.time_limit_seconds = field_as<double>(j, "time_limit_seconds", path);
    if (j.contains("later_parts")) {
        const ojson& parts = j.at("later_parts");
        if (!parts.is_array()) throw ReportError("report: " + path + " later_parts is not a list");
        const std::string where = path + " later_parts";
        for (const ojson& p : parts) r.later_parts.push_back(stored_part(p, where));
    }
    if (j.contains("never_ran")) r.never_ran = strings_of(j, "never_ran", path);
    return r;
}

std::vector<Catch> catches(const BugResult& bug) {
    std::vector<Catch> out;
    std::set<std::string> seen;
    for (const CaughtBy& c : bug.red.caught_by)
        if (seen.insert(c.test).second) out.push_back(Catch{c.test, false, c.checks, c.exceptions});
    for (const std::string& t : bug.red.caught_through_shared_state)
        if (seen.insert(t).second) out.push_back(Catch{t, true, {}, {}});
    return out;
}

std::map<int, BugResult> load_bugs(const std::string& run_dir, const ReadRunFile& read) {
    std::map<int, BugResult> bugs;
    const fs::path bugs_dir = as_path(run_dir) / "bugs";
    for (const hydra::DirEntry& e : hydra::list_dir(utf8_of(bugs_dir))) {
        if (e.is_dir || as_path(e.name).extension() != ".json") continue;
        const std::string path = utf8_of(bugs_dir / as_path(e.name));
        const std::optional<std::string> text = read(path);
        if (!text) throw ReportError("report: " + path + " was listed and cannot be found");
        BugResult bug = stored_result(json_or_report_error(path, *text), path);
        if (utf8_of(as_path(e.name).stem()) != std::to_string(bug.number))
            throw ReportError("report: " + path + " holds bug " + std::to_string(bug.number));
        const int n = bug.number;
        bugs.emplace(n, std::move(bug));
    }
    return bugs;
}

Report build_report(const std::string& run_dir, const std::string& mutants_path, const ReadRunFile& read) {
    Report r;
    const fs::path dir = as_path(run_dir);
    r.run = utf8_of(dir.filename());

    const ListingCounts listing = read_listing(mutants_path);
    const std::optional<std::string> mutants_text = read(mutants_path);
    if (!mutants_text) throw ReportError("report: no " + mutants_path);
    read_mutants(mutants_path, *mutants_text, r);

    const std::string map_out = utf8_of(dir / "map.out");
    const std::optional<std::string> map_text = read(map_out);
    if (!map_text) throw ReportError("report: no " + map_out + "; " + run_dir + " is not a run folder");
    const std::set<int> listed(listing.numbers.begin(), listing.numbers.end());
    r.map = build_map(parse_listener(*map_text), listed);

    const std::string red_path = utf8_of(dir / "red_with_no_bug.txt");
    const std::optional<std::string> red_text = read(red_path);
    if (!red_text) throw ReportError("report: no " + red_path);
    if (lines_of(*red_text) != r.map.red_with_no_bug)
        throw ReportError("report: " + red_path + " does not match the mapping run in map.out");

    r.bugs = load_bugs(run_dir, read);
    std::vector<int> unknown;
    for (const auto& [n, bug] : r.bugs)
        if (listed.count(n) == 0) unknown.push_back(n);
    if (!unknown.empty()) {
        std::vector<std::string> names;
        for (const int n : unknown) names.push_back(std::to_string(n));
        throw ReportError("report: bug runs " + join(names, ", ") + " are not in " + mutants_path);
    }

    for (const std::string& tid : r.map.order) {
        const std::vector<int>& switches = r.map.tests.at(tid).switches;
        std::set<int> once(switches.begin(), switches.end());
        r.tests[tid].reaches.assign(once.begin(), once.end());
    }
    for (const auto& [n, bug] : r.bugs) {
        std::vector<Catch> found = catches(bug);
        for (const Catch& c : found) {
            const auto it = r.tests.find(c.test);
            if (it == r.tests.end())
                throw ReportError("report: bug " + std::to_string(n) + " credits " + c.test +
                                  ", which the mapping run does not hold");
            it->second.caught.push_back(n);
        }
        r.catch_total += found.size();
        r.catches.emplace(n, std::move(found));
        for (const std::string& t : bug.red.red_unexplained) r.errors.emplace_back(n, t);
    }

    for (const auto& [title, state] : state_lists()) {
        std::vector<int>& list = r.lists[state];
        for (const auto& [n, bug] : r.bugs)
            if (bug.state == state) list.push_back(n);
    }
    const std::vector<int> reached = reached_switches(r.map);
    const std::set<int> reached_set(reached.begin(), reached.end());
    for (const int n : listed)
        if (reached_set.count(n) == 0) r.not_reached.push_back(n);
    for (const int n : reached)
        if (r.bugs.count(n) == 0) r.not_run.push_back(n);
    return r;
}

std::vector<std::string> zero_first(const Report& r) {
    std::vector<std::string> order;
    for (const auto& [tid, t] : r.tests) order.push_back(tid);
    std::sort(order.begin(), order.end(), [&](const std::string& a, const std::string& b) {
        const ReportTest& x = r.tests.at(a);
        const ReportTest& y = r.tests.at(b);
        if (x.caught.size() != y.caught.size()) return x.caught.size() < y.caught.size();
        if (x.reaches.size() != y.reaches.size()) return x.reaches.size() > y.reaches.size();
        return a < b;
    });
    return order;
}

std::string report_text(const Report& r) {
    std::vector<std::string> out = {"Mutation report for run " + r.run + ".", ""};
    out.insert(out.end(), opening().begin(), opening().end());
    out.push_back("");
    std::vector<std::string> states;
    for (const auto& [title, state] : state_lists())
        states.push_back(spaced(state) + " " + std::to_string(r.lists.at(state).size()));
    size_t zero = 0;
    for (const auto& [tid, t] : r.tests) zero += t.caught.empty() ? 1 : 0;
    const std::string listed = std::to_string(r.mutants.size());
    out.push_back("Counts.");
    out.push_back("Bugs planted: " + listed + ". Spots skipped: " + std::to_string(r.skipped.size()) + ".");
    out.push_back("Bugs some test reaches: " + std::to_string(r.mutants.size() - r.not_reached.size()) +
                  ". Bugs no test reaches: " + std::to_string(r.not_reached.size()) + ".");
    out.push_back("Bug runs: " + std::to_string(r.bugs.size()) + ": " + join(states, ", ") + ".");
    out.push_back("Bugs reached but never run, because the run stopped first: " + std::to_string(r.not_run.size()) + ".");
    out.push_back("Tests in the mapping run: " + std::to_string(r.map.order.size()) +
                  ". Red with no bug: " + std::to_string(r.map.red_with_no_bug.size()) +
                  ". Tests that caught no bug: " + std::to_string(zero) + ".");
    out.push_back("Catches, each a test and a bug it caught: " + std::to_string(r.catch_total) +
                  ". bugs.txt and tests.txt count the same catches.");
    out.push_back("Red tests with no cause the run shows (errors): " + std::to_string(r.errors.size()) + ".");
    out.push_back("");
    for (const auto& [title, state] : state_lists()) {
        const std::vector<int>& list = r.lists.at(state);
        out.push_back("== " + title + " (" + std::to_string(list.size()) + ")");
        for (const int n : list) {
            std::string line = bug_line(n, r);
            const BugResult& bug = r.bugs.at(n);
            if (state == "crashed" && bug.crash) line += "; " + crash_words(*bug.crash);
            else if (state == "incomplete") line += "; " + join(bug.why, "; ");
            out.push_back(line);
        }
        out.push_back("");
    }
    out.push_back("== Bugs no test reaches (" + std::to_string(r.not_reached.size()) + ")");
    for (const int n : r.not_reached) out.push_back(bug_line(n, r));
    out.push_back("");
    out.push_back("== Bugs reached but never run, because the run stopped first (" + std::to_string(r.not_run.size()) + ")");
    for (const int n : r.not_run) out.push_back(bug_line(n, r));
    out.push_back("");
    out.push_back("== Red tests with no cause the run shows, errors (" + std::to_string(r.errors.size()) + ")");
    for (const auto& [n, t] : r.errors) out.push_back("bug " + std::to_string(n) + ": " + t);
    out.push_back("");
    out.push_back("== Tests red with no bug, in the mapping run (" + std::to_string(r.map.red_with_no_bug.size()) + ")");
    out.insert(out.end(), r.map.red_with_no_bug.begin(), r.map.red_with_no_bug.end());
    out.push_back("");
    out.push_back("== Spots skipped (" + std::to_string(r.skipped.size()) + ")");
    for (const ReportSkip& s : r.skipped) {
        const auto it = r.skip_reason_words.find(s.reason);
        out.push_back(s.file + " line " + std::to_string(s.line) + ", " + s.change + ": " +
                      (it == r.skip_reason_words.end() ? s.reason : it->second));
    }
    return join(out, "\n") + "\n";
}

std::string bugs_text(const Report& r) {
    std::vector<std::string> out = {"Each bug run: its verdict and every test that went red in it.", ""};
    for (const auto& [n, bug] : r.bugs) {
        out.push_back(bug_line(n, r));
        out.push_back("  " + words_for(bug.state) + ", " + seconds_text(bug.seconds) + " s");
        if (bug.state == "crashed" && bug.crash) out.push_back("  crash: " + crash_words(*bug.crash));
        for (const std::string& why : bug.why) out.push_back("  why: " + why);
        const std::vector<Catch>& found = r.catches.at(n);
        out.push_back("  catches: " + std::to_string(found.size()));
        for (const Catch& c : found) {
            out.push_back(std::string("  ") + catch_how(c) + ": " + c.test);
            // A check in a loop fails once per pass, so each place is given
            // once, in the order it first failed, with its count.
            std::vector<std::pair<std::string, int>> times;
            for (const CheckAt& at : c.checks) {
                const std::string place = at.file + ":" + std::to_string(at.line);
                const auto it = std::find_if(times.begin(), times.end(), [&](const auto& p) { return p.first == place; });
                if (it == times.end()) times.emplace_back(place, 1);
                else ++it->second;
            }
            for (const auto& [place, k] : times)
                out.push_back("    failed check at " + place + (k > 1 ? " (" + std::to_string(k) + " times)" : ""));
            for (const std::string& e : c.exceptions) out.push_back("    exception: " + e);
        }
        for (const std::string& t : bug.red.red_unexplained)
            out.push_back("  red with no cause the run shows (an error): " + t);
        if (bug.red_in_file)
            for (const std::string& t : *bug.red_in_file)
                out.push_back("  red in its file, not sorted because the run " + spaced(bug.state) + ": " + t);
        if (bug.running_at_limit && !bug.running_at_limit->empty())
            out.push_back("  running at the time limit: " + *bug.running_at_limit);
        for (size_t i = 0; i < bug.later_parts.size(); ++i) {
            const LaterPart& p = bug.later_parts[i];
            out.push_back("  part " + std::to_string(i + 2) + ", from " + p.first_test + ": " +
                          spaced(p.state) + ", " + seconds_text(p.seconds) + " s");
            if (p.state == "crashed" && p.crash) out.push_back("    crash: " + crash_words(*p.crash));
            for (const std::string& why : p.why) out.push_back("    why: " + why);
            if (p.red_in_file)
                for (const std::string& t : *p.red_in_file)
                    out.push_back("    red in its file, not sorted because the part " + spaced(p.state) + ": " + t);
            if (p.running_at_limit && !p.running_at_limit->empty())
                out.push_back("    running at the time limit: " + *p.running_at_limit);
        }
        if (!bug.never_ran.empty())
            out.push_back("  tests no counted part of its run started, not counted for it: " +
                          std::to_string(bug.never_ran.size()) + ", first " + bug.never_ran.front());
        out.push_back("");
    }
    return join(out, "\n");
}

std::string tests_text(const Report& r) {
    const std::vector<std::string> order = zero_first(r);
    std::vector<std::string> zero, some;
    for (const std::string& t : order) (r.tests.at(t).caught.empty() ? zero : some).push_back(t);
    const auto row = [&](const std::string& t) {
        const ReportTest& rec = r.tests.at(t);
        return "caught " + std::to_string(rec.caught.size()) + " | reaches " + std::to_string(rec.reaches.size()) +
               " | " + t;
    };
    std::vector<std::string> out = {
        "Each test: how many bugs it caught and how many it reaches in the mapping run.",
        "A test can catch a bug it does not reach, through state an earlier test left (bugs.txt says which).",
        "",
    };
    out.push_back("== Tests that caught no bug (" + std::to_string(zero.size()) + ")");
    for (const std::string& t : zero) out.push_back(row(t));
    out.push_back("");
    out.push_back("== Tests that caught at least one bug (" + std::to_string(some.size()) + ")");
    for (const std::string& t : some) {
        out.push_back(row(t));
        std::vector<std::string> numbers;
        for (const int n : r.tests.at(t).caught) numbers.push_back(std::to_string(n));
        out.push_back("  bugs: " + join(numbers, ", "));
    }
    return join(out, "\n") + "\n";
}

Report write_report(const std::string& run_dir, const std::string& mutants_path, const ReadRunFile& read,
                    const std::optional<std::string>& out_dir) {
    Report r = build_report(run_dir, mutants_path, read);
    const std::string out = out_dir ? *out_dir : run_dir;
    std::error_code ec;
    fs::create_directories(hydra::os_path(out), ec);
    if (ec) throw ReportError("report: cannot make " + out + ": " + ec.message());
    write_run_file(utf8_of(as_path(out) / "report.txt"), report_text(r));
    write_run_file(utf8_of(as_path(out) / "bugs.txt"), bugs_text(r));
    write_run_file(utf8_of(as_path(out) / "tests.txt"), tests_text(r));
    return r;
}

}  // namespace mutate
