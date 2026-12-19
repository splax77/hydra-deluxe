// The mutation tool's listener-file reader and map (tools/mutate/map.h) on
// the files a real mutation run left: the mapping run's listener file and
// console output, the mutants.json its build was made from, and two bug runs'
// listener files, and one short listener file a test writes for the reader.
// Every check states a property each test, switch or argument
// must have; none pins a count from that run.

#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "json.hpp"
#include "mutate/map.h"
#include "source_tree.h"

namespace {

// A real mutation run of tests\test_replay.cpp: its mapping run, the
// mutants.json of the build it ran, and its bug runs.
std::string run_file(const std::string& rel) {
    const std::filesystem::path path =
        sourcetree::root() / "testdata" / "mutate_runs" / "20261126-162444" / std::filesystem::u8path(rel);
    return hydra::read_file_text(path.u8string());
}

const mutate::ListenerFile& map_out() {
    static const mutate::ListenerFile parsed = mutate::parse_listener(run_file("map.out"));
    return parsed;
}

std::set<int> listed_switches() {
    const nlohmann::json listing = nlohmann::json::parse(run_file("mutants.json"));
    std::set<int> out;
    for (const auto& m : listing.at("mutants")) out.insert(m.at("number").get<int>());
    return out;
}

const mutate::TestMap& test_map() {
    static const mutate::TestMap m = mutate::build_map(map_out(), listed_switches());
    return m;
}

// The --test-files the run was given, as its map.json kept them.
mutate::TestFiles run_test_files() {
    const nlohmann::json kept = nlohmann::json::parse(run_file("map.json"));
    return kept.at("test_files").get<std::vector<std::string>>();
}

// The lines of `text`, each without its line break.
std::vector<std::string> console_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t from = 0;
    while (from < text.size()) {
        size_t nl = text.find('\n', from);
        if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(from, nl - from);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
        from = nl + 1;
    }
    return out;
}

}  // namespace

TEST_CASE("mutate map: a whole mapping run's file reads with every test ended and in the order it ran") {
    const mutate::ListenerFile& p = map_out();
    REQUIRE_FALSE(p.order.empty());
    CHECK_FALSE(p.partial_line);
    CHECK(p.unended.empty());
    CHECK_FALSE(p.running_at_end.has_value());
    CHECK(p.tests.size() == p.order.size());
    for (const std::string& id : p.order) {
        const mutate::TestRecord& t = p.tests.at(id);
        CHECK(mutate::test_id(t.name, t.file, t.line) == id);
    }
}

TEST_CASE("mutate map: each test's file and line are the ones doctest's console output heads it with") {
    // The listener escapes each backslash of a path; read back, the path is
    // the one doctest prints before the test's line in its console output.
    const std::vector<std::string> log = console_lines(run_file("map.log"));
    const std::set<std::string> logged(log.begin(), log.end());
    for (const std::string& id : map_out().order) {
        const mutate::TestRecord& t = map_out().tests.at(id);
        CHECK_MESSAGE(logged.count(t.file + "(" + std::to_string(t.line) + "):") == 1, id);
    }
}

TEST_CASE("mutate map: a file cut part way through a test's line leaves that test unended and running") {
    const std::string text = run_file("map.out");
    const size_t last_test = text.rfind("\ntest\t");
    REQUIRE(last_test != std::string::npos);
    const std::string cut = text.substr(0, last_test + 1 + 7);
    const mutate::ListenerFile p = mutate::parse_listener(cut);
    const std::string last = map_out().order.back();
    CHECK(p.partial_line);
    CHECK(p.unended == std::vector<std::string>{last});
    REQUIRE(p.running_at_end.has_value());
    CHECK(*p.running_at_end == last);
    CHECK(p.tests.count(last) == 0);
}

