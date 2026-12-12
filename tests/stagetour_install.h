// Writes made-up Stage Tour install folders for the tests to open through
// stagetour::SongSource: a package the test builds, or one holding one song,
// and the two game files its key comes from (stagetour_bytes.h and
// stagetour_chart_bytes.h build the bytes). Nothing here comes from the game
// (GC4).

#ifndef HYDRA_TESTS_STAGETOUR_INSTALL_H
#define HYDRA_TESTS_STAGETOUR_INSTALL_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/preview_source.h"  // audio_ms_of_chart_ms, kStageTourAudioOffsetMs
#include "app/preview_view.h"    // build_preview_base, last_drawn_note, last_note_ms
#include "core/rules.h"          // default_rules
#include "core/winstr.h"
#include "load_util.h"            // kTestFillRule
#include "parse/chart_reading.h"
#include "parse/stagetour_chart.h"  // read_stagetour_chart
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_chart_bytes.h"
#include "temp_util.h"

namespace stinstall {

// A package whose one song, "song_a", has `song_file` as both its chart blob
// and its audio blob, stored plain for the pass-through decryptor, and names
// `key_md5` as its key.
inline std::vector<uint8_t> package_with_song(const std::vector<uint8_t>& song_file,
                                              const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = hydra::stagetour::kPackageMagic;
    p.version = hydra::stagetour::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest = {'{', '}'};
    const int32_t length = static_cast<int32_t>(song_file.size());
    p.songs.push_back({"song_a", key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the blobs go
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    p.songs[0].chart.position = at;
    p.songs[0].audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// The audio length, in ms, that reaches `song_file`'s last note: the latest,
// over every difficulty the game's chart reader (stagetour::read_stagetour_chart)
// reads, of the Preview's last note (app::last_note_ms), moved from chart time
// into the audio's time by the Preview's sync rule (app::audio_ms_of_chart_ms
// with kStageTourAudioOffsetMs), and rounded up to whole ms, so it never
// ends before that note. 0 when the chart holds no note. Throws what the reader throws.
inline int64_t audio_ms_to_last_note(const std::vector<uint8_t>& song_file) {
    using hydra::Difficulty;
    double last = 0.0;
    for (Difficulty d : {Difficulty::Beginner, Difficulty::Easy, Difficulty::Medium, Difficulty::Hard,
                         Difficulty::Expert, Difficulty::ExpertPlus}) {
        hydra::ChartReading reading;
        reading.difficulty = d;
        const hydra::Song song =
            hydra::stagetour::read_stagetour_chart(song_file, reading, hydra::core::default_rules(),
                                                   hydra::kTestFillRule)
                .song;
        const hydra::app::PreviewScene scene = hydra::app::build_preview_base(song);
        if (hydra::app::last_drawn_note(scene) == nullptr) continue;
        // In parentheses: the GUI runners include Windows' headers first, whose max macro would take it.
        last = (std::max)(last, hydra::app::audio_ms_of_chart_ms(hydra::app::last_note_ms(scene),
                                                                 hydra::app::kStageTourAudioOffsetMs,
                                                                 song.timing().speed_ratio()));
    }
    return static_cast<int64_t>(std::ceil(last));
}

// One song a made-up manifest lists, by its id and the Song section's Name
// and Artist. `hidden`, when set, is written as the Chart section's Hidden
// flag; unset, the song has no Chart section.
struct ListedSong {
    std::string id;
    std::string name;
    std::string artist;
    std::optional<bool> hidden = std::nullopt;
};

// A manifest listing `songs`, each holding `song_file`. Each song's
// SongLength is the game's audio length, which the library scan reads
// (app/stagetour_library.cpp) and the Preview ends at; a real song's audio
// runs to its last note at least, so it is audio_ms_to_last_note.
inline std::string manifest_listing(const std::vector<ListedSong>& songs, const std::vector<uint8_t>& song_file) {
    const std::string length = std::to_string(audio_ms_to_last_note(song_file));
    std::string manifest = R"({"Songs": {)";
    for (size_t i = 0; i < songs.size(); ++i) {
        if (i > 0) manifest += ", ";
        manifest += "\"" + songs[i].id + R"(": {"Song": {"Name": ")" + songs[i].name + R"(", "Artist": ")" +
                    songs[i].artist + R"(", "SongLength": )" + length + "}";
        if (songs[i].hidden)
            manifest += std::string(R"(, "Chart": {"Hidden": )") + (*songs[i].hidden ? "true" : "false") + "}";
        manifest += "}";
    }
    return manifest + "}}";
}

// A package whose manifest text is `manifest` and which holds the songs
// `song_ids`, each with `song_file` as both its chart blob and its audio blob,
// stored plain for the pass-through decryptor. Everything names `key_md5` as
// its key. The manifest decides which of the held songs the game lists.
inline std::vector<uint8_t> package_with_manifest(const std::string& manifest,
                                                  const std::vector<std::string>& song_ids,
                                                  const std::vector<uint8_t>& song_file,
                                                  const stbytes::Bytes16& key_md5) {
    stbytes::Package p;
    p.magic = hydra::stagetour::kPackageMagic;
    p.version = hydra::stagetour::kPackageVersion;
    p.manifest_key_asset_md5 = key_md5;
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest.assign(manifest.begin(), manifest.end());
    const int32_t length = static_cast<int32_t>(song_file.size());
    for (const std::string& id : song_ids)
        p.songs.push_back({id, key_md5, {stbytes::bytes16(0x40), 0, length}, {stbytes::bytes16(0x50), 0, length}});
    // A blob's position does not change the index's size, so the blobs go
    // right after the index this writes.
    const int64_t at = static_cast<int64_t>(stbytes::package_bytes(p).size());
    for (stbytes::Song& s : p.songs) s.chart.position = s.audio.position = at;
    std::vector<uint8_t> out = stbytes::package_bytes(p);
    out.insert(out.end(), song_file.begin(), song_file.end());
    return out;
}

// testtemp::write_bytes, after making the file's folder: an install's files
// sit in folders the test has not made yet.
inline void write_in_new_folder(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories(hydra::os_path(path).parent_path());
    testtemp::write_bytes(path, bytes);
}

// A snare every quarter note for 16 measures, at Expert, with two Star Power
// phrases of four notes each. It has no fill, and Stage Tour takes fills only
// from the chart (GameRules::fill_source), so the best path never activates;
// a test that needs an activation writes its own fill.
inline std::vector<uint8_t> snare_song_file() {
    stchart::Chart c;
    const int64_t quarter = stchart::kUsPerQuarter;
    for (int beat = 0; beat < 64; ++beat) c.notes[3].push_back({beat * quarter, stchart::kSnare});
    c.sp = {{8 * quarter, 12 * quarter}, {24 * quarter, 28 * quarter}};
    return stchart::song_file(c);
}

// Writes an install folder's three song files under `folder`: the package
// `make_package` builds around `song_file`, and the two key-asset files. The key
// asset's MD5 is the key reader's own answer, handed to `make_package` for the
// package to name. It throws when the key reader finds other than one key
// asset, so the GUI test runners, which have no doctest, can use it too.
inline void write_install(const std::string& folder, const std::vector<uint8_t>& song_file,
                          const std::function<std::vector<uint8_t>(const std::vector<uint8_t>&,
                                                                   const stbytes::Bytes16&)>& make_package) {
    const std::vector<uint8_t> ggm = stbytes::globalgamemanagers_bytes({"songkey"}, {});
    const std::vector<uint8_t> res = stbytes::resources_assets_bytes({{"songkey", {9, 8, 7, 6}}}, 8);
    const hydra::stagetour::KeyAssets keys = hydra::stagetour::read_key_assets(ggm, res);
    if (keys.assets.size() != 1) {
        throw std::runtime_error("the made-up install's key files gave " + std::to_string(keys.assets.size()) +
                                 " key assets, not 1");
    }
    const hydra::stagetour::InstallFiles files = hydra::stagetour::install_files(folder);
    write_in_new_folder(files.package, make_package(song_file, keys.assets[0].md5));
    write_in_new_folder(hydra::join_folder(files.data_folder, "globalgamemanagers"), ggm);
    write_in_new_folder(hydra::join_folder(files.data_folder, "resources.assets"), res);
}

// write_install with package_with_song: one song, "song_a", holding `song`,
// stored plain (read it with the pass-through decryptor).
inline void write_install(const std::string& folder, const std::vector<uint8_t>& song) {
    write_install(folder, song, package_with_song);
}

}  // namespace stinstall

#endif
