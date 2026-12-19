// The one reader of a written drum chart's chord times for the pad-order
// tests. A case writes the lines of an [ExpertDrums] section; these read them
// with the real parser (load_util.h) and hand back core/note_window.h's
// chord_times for them.

#ifndef HYDRA_TESTS_DRUM_CHORD_TIMES_H
#define HYDRA_TESTS_DRUM_CHORD_TIMES_H

#include <cstdint>
#include <string>
#include <vector>

#include "chart_text.h"
#include "core/note_window.h"
#include "load_util.h"
#include "parse/chart_reading.h"

namespace hydra::test::drum_charts {

// The parsed chords of a chart whose [ExpertDrums] section holds `lines`.
inline ChordTimes drum_chords(const std::string& lines, const ChartReading& reading = ChartReading{}) {
    const std::vector<uint8_t> data = testchart::chart_bytes(testchart::section("ExpertDrums", lines));
    return chord_times(load_songbytes_chart(data, reading));
}

// The parsed chords of the same section read at song speed `speed_percent`.
inline ChordTimes drums_at_speed(const std::string& lines, int speed_percent) {
    ChartReading reading;
    reading.speed_percent = speed_percent;
    return drum_chords(lines, reading);
}

}  // namespace hydra::test::drum_charts

#endif  // HYDRA_TESTS_DRUM_CHORD_TIMES_H
