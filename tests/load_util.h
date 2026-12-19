// The chart loaders as the tests call them. parse/song.h's loaders take the
// rules and the fill rule with no default, so production code that forgets
// the fill rule fails to compile (D115: the Preview read 1.1 fills under the
// "1.0 rules" setting that way). Tests mostly read charts the way the
// app's default settings do, so this header names their fill rule once,
// kTestFillRule, and gives each loader the shorter forms the tests used
// before. A test about another game version's fills passes its rule to the
// form that ends at the fill rule.
//
// The loaders also take the chart's id with no default (parse/song.h says
// which loads need it). Every form here passes no id, so a test load that
// needs one throws, exactly as a production load with no id does. A test of
// 1.0's Note Shuffle passes the id to the full form.

#ifndef HYDRA_TESTS_LOAD_UTIL_H
#define HYDRA_TESTS_LOAD_UTIL_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/rules.h"
#include "parse/chart_reading.h"
#include "parse/song.h"

namespace hydra {

// The fill rule every test load uses unless it names its own: Clone Hero
// 1.1's generator, the app's default ("1.0 rules" off).
inline constexpr FillDeadlineRule kTestFillRule = FillDeadlineRule::Ch11;

#define HYDRA_TEST_LOADER(name, Source)                                                        \
    inline Song name(Source src, const ChartReading& reading, const core::Rules& rules,       \
                     FillDeadlineRule fills) {                                                \
        return name(src, reading, rules, fills, std::string_view{});                         \
    }                                                                                         \
    inline Song name(Source src, const ChartReading& reading, const core::Rules& rules) {     \
        return name(src, reading, rules, kTestFillRule);                                     \
    }                                                                                         \
    inline Song name(Source src, const ChartReading& reading) {                              \
        return name(src, reading, core::default_rules(), kTestFillRule);                     \
    }

HYDRA_TEST_LOADER(load_songpath, const std::string&)
HYDRA_TEST_LOADER(load_songpath_with_notes, const std::string&)
HYDRA_TEST_LOADER(load_songpath_mid, const std::string&)
HYDRA_TEST_LOADER(load_songpath_chart, const std::string&)
HYDRA_TEST_LOADER(load_songpath_sng, const std::string&)
HYDRA_TEST_LOADER(load_songpath_srb, const std::string&)
HYDRA_TEST_LOADER(load_songbytes_mid, const std::vector<uint8_t>&)
HYDRA_TEST_LOADER(load_songbytes_chart, const std::vector<uint8_t>&)
HYDRA_TEST_LOADER(load_songbytes_sng, const std::vector<uint8_t>&)
HYDRA_TEST_LOADER(load_songbytes_srb, const std::vector<uint8_t>&)

#undef HYDRA_TEST_LOADER

// A .chart's text read as the app reads a .chart file's bytes, with the
// default reading.
inline Song load_songtext_chart(const std::string& text) {
    return load_songbytes_chart(std::vector<uint8_t>(text.begin(), text.end()), ChartReading{});
}

inline Song load_songpath_from_bytes(const std::string& path, const std::vector<uint8_t>& bytes,
                                     const ChartReading& reading, const core::Rules& rules) {
    return load_songpath_from_bytes(path, bytes, reading, rules, kTestFillRule, std::string_view{});
}
inline Song load_songpath_from_bytes(const std::string& path, const std::vector<uint8_t>& bytes,
                                     const ChartReading& reading) {
    return load_songpath_from_bytes(path, bytes, reading, core::default_rules(), kTestFillRule,
                                    std::string_view{});
}

inline Song load_songpath_reading(const ByteSource& src, const std::string& path,
                                  const ChartReading& reading, const core::Rules& rules) {
    return load_songpath_reading(src, path, reading, rules, kTestFillRule, std::string_view{});
}
inline Song load_songpath_reading(const ByteSource& src, const std::string& path,
                                  const ChartReading& reading) {
    return load_songpath_reading(src, path, reading, core::default_rules(), kTestFillRule,
                                 std::string_view{});
}

// Each chord's code (core/model.h's Chord::code), in song order.
inline std::vector<std::string> chord_codes(const std::vector<SongTimestamp>& sequence) {
    std::vector<std::string> out;
    for (const SongTimestamp& ts : sequence) out.push_back(ts.chord.code());
    return out;
}
inline std::vector<std::string> chord_codes(const Song& song) { return chord_codes(song.sequence); }

// Each chord's tick, in song order.
inline std::vector<int64_t> chord_ticks(const Song& song) {
    std::vector<int64_t> out;
    for (const SongTimestamp& ts : song.sequence) out.push_back(ts.timecode.ticks());
    return out;
}

}  // namespace hydra

#endif  // HYDRA_TESTS_LOAD_UTIL_H
