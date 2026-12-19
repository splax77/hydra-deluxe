// The Preview's Stage Tour song source (app/preview_source.h) and Stage
// Tour's song end (app/song_length.h), on song files and an install folder
// the tests write (stagetour_bytes.h, stagetour_chart_bytes.h).

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/config.h"  // GameMode
#include "app/preview_source.h"
#include "app/preview_view.h"  // PreviewNote::flam
#include "scoped_game_mode.h"
#include "scratch_paths.h"  // ScopedPathOverrides
#include "ui/preview_controller.h"
#include "ui/preview_load_job.h"  // StageTourPlace
#include "wait_util.h"  // poll_until_idle
#include "app/song_length.h"
#include "app/stagetour_song.h"  // open_stage_tour_songs
#include "app/user_messages.h"  // plain_error_line
#include "core/error_kind.h"  // KindedError, ErrorKind::NoSongLength
#include "core/game_rules.h"  // kStageTourRules
#include "core/rules.h"
#include "core/winstr.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "stagetour/fsb5_reader.h"  // read_fsb5_streams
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
    // The last note the Preview draws (app::last_note_ms); the Stage Tour
    // reader leaves Song::last_note_end_tick_ unset.
    const app::PreviewScene scene = app::build_preview_base(ps.song);
    REQUIRE(app::last_drawn_note(scene) != nullptr);
    const double last_note_ms = app::last_note_ms(scene);

    hydra::store::ChartTimingMeta meta;
    meta.length_ms = 8000.0;
    const std::optional<double> length = app::song_length_ms(meta, ps.song);
    REQUIRE(length.has_value());
    CHECK(*length == doctest::Approx(8000.0 + app::kStageTourEndDelayMs));
    CHECK(*length < last_note_ms);

    // A manifest length past the last note is used the same way.
    meta.length_ms = 30000.0;
    CHECK(app::song_length_ms(meta, ps.song) == doctest::Approx(30000.0 + app::kStageTourEndDelayMs));
}

TEST_CASE("preview stagetour: with no manifest length a Stage Tour song has no end") {
    const app::PreviewSong ps = read_song(snare_chart(16));
    CHECK_FALSE(app::song_length_ms(hydra::store::ChartTimingMeta{}, ps.song).has_value());
}

TEST_CASE("preview stagetour: audio that is not a sound bank comes back as a whole-song failure with the sound bank reader's refusal") {
    const std::string folder = testtemp::temp_dir("preview_stagetour_install");
    // Stage Tour's database, and so the stored charts beside it, in the test's folder.
    const ScopedPathOverrides store_here([&](app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(folder, std::string(app::database_file_name(app::GameMode::StageTour)));
    });
    write_install(folder, stchart::song_file(snare_chart(16)));
    // The install as the Preview opens it (app::open_stage_tour_songs).
    const std::shared_ptr<app::StageTourSongs> install =
        app::open_stage_tour_songs(folder, st::Decrypt::PassThrough, "");
    // The song's audio blob holds a song file, which is no sound bank. The
    // reader's own refusal of those bytes, as its one plain line:
    std::string refusal;
    try {
        st::read_fsb5_streams(install->song_audio("song_a"));
    } catch (const std::runtime_error& e) {
        refusal = app::plain_error_line(e);
    }
    REQUIRE_FALSE(refusal.empty());

    const app::StageTourPreviewAudio audio = app::resolve_stagetour_preview_stems(*install, "song_a");
    CHECK(audio.tracks.empty());
    CHECK(audio.error == refusal);
    // The same install still reads the song's notes afterwards.
    CHECK_FALSE(install->song_file("song_a").empty());
}

namespace {

// How many of the scene's notes carry the flam mark, each checked against the
// reader's own flam chords: a note is marked exactly when its chord is one and
// it is not the chord's kick (app::PreviewNote::flam).
size_t checked_flams(const hydra::ui::PreviewController& pc, const st::StageTourChart& direct) {
    std::set<int64_t> flam_ticks;
    for (size_t i : direct.flam_chords) flam_ticks.insert(direct.song.sequence.at(i).timecode.ticks());
    size_t flams = 0;
    for (const app::PreviewNote& n : pc.scene().notes) {
        CHECK(n.flam == (flam_ticks.count(n.tick) > 0 && n.lane != app::PreviewLane::Kick));
        if (n.flam) ++flams;
    }
    return flams;
}

}  // namespace

