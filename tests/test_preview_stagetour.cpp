// The Preview's Stage Tour song source (app/preview_source.h) and Stage
// Tour's song end (app/song_length.h), on song files and an install folder
// the tests write (stagetour_bytes.h, stagetour_chart_bytes.h).

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "app/preview_source.h"
#include "app/song_length.h"
#include "core/game_rules.h"  // kStageTourRules
#include "core/rules.h"
#include "core/winstr.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "stagetour_install.h"
#include "store/record_store.h"  // ChartTimingMeta
#include "temp_util.h"

namespace st = hydra::stagetour;
namespace app = hydra::app;

namespace {

constexpr int64_t kQuarter = stchart::kUsPerQuarter;

// A snare every quarter note for `beats` beats, at Expert, with the third
// note flagged as a flam.
stchart::Chart snare_chart(int beats) {
    stchart::Chart c;
    for (int beat = 0; beat < beats; ++beat) c.notes[3].push_back({beat * kQuarter, stchart::kSnare});
    c.expert_flags.push_back({2 * kQuarter, stchart::kFlam});
    return c;
}

hydra::ChartReading expert() {
    hydra::ChartReading r;
    r.difficulty = hydra::Difficulty::Expert;
    return r;
}

app::PreviewSong read_song(const stchart::Chart& c) {
    return app::resolve_stagetour_preview_song(stchart::song_file(c), expert(), hydra::core::default_rules(),
                                               hydra::kTestFillRule);
}

using stinstall::write_install;

}  // namespace

TEST_CASE("preview stagetour: the song is read by the Stage Tour reader, flams and all, with no audio offset") {
    const stchart::Chart c = snare_chart(16);
    const app::PreviewSong ps = read_song(c);
    CHECK(ps.song.game_rules == &hydra::kStageTourRules);
    CHECK(ps.audio_offset_ms == app::kStageTourAudioOffsetMs);
    // The flam chords are the reader's own, carried whole.
    const st::StageTourChart direct =
        st::read_stagetour_chart(stchart::song_file(c), expert(), hydra::core::default_rules(), hydra::kTestFillRule);
    REQUIRE_FALSE(direct.flam_chords.empty());
    CHECK(ps.flam_chords == direct.flam_chords);
    // The flagged note is the third chord.
    CHECK(ps.flam_chords == std::vector<size_t>{2});
}

TEST_CASE("preview stagetour: a Stage Tour song ends at the manifest's length plus the game's end delay") {
    // Notes run to beat 39 (18.72 s); the manifest says 8 s. The game still
    // ends the run at 8 s plus its delay, with later notes unplayed.
    stchart::Chart c = snare_chart(40);
    c.end_us = 40 * kQuarter;
    const app::PreviewSong ps = read_song(c);
    REQUIRE(ps.song.last_note_end_tick.has_value());

    hydra::store::ChartTimingMeta meta;
    meta.length_ms = 8000.0;
    const std::optional<double> length = app::song_length_ms(meta, ps.song);
    REQUIRE(length.has_value());
    CHECK(*length == doctest::Approx(8000.0 + app::kStageTourEndDelayMs));
    CHECK(*length < ps.song.timecode(*ps.song.last_note_end_tick).ms());

    // A manifest length past the last note is used the same way.
    meta.length_ms = 30000.0;
    CHECK(app::song_length_ms(meta, ps.song) == doctest::Approx(30000.0 + app::kStageTourEndDelayMs));
}

TEST_CASE("preview stagetour: with no manifest length a Stage Tour song has no end") {
    const app::PreviewSong ps = read_song(snare_chart(16));
    CHECK_FALSE(app::song_length_ms(hydra::store::ChartTimingMeta{}, ps.song).has_value());
}

TEST_CASE("preview stagetour: audio that cannot be decoded gives no stems, so the song previews silent") {
    const std::string folder = testtemp::temp_dir("preview_stagetour_install");
    write_install(folder, stchart::song_file(snare_chart(16)));
    st::SongSource source(folder, st::SongSource::Decrypt::PassThrough);
    // The song's audio blob holds a song file, which is no sound bank.
    CHECK(app::resolve_stagetour_preview_stems(source, folder, "song_a").empty());
    // The same source still reads the song's notes afterwards.
    CHECK_FALSE(source.song_file("song_a").empty());
}
