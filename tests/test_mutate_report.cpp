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

std::vector<std::string> report_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        out.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return out;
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
    const std::vector<std::string> report = report_lines(mutate::report_text(r));
    const std::vector<std::string> bugs = report_lines(mutate::bugs_text(r));
    const std::vector<std::string> tests = report_lines(mutate::tests_text(r));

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
