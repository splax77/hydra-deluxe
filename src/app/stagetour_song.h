// One Stage Tour song under the user's settings: finding the user's install,
// opening it once for the whole process (open_stage_tour_songs), picking a
// song the game lists, reading a song under a run's settings, and analyzing a
// library entry as a batch item. The app, hydra_replay, hydra_batch, the Path
// Builder, hydra_stcheck and hydra_bench all go through here, so a Stage Tour
// song reads the same in each of them.

#ifndef HYDRA_APP_STAGETOUR_SONG_H
#define HYDRA_APP_STAGETOUR_SONG_H

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "app/analysis.h"           // AnalysisSettings, ItemAnalyzer, ScanItem
#include "app/config.h"             // Settings
#include "app/stagetour_library.h"  // StageTourScan
#include "core/error_kind.h"     // KindedError
#include "parse/song.h"          // Song
#include "stagetour/install.h"   // InstallSearch
#include "stagetour/song_file.h" // Decrypt, InstallIndex

namespace hydra::app {

// The user's Stage Tour install: stagetour::find_user_install, the install
// Steam's library list names. A test's PathOverrides::stagetour_install_folder
// is searched in its place when set; this is that field's one reader.
stagetour::InstallSearch find_stage_tour_install();

// find_stage_tour_install's answer when it found an install. Throws
// std::runtime_error with the search's reason when it found none.
stagetour::InstallSearch require_stage_tour_install();

// Test seam, the one owner of how the main app and the Path Builder decrypt
// the Stage Tour install's songs. A test that wrote its own install sets
// PassThrough, because its files hold plain bytes; Dll, the install's own
// AssetLoading.dll, puts the user's back. Only tests set it. It also lets go of
// the install open_stage_tour_songs holds (release_stage_tour_songs): a GUI
// test run writes a new install into the same folder, under the same build id,
// before it sets this.
void set_stage_tour_decrypt_for_test(stagetour::Decrypt decrypt);

// The choice set_stage_tour_decrypt_for_test made. A caller reads it on its
// own thread, then hands the value to any worker.
stagetour::Decrypt stage_tour_decrypt();

// The sentence that refuses a song id the game does not list.
std::string unlisted_song_sentence(std::string_view song_id);

// The error that refuses a song id the game does not list. Its text is
// unlisted_song_sentence, and its kind (core/error_kind.h) makes
// app::plain_error show that text as the message (kind_sentence in
// app/user_messages.cpp says which kinds do and whether a details line goes
// under it).
KindedError unlisted_song_error(std::string_view song_id);

// The sentence that refuses a song id Stage Tour's saved library has no row
// for (app::save_scan_as_library writes the rows).
std::string unscanned_song_sentence(std::string_view song_id);

// The error that refuses a song id Stage Tour's saved library has no row for,
// or a library with no database file. Its text is unscanned_song_sentence, and
// its kind is unlisted_song_error's, so it shows the same way. The Path
// Builder's open throws it.
KindedError unscanned_song_error(std::string_view song_id);

// The entry in `entries` (a Stage Tour library scan's,
// app::scan_stage_tour_package) whose id is `song_id`, or null when the game
// lists no such song.
const ScanItem* find_listed_song(const std::vector<ScanItem>& entries, std::string_view song_id);

// The Stage Tour song in `file`, a decrypted song file
// (StageTourSongs::song_file), read under `settings`:
// read_stagetour_chart with the settings' reading, rules and fill rule.
Song read_stage_tour_song(const std::vector<uint8_t>& file, const AnalysisSettings& settings);

// A Stage Tour install read for songs, shared by every reader in the process.
// It keeps what was read once, the package index and the key assets
// (stagetour::read_install_index), and holds no game file open between reads:
// each read opens the package and loads the game's decryptor for that read and
// closes both after (stagetour::with_package_open). open_stage_tour_songs is
// the one place it is made.
class StageTourSongs {
public:
    StageTourSongs(const std::string& folder, stagetour::Decrypt decrypt, std::string build_id);
    StageTourSongs(const StageTourSongs&) = delete;
    StageTourSongs& operator=(const StageTourSongs&) = delete;

    // The decrypted song file of `song_id` (stagetour::read_song_file), under
    // the lock.
    std::vector<uint8_t> song_file(std::string_view song_id);

    // The decrypted audio of `song_id` (stagetour::read_song_audio), on a
    // decryptor of its own, so it takes no lock, as the Preview's audio read
    // took none before.
    std::vector<uint8_t> song_audio(std::string_view song_id) const;

    // The library listing (app::scan_stage_tour_package), under the lock.
    StageTourScan scan();

    // The package index and the key assets, read when the install was opened.
    const stagetour::PackageIndex& index() const { return install_.index; }
    const stagetour::KeyAssets& keys() const { return install_.keys; }

private:
    std::string build_id_;
    stagetour::Decrypt decrypt_;
    stagetour::InstallIndex install_;
    std::mutex lock_;  // one decrypting read at a time through this handle
};

// The install at `folder` (InstallSearch::folder), decrypted as `decrypt` says,
// under the build id `build_id` (InstallSearch::build_id). The first call reads
// its package index and key assets; every later call with the same three
// values returns the same handle, so those are read once while the process
// runs. A call with any other value reads that install and lets the old one go
// once its last holder drops it. Throws what stagetour::read_install_index
// throws; a failed open is not kept, so the next call tries again.
std::shared_ptr<StageTourSongs> open_stage_tour_songs(const std::string& folder,
                                                      stagetour::Decrypt decrypt,
                                                      const std::string& build_id);

// Lets go of the install open_stage_tour_songs holds; a holder keeps its own
// handle until it drops it.
void release_stage_tour_songs();

// What analyzes one entry of a Stage Tour run over `songs`
// (BatchCallbacks::analyze_item). The entry's id (ScanItem::md5) names its song
// in the package; its song file is read by StageTourSongs::song_file, then read
// by read_stage_tour_song and analyzed by analyze_chart. It keeps `songs`
// alive.
ItemAnalyzer stage_tour_item_analyzer(std::shared_ptr<StageTourSongs> songs);

}  // namespace hydra::app

#endif  // HYDRA_APP_STAGETOUR_SONG_H
