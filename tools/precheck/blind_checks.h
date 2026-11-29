// The hydra_precheck modes that check what a blind auditor wrote, and the
// mode that prints the facts format an auditor's brief copies. Each mode
// reads its own arguments, the ones after its flag, and calls the checks in
// blind_formats.h, the one owner of the formats and their rules.
//
//   --check-facts <copy> <facts>
//       checks a facts file against the facts format, every cite against the
//       copy whose root (the folder that holds code/) is <copy>;
//   --check-traces <copy> <kinds.md> <trace file> [<trace file> ...]
//   --check-traces --format
//       checks the stand-in traces against the kinds of kinds.md, or prints
//       the traces format;
//   --facts-format
//       prints the facts format.
//
// A check prints one line per problem and a closing line with the counts. It
// returns 0 when the file is clean and 1 when it holds a problem. A usage
// error (wrong arguments, a named file missing, a copy with no code folder)
// writes why to `err` and returns 2.
#pragma once

#include <ostream>
#include <string>
#include <vector>

namespace precheck {

// True when `flag` names one of the modes above.
bool is_blind_check_flag(const std::string& flag);

// Runs the mode `flag` on `args`, the arguments after it, writing its report
// to `out`. Throws std::runtime_error when a file cannot be read.
int run_blind_check(const std::string& flag, const std::vector<std::string>& args, std::ostream& out,
                    std::ostream& err);

}  // namespace precheck
