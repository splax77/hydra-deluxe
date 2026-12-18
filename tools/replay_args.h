// The two valueless options hydra_replay's chart commands share, read in one
// place so every command that takes them reads them the same way.

#ifndef HYDRA_TOOLS_REPLAY_ARGS_H
#define HYDRA_TOOLS_REPLAY_ARGS_H

#include <string>

#include "app/config.h"       // kLegacyFillsFlag
#include "core/fill_rule.h"  // FillDeadlineRule

namespace hydra {

// Sets `pretty` for --pretty, and `fill_rule` to Clone Hero 1.0's for
// app::kLegacyFillsFlag. True when `arg` was one of the two, so the caller
// reads the next argument.
inline bool take_shared_switch(const std::string& arg, bool& pretty, FillDeadlineRule& fill_rule) {
    if (arg == "--pretty") {
        pretty = true;
        return true;
    }
    if (arg == app::kLegacyFillsFlag) {
        fill_rule = FillDeadlineRule::Ch10;
        return true;
    }
    return false;
}

}  // namespace hydra

#endif