TEST_CASE("preview stagetour: the Preview loads a Stage Tour song from its install, with no tracks when its audio is not a sound bank, its flams marked") {
    const std::string folder = testtemp::temp_dir("preview_stagetour_load");
    // Stage Tour's database, and so the stored charts beside it, in the test's folder.
    const ScopedPathOverrides store_here([&](app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(folder, std::string(app::database_file_name(app::GameMode::StageTour)));
    });
    const stchart::Chart c = snare_chart(16);
    // The manifest lists the song, so the library scan below reads its row.
    stinstall::write_listed_install(folder, stchart::song_file(c));
    const ScopedGameMode mode(app::GameMode::StageTour);
    hydra::ui::PreviewController pc(nullptr, nullptr);
    pc.set_stage_tour_finder(
        [folder] { return hydra::ui::StageTourPlace{folder, st::Decrypt::PassThrough}; });
    // The library scan's own entry: the song id as its md5, no chart file,
    // and the manifest's length.
    const std::vector<hydra::store::ChartLibraryEntry> listed =
        app::open_stage_tour_songs(folder, st::Decrypt::PassThrough, "")->scan().entries;
    REQUIRE(listed.size() == 1);
    const hydra::store::ChartLibraryEntry& entry = listed[0];

    pc.open(entry, expert(), hydra::kTestFillRule, nullptr, "", 4);
    testwait::poll_until_idle(pc, "the Stage Tour song's Preview to load");
    REQUIRE_FALSE(pc.has_error());
    // The song's audio blob is no sound bank, so no track opens; the chart
    // still loads, since that is a whole-song failure, not a fatal one
    // (resolve_stagetour_preview_stems).
    CHECK_FALSE(pc.has_audio());
    CHECK_FALSE(pc.chart_changed());
    REQUIRE_FALSE(pc.scene().notes.empty());
    const st::StageTourChart direct =
        st::read_stagetour_chart(stchart::song_file(c), expert(), hydra::core::default_rules(), hydra::kTestFillRule);
    REQUIRE_FALSE(direct.flam_chords.empty());
    CHECK(checked_flams(pc, direct) > 0);

    // Another mode of the same song reloads only its notes, from the install
    // again, and keeps the flam marks.
    hydra::ChartReading other = expert();
    other.prodrums = !other.prodrums;
    pc.open(entry, other, hydra::kTestFillRule, nullptr, "", 4);
    CHECK_FALSE(pc.loading());
    testwait::poll_until_idle(pc, "the Stage Tour song's notes to reload");
    REQUIRE_FALSE(pc.has_error());
    CHECK(pc.full_load_count() == 1);
    const st::StageTourChart direct_other =
        st::read_stagetour_chart(stchart::song_file(c), other, hydra::core::default_rules(), hydra::kTestFillRule);
    CHECK(checked_flams(pc, direct_other) > 0);
}

TEST_CASE("preview stagetour: a Stage Tour song whose install cannot be found fails with the finder's reason") {
    const ScopedGameMode mode(app::GameMode::StageTour);
    hydra::ui::PreviewController pc(nullptr, nullptr);
    pc.set_stage_tour_finder([]() -> hydra::ui::StageTourPlace { throw std::runtime_error("no install here"); });
    hydra::store::ChartLibraryEntry entry;
    entry.md5 = hydra::store::ChartHash::from_stage_tour_id("song_a");
    pc.open(entry, expert(), hydra::kTestFillRule, nullptr, "", 4);
    testwait::poll_until_idle(pc, "the Stage Tour song's Preview to fail");
    REQUIRE(pc.has_error());
    CHECK((pc.error() + pc.error_detail()).find("no install here") != std::string::npos);
}

