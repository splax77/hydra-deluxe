// The Stage Tour way in for the command-line tools: which game a run reads
// (app/game_flag.h), which database it opens (cli/batch_scope.h), and the
// opener both tools read
// a song through (stagetour/song_file.h), on a package and an install folder
// the tests write (stagetour_bytes.h, stagetour_chart_bytes.h).

#include "doctest.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/config.h"
#include "app/game_flag.h"
#include "json.hpp"
#include "cli/batch_scope.h"
#include "cli_process_util.h"
#include "core/game_rules.h"  // kStageTourRules
#include "core/stars.h"       // star_cutoffs, path_stars
#include "core/winstr.h"
#include "load_util.h"  // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"
#include "replay_json.h"      // paths_json
#include "search/pather.h"    // analyze_chart
#include "stagetour/decryptor.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "temp_util.h"

#ifndef HYDRA_REPLAY_EXE
#error "the CLI exe paths must be defined (see CMakeLists.txt)"
#endif

namespace st = hydra::stagetour;
namespace app = hydra::app;
namespace cli = hydra::cli;

namespace {

// A snare every quarter note for 16 measures, at Expert, with two Star Power
// phrases of four notes each so the engine has activations to place.
std::vector<uint8_t> snare_song_file() {
    stchart::Chart c;
    const int64_t quarter = stchart::kUsPerQuarter;
    for (int beat = 0; beat < 64; ++beat) c.notes[3].push_back({beat * quarter, stchart::kSnare});
    c.sp = {{8 * quarter, 12 * quarter}, {24 * quarter, 28 * quarter}};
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

// Writes an install folder's three song files under `folder`: a package whose
// one song, "song_a", holds `song`, stored plain (read it with the
// pass-through decryptor), and the two key-asset files the song's key comes
// from. The key asset's MD5 is the key reader's own answer, which the package
// then names.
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
    CHECK(app::game_from_word(app::kStageTourGameWord) == app::GameMode::StageTour);
    CHECK(app::game_from_word(app::kCloneHeroGameWord) == app::GameMode::CloneHero);
    CHECK_FALSE(app::game_from_word("guitarhero").has_value());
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
    const std::string folder = testtemp::temp_dir("stagetour_cli_install");
    const std::vector<uint8_t> song = snare_song_file();
    write_install(folder, song);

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

// hydra_replay opens the song through the install's package, scores the path
// a file names, and prices the song's stars under Stage Tour's rules. Every
// expected value is an owner's answer for the song analyzed in this process:
// analyze_chart for the paths, Path::totalscore and chart_base_score for the
// scores, star_cutoffs and path_stars for the stars.
TEST_CASE("stagetour cli: hydra_replay score on a test-written install prints the total analyze_chart returns") {
    const std::string folder = testtemp::temp_dir("stagetour_cli_replay_install");
    const std::vector<uint8_t> song_bytes = snare_song_file();
    write_install(folder, song_bytes);

    // The settings the sandboxed exe reads: the app's defaults.
    const app::Settings settings{};
    const hydra::Song song = st::read_stagetour_chart(song_bytes, settings.reading(), settings.rules,
                                                      hydra::fill_rule_for(settings.legacy_fills))
                                 .song;
    const hydra::HydraRecord rec = hydra::analyze_chart(song, settings.to_analysis_settings());
    REQUIRE_FALSE(rec.paths.empty());
    const hydra::Path& best = rec.best_path();

    const std::filesystem::path dir = hydra::os_path(testtemp::temp_dir("stagetour_cli_replay_run"));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::filesystem::path replay = cliproc::copy_tool(dir, HYDRA_REPLAY_EXE);
    cliproc::copy_tool_dlls(dir, HYDRA_REPLAY_EXE);

    // The paths the run scores, in the shape `score --path` reads.
    nlohmann::json doc;
    doc["paths"] = hydra::paths_json(rec.all_paths(), song.timing());
    const std::string paths_file = (dir / "paths.json").u8string();
    const std::string text = doc.dump();
    testtemp::write_bytes(paths_file, std::vector<uint8_t>(text.begin(), text.end()));
    const std::string out_file = (dir / "score.json").u8string();

    const cliproc::RunResult run = cliproc::run_exe(
        replay, {"score", "--game", std::string(app::kStageTourGameWord), "--song", "song_a", "--install", folder,
                 "--pass-through", "--path", paths_file, "--index", "0", "--out", out_file});
    INFO("score printed: " << run.output);
    REQUIRE(run.exit_code == 0);
    // The stream closes as soon as the file is parsed: an open stream shares
    // no delete access, so the folder's removal at the end would be refused.
    const nlohmann::json printed = [&] {
        std::ifstream in(hydra::os_path(out_file), std::ios::binary);
        REQUIRE(in);
        return nlohmann::json::parse(in);
    }();

    CHECK(printed["game"].get<std::string>() == app::kStageTourGameWord);
    CHECK(printed["final"]["total"].get<int64_t>() == best.totalscore());
    const hydra::StarCutoffs cutoffs = hydra::star_cutoffs(best, hydra::kStageTourRules);
    CHECK(printed["stars"]["chart_base_score"].get<int64_t>() == best.chart_base_score());
    CHECK(printed["stars"]["chart_base_score"].get<int64_t>() == printed["base_score"].get<int64_t>());
    REQUIRE(printed["stars"]["cutoffs"].size() == static_cast<size_t>(cutoffs.star_count));
    for (int k = 0; k < cutoffs.star_count; ++k)
        CHECK(printed["stars"]["cutoffs"][static_cast<size_t>(k)].get<int64_t>() ==
              cutoffs.cutoffs[static_cast<size_t>(k)]);
    // The best path, scored as itself, earns the stars the engine gives it.
    CHECK(printed["stars"]["earned"].get<int>() == hydra::path_stars(best, hydra::kStageTourRules));

    // A song id the package lacks is refused by name, and nothing is scored.
    const cliproc::RunResult missing = cliproc::run_exe(
        replay, {"score", "--game", std::string(app::kStageTourGameWord), "--song", "no_such_song", "--install",
                 folder, "--pass-through"});
    CHECK(missing.exit_code != 0);
    CHECK(missing.output.find("no_such_song") != std::string::npos);

    std::filesystem::remove_all(dir);
}
