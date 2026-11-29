// hydra_replay video-check (tools/replay_video.h): the engine's figures come
// from their owners, every row with no owner prints "not available" naming
// itself, a readings file with a failed stage and no frames is accepted, and a
// readings file that is not there ends the run naming its path.
//
// No test here opens a video. Each readings file is written by the test as
// input for the real code, in the shape hydra_fcvideo read writes.

#include "doctest.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/config.h"
#include "app/rules_file.h"   // load_tool_rules
#include "audio_chart_fixtures.h"  // write_text_file
#include "core/model.h"       // kNormalSpeedPercent, kMaxSpeedPercent
#include "core/replay.h"      // replay_path
#include "corpus_util.h"
#include "parse/song.h"       // load_songpath
#include "replay_video.h"
#include "search/graph.h"     // fill_rule_for
#include "temp_util.h"

using namespace hydra;
using ojson = nlohmann::ordered_json;

namespace {

// Runs video-check on `readings` (written to a scratch file) and `chart`, and
// hands back its exit code and what it emitted.
struct CheckRun {
    int code = -1;
    std::optional<ojson> out;
};

CheckRun run_check(const ojson& readings, const std::string& chart, const std::string& tag) {
    const testtemp::ScopedFile file("video_check_" + tag, ".json");
    audiochart::write_text_file(file.path, readings.dump());
    CheckRun run;
    const EmitOrderedJson emit = [&](const ojson& j, const std::string&, bool) { run.out = j; };
    run.code = run_video_check({"hydra_replay", "video-check", "--readings", file.path, "--chart", chart}, emit);
    return run;
}

// A readings file that declares a playback speed and states nothing read.
ojson declaring_speed(double speed) {
    ojson r;
    r["alignment"]["declared_speed"] = speed;
    return r;
}

// The first corpus chart with paths at the app's defaults.
const corpus::ChartWithPaths& chart_with_paths() {
    static const corpus::ChartWithPaths c = corpus::first_chart_with_paths(app::Settings{}.to_analysis_settings());
    return c;
}

}  // namespace

TEST_CASE("video-check: the best score and the no-Star-Power score are what their owners give for the chart") {
    const std::string& chart = chart_with_paths().chart;
    const CheckRun run = run_check(declaring_speed(1.0), chart, "scores");
    REQUIRE(run.code == 0);
    REQUIRE(run.out);
    const ojson& engine = run.out->at("engine");
    INFO(chart);

    // The owners, called as video-check calls them: the app's defaults, the
    // rules file a run reads, the normal fill rule.
    app::Settings s;
    REQUIRE(app::load_tool_rules(std::nullopt, s.rules) == 0);
    const app::AnalysisResult analysis = app::analyze_chart_file(chart, s.to_analysis_settings());
    const std::optional<int64_t> best = analysis.record.optimal_score();
    REQUIRE(best);
    const Song song = load_songpath(chart, s.reading(), s.rules, fill_rule_for(s.legacy_fills));
    const int64_t no_sp = replay_path(song, {}, s.rules).final.total();

    CHECK(engine.at("best_path_score").get<int64_t>() == *best);
    CHECK(engine.at("no_star_power_score").get<int64_t>() == no_sp);
    // A declared full speed is timed at the speed a chart plays at as written.
    CHECK(engine.at("speed_percent").get<int>() == kNormalSpeedPercent);
}

TEST_CASE("video-check: every row with no owner gets a not-available line naming the row") {
    const CheckRun run = run_check(ojson::object(), chart_with_paths().chart, "rows");
    REQUIRE(run.code == 0);
    REQUIRE(run.out);
    const ojson& lines = run.out->at("not_available");
    REQUIRE(lines.is_array());
    CHECK(lines.size() == kVideoCheckUnansweredRows.size());
    for (const UnansweredRow& r : kVideoCheckUnansweredRows) {
        INFO(r.id);
        bool found = false;
        for (const ojson& line : lines) {
            if (line.at("row").get<std::string>() != r.id) continue;
            found = true;
            const std::string answer = line.at("answer").get<std::string>();
            CHECK(answer.find("not available") != std::string::npos);
            CHECK(answer.find(std::string("row ") + r.id + " ") != std::string::npos);
        }
        CHECK(found);
    }
}

