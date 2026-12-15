// The song.ini drum keys as one small type. It lives in core so that the
// chart readers (parse/song.h) and the library database (store) can both hold
// it; the store links core and not parse.

#ifndef HYDRA_CORE_DRUM_KEYS_H
#define HYDRA_CORE_DRUM_KEYS_H

namespace hydra {

// The two song.ini keys that change how a drum chart is read: five_lane_drums
// and pro_drums. The drum reader in parse/song.cpp says what each one does
// (midi_drum_chart_flags, ChartParser::parse); a .chart reads only the first.
// Both false is a chart with neither key, or one with no song.ini. The readers
// that fill one are chart_drum_keys and chart_drum_keys_beside (parse/song.h).
struct ChartDrumKeys {
    bool five_lane_drums = false;
    bool pro_drums = false;
};

}  // namespace hydra

#endif  // HYDRA_CORE_DRUM_KEYS_H