namespace {

// What the Preview shows for a Stage Tour song whose library row is `entry`,
// on an install whose manifest states a length (stinstall::write_listed_install).
struct Shown {
    bool error = false;
    std::string sentence;
    std::string detail;
};

Shown stagetour_preview_shown(const std::string& folder, const hydra::store::ChartLibraryEntry& entry) {
    const ScopedGameMode mode(app::GameMode::StageTour);
    hydra::ui::PreviewController pc(nullptr, nullptr);
    pc.set_stage_tour_finder([folder] { return hydra::ui::StageTourPlace{folder, st::Decrypt::PassThrough}; });
    pc.open(entry, expert(), hydra::kTestFillRule, nullptr, "", 4);
    testwait::poll_until_idle(pc, "the Stage Tour song's Preview to settle");
    return Shown{pc.has_error(), pc.error(), pc.error_detail()};
}

// The owner's refusal for a song read from `song_file` with the row timing
// `scanned`: the sentence and details line the Preview must show.
Shown no_length_refusal(const std::vector<uint8_t>& song_file, const std::optional<hydra::store::ChartTimingMeta>& scanned) {
    const app::PreviewSong ps = app::resolve_stagetour_preview_song(song_file, expert(), hydra::core::default_rules(),
                                                                    hydra::kTestFillRule);
    try {
        app::preview_song_length_ms(scanned, "", ps.song);
    } catch (const hydra::KindedError& e) {
        CHECK(e.kind() == hydra::ErrorKind::NoSongLength);
        return Shown{true, app::plain_error(e), app::plain_error_detail(e)};
    }
    return Shown{};
}

}  // namespace

TEST_CASE("preview stagetour: a Stage Tour song whose library row holds no length fails loudly, naming why") {
    const std::string folder = testtemp::temp_dir("preview_stagetour_no_length");
    const ScopedPathOverrides store_here([&](app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(folder, std::string(app::database_file_name(app::GameMode::StageTour)));
    });
    const std::vector<uint8_t> song_file = stchart::song_file(snare_chart(16));
    stinstall::write_listed_install(folder, song_file);
    // The scan's own row previews: its manifest states a length.
    const std::vector<hydra::store::ChartLibraryEntry> listed =
        app::open_stage_tour_songs(folder, st::Decrypt::PassThrough, "")->scan().entries;
    REQUIRE(listed.size() == 1);
    REQUIRE(listed[0].timing.has_value());
    CHECK_FALSE(stagetour_preview_shown(folder, listed[0]).error);

    // Each way a row reaches the Preview with no length: a row read with no
    // timing at all, and a row whose timing holds no length.
    std::vector<std::optional<hydra::store::ChartTimingMeta>> no_length = {std::nullopt,
                                                                          hydra::store::ChartTimingMeta{}};
    for (const std::optional<hydra::store::ChartTimingMeta>& timing : no_length) {
        CAPTURE(timing.has_value());
        hydra::store::ChartLibraryEntry row = listed[0];
        row.timing = timing;
        const Shown want = no_length_refusal(song_file, timing);
        REQUIRE(want.error);
        // The reason is its own details line, under the kind's sentence.
        CHECK_FALSE(want.detail.empty());
        CHECK(want.sentence != want.detail);
        const Shown shown = stagetour_preview_shown(folder, row);
        CHECK(shown.error);
        CHECK(shown.sentence == want.sentence);
        CHECK(shown.detail == want.detail);
    }
    // The two causes read as two different reasons.
    CHECK(no_length_refusal(song_file, std::nullopt).detail != no_length_refusal(song_file, hydra::store::ChartTimingMeta{}).detail);
}

TEST_CASE("preview stagetour: a controller with no finder set fails a Stage Tour song with a plain error") {
    const ScopedGameMode mode(app::GameMode::StageTour);
    hydra::ui::PreviewController pc(nullptr, nullptr);
    hydra::store::ChartLibraryEntry entry;
    entry.md5 = hydra::store::ChartHash::from_stage_tour_id("song_a");
    pc.open(entry, expert(), hydra::kTestFillRule, nullptr, "", 4);
    testwait::poll_until_idle(pc, "the Stage Tour song's Preview to fail");
    REQUIRE(pc.has_error());
    CHECK((pc.error() + pc.error_detail()).find("no Stage Tour install") != std::string::npos);
}
