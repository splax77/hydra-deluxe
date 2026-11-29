// hydra_replay video-check: what hydra_fcvideo read off a video, set beside
// what the engine says about the chart, for hydra_fcvideo report to print.
//
// It compares nothing. The engine's figures come from their owners called as
// they are: the best path's score from the analysis record (result_json,
// replay_json.h) and the score with no Star Power from the replay with no
// windows, the way `score` with no --acts prices it. The readings are copied
// as the readings file gives them. Each game question the report would need
// a rule for, and no owner answers yet, gets one "not available" line naming
// its row (kVideoCheckUnansweredRows).
//
// The readings file is hydra_fcvideo read's output (tools/fcvideo/main.cpp,
// run_read). A part of it that is not there is reported as not present,
// never filled in.

#ifndef HYDRA_TOOLS_REPLAY_VIDEO_H
#define HYDRA_TOOLS_REPLAY_VIDEO_H

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/config.h"

namespace hydra {

// One game question video-check would answer, which has no owner yet. `id` is
// its row in the owner map of docs/plans/2026-11-28-fcvideo-working.md;
// `question` is that row's question.
struct UnansweredRow {
    const char* id;
    const char* question;
};

// The rows video-check prints "not available" for, in the order it prints
// them. A row leaves this list only when its answer is built.
inline constexpr std::array<UnansweredRow, 8> kVideoCheckUnansweredRows{{
    {"M1", "Which chords did the player activate Star Power on, judged from what the disc showed?"},
    {"M2", "Where did each Star Power window end in the played run, judged from the score?"},
    {"M3", "Which chord lost points, how many, and is the loss frontend, backend, dynamics or declared?"},
    {"M4", "Is the run a full combo?"},
    {"M5", "Do the squeeze points on the game's end screen agree with Hydra's losses?"},
    {"M6", "Does the score read off the screen follow the score the engine says the chords total at that time?"},
    {"M7", "Does the multiplier disc ramp where the engine says it should?"},
    {"V-O18", "Is the played path one of the paths Hydra found for the chart?"},
}};

// The line printed for a row with no owner: "not available: row M1 has no
// owner yet".
std::string not_available_line(const UnansweredRow& row);

// The readings file at `path`, parsed. Throws std::runtime_error naming the
// path when it cannot be opened, is not JSON, or is not a JSON object.
nlohmann::ordered_json read_readings_file(const std::string& path);

// video-check's JSON for `readings` and the chart at `chart`, priced under
// `settings` (the app's defaults with the run's fill rule and rules file).
// The playback speed is the one the readings file declares; the engine part
// says why it is not available when that speed is missing or is not a speed
// the app's Song speed setting can hold. Throws what analyze_chart_file and
// load_songpath throw.
nlohmann::ordered_json video_check_json(const nlohmann::ordered_json& readings, const std::string& readings_path,
                                        const std::string& chart, const app::Settings& settings);

// How video-check writes its JSON: to `out`, or to stdout when it is empty,
// indented when `pretty`. Ordered, because the report prints the keys in the
// order they are written.
using EmitOrderedJson = std::function<void(const nlohmann::ordered_json&, const std::string& out, bool pretty)>;

// The writer hydra_replay passes to run_video_check. Throws std::runtime_error
// naming `out` when it cannot write it.
void write_ordered_json(const nlohmann::ordered_json& j, const std::string& out, bool pretty);

// The `video-check` command: reads its own flags from `args` (args[1] is
// "video-check") and writes its JSON through `emit`. Returns 0 when it ran
// and 2 for a bad argument. Throws when the readings file cannot be read,
// and what video_check_json throws.
int run_video_check(const std::vector<std::string>& args, const EmitOrderedJson& emit);

// The usage lines for `video-check`.
const char* video_check_usage();

}  // namespace hydra

#endif  // HYDRA_TOOLS_REPLAY_VIDEO_H
