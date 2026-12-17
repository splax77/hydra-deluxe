#include "app/allocator.h"

#ifdef HYDRA_MIMALLOC
#include <mimalloc.h>
#else
// The build without mimalloc (HYDRA_MIMALLOC in CMakeLists.txt; only the
// AddressSanitizer build) runs on the Windows heap.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace hydra::app {

#ifdef HYDRA_MIMALLOC

void return_freed_memory() {
    // true: purge every arena now, not only what has waited its delay.
    mi_collect(true);
}

std::optional<double> freed_memory_delay_seconds() {
    // mimalloc's own sum is mi_arena_purge_delay (arena.c), which it does not
    // export. Either option at 0 means at once, and below 0 means never.
    const long delay_ms = mi_option_get(mi_option_purge_delay);
    const long arena_mult = mi_option_get(mi_option_arena_purge_mult);
    if (delay_ms <= 0 || arena_mult <= 0) return std::nullopt;
    return static_cast<double>(delay_ms) * static_cast<double>(arena_mult) / 1000.0;
}

size_t committed_bytes() {
    size_t current_commit = 0;
    mi_process_info(nullptr, nullptr, nullptr, nullptr, nullptr, &current_commit, nullptr,
                    nullptr);
    return current_commit;
}

bool malloc_redirected() { return mi_is_redirected(); }

#else

// The Windows heap has no purge delay to cut short.
void return_freed_memory() {}

std::optional<double> freed_memory_delay_seconds() { return std::nullopt; }

size_t committed_bytes() {
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return 0;
    return counters.PagefileUsage;  // the process's private committed bytes
}

bool malloc_redirected() { return false; }

#endif

}  // namespace hydra::app
