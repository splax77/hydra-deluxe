// The mutation tool's scoring (tools/mutate/score.h) on the files a real
// mutation run left: the mapping run's listener file and console output, the
// mutants.json its build was made from, and every bug run's listener file,
// console output and stored process facts (exit code, seconds, timed out).
// Every check states a property each verdict must have; none pins a count or
// a stored verdict from that run.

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
#include "mutate/runner.h"
#include "mutate/score.h"
#include "source_tree.h"
#include "temp_util.h"

namespace {

namespace fs = std::filesystem;

// The kept folder of a real mutation run of tests\test_replay.cpp.
fs::path kept_run_folder() { return sourcetree::root() / "testdata" / "mutate_runs" / "20261126-162444"; }

std::string kept_path(const std::string& rel) { return (kept_run_folder() / fs::u8path(rel)).u8string(); }

// The reader the scoring takes, the runner's own.
const mutate::ReadRunFile& reader() {
    static const mutate::ReadRunFile read = mutate::read_run_file;
    return read;
}

mutate::ListingCounts kept_listing() { return mutate::read_listing(kept_path("mutants.json")); }

const mutate::TestMap& kept_map() {
    static const mutate::TestMap m = [] {
        const mutate::ListingCounts listing = kept_listing();
        const std::set<int> listed(listing.numbers.begin(), listing.numbers.end());
        return mutate::build_map(mutate::parse_listener(hydra::read_file_text(kept_path("map.out"))), listed);
    }();
    return m;
}

// One bug run as its folder holds it: the process facts its json stored, and
// its two files.
struct KeptBugRun {
    int number = 0;
    std::optional<int64_t> exit_code;
    double seconds = 0;
    bool timed_out = false;
    std::string out_path;
    std::string log_path;
};

std::vector<KeptBugRun> kept_bug_runs() {
    std::vector<KeptBugRun> runs;
    for (const hydra::DirEntry& e : hydra::list_dir(kept_path("bugs"))) {
        if (e.is_dir || fs::u8path(e.name).extension() != ".json") continue;
        const nlohmann::json stored = nlohmann::json::parse(hydra::read_file_text(kept_path("bugs/" + e.name)));
        KeptBugRun run;
        run.number = stored.at("number").get<int>();
        if (!stored.at("exit_code").is_null()) run.exit_code = stored.at("exit_code").get<int64_t>();
        run.seconds = stored.at("seconds").get<double>();
        run.timed_out = stored.at("timed_out").get<bool>();
        run.out_path = kept_path("bugs/" + std::to_string(run.number) + ".out");
        run.log_path = kept_path("bugs/" + std::to_string(run.number) + ".log");
        runs.push_back(run);
    }
    return runs;
}

mutate::TestFiles kept_test_files() { return mutate::stored_test_files(kept_run_folder().u8string(), reader()); }

mutate::BugResult score_kept(const KeptBugRun& run, std::optional<int64_t> exit_code) {
    return mutate::result_from_files(run.number, kept_map(), mutate::files_for(run.number, kept_map(), kept_test_files()),
                                     run.out_path, run.log_path, exit_code, run.seconds, run.timed_out, reader());
}

bool is_failed_in(const mutate::ListenerFile& parsed, const std::string& tid) {
    const auto it = parsed.tests.find(tid);
    return it != parsed.tests.end() && !it->second.passed;
}

// The first kept bug run whose files and exit code meet `pick`.
template <class Pick>
std::optional<KeptBugRun> first_run(Pick pick) {
    for (const KeptBugRun& run : kept_bug_runs()) {
        const std::optional<std::string> log = mutate::read_run_file(run.log_path);
        if (pick(run, log ? *log : std::string())) return run;
    }
    return std::nullopt;
}

constexpr int64_t kNtstatusErrorBits = 0xC0000000LL;

}  // namespace

