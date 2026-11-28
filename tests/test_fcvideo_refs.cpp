// hydra_fcvideo's regression runner, end-screen block and album names
// (tools/fcvideo/refs.h, endscreen.h, album.h). No video is decoded and no
// program is started: each test writes the files the code reads.

#include "doctest.h"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "album.h"
#include "endscreen.h"
#include "refs.h"
#include "temp_util.h"

#include "core/winstr.h"

namespace {

void write_text(const std::string& path, const std::string& text) {
    testtemp::write_bytes(path, std::vector<uint8_t>(text.begin(), text.end()));
}

// A refs.json with one case per (name, video) pair, each expecting a loss
// count, so the runner has something it would compare.
std::string refs_file(const std::string& dir, const std::vector<std::pair<std::string, std::string>>& cases) {
    nlohmann::ordered_json doc;
    doc["cases"] = nlohmann::ordered_json::array();
    for (const auto& [name, video] : cases)
        doc["cases"].push_back({{"name", name}, {"video", video}, {"flags", nlohmann::ordered_json::array()},
                                {"losses", 1}});
    const std::string path = hydra::join_folder(dir, "refs.json");
    write_text(path, doc.dump());
    return path;
}

}  // namespace

TEST_CASE("refs fails a case whose video is missing, and never runs it") {
    const std::string dir = testtemp::temp_dir("fcvideo_refs_missing");
    const std::string missing = hydra::join_folder(dir, "no such video.mkv");
    const auto cases = fcvideo::load_refs(refs_file(dir, {{"gone", missing}}));
    int runs = 0;
    const auto results = fcvideo::run_refs(cases, {}, false, [&](const fcvideo::RefCase&, bool) {
        ++runs;
        return fcvideo::CaseRun{};
    });
    REQUIRE(results.size() == 1);
    CHECK_FALSE(results[0].pass);
    CHECK(results[0].why.find(missing) != std::string::npos);
    CHECK(runs == 0);
    CHECK_FALSE(fcvideo::all_passed(results));
    testtemp::remove_dir(dir);
}

TEST_CASE("refs fails a case whose run stops, carrying the reason") {
    const std::string dir = testtemp::temp_dir("fcvideo_refs_stop");
    // Any file that exists stands as the video: the runner below never reads it.
    const std::string video = hydra::join_folder(dir, "present.mkv");
    write_text(video, "x");
    const auto cases = fcvideo::load_refs(refs_file(dir, {{"stops", video}}));
    const auto results = fcvideo::run_refs(cases, {}, false, [](const fcvideo::RefCase&, bool) -> fcvideo::CaseRun {
        throw std::runtime_error("ffmpeg not found");
    });
    REQUIRE(results.size() == 1);
    CHECK_FALSE(results[0].pass);
    CHECK(results[0].why == "ffmpeg not found");
    testtemp::remove_dir(dir);
}

TEST_CASE("refs refuses a case name refs.json does not hold") {
    const std::string dir = testtemp::temp_dir("fcvideo_refs_name");
    const auto cases = fcvideo::load_refs(refs_file(dir, {{"one", hydra::join_folder(dir, "a.mkv")}}));
    CHECK_THROWS_AS(fcvideo::run_refs(cases, {"two"}, false,
                                      [](const fcvideo::RefCase&, bool) { return fcvideo::CaseRun{}; }),
                    std::runtime_error);
    testtemp::remove_dir(dir);
}

TEST_CASE("refs passes no case that holds no expected value") {
    fcvideo::RefCase c;
    c.name = "empty";
    fcvideo::CaseRun run;
    run.check = nlohmann::ordered_json::object();
    CHECK_FALSE(fcvideo::judge_case(c, run).pass);
    CHECK_FALSE(fcvideo::all_passed({}));
}

TEST_CASE("an end screen that was not read writes every field as unread") {
    fcvideo::EndScreen e;
    e.image = "frame.png";
    e.unread_reason = "winocr.ps1 exited 1";
    const auto j = fcvideo::end_screen_json(e);
    CHECK(j["status"] == "unread");
    CHECK(j["ocr_engine"] == "unread");
    CHECK(j["text"] == "unread");
    CHECK(j["lines"] == "unread");
}

TEST_CASE("album songs take their names from the song.ini beside the album chart") {
    const std::string root = testtemp::temp_dir("fcvideo_album_names");
    const std::string album = hydra::join_folder(root, "Album");
    const std::string closer = hydra::join_folder(root, "Second Near");
    const std::string farther = hydra::join_folder(root, "Second Far");
    const std::string first = hydra::join_folder(root, "First");
    for (const std::string& d : {album, closer, farther, first})
        std::filesystem::create_directories(hydra::os_path(d));
    write_text(hydra::join_folder(album, "song.ini"), "[song]\nname = The Album\ntrack = 1\n");
    write_text(hydra::join_folder(first, "song.ini"), "[song]\nname = Opener\ntrack = 1\n");
    write_text(hydra::join_folder(closer, "song.ini"), "[song]\nname = Near\ntrack = 2\nsong_length = 100500\n");
    write_text(hydra::join_folder(farther, "song.ini"), "[song]\nname = Far\ntrack = 2\nsong_length = 150000\n");

    std::vector<fcvideo::AlbumSong> songs(3);
    songs[0].number = 1;
    songs[0].end_ms = 90000;
    songs[1].number = 2;
    songs[1].start_ms = 90000;
    songs[1].end_ms = 190000;
    songs[2].number = 3;
    songs[2].start_ms = 190000;
    fcvideo::name_songs(songs, fcvideo::read_siblings(album));

    // The album chart's own song.ini is not a sibling, so track 1 is Opener.
    CHECK(songs[0].name == std::optional<std::string>("Opener"));
    // Song 2 lasts 100,000 ms; Near's song_length is the closer of the two.
    CHECK(songs[1].name == std::optional<std::string>("Near"));
    CHECK(songs[1].name_source == std::optional<std::string>(hydra::join_folder(closer, "song.ini")));
    // No chart claims track 3: no name is made up for it.
    CHECK_FALSE(songs[2].name.has_value());
    CHECK_FALSE(songs[2].name_note.empty());
    CHECK(fcvideo::album_json(songs)[2]["name"] == "unknown");
    testtemp::remove_dir(root);
}