TEST_CASE("mutate map: a bug run's failed checks and exceptions belong to tests doctest failed") {
    for (const char* bug : {"bugs/1.out", "bugs/11.out", "bugs/114.out"}) {
        CAPTURE(bug);
        const mutate::ListenerFile p = mutate::parse_listener(run_file(bug));
        CHECK_FALSE((p.checks.empty() && p.exceptions.empty()));
        for (const auto& checked : p.checks) {
            CHECK(p.tests.count(checked.first) == 1);
            if (p.tests.count(checked.first) != 1) continue;
            CHECK_FALSE(p.tests.at(checked.first).passed);
        }
        for (const auto& thrown : p.exceptions) {
            CHECK(p.tests.count(thrown.first) == 1);
            if (p.tests.count(thrown.first) != 1) continue;
            CHECK_FALSE(p.tests.at(thrown.first).passed);
        }
    }
}

TEST_CASE("mutate map: a record the listener does not write is refused") {
    const std::vector<std::string> real = console_lines(run_file("bugs/11.out"));
    std::string check_line;
    for (const std::string& line : real)
        if (line.rfind("check\t", 0) == 0) check_line = line;
    REQUIRE_FALSE(check_line.empty());
    // A check before any test started names a test that is not running.
    CHECK_THROWS_AS(mutate::parse_listener(check_line + "\n"), mutate::MapError);
    // A record with one field too many, and a kind the listener has no name for.
    CHECK_THROWS_AS(mutate::parse_listener(real.front() + "\tmore\n"), mutate::MapError);
    CHECK_THROWS_AS(mutate::parse_listener("begin" + real.front().substr(real.front().find('\t')) + "\n"),
                    mutate::MapError);
    // Escapes the listener never writes.
    CHECK_THROWS_AS(mutate::unescape_field("tests\\xtest.cpp"), mutate::MapError);
    CHECK_THROWS_AS(mutate::unescape_field("tests\\"), mutate::MapError);
}

TEST_CASE("mutate map: each switch reaches exactly the tests whose record names it") {
    const mutate::TestMap& m = test_map();
    for (const std::string& id : m.order)
        for (const int n : m.tests.at(id).switches) {
            CHECK(m.reach.count(n) == 1);
            if (m.reach.count(n) != 1) continue;
            CHECK(std::count(m.reach.at(n).begin(), m.reach.at(n).end(), id) == 1);
        }
    for (const auto& reached : m.reach)
        for (const std::string& id : reached.second) {
            const std::vector<int>& sw = m.tests.at(id).switches;
            CHECK(std::find(sw.begin(), sw.end(), reached.first) != sw.end());
        }
    for (const std::string& id : m.red_with_no_bug) CHECK_FALSE(m.tests.at(id).passed);
    for (const std::string& id : m.order)
        if (!m.tests.at(id).passed)
            CHECK(std::count(m.red_with_no_bug.begin(), m.red_with_no_bug.end(), id) == 1);
    const std::vector<int> all = mutate::reached_switches(m);
    CHECK(std::is_sorted(all.begin(), all.end()));
    for (const auto& reached : m.reach) CHECK(std::binary_search(all.begin(), all.end(), reached.first));
}

TEST_CASE("mutate map: a reached switch mutants.json does not list stops the map") {
    std::set<int> listed = listed_switches();
    REQUIRE_FALSE(test_map().reach.empty());
    listed.erase(test_map().reach.begin()->first);
    CHECK_THROWS_AS(mutate::build_map(map_out(), listed), mutate::MapError);
}

TEST_CASE("mutate map: a bug run takes exactly the files of the tests that reach its switch") {
    const mutate::TestMap& m = test_map();
    const mutate::TestFiles given = run_test_files();
    for (const int n : mutate::reached_switches(m)) {
        CAPTURE(n);
        const mutate::TestFiles files = mutate::files_for(n, m, given);
        CHECK(files.has_value());
        if (!files.has_value()) continue;
        CHECK(std::is_sorted(files->begin(), files->end()));
        CHECK(std::adjacent_find(files->begin(), files->end()) == files->end());
        std::set<std::string> reaching;
        for (const std::string& id : m.reach.at(n)) reaching.insert(m.tests.at(id).file);
        CHECK(std::set<std::string>(files->begin(), files->end()) == reaching);
        CHECK(mutate::run_args(n, m, given) == mutate::filter_arg(files));
    }
}

