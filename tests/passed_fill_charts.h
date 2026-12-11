// Charts the passed-over fill tests write: three charts the same in every way
// but the mark on fill A's activation note (Chord::activation_note). Chart X
// accents it, chart Y leaves it plain and chart W ghosts it. The search tests
// in test_fills_and_skips.cpp price paths on them; the tied-variant and replay
// tests read the same charts.
#ifndef HYDRA_TESTS_PASSED_FILL_CHARTS_H
#define HYDRA_TESTS_PASSED_FILL_CHARTS_H

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/model.h"
#include "core/song.h"
#include "record_fixtures.h"  // mark_phrase_end

namespace hydra::test::passed_fill {

// 240 BPM at 480 ticks a beat: a measure is 1920 ticks (1000 ms). A plain red
// note on every beat from 0 to kChartEnd, except fill A's last chord.
inline constexpr int kResolution = 480;
inline constexpr double kBpm = 240.0;
inline constexpr int64_t kChartEnd = 48000;
inline constexpr int64_t kFillLength = 960;

// Fill 0, an early plain fill. A path that activates here starts again from
// an empty meter (Engine::branch_activate), and no phrase ends between its
// window and fill A, so fill A is never offered to it.
inline constexpr int64_t kFill0 = 5760;
// Fill A. Its last chord is a ghost red tom under a blue cymbal; the cymbal,
// on the higher pad, is the chord's activation note and carries the chart's
// mark.
inline constexpr int64_t kFillA = 19200;
// Fill B, a later plain fill.
inline constexpr int64_t kFillB = 28800;

// Phrase ends: two before fill 0, which make a path ready for fill 0 and, if
// it passes fill 0 over, for fill A; two between fill A and fill B, which make
// a path that spent its bars at fill 0 ready again for fill B.
inline const std::vector<int64_t> kPhraseEnds{480, 960, 21120, 22080};

// The mark on fill A's activation note.
enum class FillAMark { Accent, Plain, Ghost };

inline Song passed_fill_chart(FillAMark mark) {
    Song song(kResolution);
    song.bpm_changes[0] = kBpm;
    song.build_timing();
    for (int64_t t = 0; t <= kChartEnd; t += kResolution) {
        SongTimestamp ts;
        ts.timecode = song.timecode(t);
        if (t == kFillA) {
            ts.chord.add_note(NoteColor::Red).dynamictype = NoteDynamicType::Ghost;
            ChordNote& top = ts.chord.add_note(NoteColor::Blue);
            top.cymbaltype = NoteCymbalType::Cymbal;
            top.dynamictype = mark == FillAMark::Accent  ? NoteDynamicType::Accent
                              : mark == FillAMark::Ghost ? NoteDynamicType::Ghost
                                                         : NoteDynamicType::Normal;
        } else {
            ts.chord.add_note(NoteColor::Red);
        }
        if (std::find(kPhraseEnds.begin(), kPhraseEnds.end(), t) != kPhraseEnds.end())
            mark_phrase_end(ts, t, kResolution);
        if (t == kFill0 || t == kFillA || t == kFillB) ts.activation_length = kFillLength;
        song.sequence.push_back(std::move(ts));
    }
    return song;
}

inline Song chart_x() { return passed_fill_chart(FillAMark::Accent); }
inline Song chart_y() { return passed_fill_chart(FillAMark::Plain); }
inline Song chart_w() { return passed_fill_chart(FillAMark::Ghost); }

}  // namespace hydra::test::passed_fill

#endif  // HYDRA_TESTS_PASSED_FILL_CHARTS_H
