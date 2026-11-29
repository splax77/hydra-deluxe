// The machine recorder: a process of its own beside the game that writes what
// the whole machine was doing, so a stall in the worker has a witness outside
// the worker. It reads the process table the way Task Manager does and the
// game's song clock from the game's memory. It needs no administrator rights,
// starts no trace, changes nothing on the machine and writes only under its
// folder. report.h reads the three files back.
//
// It stops on the first of four ends (the kStop names below), and each end
// leaves its name on the last row of samples.csv. The design is point 2 of
// docs/superpowers/plans/2026-11-07-ch-run-timing.md.

#ifndef CH_MACHINE_RECORDER_H
#define CH_MACHINE_RECORDER_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ch_machine {

// The three files, and the columns report.cpp and recorder_link.cpp read.
inline constexpr const char* kSamplesFile = "samples.csv";
inline constexpr const char* kProcessesFile = "processes.csv";
inline constexpr const char* kThreadsFile = "threads.csv";
inline constexpr const char* kWallColumn = "wall_s";
inline constexpr std::array<const char*, 13> kSamplesColumns = {
    "sample", "wall_s", "sample_ms", "processes", "threads", "ready_threads", "clock_s",
    "clock_wall_before_s", "clock_wall_after_s", "recorder_pid", "period_ms", "stop_reason",
    "process_time_s"};
inline constexpr std::array<const char*, 8> kProcessesColumns = {
    "sample", "pid", "parent_pid", "name", "cpu_ms", "read_bytes", "write_bytes", "hard_faults"};
inline constexpr std::array<const char*, 8> kThreadsColumns = {
    "sample", "pid", "tid", "state", "wait_reason", "reads_as", "switches", "cpu_ms"};

inline constexpr const char* kStopStdin = "stdin closed";
inline constexpr const char* kStopParent = "parent gone";
inline constexpr const char* kStopCap = "cap";
inline constexpr const char* kStopSeconds = "seconds";

// The words a thread state number reads as; reads_as owns the mapping.
inline constexpr const char* kRunning = "running";
inline constexpr const char* kReady = "ready";
inline constexpr const char* kWaiting = "waiting";
inline constexpr const char* kOther = "other";
const char* reads_as(uint32_t state);

// What the recorder's command line asked for.
struct RecorderOptions {
    std::string out;
    uint32_t parent = 0;
    double rate_per_s = 0;
    double cap_s = 0;       // 0: no cap
    double seconds = 0;     // 0: not a run by hand
    int64_t target = -1;    // -1: wait for the stdin `pid` line
    uint64_t clock_offset = 0;
    bool has_clock_offset = false;
};

// Runs the recorder, printing its start and stop lines, and returns its exit
// code. Throws std::runtime_error when it cannot start (the parent cannot be
// opened, the folder already holds a recording).
int run_recorder(const RecorderOptions& options);

// The `record` command: parses `args` (the words after `record`), reads the
// rate and the cap margin from run_limits.json and runs the recorder.
int record_command(const std::vector<std::string>& args);

}  // namespace ch_machine

#endif  // CH_MACHINE_RECORDER_H
