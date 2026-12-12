// The Path Builder on a Stage Tour song: the launch's command line
// (app/launch.h) and the builder's open of a song from an install folder
// (pathbuilder/pb_state.h), on an install the test writes (stagetour_bytes.h,
// stagetour_chart_bytes.h). Nothing here comes from the game.

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "pb_open_util.h"  // scratch_settings, testwait
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "stagetour_install_util.h"
#include "temp_util.h"

#include "app/config.h"     // GameMode
#include "app/game_flag.h"  // kGameFlag, kSongFlag, the games' words
#include "app/launch.h"
#include "core/game_rules.h"  // kStageTourRules
#include "core/winstr.h"
#include "parse/stagetour_chart.h"
#include "pathbuilder/pb_state.h"
#include "search/pather.h"  // analyze_chart
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"

namespace st = hydra::stagetour;
namespace app = hydra::app;
using hydra::pathbuilder::OpenChart;
using hydra::pathbuilder::PbState;
using hydra::pathbuilder::StageTourInstall;

namespace {

using stinstall::snare_song_file;

// The manifest lists "song_a" only; the package also holds "song_b", which the
// game therefore does not list.
const char* const kManifest =
    R"({"Songs": {"song_a": {"Song": {"Name": "Snare Song", "Artist": "Test Band"}}}})";

// A package holding the manifest and the songs "song_a" and "song_b", both with
// `song_file` as their chart blob, all stored plain for the pass-through
// decryptor and all naming `key_md5` as their key.
std::vector<uint8_t> package_with_songs(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = key_md5;
    p.manifest_salt = stbytes::bytes16(0x20);
    const std::string manifest = kManifest;
    p.manifest.assign(manifest.begin(), manifest.end());
    const int32_t length = static_cast<int32_t>(song_file.size());
    for (const char* id : {"song_a", "song_b"})
        p.songs.push_back({id, key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the chart goes
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    for (stbytes::Song& s : p.songs) s.chart.position = s.audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// An install folder under `folder` holding `song` as "song_a" and "song_b".
void write_two_song_install(const std::string& folder, const std::vector<uint8_t>& song) {
    stinstall::write_install(folder, [&](const stbytes::Bytes16& key_md5) { return package_with_songs(song, key_md5); });
}

// The test's install, read undecrypted. Its build id only names the scan's
// results stamp, which the builder does not store.
StageTourInstall test_install(const std::string& folder) {
    return StageTourInstall{folder, "1", st::SongSource::Decrypt::PassThrough};
}

}  // namespace

TEST_CASE("pb stagetour: the launch's command line reads back as the song it was written from") {
    const app::PathBuilderSong ch{app::GameMode::CloneHero, "C:/songs/a b/notes.chart"};
    const app::PathBuilderSong stage{app::GameMode::StageTour, "song_a"};
    // A Clone Hero chart file is the line's one argument, as before Stage Tour.
    CHECK(app::path_builder_args(ch) == std::vector<std::string>{ch.chart});
    // A Stage Tour song names its game and its id, in game_flag.h's words.
    const std::vector<std::string> st_args = app::path_builder_args(stage);
    CHECK(st_args == std::vector<std::string>{std::string(app::kGameFlag), std::string(app::kStageTourGameWord),
                                              std::string(app::kSongFlag), stage.chart});
    for (const app::PathBuilderSong& song : {ch, stage}) {
        const app::PathBuilderArgs read = app::read_path_builder_args(app::path_builder_args(song));
        CHECK(read.error.empty());
        REQUIRE(read.song.has_value());
        CHECK(*read.song == song);
    }
    // No arguments open nothing, and say nothing.
    const app::PathBuilderArgs none = app::read_path_builder_args({});
    CHECK_FALSE(none.song.has_value());
    CHECK(none.error.empty());
}

TEST_CASE("pb stagetour: a line naming no game, or a Stage Tour game with no song, opens nothing and says why") {
    const app::PathBuilderArgs other = app::read_path_builder_args({std::string(app::kGameFlag), "guitarhero"});
    CHECK_FALSE(other.song.has_value());
    CHECK(other.error == app::unknown_game_error("guitarhero"));
    const app::PathBuilderArgs no_song =
        app::read_path_builder_args({std::string(app::kGameFlag), std::string(app::kStageTourGameWord)});
    CHECK_FALSE(no_song.song.has_value());
    CHECK(no_song.error.find(std::string(app::kSongFlag)) != std::string::npos);
}

TEST_CASE("pb stagetour: a song from an install opens under Stage Tour's rules, with the analysis its batch makes") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_install");
    const std::vector<uint8_t> song_file = snare_song_file();
    write_two_song_install(folder, song_file);
    const hydra::app::Settings settings = scratch_settings();

    PbState s;
    s.open_stage_tour_with(test_install(folder), "song_a", settings);
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    REQUIRE(s.error().empty());
    const OpenChart* c = s.chart();
    REQUIRE(c != nullptr);

    // Every chord is the Stage Tour reader's, built under Stage Tour's rules.
    REQUIRE_FALSE(c->song.sequence.empty());
    CHECK(c->song.game_rules == &hydra::kStageTourRules);
    for (const auto& step : c->song.sequence) CHECK(&step.chord.game_rules() == &hydra::kStageTourRules);
    // The entry is the library scan's: the song's id, and the manifest's names.
    CHECK(c->entry.md5 == "song_a");
    CHECK(c->entry.title == "Snare Song");
    CHECK(c->entry.artist == "Test Band");
    CHECK(c->chart_path == "song_a");

    // The record is the one the Stage Tour batch stores for this song: the
    // same file through read_stagetour_chart and analyze_chart, under the
    // same settings.
    const hydra::app::AnalysisSettings run = settings.batch_run().settings;
    const hydra::Song batch_song =
        st::read_stagetour_chart(song_file, run.reading(), run.rules, hydra::fill_rule_for(run.legacy_fills)).song;
    const hydra::HydraRecord batch = hydra::analyze_chart(batch_song, run, {});
    REQUIRE(c->has_star_power());
    REQUIRE_FALSE(c->record.paths.empty());
    REQUIRE_FALSE(batch.paths.empty());
    CHECK(c->record.best_path().totalscore() == batch.best_path().totalscore());
}

TEST_CASE("pb stagetour: a song the game does not list is refused by its id, and the open chart stays") {
    const std::string folder = testtemp::temp_dir("pb_stagetour_unlisted");
    write_two_song_install(folder, snare_song_file());
    PbState s;
    s.open_stage_tour_with(test_install(folder), "song_b", scratch_settings());
    testwait::poll_until_idle(s, "the Path Builder's Stage Tour open to finish");
    CHECK(s.chart() == nullptr);
    CHECK(s.error().find("song_b") != std::string::npos);
}
