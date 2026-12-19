// The mutation gate (tools/mutate/gate.h) and the precheck's --added-lines
// text it reads (AddedLines::listing_text, tools/precheck/range.h), on real
// inputs: the kept run of tests\test_replay.cpp under testdata/mutate_runs,
// and the range that run was gated on, this repo's fe2d40e35...f55d80fde (the
// RTA-e1 branch, merged by 2b84d5a5c).
#include "doctest.h"

#include <filesystem>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "mutate/gate.h"
#include "mutate/report.h"
#include "precheck/range.h"
#include "source_tree.h"

namespace {

namespace fs = std::filesystem;

// The run folder and the range it was gated on.
fs::path gate_run_folder() { return sourcetree::root() / "testdata" / "mutate_runs" / "20261126-162444"; }
const char* const kGateBase = "fe2d40e352a0ed1b01dab377a77af701ea483e4d";
const char* const kGateTip = "f55d80fdec5b633828aef35c71e3cf2e09ed06ff";

std::optional<std::string> gate_read(const std::string& utf8_path) {
    if (!hydra::file_exists_utf8(utf8_path)) return std::nullopt;
    return hydra::read_file_text(utf8_path);
}

const mutate::Report& gate_report() {
    static const mutate::ReadRunFile read = gate_read;
    static const mutate::Report r = mutate::build_report(
        gate_run_folder().u8string(), (gate_run_folder() / "mutants.json").u8string(), read);
    return r;
}

const precheck::AddedLines& gate_range_added() {
    static const precheck::Repo repo(sourcetree::root().u8string());
    static const precheck::AddedLines a = precheck::AddedLines::from_diff(repo, kGateBase, kGateTip);
    return a;
}

// The kept run folder's gate.txt, which the Python gate wrote on the same run
// and range: each "passed:" or "refused:" line's verdict and test line.
std::vector<std::string> kept_verdicts() {
    std::vector<std::string> out;
    const std::string text = hydra::read_file_text((gate_run_folder() / "gate.txt").u8string());
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = hydra::trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (!hydra::starts_with(line, "passed: ") && !hydra::starts_with(line, "refused: ")) continue;
        const size_t space = line.find(' ', line.find(".cpp:"));
        out.push_back(mutate::gate_path(line.substr(0, space)));
    }
    return out;
}

}  // namespace

TEST_CASE("mutate gate: the precheck's added-lines text reads back as the lines AddedLines holds") {
    const precheck::AddedLines& a = gate_range_added();
    const mutate::AddedByFile parsed = mutate::parse_added_lines(a.listing_text());
    std::vector<std::string> files;
    for (const auto& kv : parsed) files.push_back(kv.first);
    CHECK(files == a.files());
    for (const auto& [file, lines] : parsed) {
        const std::vector<int> listed(lines.begin(), lines.end());
        CHECK(listed == a.lines(file, 1 << 30));
    }
    // The range's one hunk in the test file: 161 lines from line 492.
    std::set<int> replay;
    for (int l = 492; l < 492 + 161; ++l) replay.insert(l);
    CHECK(parsed.at("tests/test_replay.cpp") == replay);
}

TEST_CASE("mutate gate: a whole-tree AddedLines has no list to print") {
    CHECK_THROWS_AS((void)precheck::AddedLines::whole({"tests/test_replay.cpp"}).listing_text(), std::logic_error);
}

TEST_CASE("mutate gate: the kept run and its range give the verdicts the kept gate.txt holds") {
    const mutate::Report& r = gate_report();
    const mutate::GateResult g =
        mutate::judge(r, mutate::parse_added_lines(gate_range_added().listing_text()), {"tests\\test_replay.cpp"});
    CHECK(g.refused.empty());
    CHECK(g.not_judged == 0);
    CHECK(g.passed == 5);
    CHECK(g.file_lines.empty());
    std::vector<std::string> verdicts;
    for (const std::string& l : g.test_lines) verdicts.push_back(l.substr(0, l.find(' ', l.find(".cpp:"))));
    CHECK(verdicts == kept_verdicts());
    CHECK(mutate::gate_text(g).find("gate: 0 refused, 5 passed, 0 not judged.\n") != std::string::npos);
    CHECK(mutate::gate_file_text(g, r).empty());
}

