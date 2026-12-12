// The Stage Tour library scan: the songs the game's own song list shows, read
// from the package's manifest, as library entries (store::ChartLibraryEntry)
// for Stage Tour's own database. The scan decrypts the manifest once and
// reads no chart: every field an entry holds is one the manifest states.
//
// The manifest is JSON (docs/stage-tour/README.md, "Metadata"). Its Songs
// object is keyed by the same text id the package index gives each song, and
// that id is the entry's chart id. Stage Tour's database is its own file
// (app::database_file_name), so no Stage Tour id reaches Clone Hero's tables.

#ifndef HYDRA_APP_STAGETOUR_LIBRARY_H
#define HYDRA_APP_STAGETOUR_LIBRARY_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/winstr.h"           // ByteSource
#include "stagetour/decryptor.h"   // Decryptor
#include "stagetour/key_assets.h"  // KeyAssets
#include "stagetour/package.h"     // PackageIndex
#include "store/record_store.h"    // ChartLibraryEntry

namespace hydra::app {

// The library entries the manifest `manifest_json` makes, one per song the
// game lists, in the package index's song order. A song is listed when its
// Chart section's Hidden flag is missing or false, as SongContainer.
// LoadManifest sorts songs into the list and the hidden rest. Each entry's
// id (ChartLibraryEntry::md5) is the song's text id; its title, artist and
// album are the Song section's Name, Artist and Album; its charter is the
// Chart section's Author; its stated length is the Song section's SongLength
// in ms, through stated_length_ms (app/song_length.h). A field the manifest
// leaves out reads as empty. The entry's path and root folder stay empty:
// discover_charts (app/analysis.h) is their owner, and it answers for Clone
// Hero's song folders only.
//
// Throws std::runtime_error with a plain message when the text is not JSON,
// has no Songs object, holds a field of the wrong kind, or lists a song the
// package index lacks: that song's chart could not be read.
std::vector<store::ChartLibraryEntry> stage_tour_library_entries(const std::vector<uint8_t>& manifest_json,
                                                                 const stagetour::PackageIndex& index);

// A song the game keeps off its list (its Chart section's Hidden flag is
// true), by its Song section's Name and Artist as the manifest states them.
struct HiddenSong {
    std::string title;
    std::string artist;
};

// The songs stage_tour_library_entries leaves out as hidden, in the package
// index's song order. Throws as stage_tour_library_entries does.
std::vector<HiddenSong> stage_tour_hidden_songs(const std::vector<uint8_t>& manifest_json,
                                                const stagetour::PackageIndex& index);

// The Artist the manifest gives every tutorial (the albums are "Stage Tour
// Tutorials - <instrument>"). The Game folder window counts the tutorials by
// it.
inline constexpr std::string_view kTutorialArtist = "Tutorial";

// The Game folder window's "In the library" line: `listed` songs, then what
// the library leaves out, read from `hidden`. The tutorials (kTutorialArtist)
// are counted; every other hidden song is named by its title, lower-cased,
// so the calibration track reads "the calibration track". With nothing
// hidden the line is the count alone.
std::string library_listed_line(size_t listed, const std::vector<HiddenSong>& hidden);

// What one scan of a package found: its entries, the songs it left out as
// hidden, and the results stamp its install's rows are written with
// (store::stage_tour_install_stamp).
struct StageTourScan {
    std::vector<store::ChartLibraryEntry> entries;
    std::vector<HiddenSong> hidden;
    std::string results_stamp;
};

// Scans the package `package`: reads its index, finds the manifest's key asset in `keys`, decrypts the manifest through
// `decryptor` and makes the entries with stage_tour_library_entries. Reads
// no chart. `steam_build_id` is the install's build id
// (stagetour::InstallSearch::build_id). Throws std::runtime_error when the
// build id is empty, when no key asset has the manifest's MD5, or when any
// step above throws.
StageTourScan scan_stage_tour_package(const ByteSource& package, const stagetour::KeyAssets& keys, stagetour::Decryptor& decryptor,
                                      std::string_view steam_build_id);

}  // namespace hydra::app

#endif  // HYDRA_APP_STAGETOUR_LIBRARY_H
