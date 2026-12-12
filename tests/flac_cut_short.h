// The FLAC fixture cut short, for the tests that need a stem which opens, plays
// part of its audio and then stops early. It lives in its own header, which
// audio_util.h includes, because the GUI test runner (tests/ui) shares it and
// does not link doctest, which audio_util.h needs.

#ifndef HYDRA_TESTS_FLAC_CUT_SHORT_H
#define HYDRA_TESTS_FLAC_CUT_SHORT_H

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/winstr.h"  // read_file_bytes
#include "testdata_dirs.h"  // testdata_root

namespace testaudio {

// testdata/audio/sine220.flac cut short: its "fLaC" mark and metadata blocks
// whole, so its STREAMINFO still gives the whole file's length, and then only
// the first half of its audio frames. Each metadata block starts with a
// 4-byte header: a last-block bit and a 7-bit type, then a 24-bit big-endian
// length (RFC 9639, section 8.1). Throws std::runtime_error when the fixture
// is not laid out that way, which fails the test that called it.
inline std::vector<uint8_t> flac_cut_short() {
    std::vector<uint8_t> b = hydra::read_file_bytes(corpus::testdata_root() + "/audio/sine220.flac");
    if (b.size() <= 4 || std::string(b.begin(), b.begin() + 4) != "fLaC")
        throw std::runtime_error("sine220.flac is not a FLAC file");
    std::size_t at = 4;  // the first metadata block's header
    for (bool last = false; !last;) {
        if (at + 4 > b.size()) throw std::runtime_error("sine220.flac: a metadata block runs past the file");
        last = (b[at] & 0x80) != 0;
        const std::size_t len = (std::size_t{b[at + 1]} << 16) | (std::size_t{b[at + 2]} << 8) |
                                std::size_t{b[at + 3]};
        at += 4 + len;
    }
    if (at >= b.size()) throw std::runtime_error("sine220.flac: no audio frames follow the metadata");
    b.resize(at + (b.size() - at) / 2);
    return b;
}

}  // namespace testaudio

#endif  // HYDRA_TESTS_FLAC_CUT_SHORT_H
