// The one .sng fixture writer the tests share, like srb_util.h for .srb.
//
// Tests fabricate a .sng through Hydra's own writer, hydra::sng_write in
// parse/sng.h, so the layout is written in one place. Audit finding 117:
// every test that builds a .sng builds it through here.

#ifndef HYDRA_TESTS_SNG_UTIL_H
#define HYDRA_TESTS_SNG_UTIL_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "parse/sng.h"

namespace testsng {

// A .sng holding `meta` and `files`, as hydra::sng_write writes it.
inline std::vector<uint8_t> make_sng(
    const std::vector<std::pair<std::string, std::string>>& meta,
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
    return hydra::sng_write(meta, files);
}

}  // namespace testsng

#endif  // HYDRA_TESTS_SNG_UTIL_H
