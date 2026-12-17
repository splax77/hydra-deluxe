// See break_list.h.

#include "core/break_list.h"

namespace hydra {

std::vector<SongBreak> find_breaks(const std::vector<SongTimestamp>& sequence) {
    std::vector<SongBreak> out;
    double from_ms = 0.0;
    for (const SongTimestamp& ts : sequence) {
        const double onset_ms = ts.timecode.ms();
        if (onset_ms - from_ms > kBreakLongerThanMs) out.push_back({from_ms, onset_ms});
        from_ms = onset_ms;
    }
    return out;
}

}  // namespace hydra
