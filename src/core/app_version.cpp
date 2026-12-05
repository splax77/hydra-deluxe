// The running app's version. CMakeLists.txt gives HYDRA_VERSION to this file
// as a source-file property rather than to all of hydra_core, so a release
// bump recompiles this file, not every file that links hydra_core. The
// single-owner rule "Which file reads the build's version text?"
// (tests/single_owner/rules/core.json) names the files that may read it.

#include "core/app_version.h"

#include <optional>
#include <stdexcept>

#ifndef HYDRA_VERSION
#error "HYDRA_VERSION must be defined by the build for this file (see CMakeLists.txt)"
#endif

namespace hydra::core {

AppVersion running_version() {
    const std::optional<AppVersion> v = parse_version(HYDRA_VERSION);
    if (!v) throw std::logic_error("HYDRA_VERSION is not a version: " HYDRA_VERSION);
    return *v;
}

}  // namespace hydra::core
