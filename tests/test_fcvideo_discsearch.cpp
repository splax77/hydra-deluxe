// The disc search's change list (tools/fcvideo/discsearch.h), read from a
// score file hydra_replay writes itself, checked against the engine's replay
// rows worked out in this process on the same chart at the same settings
// (rows M9 and M10 of docs/plans/2026-11-28-fcvideo-working.md). Finding the
// box in real frames needs a video, so no test here does it.
#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "json.hpp"

#include "../tools/fcvideo/discsearch.h"
#include "app/config.h"
#include "core/replay.h"  // replay_path
#include "core/winstr.h"
#include "corpus_util.h"
#include "hydra_mcp/win_process.h"
#include "parse/song.h"
#include "replay_json.h"  // windows_from_json
#include "search/graph.h"  // fill_rule_for
#include "temp_util.h"
#include "wait_util.h"

#ifndef HYDRA_REPLAY_EXE
#error "HYDRA_REPLAY_EXE must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;

namespace {

// hydra_replay copied, with the DLLs built beside it, into a scratch folder of
// its own, so it reads no hydra_rules.ini but the defaults the test uses.
struct ReplayBox {
    fs::path dir, exe;
    ReplayBox() {
        dir = hydra::os_path(testtemp::temp_dir("fcvideo_discsearch"));
        fs::remove_all(dir);
        fs::create_directories(dir);
        const fs::path built = fs::u8path(HYDRA_REPLAY_EXE).make_preferred();
        exe = dir / built.filename();
        fs::copy_file(built, exe);
        for (const fs::directory_entry& e : fs::directory_iterator(built.parent_path()))
            if (e.path().extension() == ".dll") fs::copy_file(e.path(), dir / e.path().filename());
    }
    ~ReplayBox() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    // Runs hydra_replay with `args`; the run must end with exit 0.
    void run(const std::vector<std::string>& args) const {
        std::vector<std::wstring> argv{exe.wstring()};
        std::string shown = "hydra_replay";
        for (const std::string& a : args) {
            argv.push_back(hydra::utf8_to_wide(a));
            shown += " " + a;
        }
        const hydra_mcp::Captured r =
            hydra_mcp::run_capture(argv, static_cast<DWORD>(testwait::kWaitCap.count()));
        INFO(shown << "\nstdout: " << r.out << "\nstderr: " << r.err);
        REQUIRE_MESSAGE(r.started, r.start_error);
        REQUIRE_FALSE(r.timed_out);
        REQUIRE(r.exit_code == 0);
    }
    std::string file(const char* name) const { return (dir / name).u8string(); }
};

// The engine's answer to row M9 and M10, from the replay rows: the time of
// every chord whose shown multiplier differs from the chord before, up to the
// first chord Star Power pays.
std::vector<double> engine_change_times(const hydra::ReplayResult& r) {
    std::vector<double> out;
    for (size_t i = 1; i < r.chords.size(); ++i) {
        if (r.chords[i].in_sp) break;
        if (r.chords[i].multiplier_shown != r.chords[i - 1].multiplier_shown) out.push_back(r.chords[i].ms);
    }
    return out;
}

const hydra::ReplayChord* first_paid(const hydra::ReplayResult& r) {
    for (const hydra::ReplayChord& c : r.chords)
        if (c.in_sp) return &c;
    return nullptr;
}

}  // namespace

