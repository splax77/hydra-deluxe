#pragma once
// The one check both ch_facts test files make before they read a real input:
// the file must be on this machine, and the case says so and fails when it is
// not, so a missing input is never a pass.

#include <string>

#include "core/winstr.h"
#include "doctest.h"

namespace ch_facts_tests {

inline void require_on_disk(const std::string& path) {
    INFO("not on this machine: " << path);
    REQUIRE(hydra::file_exists_utf8(path));
}

}  // namespace ch_facts_tests