TEST_CASE("mutate map: the run's own test files pass the check, and a file it ran no test from stops it") {
    const mutate::TestMap& m = test_map();
    CHECK_NOTHROW(mutate::check_test_files(std::nullopt, m));
    CHECK_NOTHROW(mutate::check_test_files(run_test_files(), m));
    std::vector<std::string> more = *run_test_files();
    more.push_back("tests\\test_mutate_map.cpp");
    CHECK_THROWS_AS(mutate::check_test_files(more, m), mutate::MapError);
    CHECK_THROWS_AS(mutate::check_test_files(std::vector<std::string>{}, m), mutate::MapError);
}

TEST_CASE("mutate map: the filter is one doctest argument naming each file with its backslashes and commas escaped") {
    CHECK(mutate::filter_arg(std::nullopt).empty());
    CHECK(mutate::filter_arg(std::vector<std::string>{"tests\\test_replay.cpp", "tests\\a,b.cpp"}) ==
          std::vector<std::string>{"-sf=tests\\\\test_replay.cpp,tests\\\\a\\,b.cpp"});
    CHECK_THROWS_AS(mutate::filter_arg(std::vector<std::string>{}), mutate::MapError);
    CHECK_THROWS_AS(mutate::filter_arg(std::vector<std::string>{"tests\\test_*.cpp"}), mutate::MapError);
    CHECK_THROWS_AS(mutate::filter_arg(std::vector<std::string>{"tests\\test_?.cpp"}), mutate::MapError);
}

TEST_CASE("mutate map: the mapping run asks for each test's time, then filters to its test files") {
    const mutate::TestMap& m = test_map();
    const std::vector<std::string> every = mutate::run_args(std::nullopt, m, std::nullopt);
    CHECK(every == std::vector<std::string>{mutate::duration_arg()});
    const std::vector<std::string> some = mutate::run_args(std::nullopt, m, run_test_files());
    REQUIRE(some.size() == 2);
    CHECK(some[0] == mutate::duration_arg());
    // The mapping filter takes either slash, so it is not the bug runs' filter
    // on the same names; it still names each file.
    CHECK(some[1] != mutate::filter_arg(run_test_files()).front());
    CHECK(some[1].find('?') != std::string::npos);
}

TEST_CASE("mutate map: a --test-files name takes either slash, whichever slash the listener recorded") {
    const mutate::TestFiles given =
        mutate::given_test_files(std::vector<std::string>{"tests\\test_a.cpp", "tests/test_b.cpp"});
    REQUIRE(given.has_value());
    CHECK(*given == std::vector<std::string>{"tests/test_a.cpp", "tests/test_b.cpp"});
    CHECK_FALSE(mutate::given_test_files(std::nullopt).has_value());

    // A mapping run whose listener recorded the path with a forward slash, and
    // one that recorded it with a backslash (the listener escapes each
    // backslash of a field): each typed form must match each recorded form.
    const std::string recorded_forms[] = {"tests/test_a.cpp", "tests\\test_a.cpp"};
    const std::string escaped_forms[] = {"tests/test_a.cpp", "tests\\\\test_a.cpp"};
    const std::string typed_forms[] = {"tests/test_a.cpp", "tests\\test_a.cpp"};
    for (size_t r = 0; r < 2; ++r) {
        const mutate::TestMap m = mutate::build_map(
            mutate::parse_listener("start\tA\t" + escaped_forms[r] + "\t10\ntest\tA\t" + escaped_forms[r] +
                                   "\t10\tpassed\t3\n"),
            std::set<int>{3});
        for (const std::string& typed : typed_forms) {
            CAPTURE(recorded_forms[r]);
            CAPTURE(typed);
            const mutate::TestFiles named = mutate::given_test_files(std::vector<std::string>{typed});
            CHECK_NOTHROW(mutate::check_test_files(named, m));
            // The files are carried as the listener recorded them.
            CHECK(mutate::recorded_test_files(named, m) ==
                  mutate::TestFiles(std::vector<std::string>{recorded_forms[r]}));
            // The mapping run's filter holds a wildcard where the path has a
            // slash, so it selects the file under either slash.
            CHECK(mutate::run_args(std::nullopt, m, named) ==
                  std::vector<std::string>{mutate::duration_arg(), "-sf=tests?test_a.cpp"});
        }
        // A file the run recorded no test from, and a recorded file not named.
        CHECK_THROWS_AS(mutate::check_test_files(std::vector<std::string>{"tests/test_b.cpp"}, m), mutate::MapError);
        CHECK_THROWS_AS(mutate::check_test_files(std::vector<std::string>{}, m), mutate::MapError);
    }
    // A wildcard the user typed is still refused, and no names means every file.
    CHECK_THROWS_AS(mutate::run_args(std::nullopt, test_map(), std::vector<std::string>{"tests/test_?.cpp"}),
                    mutate::MapError);
    CHECK_FALSE(mutate::recorded_test_files(std::nullopt, test_map()).has_value());
}

