// The report over one recorder folder: who had the CPU, which threads waited
// for one, and whether the game's clock kept up with wall time. Read-only.
//
//     ch_machine report <folder> <game pid> [--worker <pid>] [--from <wall s>] [--to <wall s>]
//
// docs/superpowers/plans/2026-11-07-ch-run-timing.md, design point 2 ("The
// clock's excess" and "The reader") and the guard at the top of its T6
// section, says what each section means. recorder.h owns the three files and
// the reads_as words; this file only reads them.
//
// A sample's amounts cover the slice since the sample before it, so a window
// holds every sample stamped inside it and the slices those samples end. Times
// and amounts are read from the files' text as whole billionths (of a second,
// or of a millisecond for CPU time), so sums add exactly.

#ifndef CH_MACHINE_REPORT_H
#define CH_MACHINE_REPORT_H

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "run_limits.h"

namespace ch_machine {

// The report cannot go on. The message says why, for the reader.
class Refused : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A decimal text as a whole number of 10^-`places` units, rounded half up
// past the last place. Throws std::invalid_argument on text that is no number.
int64_t parse_scaled(const std::string& text, int places);

struct ReportOptions {
    std::string folder;
    uint32_t pid = 0;
    std::optional<uint32_t> worker;
    std::optional<int64_t> from_ns, to_ns;  // wall times, in billionths of a second
    std::string documents_dir;               // the game's settings.ini folder
};

// The report, line by line. Throws Refused when it cannot go on.
std::vector<std::string> report_lines(const RunLimits& limits, const ReportOptions& options);

// The game's own folder under the user's Documents, where settings.ini sits.
std::string game_documents_dir();

// The `report` command: parses `args` (the words after `report`), prints the
// report or its refusal and returns the exit code.
int report_command(const std::vector<std::string>& args);

}  // namespace ch_machine

#endif  // CH_MACHINE_REPORT_H
