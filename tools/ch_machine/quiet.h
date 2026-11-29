// The quiet-machine check ch_start runs before every launch: is a compiler
// running, is the CPU busy, was a build folder written to just now. It answers
// with the facts as text lines and one verdict, and it changes nothing on the
// machine. Its numbers and names come from run_limits.json.
//
// ch_start is the one caller. ch_run_chart must not call it: a sample there
// would wait before the first press, and the running game would read as load.
// A check that could not look (a reader failed, the scan hit its cap) never
// says quiet. The design is point 1 of
// docs/superpowers/plans/2026-11-07-ch-run-timing.md.

#ifndef CH_MACHINE_QUIET_H
#define CH_MACHINE_QUIET_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "run_limits.h"

namespace ch_machine {

// One running process; `command_line` is empty when Windows hides it.
struct Proc {
    std::string name;
    uint32_t pid = 0;
    std::optional<std::string> command_line;
};

struct QuietReport {
    bool quiet = false;
    std::vector<std::string> lines;
};

// Is this process name one of quiet_compiler_names, with or without .exe.
bool is_compiler(const RunLimits& limits, const std::string& process_name);

// Is this an idle-capable MSBuild helper. A hidden command line is not,
// because a check that could not look never says quiet.
bool is_msbuild_helper(const Proc& process);

// Every running process with its command line.
std::vector<Proc> list_processes();

// Reads the machine once and says whether a launch may go ahead. `home` is
// the user's home folder, under which the checkout's build folders are found.
// The CPU sample comes before the folder scan, so the scan's own work is not
// counted as load.
QuietReport quiet_report(const RunLimits& limits, const std::string& home);

// The user's home folder.
std::string home_folder();

// The refusal ch_start replies with.
std::string refusal_text(const QuietReport& report);

}  // namespace ch_machine

#endif  // CH_MACHINE_QUIET_H