TEST_CASE("mutate score: every kept bug run gets one state, and its red tests are ones the bug can explain") {
    const mutate::TestMap& m = kept_map();
    const std::set<std::string> states = {"timed_out", "crashed", "incomplete", "caught", "survived"};
    const std::vector<KeptBugRun> runs = kept_bug_runs();
    REQUIRE_FALSE(runs.empty());
    for (const KeptBugRun& run : runs) {
        CAPTURE(run.number);
        const mutate::BugResult r = score_kept(run, run.exit_code);
        CHECK(states.count(r.state) == 1);
        CHECK(r.crash.has_value() == (r.state == "crashed"));
        CHECK(r.why.empty() == (r.state != "incomplete"));
        const bool found = !r.red.caught_by.empty() || !r.red.caught_through_shared_state.empty();
        if (r.state == "caught") CHECK(found);
        if (r.state == "survived") CHECK_FALSE(found);
        // doctest exits 0 only when no test failed, so nothing went red.
        if (run.exit_code == mutate::kExitPassed) {
            CHECK(r.state != "caught");
            CHECK(r.state != "crashed");
        }
        const mutate::ListenerFile parsed = mutate::parse_listener(*mutate::read_run_file(run.out_path));
        const auto red_here = [&](const std::string& tid) {
            return is_failed_in(parsed, tid) || (r.crash && r.crash->test == tid);
        };
        std::set<std::string> reach;
        if (m.reach.count(run.number)) reach.insert(m.reach.at(run.number).begin(), m.reach.at(run.number).end());
        const std::set<std::string> no_bug(m.red_with_no_bug.begin(), m.red_with_no_bug.end());
        const bool outside = std::find(m.outside.begin(), m.outside.end(), run.number) != m.outside.end();
        for (const mutate::CaughtBy& c : r.red.caught_by) {
            CHECK(red_here(c.test));
            CHECK(no_bug.count(c.test) == 0);
            const auto it = parsed.tests.find(c.test);
            const bool noted = it != parsed.tests.end() &&
                std::count(it->second.switches.begin(), it->second.switches.end(), run.number) > 0;
            CHECK((reach.count(c.test) > 0 || outside || noted));
        }
        std::vector<std::string> indirect = r.red.caught_through_shared_state;
        indirect.insert(indirect.end(), r.red.red_unexplained.begin(), r.red.red_unexplained.end());
        for (const std::string& tid : indirect) {
            CHECK(red_here(tid));
            CHECK(no_bug.count(tid) == 0);
            CHECK(reach.count(tid) == 0);
        }
    }
}

TEST_CASE("mutate score: a crash doctest reports counts only with its exit code and its console line") {
    const std::optional<KeptBugRun> run = first_run([](const KeptBugRun& r, const std::string& log) {
        return r.exit_code == mutate::kExitFailed && log.find("test case CRASHED: ") != std::string::npos;
    });
    REQUIRE(run.has_value());
    const mutate::ListenerFile parsed = mutate::parse_listener(*mutate::read_run_file(run->out_path));
    REQUIRE_FALSE(parsed.order.empty());

    const mutate::BugResult crashed = score_kept(*run, run->exit_code);
    REQUIRE(crashed.state == "crashed");
    REQUIRE(crashed.crash.has_value());
    CHECK(crashed.crash->test == parsed.order.back());

    // The same files with an exit code that goes with no crash: doctest's
    // all-passed code, or the abort code with a message other than SIGABRT's.
    CHECK(score_kept(*run, mutate::kExitPassed).state == "incomplete");
    const mutate::TestFiles files = mutate::files_for(run->number, kept_map(), kept_test_files());
    const std::vector<std::string> expected = mutate::expected_tests(files, kept_map());
    const std::optional<std::string> log = mutate::read_run_file(run->log_path);
    REQUIRE(log.has_value());
    if (log->find("SIGABRT") == std::string::npos) CHECK_FALSE(mutate::find_crash(&parsed, 3, log, expected).has_value());
    // No console output: the crash line is the evidence, so no crash is proven.
    CHECK_FALSE(mutate::find_crash(&parsed, run->exit_code, std::nullopt, expected).has_value());
    // A run whose file holds no tests at all proves nothing.
    CHECK_FALSE(mutate::find_crash(nullptr, run->exit_code, log, expected).has_value());
}

