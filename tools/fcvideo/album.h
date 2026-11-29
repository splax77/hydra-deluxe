// The album split: where each song of a chart that holds a whole record
// begins, and what each song is called (owner-map row V-O19, which the tool
// owns: a fact about files). Song starts come from the chart's practice
// sections as `hydra_replay score` prints them; names come from the song.ini
// files of the charts that sit beside the album chart. The requirement is the
// video-tools README, "Album charts". Nothing here reads the audio, a chart
// file, or a name from anywhere but a file on disk.

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace fcvideo {

// One practice section as `hydra_replay score` writes it under "sections":
// its tick, its time in ms and the name Clone Hero shows for it.
struct ScoreSection {
    long long tick = 0;
    double ms = 0;
    std::string name;
};

// Reads the "sections" list of `hydra_replay score`'s JSON. Throws
// std::runtime_error when the list is missing or a section lacks a field.
std::vector<ScoreSection> sections_from_score(const nlohmann::json& score);

// One song of the split. `first_section` is the index into the sections of
// the section it starts at, empty for the first song when it starts before
// any section. `end_ms` is the next song's start, or the chart's end for the
// last song when the caller knows it.
struct AlbumSong {
    int number = 0;  // 1 for the first song
    double start_ms = 0;
    std::optional<double> end_ms;
    std::optional<size_t> first_section;
    std::optional<std::string> name;         // empty prints as unknown
    std::optional<std::string> name_source;  // the song.ini the name came from
    std::string name_note;                   // why there is no name, when there is none
};

// Where each song begins. A chart that holds one song gives one entry.
std::vector<AlbumSong> split_songs(const std::vector<ScoreSection>& sections, std::optional<double> chart_end_ms);

// What one neighbouring chart's song.ini says, as read.
struct SiblingIni {
    std::string path;  // the song.ini, UTF-8
    std::optional<std::string> name;
    std::optional<int> track;
    std::optional<double> song_length_ms;
};

// Reads the song.ini of every folder beside `album_folder` (its parent's
// other subfolders). A folder with no song.ini is left out.
std::vector<SiblingIni> read_siblings(const std::string& album_folder);

// Names each song from the siblings: track k names song k, and where two
// charts claim the same track the one whose song_length is closest to the
// song's own length wins. A song left without a name says why in name_note.
void name_songs(std::vector<AlbumSong>& songs, const std::vector<SiblingIni>& siblings);

// The JSON "album" list: one object per song, a missing value as null.
nlohmann::ordered_json album_json(const std::vector<AlbumSong>& songs);

}  // namespace fcvideo