TEST_CASE("fcvideo discsearch: the changes are the engine's, and stop at the first chord Star Power pays") {
    const hydra::app::Settings s{};
    const std::string chart = corpus::first_chart_with_paths(s.to_analysis_settings()).chart;
    INFO("chart: " << chart);
    const ReplayBox box;
    const std::string dump = box.file("dump.json"), score = box.file("score.json");
    box.run({"dump", "--chart", chart, "--out", dump});
    box.run({"score", "--chart", chart, "--path", dump, "--index", "0", "--out", score});

    const nlohmann::json dump_doc = fcvideo::read_json_file(dump);
    const hydra::Song song = hydra::load_songpath(chart, s.reading(), s.rules, hydra::fill_rule_for(s.legacy_fills));
    const hydra::ReplayResult r = hydra::replay_path(song, hydra::windows_from_json(dump_doc["paths"][0]), s.rules);
    const hydra::ReplayChord* paid = first_paid(r);
    // The input must hold what the case is about: a paid chord, with changes
    // before it and the chords after it left out.
    REQUIRE(paid != nullptr);
    const std::vector<double> expected = engine_change_times(r);
    REQUIRE(!expected.empty());

    const fcvideo::DiscChanges got = fcvideo::disc_changes(fcvideo::load_disc_chords(score));
    CHECK(got.times() == expected);
    REQUIRE(got.sp_ms.has_value());
    CHECK(*got.sp_ms == paid->ms);
    CHECK(got.end_ms == paid->ms);
    for (const fcvideo::DiscMark& m : got.changes) CHECK(m.ms < paid->ms);
    REQUIRE(got.start.has_value());
    CHECK(got.start->ms == r.chords.front().ms);
}

TEST_CASE("fcvideo discsearch: a score file with no paid chord keeps every change and says so") {
    const hydra::app::Settings s{};
    const std::string chart = corpus::first_chart_with_paths(s.to_analysis_settings()).chart;
    INFO("chart: " << chart);
    const ReplayBox box;
    const std::string score = box.file("score.json");
    // No --path and no --acts: the run with no Star Power.
    box.run({"score", "--chart", chart, "--out", score});

    const hydra::Song song = hydra::load_songpath(chart, s.reading(), s.rules, hydra::fill_rule_for(s.legacy_fills));
    const hydra::ReplayResult r = hydra::replay_path(song, {}, s.rules);
    REQUIRE(first_paid(r) == nullptr);
    const std::vector<double> expected = engine_change_times(r);
    REQUIRE(!expected.empty());

    fcvideo::DiscChanges got;
    REQUIRE_NOTHROW(got = fcvideo::disc_changes(fcvideo::load_disc_chords(score)));
    CHECK(got.times() == expected);
    CHECK_FALSE(got.sp_ms.has_value());
    CHECK(got.end_ms == r.chords.back().ms);
    CHECK_FALSE(got.note.empty());
}

TEST_CASE("fcvideo discsearch: a score file with no change gives no change, and the search names --roi disc=") {
    const hydra::app::Settings s{};
    const std::string chart = corpus::first_chart_with_paths(s.to_analysis_settings()).chart;
    INFO("chart: " << chart);
    const ReplayBox box;
    const std::string score = box.file("score.json");
    box.run({"score", "--chart", chart, "--out", score});

    // The real file's chords up to the first one whose shown multiplier
    // differs from the chord before: a stretch the engine says holds no change.
    nlohmann::json doc = fcvideo::read_json_file(score);
    const nlohmann::json& all = doc["chords"];
    nlohmann::json kept = nlohmann::json::array();
    for (size_t i = 0; i < all.size(); ++i) {
        if (i > 0 && all[i]["multiplier_shown"] != all[i - 1]["multiplier_shown"]) break;
        kept.push_back(all[i]);
    }
    REQUIRE(kept.size() < all.size());
    doc["chords"] = kept;
    const std::string prefix = box.file("prefix.json");
    {
        std::ofstream out(hydra::os_path(prefix), std::ios::binary);
        out << doc.dump();
    }

    fcvideo::DiscChanges got;
    REQUIRE_NOTHROW(got = fcvideo::disc_changes(fcvideo::load_disc_chords(prefix)));
    CHECK(got.changes.empty());

    const std::vector<fcvideo::DiscWindow> windows =
        fcvideo::disc_windows(got, std::numeric_limits<double>::infinity(), fcvideo::QuietOptions{});
    fcvideo::DiscSearch found;
    REQUIRE_NOTHROW(found = fcvideo::find_disc_box(windows, {}, {}));
    CHECK_FALSE(found.box.has_value());
    CHECK(found.reason.find("--roi disc=") != std::string::npos);
}