TEST_CASE("mutate score: a crash Windows ends counts only with an error NTSTATUS and the running test's start last") {
    const std::optional<KeptBugRun> run = first_run([](const KeptBugRun& r, const std::string&) {
        return r.exit_code && (*r.exit_code & kNtstatusErrorBits) == kNtstatusErrorBits;
    });
    REQUIRE(run.has_value());
    const mutate::ListenerFile parsed = mutate::parse_listener(*mutate::read_run_file(run->out_path));

    const mutate::BugResult crashed = score_kept(*run, run->exit_code);
    REQUIRE(crashed.state == "crashed");
    REQUIRE(parsed.running_at_end.has_value());
    CHECK(crashed.crash->test == *parsed.running_at_end);

    // STATUS_CONTROL_C_EXIT (Microsoft's NTSTATUS values): stopped, not crashed.
    // Its file still has a test that started and never ended.
    const mutate::BugResult stopped = score_kept(*run, 0xC000013ALL);
    CHECK(stopped.state == "incomplete");
    CHECK_FALSE(stopped.crash.has_value());
    // doctest's own failed code with no console crash line is no crash either.
    CHECK(score_kept(*run, mutate::kExitFailed).state == "incomplete");
}

TEST_CASE("mutate score: a cut, missing or refused listener file is never counted") {
    const std::optional<KeptBugRun> run = first_run([](const KeptBugRun& r, const std::string&) {
        return r.exit_code == mutate::kExitFailed && !r.timed_out;
    });
    REQUIRE(run.has_value());
    const mutate::TestMap& m = kept_map();
    const mutate::TestFiles files = mutate::files_for(run->number, m, kept_test_files());
    const std::string text = *mutate::read_run_file(run->out_path);
    const std::optional<std::string> log = mutate::read_run_file(run->log_path);

    // Cut the file one byte short of a line's end, as a process stopped while
    // writing that line leaves it.
    const size_t line_end = text.find('\n', text.size() / 2);
    REQUIRE(line_end != std::string::npos);
    REQUIRE(line_end > 0);
    REQUIRE(text[line_end - 1] != '\n');
    const mutate::ListenerFile cut = mutate::parse_listener(text.substr(0, line_end - 1));
    REQUIRE(cut.partial_line);
    const mutate::BugResult from_cut = mutate::bug_result(run->number, m, files, &cut, run->exit_code, run->seconds,
                                                          false, log);
    CHECK(from_cut.state == "incomplete");
    REQUIRE(from_cut.red_in_file.has_value());

    const mutate::BugResult no_file =
        mutate::bug_result(run->number, m, files, nullptr, run->exit_code, run->seconds, false, log);
    CHECK(no_file.state == "incomplete");
    CHECK_FALSE(no_file.red_in_file.has_value());

    // A refusal of the file is the reason the run is not counted, even when
    // the file read on its own would have been whole.
    const mutate::ListenerFile whole = mutate::parse_listener(text);
    const std::string refusal = "the listener file could not be read";
    const mutate::BugResult refused = mutate::bug_result(run->number, m, files, &whole, run->exit_code, run->seconds,
                                                         false, log, refusal);
    CHECK(refused.state == "incomplete");
    CHECK(std::count(refused.why.begin(), refused.why.end(), refusal) == 1);
}

TEST_CASE("mutate score: a run the time limit stopped is timed out whatever its file shows") {
    const std::optional<KeptBugRun> run = first_run([](const KeptBugRun& r, const std::string&) {
        return r.exit_code == mutate::kExitFailed;
    });
    REQUIRE(run.has_value());
    const mutate::TestMap& m = kept_map();
    const mutate::TestFiles files = mutate::files_for(run->number, m, kept_test_files());
    const mutate::ListenerFile parsed = mutate::parse_listener(*mutate::read_run_file(run->out_path));

    const mutate::BugResult r = mutate::bug_result(run->number, m, files, &parsed, std::nullopt, run->seconds, true);
    CHECK(r.state == "timed_out");
    CHECK(r.has_running_at_limit);
    REQUIRE(r.red_in_file.has_value());
    CHECK_FALSE(r.red_in_file->empty());
    const std::set<std::string> red_listed(r.red_in_file->begin(), r.red_in_file->end());
    for (const std::string& tid : parsed.order) CHECK((red_listed.count(tid) > 0) == is_failed_in(parsed, tid));

    const mutate::BugResult blind = mutate::bug_result(run->number, m, files, nullptr, std::nullopt, run->seconds, true);
    CHECK(blind.state == "timed_out");
    CHECK_FALSE(blind.red_in_file.has_value());
    CHECK_FALSE(blind.has_running_at_limit);
}

