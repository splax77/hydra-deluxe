// hydra_fcvideo's end-screen block and album names (tools/fcvideo/endscreen.h,
// album.h). No video is read and no program is started: each test writes the
// files the code reads.

#include "doctest.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../tools/fcvideo/album.h"
#include "../tools/fcvideo/endscreen.h"
#include "audio_chart_fixtures.h"  // write_text_file
#include "temp_util.h"

#include "core/winstr.h"

using audiochart::write_text_file;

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
    write_text_file(hydra::join_folder(album, "song.ini"), "[song]\nname = The Album\ntrack = 1\n");
    write_text_file(hydra::join_folder(first, "song.ini"), "[song]\nname = Opener\ntrack = 1\n");
    write_text_file(hydra::join_folder(closer, "song.ini"), "[song]\nname = Near\ntrack = 2\nsong_length = 100500\n");
    write_text_file(hydra::join_folder(farther, "song.ini"), "[song]\nname = Far\ntrack = 2\nsong_length = 150000\n");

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
