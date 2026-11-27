// The chart the overlap check's tests share: one written chart whose squeeze
// fails that check at the game's top speed and passes it at the normal speed.
// The engine sweeps (test_engine_sweeps.cpp) and the activation rows
// (test_activation_rows.cpp) both load it from here, so each reads the same
// chart.
#ifndef HYDRA_TESTS_OVERLAP_CHART_H
#define HYDRA_TESTS_OVERLAP_CHART_H

#include <cstdint>
#include <string>

#include "chart_text.h"  // testchart::line, section, chart_bytes
#include "load_util.h"   // load_songbytes_chart
#include "parse/chart_reading.h"
#include "parse/song.h"

namespace overlapchart {

// A chart at 120 BPM, 192 ticks a beat, built so that at the game's top speed
// (a beat is 10 ms there) a squeeze-in's squeezed note, pressed early, lands
// before the window of the same-pad note just before it opens, while the
// squeeze's sum is still safe. At the normal speed the same ticks are fifty
// times further apart and no window reaches another note.
//
// A kick on every beat up to the activation chord, two phrases that bank two
// bars, and a fill whose last note is the activation chord, a kick and a Red.
// Two bars after it (kSafeEndTick) Star Power would end. A lone Red phrase
// just after that end (kNearSqinTick) is squeezed in at the normal speed; at
// the top speed it is a hair past the end. Its bar moves the end two measures
// on, and a lone Red phrase twelve beats after that (kFarSqinTick) is the
// squeeze-in the top speed checks. A Red 38 ticks (about 2 ms at the top
// speed) before it shares its pad, and a Yellow one beat before that keeps
// that Red's window narrow. Nothing follows the last phrase, so its window is
// wide on the late side.
inline constexpr int64_t kOverlapActivationTick = 19392;
inline constexpr int64_t kSafeEndTick = kOverlapActivationTick + 3072;
inline constexpr int64_t kNearSqinTick = kSafeEndTick + 19;
inline constexpr int64_t kFarSqinTick = kSafeEndTick + 1536 + 2304;
inline constexpr int64_t kSamePadTick = kFarSqinTick - 38;
inline constexpr int64_t kYellowTick = kSamePadTick - 192;

inline hydra::Song overlap_song(int speed_percent) {
    std::string lines;
    for (int64_t t = 0; t <= kOverlapActivationTick; t += 192) lines += testchart::line(t, "N 0 0");
    lines += testchart::line(kOverlapActivationTick, "N 1 0");
    lines += testchart::line(0, "S 2 384");
    lines += testchart::line(768, "S 2 384");
    lines += testchart::line(kOverlapActivationTick - 192, "S 64 192");
    lines += testchart::line(kNearSqinTick, "N 1 0");
    lines += testchart::line(kNearSqinTick, "S 2 1");
    lines += testchart::line(kYellowTick, "N 2 0");
    lines += testchart::line(kSamePadTick, "N 1 0");
    lines += testchart::line(kFarSqinTick, "N 1 0");
    lines += testchart::line(kFarSqinTick, "S 2 1");
    hydra::ChartReading reading;
    reading.speed_percent = speed_percent;
    return hydra::load_songbytes_chart(testchart::chart_bytes(testchart::section("ExpertDrums", lines)), reading);
}

}  // namespace overlapchart

#endif  // HYDRA_TESTS_OVERLAP_CHART_H
