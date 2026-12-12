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

// A package whose one song, "song_a", holds `song_file` as both its chart blob
// and its audio blob, stored plain for the pass-through decryptor, and names
// `key_md5` as its key. The audio blob is a song file, not a sound bank.
std::vector<uint8_t> package_with_song(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest = {'{', '}'};
    const int32_t length = static_cast<int32_t>(song_file.size());
    p.songs.push_back({"song_a", key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    p.songs[0].chart.position = at;
    p.songs[0].audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

void write_in_new_folder(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories(hydra::os_path(path).parent_path());
    testtemp::write_bytes(path, bytes);
}

// An install folder under `folder` with the package above and the two
// key-asset files its song's key comes from.
void write_install(const std::string& folder, const std::vector<uint8_t>& song) {
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes({"songkey"}, {});
    const std::vector<uint8_t> res = stbytes::resources_assets_bytes({{"songkey", {9, 8, 7, 6}}}, 8);
    const st::KeyAssets keys = st::read_key_assets(ggm, res);
    REQUIRE(keys.assets.size() == 1);
    const st::InstallFiles files = st::install_files(folder);
    write_in_new_folder(files.package, package_with_song(song, keys.assets[0].md5));
    write_in_new_folder(hydra::join_folder(files.data_folder, "globalgamemanagers"), ggm);
    write_in_new_folder(hydra::join_folder(files.data_folder, "resources.assets"), res);
}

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
