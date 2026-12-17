// Builds made-up decrypted Stage Tour song files in memory, for the tests to
// hand to the real chart reader (parse/stagetour_chart.h). Nothing here comes
// from the game; every byte is one a test chose. The layout is the one
// parse/stagetour_chart.h names as its source, and the magics and versions
// are the reader's own constants, read by name.

#ifndef HYDRA_TESTS_STAGETOUR_CHART_BYTES_H
#define HYDRA_TESTS_STAGETOUR_CHART_BYTES_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "bytes_util.h"
#include "parse/stagetour_chart.h"

namespace stchart {

// One note as the chart stores it, at a time in microseconds.
struct Note {
    int64_t us = 0;
    uint8_t lanes = 0;
    uint8_t dynamics = 0;  // the dynamics byte: kAccent / kGhost per colour below
};

// A flag on the Expert note at or after `us`.
struct Flag {
    int64_t us = 0;
    uint8_t flag = 0;
};

struct Span {
    int64_t start_us = 0;
    int64_t end_us = 0;
};

struct Tempo {
    int64_t tick = 0;
    int32_t us_per_quarter = 0;
};

struct TimeSig {
    int64_t tick = 0;
    uint8_t numerator = 4;
    uint8_t denominator_power = 2;
};

// A practice section: its start in microseconds and its name.
struct Section {
    int64_t us = 0;
    std::string name;
};

// The lanes byte's bits and the flag bits, as the chart writes them.
constexpr uint8_t kKick = 1, kSnare = 2, kYellowPad = 4, kBluePad = 8, kGreenPad = 16;
constexpr uint8_t kYellowCymbal = 32, kBlueCymbal = 64, kGreenCymbal = 128;
constexpr uint8_t kPlusKickOnly = 1, kNonPlusKickOnly = 2, kFlam = 4;
// The dynamics byte's bits: an accent per colour, then a ghost per colour.
constexpr uint8_t kSnareAccent = 1, kYellowAccent = 2, kBlueAccent = 4, kGreenAccent = 8;
constexpr uint8_t kSnareGhost = 16, kYellowGhost = 32, kBlueGhost = 64, kGreenGhost = 128;

// The default resolution and tempo: one tick is 1,000 microseconds.
constexpr int32_t kResolution = 480;
constexpr int32_t kUsPerQuarter = 480'000;

struct Chart {
    uint32_t song_magic = hydra::stagetour::kSongFileMagic;
    uint32_t song_version = hydra::stagetour::kSongFileVersion;
    uint32_t chart_magic = hydra::stagetour::kChartMagic;
    uint32_t chart_version = hydra::stagetour::kChartVersion;
    int32_t resolution = kResolution;
    int64_t end_us = 0;
    std::vector<Tempo> tempos{{0, kUsPerQuarter}};
    std::vector<TimeSig> sigs{{0, 4, 2}};
    // With none, the sections track is empty (a length of 0).
    std::vector<Section> sections;
    // Bytes added at the end of the sections track, after its last section.
    std::vector<uint8_t> sections_trailer;
    std::vector<Span> sp, solos, single_rolls, double_rolls, fills, flips;
    std::array<std::vector<Note>, 4> notes;  // Easy, Medium, Hard, Expert
    std::vector<Flag> expert_flags;
    // Bytes added at the end of the drum track, after everything it holds.
    std::vector<uint8_t> drum_trailer;
};

inline void put_v7(std::vector<uint8_t>& out, uint64_t v) {
    while (v >= 0x80) {
        out.push_back(static_cast<uint8_t>(v | 0x80));
        v >>= 7;
    }
    out.push_back(static_cast<uint8_t>(v));
}

inline void put_spans(std::vector<uint8_t>& out, const std::vector<Span>& spans) {
    testbytes::put_u32(out, spans.size());
    int64_t prev_end = 0;
    for (const Span& s : spans) {
        put_v7(out, static_cast<uint64_t>(s.start_us - prev_end));
        put_v7(out, static_cast<uint64_t>(s.end_us - s.start_us));
        prev_end = s.end_us;
    }
}

inline void put_track(std::vector<uint8_t>& out, const std::vector<uint8_t>& body) {
    testbytes::put_u32(out, hydra::stagetour::kTrackMagic);
    testbytes::put_u32(out, body.size());
    out.insert(out.end(), body.begin(), body.end());
}

inline std::vector<uint8_t> sync_track(const Chart& c) {
    std::vector<uint8_t> out;
    testbytes::put_u32(out, c.tempos.size());
    int64_t tick = 0;
    for (const Tempo& t : c.tempos) {
        put_v7(out, static_cast<uint64_t>(t.tick - tick));
        tick = t.tick;
        testbytes::put_u32(out, static_cast<uint32_t>(t.us_per_quarter));
    }
    testbytes::put_u32(out, c.sigs.size());
    tick = 0;
    for (const TimeSig& s : c.sigs) {
        put_v7(out, static_cast<uint64_t>(s.tick - tick));
        tick = s.tick;
        out.push_back(s.numerator);
        out.push_back(s.denominator_power);
    }
    return out;
}

inline std::vector<uint8_t> sections_track(const Chart& c) {
    std::vector<uint8_t> out;
    if (c.sections.empty()) return out;
    testbytes::put_u32(out, c.sections.size());
    int64_t us = 0;
    for (const Section& s : c.sections) {
        put_v7(out, static_cast<uint64_t>(s.us - us));
        us = s.us;
        put_v7(out, s.name.size());
        out.insert(out.end(), s.name.begin(), s.name.end());
    }
    out.insert(out.end(), c.sections_trailer.begin(), c.sections_trailer.end());
    return out;
}

inline std::vector<uint8_t> drum_track(const Chart& c) {
    std::vector<uint8_t> out;
    put_spans(out, c.sp);
    put_spans(out, c.solos);
    put_spans(out, c.single_rolls);
    put_spans(out, c.double_rolls);
    put_spans(out, c.fills);
    put_spans(out, c.flips);
    put_spans(out, {});  // face-off lists
    put_spans(out, {});
    for (int list = 0; list < 3; ++list) testbytes::put_u32(out, 0);  // animation lists
    for (const std::vector<Note>& notes : c.notes) {
        testbytes::put_u32(out, notes.size());
        int64_t us = 0;
        for (const Note& n : notes) {
            put_v7(out, static_cast<uint64_t>(n.us - us));
            us = n.us;
            out.push_back(n.lanes);
            out.push_back(n.dynamics);
        }
    }
    testbytes::put_u32(out, c.expert_flags.size());
    int64_t us = 0;
    for (const Flag& f : c.expert_flags) {
        put_v7(out, static_cast<uint64_t>(f.us - us));
        us = f.us;
        out.push_back(f.flag);
    }
    out.insert(out.end(), c.drum_trailer.begin(), c.drum_trailer.end());
    return out;
}

// The whole decrypted song file: the STSG header with its three sections
// (no album art and no lip sync), then the compiled chart.
inline std::vector<uint8_t> song_file(const Chart& c) {
    std::vector<uint8_t> chart;
    testbytes::put_u32(chart, c.chart_magic);
    testbytes::put_u32(chart, c.chart_version);
    testbytes::put_u32(chart, static_cast<uint32_t>(c.resolution));
    testbytes::put_u64(chart, static_cast<uint64_t>(c.end_us));
    for (int t = 0; t < 10; ++t) {
        if (t == 0)
            put_track(chart, sync_track(c));
        else if (t == 2)
            put_track(chart, sections_track(c));
        else if (t == 6)
            put_track(chart, drum_track(c));
        else
            put_track(chart, {});
    }

    std::vector<uint8_t> out;
    testbytes::put_u32(out, c.song_magic);
    testbytes::put_u32(out, c.song_version);
    const uint64_t chart_at = 8 + 6 * 8;
    for (uint64_t v : {uint64_t{0}, uint64_t{0}, chart_at, uint64_t{chart.size()}, uint64_t{0}, uint64_t{0}})
        testbytes::put_u64(out, v);
    out.insert(out.end(), chart.begin(), chart.end());
    return out;
}

}  // namespace stchart

#endif  // HYDRA_TESTS_STAGETOUR_CHART_BYTES_H