TEST_CASE("video-check: a readings file with a failed stage and no frames is accepted and copied") {
    ojson stage;
    stage["stage"] = "boxes";
    stage["status"] = "failed";
    stage["reason"] = "no score box found";
    stage["fix"] = "--roi score=x,y,w,h";
    ojson readings;
    readings["stages"] = ojson::array({stage});
    readings["frames"] = ojson::array();

    const CheckRun run = run_check(readings, chart_with_paths().chart, "failed_stage");
    CHECK(run.code == 0);
    REQUIRE(run.out);
    CHECK(run.out->at("stages") == readings["stages"]);
    // The stages come first, so the report shows them first.
    CHECK(run.out->begin().key() == "stages");

    const ojson& frames = run.out->at("read").at("frames");
    CHECK(frames.at("frames").get<int>() == 0);
    CHECK(frames.at("score_read").get<int>() == 0);
    CHECK(frames.at("disc_number_read").get<int>() == 0);

    // What the file does not hold is reported as absent, never filled in.
    const ojson& read_part = run.out->at("read");
    for (const char* part : {"alignment", "end_screen", "boxes"}) {
        INFO(part);
        CHECK(read_part.at(part).is_string());
    }
    CHECK(run.out->at("engine").at("status") == "not available");
}

TEST_CASE("video-check: a declared speed the Song speed setting cannot hold gives no engine figures") {
    const std::string& chart = chart_with_paths().chart;
    // Twice the setting's top, and a fraction that is no whole percent.
    for (const double speed : {2.0 * kMaxSpeedPercent / kNormalSpeedPercent, 1.0 / 3.0}) {
        INFO(speed);
        const CheckRun run = run_check(declaring_speed(speed), chart, "bad_speed");
        REQUIRE(run.code == 0);
        REQUIRE(run.out);
        const ojson& engine = run.out->at("engine");
        CHECK(engine.at("status") == "not available");
        CHECK_FALSE(engine.contains("best_path_score"));
        CHECK_FALSE(engine.contains("no_star_power_score"));
    }
}

TEST_CASE("video-check: a readings file that does not exist ends the run naming its path") {
    const testtemp::ScopedFile missing("video_check_missing", ".json");
    int emitted = 0;
    const EmitOrderedJson emit = [&](const ojson&, const std::string&, bool) { ++emitted; };
    bool threw = false;
    try {
        run_video_check({"hydra_replay", "video-check", "--readings", missing.path, "--chart",
                         chart_with_paths().chart},
                        emit);
    } catch (const std::runtime_error& e) {
        threw = true;
        CHECK(std::string(e.what()).find(missing.path) != std::string::npos);
    }
    CHECK(threw);
    CHECK(emitted == 0);
}

TEST_CASE("video-check command: a bad argument exits 2 before any file is read") {
    int emitted = 0;
    const EmitOrderedJson emit = [&](const ojson&, const std::string&, bool) { ++emitted; };
    CHECK(run_video_check({"hydra_replay", "video-check"}, emit) == 2);
    CHECK(run_video_check({"hydra_replay", "video-check", "--chart", "x.chart"}, emit) == 2);
    CHECK(run_video_check({"hydra_replay", "video-check", "--readings", "r.json"}, emit) == 2);
    CHECK(run_video_check({"hydra_replay", "video-check", "--readings"}, emit) == 2);
    CHECK(run_video_check({"hydra_replay", "video-check", "--readings", "r.json", "--chart", "x.chart", "--bogus"},
                          emit) == 2);
    CHECK(emitted == 0);
}