TEST_CASE("mutate score: a bug run's limit is its own clean time with the same margin for every run") {
    mutate::TestMap m = kept_map();
    const mutate::TestFiles files = kept_test_files();
    REQUIRE(files.has_value());
    CHECK_THROWS_AS(mutate::clean_seconds(files, m, 1.0), mutate::ScoreError);

    mutate::add_test_seconds(m, mutate::parse_durations(hydra::read_file_text(kept_path("map.log")), m));
    const nlohmann::json kept = nlohmann::json::parse(hydra::read_file_text(kept_path("map.json")));
    const double map_seconds = kept.at("seconds").get<double>();
    CHECK(mutate::clean_seconds(std::nullopt, m, map_seconds) == map_seconds);

    const double clean = mutate::clean_seconds(files, m, map_seconds);
    for (const std::string& tid : mutate::expected_tests(files, m)) CHECK(clean >= *m.tests.at(tid).seconds);

    const double margin = mutate::test_timeout_seconds(clean) - clean;
    CHECK(margin > 0);
    for (const double other : {0.0, map_seconds, clean * 3}) CHECK(mutate::test_timeout_seconds(other) - other == doctest::Approx(margin));
}

TEST_CASE("mutate score: a rescore rewrites every bug and the summary from the folder's files, the same each time") {
    const std::string dir = testtemp::temp_dir("mutate_score_rescore");
    const fs::path copy = hydra::os_path(dir) / "run";
    std::error_code ec;
    fs::remove_all(copy, ec);
    fs::copy(hydra::os_path(kept_run_folder().u8string()), copy, fs::copy_options::recursive);
    const std::string copy_utf8 = (fs::u8path(dir) / "run").u8string();
    const mutate::ListingCounts listing = kept_listing();

    const std::vector<mutate::BugResult> first = mutate::rescore(copy_utf8, listing, reader());
    REQUIRE(first.size() == kept_bug_runs().size());
    for (size_t i = 1; i < first.size(); ++i) CHECK(first[i - 1].number < first[i].number);

    const auto snapshot = [&] {
        std::vector<std::string> texts;
        for (const mutate::BugResult& r : first)
            texts.push_back(hydra::read_file_text((fs::u8path(copy_utf8) / "bugs" / (std::to_string(r.number) + ".json")).u8string()));
        texts.push_back(hydra::read_file_text((fs::u8path(copy_utf8) / "summary.json").u8string()));
        return texts;
    };
    const std::vector<std::string> after_first = snapshot();

    // The clean time and limit each run was given are kept, not worked out.
    for (const mutate::BugResult& r : first) {
        CAPTURE(r.number);
        const nlohmann::json old =
            nlohmann::json::parse(hydra::read_file_text(kept_path("bugs/" + std::to_string(r.number) + ".json")));
        CHECK(r.clean_seconds.has_value());
        if (!r.clean_seconds.has_value()) continue;
        CHECK(*r.clean_seconds == old.at("clean_seconds").get<double>());
        CHECK(*r.time_limit_seconds == old.at("time_limit_seconds").get<double>());
    }

    // Every count in the summary agrees with the results it was written from.
    const nlohmann::json summary = nlohmann::json::parse(after_first.back());
    CHECK(summary.at("bug_runs").get<size_t>() == first.size());
    size_t by_state = 0;
    const nlohmann::json& states = summary.at("bug_runs_by_state");
    for (auto it = states.begin(); it != states.end(); ++it) {
        const std::string state = it.key();
        const size_t here = static_cast<size_t>(std::count_if(first.begin(), first.end(),
                                                              [&](const mutate::BugResult& r) { return r.state == state; }));
        CHECK(it.value().get<size_t>() == here);
        by_state += it.value().get<size_t>();
    }
    CHECK(by_state == first.size());
    const size_t found = static_cast<size_t>(std::count_if(first.begin(), first.end(), [](const mutate::BugResult& r) {
        return r.state == "caught" || r.state == "crashed" || r.state == "timed_out";
    }));
    CHECK(summary.at("bugs_found").get<size_t>() == found);

    const std::vector<mutate::BugResult> second = mutate::rescore(copy_utf8, listing, reader());
    CHECK(second.size() == first.size());
    CHECK(snapshot() == after_first);
}

