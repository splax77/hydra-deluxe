// The play tools of ch_host.exe (play_tools.cpp). The tools themselves
// register through play_tools.cpp's ToolFile; this header gives other tool
// files the one fact they need about the play state, and the tests the
// pieces of ch_run_chart that work on a schedule or a kit agent reply.

#pragma once

#include <cstdint>
#include <string>

#include "json.hpp"

namespace ch_host {

// Whether a play session (ch_play_chart or ch_run_chart) is running now.
bool play_running();

// The song folder of the chart the schedule was made from: the folder of its
// `chart`, the --chart file hydra_replay schedule read (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// schedule_chart_folder). Throws PlayRefused (play_message.h) when the
// schedule names no chart, or names it by a relative path.
std::string schedule_chart_folder(const nlohmann::json& schedule, const std::string& schedule_path);

// ---- ch_run_chart's traces on the kit agent (kit.ts's miss and hit trace contract) ----

// The miss trace's start message: `block` is miss_trace.json whole.
nlohmann::json miss_trace_start_message(const nlohmann::json& block, std::uint64_t engine_addr,
                                        std::uint64_t clock_addr);
// The hit trace's start message: `block` is hit_trace.json whole, and the
// note's class and fields come from `miss_block` (miss_trace.json).
nlohmann::json hit_trace_start_message(const nlohmann::json& block, const nlohmann::json& miss_block,
                                       std::uint64_t engine_addr, std::uint64_t clock_addr);

// What a trace's start reply says: whether its columns are the ones the CSV
// writers in trace_tools.h read, and where it hooked, or which columns it
// sent instead.
struct TraceStarted {
    bool hooked = false;
    std::string text;
};
TraceStarted miss_trace_started(const nlohmann::json& reply);
TraceStarted hit_trace_started(const nlohmann::json& reply);

// Write a trace's stop reply to its CSV at `path` and return the line saying
// what became of it. A reply that holds no stopped trace, or rows the CSV
// writers refuse, writes no file, so a missing log is never read as a run
// with nothing in it.
std::string miss_trace_end(const nlohmann::json& reply, const nlohmann::json& block, const std::string& path);
std::string hit_trace_end(const nlohmann::json& reply, const std::string& path);

}  // namespace ch_host
