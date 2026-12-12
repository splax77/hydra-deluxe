// The Stage Tour way in for the command-line tools: which game a run reads and
// which database it opens (cli/batch_scope.h), and the opener both tools read
// a song through (stagetour/song_file.h), on a package and an install folder
// the tests write (stagetour_bytes.h, stagetour_chart_bytes.h).

#include "doctest.h"

#include <cstdint>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/config.h"
#include "cli/batch_scope.h"
#include "core/game_rules.h"  // kStageTourRules
#include "core/winstr.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "stagetour/decryptor.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "temp_util.h"

namespace st = hydra::stagetour;
namespace app = hydra::app;
namespace cli = hydra::cli;

namespace {

// A snare every quarter note for 16 measures, at Expert.
std::vector<uint8_t> snare_song_file() {
    stchart::Chart c;
    for (int beat = 0; beat < 64; ++beat) c.notes[3].push_back({beat * int64_t{stchart::kUsPerQuarter}, stchart::kSnare});
    return stchart::song_file(c);
}

// A package whose one song, "song_a", has `song_file` as its chart blob,
// stored plain for the pass-through decryptor, and names `key_md5` as its key.
std::vector<uint8_t> package_with_song(const std::vector<uint8_t>& song_file, const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest = {'{', '}'};
    const int32_t length = static_cast<int32_t>(song_file.size());
    p.songs.push_back({"song_a", key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the chart goes
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    p.songs[0].chart.position = at;
    p.songs[0].audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// testtemp::write_bytes, after making the file's folder: an install's files
// sit in folders the test has not made yet.
void write_in_new_folder(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories(hydra::os_path(path).parent_path());
    testtemp::write_bytes(path, bytes);
}

}  // namespace

TEST_CASE("stagetour cli: a run reads one game, and a mix of the two is refused") {
    using app::GameMode;
    // Stage Tour with chart folders, and Clone Hero with Stage Tour song ids.
    CHECK_FALSE(cli::mixed_game_error(GameMode::StageTour, true, false, std::nullopt).empty());
    CHECK_FALSE(cli::mixed_game_error(GameMode::CloneHero, false, true, std::nullopt).empty());
    // A database named as the other game's, in any case and any folder.
    const std::string ch_db(app::database_file_name(GameMode::CloneHero));
    const std::string st_db(app::database_file_name(GameMode::StageTour));
    CHECK_FALSE(cli::mixed_game_error(GameMode::StageTour, false, true, "C:\\x\\" + ch_db).empty());
    CHECK_FALSE(cli::mixed_game_error(GameMode::CloneHero, true, false, "C:/x/" + st_db).empty());
    // Each game on its own goes ahead.
    CHECK(cli::mixed_game_error(GameMode::StageTour, false, true, std::nullopt).empty());
    CHECK(cli::mixed_game_error(GameMode::StageTour, false, true, "C:\\x\\" + st_db).empty());
    CHECK(cli::mixed_game_error(GameMode::CloneHero, true, false, std::nullopt).empty());
}

TEST_CASE("stagetour cli: a Stage Tour run opens Stage Tour's database, never Clone Hero's") {
    const std::string db = cli::run_database(app::GameMode::StageTour, std::nullopt);
    CHECK(db == app::db_path(app::GameMode::StageTour));
    CHECK(db != app::db_path(app::GameMode::CloneHero));
    // A Clone Hero run's database is the one it always opened.
    CHECK(cli::run_database(app::GameMode::CloneHero, std::nullopt) == app::db_path(app::GameMode::CloneHero));
}

TEST_CASE("stagetour cli: the game flag's words name the two games, and nothing else") {
    CHECK(cli::game_from_word(cli::kStageTourGameWord) == app::GameMode::StageTour);
    CHECK(cli::game_from_word(cli::kCloneHeroGameWord) == app::GameMode::CloneHero);
    CHECK_FALSE(cli::game_from_word("guitarhero").has_value());
}

TEST_CASE("stagetour cli: a song is opened by its id, and an id the package lacks is refused by name") {
    const std::vector<uint8_t> song = snare_song_file();
    const std::vector<uint8_t> bytes = package_with_song(song, stbytes::bytes16(0x30));
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    const st::PackageIndex index = st::read_package_index(src);
    st::KeyAssets keys;
    keys.assets.push_back({"song key", {1, 2, 3}, stbytes::bytes16(0x30)});
    st::PassThroughDecryptor decryptor(src);
    CHECK(st::read_song_file(index, keys, decryptor, "song_a") == song);
    try {
        st::read_song_file(index, keys, decryptor, "no_such_song");
        FAIL("an unknown id was read");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("no_such_song") != std::string::npos);
    }
    // A song whose key asset is missing is refused by name too.
    CHECK_THROWS_AS(st::read_song_file(index, st::KeyAssets{}, decryptor, "song_a"), std::runtime_error);
}

TEST_CASE("stagetour cli: an install folder's song reads and analyzes as the same file read directly") {
    // The key asset as the game's two files hold it; its MD5 is the key
    // reader's own answer, which the package then names.
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes({"songkey"}, {});
    const std::vector<uint8_t> res = stbytes::resources_assets_bytes({{"songkey", {9, 8, 7, 6}}}, 8);
    const st::KeyAssets keys = st::read_key_assets(ggm, res);
    REQUIRE(keys.assets.size() == 1);

    const std::string folder = testtemp::temp_dir("stagetour_cli_install");
    const st::InstallFiles files = st::install_files(folder);
    const std::vector<uint8_t> song = snare_song_file();
    write_in_new_folder(files.package, package_with_song(song, keys.assets[0].md5));
    write_in_new_folder(hydra::join_folder(files.data_folder, "globalgamemanagers"), ggm);
    write_in_new_folder(hydra::join_folder(files.data_folder, "resources.assets"), res);

    st::SongSource source(folder, st::SongSource::Decrypt::PassThrough);
    const std::vector<uint8_t> opened = source.song_file("song_a");
    CHECK(opened == song);

    // The chart reader then reads it as the Stage Tour song both tools analyze.
    const hydra::Song read = st::read_stagetour_chart(opened, hydra::ChartReading{}, hydra::core::default_rules(),
                                                      hydra::kTestFillRule)
                                 .song;
    CHECK(read.sequence.size() == 64);
    CHECK(read.game_rules == &hydra::kStageTourRules);
}
