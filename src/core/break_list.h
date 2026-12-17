// A song's breaks: the long gaps between one note and the next. The Preview
// counts each one down (build_countdown in app/preview_view.h).

#ifndef HYDRA_CORE_BREAK_LIST_H
#define HYDRA_CORE_BREAK_LIST_H

#include <vector>

#include "core/song.h"

namespace hydra {

// A gap has to be longer than this, in played milliseconds, to be a break:
// Clone Hero's own number (IN-123 on docs/clone-hero/07-internals.md).
inline constexpr double kBreakLongerThanMs = 10000.0;

// One break, in played milliseconds (Timecode::ms), so it follows the song
// speed.
struct SongBreak {
    double start_ms = 0.0;
    double end_ms = 0.0;  // the onset of the chord that ends it
};

// The song's breaks in time order, the one rule for both games. Each gap runs
// from one chord's onset to the next one's, and the first from time 0 to the
// first chord. `sequence` must be in tick order, as both parsers emit it.
// Clone Hero measures from a note's end and splits a gap at a big rock ending;
// both are left out on purpose.
std::vector<SongBreak> find_breaks(const std::vector<SongTimestamp>& sequence);

}  // namespace hydra

#endif  // HYDRA_CORE_BREAK_LIST_H
