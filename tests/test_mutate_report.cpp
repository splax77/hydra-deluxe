// The mutation tool's report (tools/mutate/report.h) on the folder a real
// mutation run left, and on copies of it with one file spoiled. Every check
// states a property the report must have against the files it read: the bug
// files' stored verdicts and the mapping run's map. None pins a count or a
// line from that run.

#include "doctest.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "json.hpp"
#include "mutate/map.h"
#include "mutate/report.h"
#include "mutate/score.h"
#include "source_tree.h"
#include "temp_util.h"
#include "text_split.h"  // printed_lines

namespace {

namespace fs = std::filesystem;

// The kept folder of a real mutation run of tests\test_replay.cpp, with the
// mutants.json its build was made from.
fs::path report_run_folder() { return sourcetree::root() / "testdata" / "mutate_runs" / "20261126-162444"; }

std::string report_run_path(const std::string& rel) { return (report_run_folder() / fs::u8path(rel)).u8string(); }

std::optional<std::string> report_read(const std::string& utf8_path) {
    if (!hydra::file_exists_utf8(utf8_path)) return std::nullopt;
    return hydra::read_file_text(utf8_path);
}

const mutate::ReadRunFile& report_reader() {
    static const mutate::ReadRunFile read = report_read;
    return read;
}

const mutate::Report& kept_report() {
    static const mutate::Report r = mutate::build_report(report_run_folder().u8string(), report_run_path("mutants.json"),
                                                         report_reader());
    return r;
}

// A fresh copy of the kept folder, for a test that spoils one of its files.
std::string report_copy(const std::string& name) {
    const std::string dir = testtemp::temp_dir(name);
    const fs::path copy = hydra::os_path(dir) / "run";
    std::error_code ec;
    fs::remove_all(copy, ec);
    fs::copy(hydra::os_path(report_run_folder().u8string()), copy, fs::copy_options::recursive);
    return (fs::u8path(dir) / "run").u8string();
}

void report_write(const std::string& utf8_path, const std::string& text) {
    std::FILE* f = hydra::fopen_utf8(utf8_path, L"wb");
    REQUIRE(f != nullptr);
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

bool starts(const std::string& s, const std::string& head) { return s.compare(0, head.size(), head) == 0; }

std::vector<int> kept_bug_numbers() {
    std::vector<int> out;
    for (const hydra::DirEntry& e : hydra::list_dir(report_run_path("bugs")))
        if (!e.is_dir && fs::u8path(e.name).extension() == ".json") out.push_back(std::stoi(fs::u8path(e.name).stem().u8string()));
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace

TEST_CASE("mutate report: a bug file read back writes out as the same json") {
    for (const int n : kept_bug_numbers()) {
        CAPTURE(n);
        const std::string path = report_run_path("bugs/" + std::to_string(n) + ".json");
        const nlohmann::ordered_json stored = nlohmann::ordered_json::parse(hydra::read_file_text(path));
        const mutate::BugResult r = mutate::stored_result(stored, path);
        CHECK(r.number == n);
        CHECK(nlohmann::json::parse(mutate::to_json(r).dump()) == nlohmann::json::parse(stored.dump()));
    }
}

namespace {

// A bug's run of three parts over three tests that reach switch 7, scored by
// bug_result from listener files written in the listener's own record shapes
// (tools/mutate/listener.cpp): part 1 crashed in the first test, the time
// limit stopped part 2 in the second, and part 3 ran the third.
mutate::BugResult three_part_bug() {
    const std::string file = "tests/test_mutate_parts.cpp";
    const std::vector<std::pair<std::string, int>> tests = {{"first", 10}, {"second", 20}, {"third", 30}};
    const auto start = [&](size_t i) {
        return "start\t" + tests[i].first + "\t" + file + "\t" + std::to_string(tests[i].second) + "\n";
    };
    const auto ended = [&](size_t i, bool passed) {
        return "test\t" + tests[i].first + "\t" + file + "\t" + std::to_string(tests[i].second) + "\t" +
               (passed ? "passed" : "failed") + "\t7\n";
    };
    const std::string crash = "SIGSEGV - Segmentation violation signal";
    std::string map_text;
    for (size_t i = 0; i < tests.size(); ++i) map_text += ended(i, true);
    const mutate::TestMap m = mutate::build_map(mutate::parse_listener(map_text), {7});
    const mutate::TestFiles files = mutate::files_for(7, m, std::nullopt);

    std::vector<mutate::PartRun> parts(3);
    parts[0].first = 1;
    parts[0].parsed = mutate::parse_listener(start(0) + "exception\tfirst\t" + crash + "\n" + ended(0, false));
    parts[0].exit_code = mutate::kExitFailed;
    parts[0].log_text = file + "(10): ERROR: test case CRASHED: " + crash + "\n";
    parts[1].first = 2;
    parts[1].parsed = mutate::parse_listener(start(1));
    parts[1].timed_out = true;
    parts[2].first = 3;
    parts[2].parsed = mutate::parse_listener(start(2) + ended(2, true));
    parts[2].exit_code = mutate::kExitPassed;
    for (size_t i = 0; i < parts.size(); ++i) {
        parts[i].seconds = 1.5 + static_cast<double>(i);
        parts[i].clean_seconds = 0.25 + static_cast<double>(i);
        parts[i].time_limit_seconds = *parts[i].clean_seconds + 5.0;
    }
    return mutate::bug_result(7, m, files, parts);
}

}  // namespace

TEST_CASE("mutate report: a bug file with later parts reads back as the same parts") {
    const mutate::BugResult bug = three_part_bug();
    REQUIRE(bug.later_parts.size() == 2);
    REQUIRE(bug.later_parts[0].has_running_at_limit);
    const nlohmann::ordered_json stored = mutate::to_json(bug);
    REQUIRE(stored.contains("later_parts"));
    const mutate::BugResult back = mutate::stored_result(stored, "7.json");
    CHECK(nlohmann::json::parse(mutate::to_json(back).dump()) == nlohmann::json::parse(stored.dump()));
    REQUIRE(back.later_parts.size() == bug.later_parts.size());
    for (size_t i = 0; i < bug.later_parts.size(); ++i) {
        CAPTURE(i);
        CHECK(back.later_parts[i].first == bug.later_parts[i].first);
        CHECK(back.later_parts[i].first_test == bug.later_parts[i].first_test);
        CHECK(back.later_parts[i].state == bug.later_parts[i].state);
        CHECK(back.later_parts[i].running_at_limit == bug.later_parts[i].running_at_limit);
        CHECK(back.later_parts[i].clean_seconds == bug.later_parts[i].clean_seconds);
    }
    CHECK(back.never_ran == bug.never_ran);
}

TEST_CASE("mutate report: a bug file with no parts reads back as a run of one part that ran every test") {
    for (const int n : kept_bug_numbers()) {
        CAPTURE(n);
        const std::string path = report_run_path("bugs/" + std::to_string(n) + ".json");
        const nlohmann::ordered_json stored = nlohmann::ordered_json::parse(hydra::read_file_text(path));
        REQUIRE_FALSE(stored.contains("later_parts"));
        const mutate::BugResult r = mutate::stored_result(stored, path);
        CHECK(r.later_parts.empty());
        CHECK(r.never_ran.empty());
    }
}

TEST_CASE("mutate report: bugs.txt names each later part's first test and how it ended") {
    mutate::Report r;
    const mutate::BugResult bug = three_part_bug();
    r.bugs.emplace(bug.number, bug);
    r.mutant_by_number[bug.number] = mutate::ReportMutant{bug.number, "src/core/model.cpp", 1, "a change"};
    r.catches.emplace(bug.number, mutate::catches(bug));
    const std::string text = mutate::bugs_text(r);
    for (size_t i = 0; i < bug.later_parts.size(); ++i) {
        const mutate::LaterPart& p = bug.later_parts[i];
        CAPTURE(i);
        CHECK(text.find("part " + std::to_string(i + 2) + ", from " + p.first_test + ": ") != std::string::npos);
    }
    CHECK(text.find("running at the time limit: " + *bug.later_parts[0].running_at_limit) != std::string::npos);
}

TEST_CASE("mutate report: every bug sits in the list of the state its file stores, and nowhere else") {
    const mutate::Report& r = kept_report();
    REQUIRE_FALSE(r.bugs.empty());
    CHECK(r.bugs.size() == kept_bug_numbers().size());
    std::set<int> listed;
    for (const auto& [state, numbers] : r.lists) {
        CHECK(std::is_sorted(numbers.begin(), numbers.end()));
        for (const int n : numbers) {
            CAPTURE(n);
            CHECK(r.bugs.at(n).state == state);
            CHECK(listed.insert(n).second);
        }
    }
    CHECK(listed.size() == r.bugs.size());
    for (const auto& [n, bug] : r.bugs) {
        bool has_words = false;
        for (const auto& entry : mutate::state_words()) has_words = has_words || entry.first == bug.state;
        CHECK(has_words);
    }
}

TEST_CASE("mutate report: the catches are the bug files' own credits, each test once, and no error is one") {
    const mutate::Report& r = kept_report();
    size_t total = 0;
    for (const auto& [n, bug] : r.bugs) {
        CAPTURE(n);
        const std::vector<mutate::Catch>& found = r.catches.at(n);
        std::set<std::string> credited;
        for (const mutate::CaughtBy& c : bug.red.caught_by) credited.insert(c.test);
        credited.insert(bug.red.caught_through_shared_state.begin(), bug.red.caught_through_shared_state.end());
        std::set<std::string> seen;
        for (const mutate::Catch& c : found) {
            CHECK(seen.insert(c.test).second);
            CHECK(credited.count(c.test) == 1);
            CHECK(std::count(bug.red.red_unexplained.begin(), bug.red.red_unexplained.end(), c.test) == 0);
            CHECK(std::count(r.tests.at(c.test).caught.begin(), r.tests.at(c.test).caught.end(), n) == 1);
        }
        CHECK(seen == credited);
        total += found.size();
    }
    CHECK(r.catch_total == total);
    size_t per_test = 0;
    for (const auto& [tid, t] : r.tests) per_test += t.caught.size();
    CHECK(per_test == total);
}

TEST_CASE("mutate report: the reached, unreached and unrun bugs are what the map and the bug files show") {
    const mutate::Report& r = kept_report();
    const std::vector<int> reached = mutate::reached_switches(r.map);
    const std::set<int> reached_set(reached.begin(), reached.end());
    for (const int n : r.not_reached) CHECK(reached_set.count(n) == 0);
    for (const int n : r.not_run) {
        CHECK(reached_set.count(n) == 1);
        CHECK(r.bugs.count(n) == 0);
    }
    CHECK(r.not_reached.size() + reached.size() == r.mutants.size());
    for (const auto& [n, bug] : r.bugs) CHECK(r.mutant_by_number.count(n) == 1);
    for (const auto& [tid, t] : r.tests) {
        const std::vector<int>& sw = r.map.tests.at(tid).switches;
        const std::set<int> once(sw.begin(), sw.end());
        CHECK(t.reaches == std::vector<int>(once.begin(), once.end()));
    }
    CHECK(r.tests.size() == r.map.order.size());
}

TEST_CASE("mutate report: tests.txt puts the tests that caught fewest first, and most reached among equals") {
    const mutate::Report& r = kept_report();
    const std::vector<std::string> order = mutate::zero_first(r);
    REQUIRE(order.size() == r.tests.size());
    for (size_t i = 1; i < order.size(); ++i) {
        const mutate::ReportTest& a = r.tests.at(order[i - 1]);
        const mutate::ReportTest& b = r.tests.at(order[i]);
        CHECK(a.caught.size() <= b.caught.size());
        if (a.caught.size() == b.caught.size()) CHECK(a.reaches.size() >= b.reaches.size());
    }
}

TEST_CASE("mutate report: the three files say the counts of one result") {
    const mutate::Report& r = kept_report();
    const std::vector<std::string> report = printed_lines(mutate::report_text(r));
    const std::vector<std::string> bugs = printed_lines(mutate::bugs_text(r));
    const std::vector<std::string> tests = printed_lines(mutate::tests_text(r));

    const std::string runs_line = "Bug runs: " + std::to_string(r.bugs.size()) + ": ";
    CHECK(std::count_if(report.begin(), report.end(), [&](const std::string& l) { return starts(l, runs_line); }) == 1);

    // bugs.txt: one heading per bug, and one line per catch.
    size_t headings = 0, catch_lines = 0;
    for (const std::string& l : bugs) {
        if (starts(l, "bug ")) ++headings;
        if (starts(l, "  red: ") || starts(l, "  red through state an earlier test left: ")) ++catch_lines;
    }
    CHECK(headings == r.bugs.size());
    CHECK(catch_lines == r.catch_total);

    // tests.txt: one row per test, whose catches add up to the same total.
    size_t rows = 0, caught = 0;
    for (const std::string& l : tests) {
        if (!starts(l, "caught ")) continue;
        ++rows;
        caught += std::stoul(l.substr(std::string("caught ").size()));
    }
    CHECK(rows == r.tests.size());
    CHECK(caught == r.catch_total);
}

TEST_CASE("mutate report: write_report writes the three texts into the folder it is given") {
    const std::string copy = report_copy("mutate_report_write");
    const std::string out = (fs::u8path(copy) / "report_out").u8string();
    const mutate::Report r = mutate::write_report(copy, report_run_path("mutants.json"), report_reader(), out);
    CHECK(hydra::read_file_text((fs::u8path(out) / "report.txt").u8string()) == mutate::report_text(r));
    CHECK(hydra::read_file_text((fs::u8path(out) / "bugs.txt").u8string()) == mutate::bugs_text(r));
    CHECK(hydra::read_file_text((fs::u8path(out) / "tests.txt").u8string()) == mutate::tests_text(r));
}

TEST_CASE("mutate report: files that do not belong together are refused") {
    const std::string mutants = report_run_path("mutants.json");
    const std::vector<int> numbers = kept_bug_numbers();
    REQUIRE_FALSE(numbers.empty());

    SUBCASE("no map.out") {
        const std::string copy = report_copy("mutate_report_no_map");
        fs::remove(hydra::os_path((fs::u8path(copy) / "map.out").u8string()));
        CHECK_THROWS_AS(mutate::build_report(copy, mutants, report_reader()), mutate::ReportError);
    }
    SUBCASE("red_with_no_bug.txt names a test the mapping run did not see red") {
        const std::string copy = report_copy("mutate_report_red");
        const std::string red = (fs::u8path(copy) / "red_with_no_bug.txt").u8string();
        report_write(red, hydra::read_file_text(red) + kept_report().map.order.front() + "\n");
        CHECK_THROWS_AS(mutate::build_report(copy, mutants, report_reader()), mutate::ReportError);
    }
    SUBCASE("a bug file named after another bug") {
        const std::string copy = report_copy("mutate_report_renamed");
        const fs::path bugs = fs::u8path(copy) / "bugs";
        const std::string from = (bugs / (std::to_string(numbers.front()) + ".json")).u8string();
        const std::string text = hydra::read_file_text(from);
        fs::remove(hydra::os_path(from));
        const int other = numbers.back() + 1;
        report_write((bugs / (std::to_string(other) + ".json")).u8string(), text);
        CHECK_THROWS_AS(mutate::build_report(copy, mutants, report_reader()), mutate::ReportError);
    }
    SUBCASE("a bug with a state the report has no words for") {
        const std::string copy = report_copy("mutate_report_state");
        const std::string path = (fs::u8path(copy) / "bugs" / (std::to_string(numbers.front()) + ".json")).u8string();
        nlohmann::ordered_json j = nlohmann::ordered_json::parse(hydra::read_file_text(path));
        j["state"] = "no_such_state";
        report_write(path, j.dump(1));
        CHECK_THROWS_AS(mutate::build_report(copy, mutants, report_reader()), mutate::ReportError);
    }
}
