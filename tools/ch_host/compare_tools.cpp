// The ch_compare tool: a run's stats copy against Hydra's score file, judged
// by hydra_replay ch-compare (tools/replay_ch_compare.h), whose lines the tool
// prints as they came. The host compares nothing itself; it only checks that
// the run's settings come all together or not at all, before anything runs.
//
// Ported from GameTools.ch_compare in tools/ch_mcp/game_tools.py (removed; git show b205e16ed:tools/ch_mcp/game_tools.py).

#include <optional>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "game_files.h"
#include "json.hpp"
#include "tools.h"

namespace ch_host::compare {

using nlohmann::json;

namespace {

// The value of `name` in the tool's arguments, or null when it was not given.
json arg(const json& args, const char* name) {
    return args.is_object() && args.contains(name) ? args.at(name) : json();
}

// hydra_replay ch-compare's lines for the arguments, or why it was not run.
std::string compare(const json& args) {
    const json stats_path = arg(args, "stats_path");
    const json score_json = arg(args, "score_json");
    if (!stats_path.is_string() || !score_json.is_string())
        return "compare refused: give stats_path and score_json";

    // The run's settings: all four or none, as ch-compare reads them. A
    // missing one is refused here, by the names this tool takes.
    const json checksum = arg(args, "checksum");
    const json speed = arg(args, "playback_speed");
    const json no_fail = arg(args, "no_fail");
    const json modifiers = arg(args, "modifiers");
    std::vector<std::string> missing;
    if (checksum.is_null()) missing.push_back("checksum");
    if (speed.is_null()) missing.push_back("playback_speed");
    if (no_fail.is_null()) missing.push_back("no_fail");
    if (modifiers.is_null()) missing.push_back("modifiers");
    if (!missing.empty() && missing.size() < 4) {
        std::string names;
        for (const std::string& m : missing) names += (names.empty() ? "" : ", ") + m;
        return "refused: give all four of the run's settings, or none; missing: " + names;
    }

    std::vector<std::string> command = {"ch-compare", "--stats", stats_path.get<std::string>(), "--score",
                                        score_json.get<std::string>()};
    if (missing.empty()) {
        if (!checksum.is_string()) return "refused: checksum is the chart's checksum as text, not " + checksum.dump();
        if (!speed.is_number_integer())
            return "refused: playback_speed is a whole percent, not " + speed.dump();
        if (!no_fail.is_boolean()) return "refused: no_fail is true or false, not " + no_fail.dump();
        if (!modifiers.is_array()) return "refused: modifiers is a list of names, not " + modifiers.dump();
        command.insert(command.end(), {"--checksum", checksum.get<std::string>(), "--speed",
                                       std::to_string(speed.get<long long>()), "--no-fail",
                                       no_fail.get<bool>() ? "on" : "off"});
        for (const json& m : modifiers) {
            if (!m.is_string()) return "refused: each modifier is a name, not " + m.dump();
            command.push_back("--modifier");
            command.push_back(m.get<std::string>());
        }
    }

    const std::string replay = hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), game_files::kReplayExe);
    try {
        // A passing run exits 0 and a failed run 1 (tools/replay_ch_compare.h);
        // either way its lines are the answer, printed as they came. Any other
        // code, a refusal among them, is named with the lines.
        const game_files::ProgramRun run = game_files::run_program_exit(replay, command, "REPLAY_CAP_S");
        if (run.exit_code == 0 || run.exit_code == 1) return run.said;
        return "hydra_replay ch-compare exited " + std::to_string(run.exit_code) + ": " + run.said;
    } catch (const std::exception& e) {
        // It could not start, or its cap passed first.
        return e.what();
    }
}

json schema() {
    return {{"type", "object"},
            {"properties",
             {{"stats_path", {{"type", "string"}}},
              {"score_json", {{"type", "string"}}},
              {"checksum", {{"type", "string"}}},
              {"playback_speed", {{"type", "integer"}}},
              {"no_fail", {{"type", "boolean"}}},
              {"modifiers", {{"type", "array"}, {"items", {{"type", "string"}}}}}}},
            {"required", json::array({"stats_path", "score_json"})}};
}

const ch_host::ToolFile kFile("compare_tools", [](ch_host::Registry& r) {
    r.add_tool({"ch_compare",
                "Run hydra_replay ch-compare on a copy of the game's scorestats.json and a hydra_replay score JSON, "
                "and print its lines unchanged: the score line and the settings lines decide, every clue line is "
                "information. checksum, playback_speed, no_fail and modifiers are the run's settings, given all "
                "four or none; with none the settings line fails. The host compares nothing itself.",
                schema(), nullptr, [](const json& args) { return mcp::ToolResult::ok(compare(args)); }});
});

}  // namespace

}  // namespace ch_host::compare
