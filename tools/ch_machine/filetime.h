// A Windows FILETIME as the files and reports hold time: seconds from 1970.
// The one place the 1601-to-1970 gap is written; the recorder's clock and the
// quiet check's file ages both ask it.
#ifndef HYDRA_TOOLS_CH_MACHINE_FILETIME_H
#define HYDRA_TOOLS_CH_MACHINE_FILETIME_H

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>

namespace ch_machine {

inline uint64_t filetime_ticks(const FILETIME& f) {
    return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}

// FILETIME counts 100 ns ticks from 1601; the files hold seconds from 1970.
inline double unix_seconds(uint64_t ticks) {
    constexpr uint64_t kUnixEpochTicks = 116444736000000000ull;
    return static_cast<double>(ticks - kUnixEpochTicks) / 1e7;
}

// The clock's reading now, in seconds from 1970.
inline double unix_now_s() {
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    return unix_seconds(filetime_ticks(ft));
}

}  // namespace ch_machine
#endif