TEST_CASE("mutate gate: each judged test's counts are the report's own") {
    const mutate::Report& r = gate_report();
    const mutate::GateResult g =
        mutate::judge(r, mutate::parse_added_lines(gate_range_added().listing_text()), {"tests/test_replay.cpp"});
    size_t checked = 0;
    for (const auto& [id, t] : r.map.tests) {
        const std::string head = "passed: tests/test_replay.cpp:" + std::to_string(t.line) + " ";
        for (const std::string& l : g.test_lines)
            if (hydra::starts_with(l, head)) {
                const mutate::ReportTest& rt = r.tests.at(id);
                CHECK(l.substr(l.rfind(": ")) == ": planted bugs caught " + std::to_string(rt.caught.size()) +
                                                     ", reached " + std::to_string(rt.reaches.size()));
                ++checked;
            }
    }
    CHECK(checked == 5);
}

TEST_CASE("mutate gate: a file with no added line inside a test is unchanged; one the run holds no test of is not judged") {
    mutate::AddedByFile added = mutate::parse_added_lines(gate_range_added().listing_text());
    added.erase("tests/test_replay.cpp");
    const mutate::GateResult g = mutate::judge(gate_report(), added, {"tests/test_replay.cpp", "src/core/model.cpp"});
    CHECK(g.test_lines.empty());
    CHECK(g.file_lines == std::vector<std::string>{
                             "unchanged: tests/test_replay.cpp: the range added no line inside any of its tests",
                             "not judged: src/core/model.cpp: the run holds no test from the file"});
    CHECK(g.not_judged == 1);
    CHECK(g.passed == 0);
}

TEST_CASE("mutate gate: a bug no part of whose run started a test is not counted for it") {
    const mutate::AddedByFile added = mutate::parse_added_lines(gate_range_added().listing_text());
    // The kept run, with the first judged test's catches taken away and every
    // bug it reaches stored as a survivor, so the gate's verdict rests on the
    // bugs it counts.
    mutate::Report r = gate_report();
    const mutate::GateResult before = mutate::judge(r, added, {"tests/test_replay.cpp"});
    REQUIRE_FALSE(before.test_lines.empty());
    std::string id;
    for (const auto& [tid, t] : r.map.tests)
        if (before.test_lines.front().find(":" + std::to_string(t.line) + " ") != std::string::npos &&
            mutate::gate_path(t.file) == "tests/test_replay.cpp")
            id = tid;
    REQUIRE_FALSE(id.empty());
    mutate::ReportTest& t = r.tests.at(id);
    t.caught.clear();
    // The bugs it reaches that have a run in the folder.
    std::vector<int> run;
    for (const int n : t.reaches) {
        const auto it = r.bugs.find(n);
        if (it == r.bugs.end()) continue;
        it->second.state = "survived";
        it->second.never_ran.clear();
        run.push_back(n);
    }
    REQUIRE_FALSE(run.empty());

    // Every bug it reaches ran it: the test caught none of them and is refused.
    const mutate::GateResult ran = mutate::judge(r, added, {"tests/test_replay.cpp"});
    REQUIRE(ran.refused.size() == 1);
    CHECK(ran.refused.front().bugs == run);

    // No part of any of their runs started it: none is counted, so it is not
    // judged, and its line says why.
    for (const int n : run) r.bugs.at(n).never_ran = {id};
    const mutate::GateResult unrun = mutate::judge(r, added, {"tests/test_replay.cpp"});
    CHECK(unrun.refused.empty());
    CHECK(unrun.not_judged == 1);
    CHECK(unrun.test_lines.front().find(std::to_string(run.size()) +
                                        " more left out, because no counted part of their run started it") !=
          std::string::npos);

    // One bug ran it: only that one is counted.
    r.bugs.at(run.front()).never_ran.clear();
    const mutate::GateResult one = mutate::judge(r, added, {"tests/test_replay.cpp"});
    REQUIRE(one.refused.size() == 1);
    CHECK(one.refused.front().bugs == std::vector<int>{run.front()});
}

TEST_CASE("mutate gate: spoiled added-lines text and a file named twice are refused") {
    const std::string text = gate_range_added().listing_text();
    CHECK_THROWS_AS((void)mutate::parse_added_lines(hydra::replace_all(text, "\t", " ")), mutate::GateError);
    CHECK_THROWS_AS((void)mutate::parse_added_lines(hydra::replace_all(text, ",", ",x")), mutate::GateError);
    CHECK_THROWS_AS((void)mutate::parse_added_lines(text + text), mutate::GateError);
    CHECK_THROWS_AS((void)mutate::judge(gate_report(), mutate::parse_added_lines(text),
                                        {"tests/test_replay.cpp", "tests\\test_replay.cpp"}),
                    mutate::GateError);
}