TEST_CASE("mutate map: a later part of a bug run takes the same filter and doctest's --first at its place") {
    const mutate::TestMap& m = test_map();
    const mutate::TestFiles given = run_test_files();
    REQUIRE_FALSE(mutate::reached_switches(m).empty());
    const int n = mutate::reached_switches(m).front();
    const std::vector<std::string> whole = mutate::run_args(n, m, given);
    // The first part starts at place 1, which is the run with no --first.
    CHECK(mutate::run_args(n, m, given, 1) == whole);
    std::vector<std::string> later = whole;
    later.push_back("--first=3");
    CHECK(mutate::run_args(n, m, given, 3) == later);
    CHECK_THROWS_AS(mutate::run_args(n, m, given, 0), mutate::MapError);
    CHECK_THROWS_AS(mutate::run_args(std::nullopt, m, given, 2), mutate::MapError);
}

TEST_CASE("mutate map: every test of the mapping run gets its own time from the console output") {
    mutate::TestMap m = test_map();
    const std::map<std::string, double> durations = mutate::parse_durations(run_file("map.log"), m);
    mutate::add_test_seconds(m, durations);
    const double run_seconds = nlohmann::json::parse(run_file("map.json")).at("seconds").get<double>();
    double own = 0;
    for (const std::string& id : m.order) {
        CHECK(m.tests.at(id).seconds.has_value());
        if (!m.tests.at(id).seconds.has_value()) continue;
        CHECK(*m.tests.at(id).seconds >= 0);
        own += *m.tests.at(id).seconds;
    }
    // Each test's own time is part of the whole run's time.
    CHECK(own <= run_seconds);
    CHECK(mutate::expected_tests(std::nullopt, m) == m.order);
    CHECK(mutate::expected_tests(run_test_files(), m) == m.order);
}

TEST_CASE("mutate map: a test with no time, or with two, is never given a guessed one") {
    const mutate::TestMap& m = test_map();
    const std::vector<std::string> log = console_lines(run_file("map.log"));
    std::string first_time;
    size_t first_at = 0;
    for (size_t i = 0; i < log.size(); ++i)
        if (log[i].find(" s: ") != std::string::npos && !log[i].empty() && log[i][0] >= '0' && log[i][0] <= '9') {
            first_time = log[i];
            first_at = i;
            break;
        }
    REQUIRE_FALSE(first_time.empty());
    std::string without;
    for (size_t i = 0; i < log.size(); ++i)
        if (i != first_at) without += log[i] + "\n";
    mutate::TestMap missing = m;
    CHECK_THROWS_AS(mutate::add_test_seconds(missing, mutate::parse_durations(without, m)), mutate::MapError);
    std::string twice;
    for (const std::string& line : log) twice += line + "\n";
    twice += first_time + "\n";
    CHECK_THROWS_AS(mutate::parse_durations(twice, m), mutate::MapError);
}
