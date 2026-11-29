// The two valueless options hydra_replay's chart commands share, read in one
// place so every command that takes them reads them the same way.

#ifndef HYDRA_TOOLS_REPLAY_ARGS_H
#define HYDRA_TOOLS_REPLAY_ARGS_H

#include <string>

#include "app/config.h"  // kLegacyFillsFlag

namespace hydra {

// Sets `pretty` for --pretty and `legacy_fills` for app::kLegacyFillsFlag.
// True when `arg` was one of the two, so the caller reads the next argument.
inline bool take_shared_switch(const std::string& arg, bool& pretty, bool& legacy_fills) {
    if (arg == "--pretty") {
        pretty = true;
        return true;
    }
    if (arg == app::kLegacyFillsFlag) {
        legacy_fills = true;
        return true;
    }
    return false;
}

}  // namespace hydra

#endif