TEST_CASE("mutate score: a rescore stops on a bug run on other files than the map gives, and on a folder with no map") {
    const std::string dir = testtemp::temp_dir("mutate_score_refuse");
    const fs::path copy = hydra::os_path(dir) / "run";
    std::error_code ec;
    fs::remove_all(copy, ec);
    fs::copy(hydra::os_path(kept_run_folder().u8string()), copy, fs::copy_options::recursive);
    const std::string copy_utf8 = (fs::u8path(dir) / "run").u8string();
    const mutate::ListingCounts listing = kept_listing();

    const std::vector<KeptBugRun> runs = kept_bug_runs();
    REQUIRE_FALSE(runs.empty());
    const std::string bug_json = (fs::u8path(copy_utf8) / "bugs" / (std::to_string(runs.front().number) + ".json")).u8string();
    nlohmann::ordered_json old = nlohmann::ordered_json::parse(hydra::read_file_text(bug_json));
    old["files"] = nlohmann::ordered_json::array({"tests\\test_mutate_score_no_such_file.cpp"});
    {
        std::FILE* f = hydra::fopen_utf8(bug_json, L"wb");
        REQUIRE(f != nullptr);
        const std::string text = old.dump(1);
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
    CHECK_THROWS_AS(mutate::rescore(copy_utf8, listing, reader()), mutate::ScoreError);

    fs::remove(copy / "map.out", ec);
    CHECK_THROWS_AS(mutate::rescore(copy_utf8, listing, reader()), mutate::ScoreError);
}

namespace {

// A bug's run in parts, on listener files these tests write in the listener's
// own record shapes (tools/mutate/listener.cpp): three tests in one file, each
// reaching switch 7 in the mapping run.
constexpr int kPartsBug = 7;
const char* const kPartsFile = "tests/test_mutate_parts.cpp";
const char* const kCrashMessage = "SIGSEGV - Segmentation violation signal";

struct PartsTest {
    const char* name;
    int line;
};
const PartsTest kPartsTests[] = {{"first", 10}, {"second", 20}, {"third", 30}};

std::string parts_id(size_t i) { return mutate::test_id(kPartsTests[i].name, kPartsFile, kPartsTests[i].line); }

std::string start_record(size_t i) {
    return std::string("start\t") + kPartsTests[i].name + "\t" + kPartsFile + "\t" + std::to_string(kPartsTests[i].line) + "\n";
}

std::string test_record(size_t i, bool passed) {
    return std::string("test\t") + kPartsTests[i].name + "\t" + kPartsFile + "\t" + std::to_string(kPartsTests[i].line) +
           "\t" + (passed ? "passed" : "failed") + "\t" + std::to_string(kPartsBug) + "\n";
}

// A test doctest's crash handler ended: its start, the crash as an exception
// record, and its failed ending, as a run that exits with doctest's failed
// code leaves them.
std::string crash_records(size_t i) {
    return start_record(i) + "exception\t" + kPartsTests[i].name + "\t" + kCrashMessage + "\n" + test_record(i, false);
}

// The console line doctest's reporter prints for that crash.
std::string crash_log(size_t i) {
    return std::string(kPartsFile) + "(" + std::to_string(kPartsTests[i].line) + "): ERROR: test case CRASHED: " +
           kCrashMessage + "\n";
}

const mutate::TestMap& parts_map() {
    static const mutate::TestMap m = [] {
        std::string text;
        for (size_t i = 0; i < 3; ++i) text += test_record(i, true);
        return mutate::build_map(mutate::parse_listener(text), {kPartsBug});
    }();
    return m;
}

mutate::TestFiles parts_files() { return mutate::files_for(kPartsBug, parts_map(), std::nullopt); }

std::vector<std::string> parts_expected() { return mutate::expected_tests(parts_files(), parts_map()); }

mutate::PartRun part_of(size_t first, const std::string& records, std::optional<int64_t> exit_code, bool timed_out,
                        const std::optional<std::string>& log = std::nullopt) {
    mutate::PartRun p;
    p.first = first;
    p.parsed = mutate::parse_listener(records);
    p.exit_code = exit_code;
    p.timed_out = timed_out;
    p.log_text = log;
    p.seconds = 1.0;
    return p;
}

// Part 1 of the bug's run: it crashed in the first of the three tests.
mutate::PartRun crashed_in_first() { return part_of(1, crash_records(0), mutate::kExitFailed, false, crash_log(0)); }

}  // namespace

TEST_CASE("mutate score: a part that crashed or timed out in a test starts the next part at the test after it") {
    const std::vector<std::string> expected = parts_expected();
    REQUIRE(expected.size() == 3);

    const mutate::PartRun crashed = crashed_in_first();
    REQUIRE(mutate::bug_result(kPartsBug, parts_map(), parts_files(), {crashed}).state == "crashed");
    CHECK(mutate::next_part_start(crashed, expected) == std::optional<size_t>(2));

    // The time limit stopped it while the first test ran.
    const mutate::PartRun stopped = part_of(1, start_record(0), std::nullopt, true);
    CHECK(mutate::next_part_start(stopped, expected) == std::optional<size_t>(2));

    // The place counts in the whole list: a part from place 2 that crashed in
    // its first test is followed at place 3.
    const mutate::PartRun second = part_of(2, crash_records(1), mutate::kExitFailed, false, crash_log(1));
    CHECK(mutate::next_part_start(second, expected) == std::optional<size_t>(3));
}

TEST_CASE("mutate score: no next part follows a part that started no test, started others, ran to the end or finished") {
    const std::vector<std::string> expected = parts_expected();

    // Stopped before any test started: the next part would stop the same way.
    CHECK_FALSE(mutate::next_part_start(part_of(1, "", std::nullopt, true), expected).has_value());
    // Its file could not be read.
    mutate::PartRun unread = part_of(1, start_record(0), std::nullopt, true);
    unread.parse_error = "the listener file could not be read";
    CHECK_FALSE(mutate::next_part_start(unread, expected).has_value());
    // It started the second test first, so its tests are not the expected ones
    // in order.
    const std::string second_first = start_record(1);
    CHECK_FALSE(mutate::next_part_start(part_of(1, second_first, std::nullopt, true), expected).has_value());
    // It was stopped in the last expected test.
    const std::string up_to_last = start_record(0) + test_record(0, true) + start_record(1) + test_record(1, true) +
                                   start_record(2);
    CHECK_FALSE(mutate::next_part_start(part_of(1, up_to_last, std::nullopt, true), expected).has_value());
    // It ended the way doctest ends a run, with every test reported.
    const std::string whole = up_to_last + test_record(2, true);
    CHECK_FALSE(mutate::next_part_start(part_of(1, whole, mutate::kExitPassed, false), expected).has_value());
}

TEST_CASE("mutate score: a bug's later part credits the tests it catches, and tests no part started never ran") {
    const mutate::TestMap& m = parts_map();
    const mutate::TestFiles files = parts_files();
    const std::vector<std::string> expected = parts_expected();
    const mutate::PartRun first = crashed_in_first();
    const mutate::PartRun rest =
        part_of(2, start_record(1) + test_record(1, false) + start_record(2) + test_record(2, true), mutate::kExitFailed,
                false);

    const auto caught = [](const mutate::BugResult& r, const std::string& id) {
        return std::count_if(r.red.caught_by.begin(), r.red.caught_by.end(),
                             [&](const mutate::CaughtBy& c) { return c.test == id; });
    };

    // One part: the bug crashed in the first test, and the other two never ran.
    const mutate::BugResult alone = mutate::bug_result(kPartsBug, m, files, {first});
    CHECK(alone.state == "crashed");
    CHECK(alone.later_parts.empty());
    CHECK(alone.never_ran == std::vector<std::string>{expected[1], expected[2]});
    CHECK(caught(alone, expected[1]) == 0);

    // Both parts: the second credits the second test, every test ran, and the
    // bug keeps its first part's state.
    const mutate::BugResult both = mutate::bug_result(kPartsBug, m, files, {first, rest});
    CHECK(both.state == "crashed");
    CHECK(caught(both, expected[0]) == 1);
    CHECK(caught(both, expected[1]) == 1);
    CHECK(caught(both, expected[2]) == 0);
    CHECK(both.never_ran.empty());
    REQUIRE(both.later_parts.size() == 1);
    CHECK(both.later_parts[0].first == 2);
    CHECK(both.later_parts[0].first_test == expected[1]);
    CHECK(both.later_parts[0].state == "caught");

    // A later part that does not start where next_part_start puts it is no
    // run the rules give.
    mutate::PartRun misplaced = rest;
    misplaced.first = 3;
    const std::vector<mutate::PartRun> misplaced_run = {first, misplaced};
    CHECK_THROWS_AS(mutate::bug_result(kPartsBug, m, files, misplaced_run), mutate::ScoreError);
}

TEST_CASE("mutate score: a later part scored incomplete counts none of its tests as run") {
    const mutate::TestMap& m = parts_map();
    const mutate::TestFiles files = parts_files();
    const std::vector<std::string> expected = parts_expected();
    // Its exit code is not doctest's own, so the part is incomplete.
    const mutate::PartRun rest = part_of(
        2, start_record(1) + test_record(1, false) + start_record(2) + test_record(2, true), 7, false);
    const mutate::BugResult r = mutate::bug_result(kPartsBug, m, files, {crashed_in_first(), rest});
    REQUIRE(r.later_parts.size() == 1);
    CHECK(r.later_parts[0].state == "incomplete");
    CHECK(r.never_ran == std::vector<std::string>{expected[1], expected[2]});
}

TEST_CASE("mutate score: a part's clean time sums the clean times of its tests from its starting place on") {
    mutate::TestMap m = parts_map();
    const std::vector<std::string> expected = parts_expected();
    mutate::add_test_seconds(m, {{expected[0], 1.0}, {expected[1], 2.0}, {expected[2], 4.0}});
    const double map_seconds = 100.0;
    const mutate::TestFiles files = parts_files();
    const double whole = mutate::clean_seconds(files, m, map_seconds);
    CHECK(whole == *m.tests.at(expected[0]).seconds + *m.tests.at(expected[1]).seconds + *m.tests.at(expected[2]).seconds);
    CHECK(mutate::clean_seconds(files, m, map_seconds, 2) == *m.tests.at(expected[1]).seconds + *m.tests.at(expected[2]).seconds);
    CHECK(mutate::clean_seconds(files, m, map_seconds, 3) == *m.tests.at(expected[2]).seconds);
    // A run of every file from place 1 takes the mapping run's own time; from
    // a later place, the times of the tests left.
    CHECK(mutate::clean_seconds(std::nullopt, m, map_seconds) == map_seconds);
    CHECK(mutate::clean_seconds(std::nullopt, m, map_seconds, 3) == *m.tests.at(m.order.back()).seconds);
    CHECK(mutate::expected_from(expected, 2) == std::vector<std::string>{expected[1], expected[2]});
    CHECK(mutate::expected_from(expected, 4).empty());
}

TEST_CASE("mutate score: a stored bug json gives each part's files and the facts its process gave") {
    using ojson = nlohmann::ordered_json;
    ojson later = {{"first", 4}, {"exit_code", nullptr}, {"seconds", 2.5}, {"timed_out", true}};
    ojson stored = {{"number", 7}, {"exit_code", 3}, {"seconds", 1.5}, {"timed_out", false},
                    {"later_parts", ojson::array({later})}};
    const std::vector<mutate::PartFiles> parts = mutate::stored_part_files("bugs", 7, stored, "bugs/7.json");
    REQUIRE(parts.size() == 2);
    for (size_t k = 0; k < parts.size(); ++k) {
        const std::string stem = mutate::part_file_stem(7, k + 1);
        REQUIRE(parts[k].out_path.size() >= stem.size() + 4);
        CHECK(parts[k].out_path.substr(parts[k].out_path.size() - stem.size() - 4) == stem + ".out");
        CHECK(parts[k].log_path.substr(parts[k].log_path.size() - stem.size() - 4) == stem + ".log");
    }
    CHECK(parts[0].first == 1);
    CHECK(parts[0].exit_code == std::optional<int64_t>(3));
    CHECK(parts[0].seconds == 1.5);
    CHECK_FALSE(parts[0].timed_out);
    CHECK(parts[1].first == 4);
    CHECK_FALSE(parts[1].exit_code.has_value());
    CHECK(parts[1].seconds == 2.5);
    CHECK(parts[1].timed_out);
    // A later part with no starting place is a json this reader refuses.
    stored["later_parts"][0].erase("first");
    CHECK_THROWS_AS(mutate::stored_part_files("bugs", 7, stored, "bugs/7.json"), mutate::ScoreError);
}
