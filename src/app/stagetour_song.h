// One Stage Tour song under the user's settings: finding the user's install,
// picking a song the game lists, reading a song under a run's settings, and
// analyzing a library entry as a batch item. hydra_replay, hydra_batch and the
// Path Builder all go through here, so a Stage Tour song reads the same in
// each of them.

#ifndef HYDRA_APP_STAGETOUR_SONG_H
#define HYDRA_APP_STAGETOUR_SONG_H

#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "app/analysis.h"        // AnalysisSettings, ItemAnalyzer, ScanItem
#include "app/config.h"          // Settings
#include "core/error_kind.h"     // KindedError
#include "parse/song.h"          // Song
#include "stagetour/install.h"   // InstallSearch
#include "stagetour/song_file.h" // SongSource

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
// AssetLoading.dll, puts the user's back. Only tests set it.
void set_stage_tour_decrypt_for_test(stagetour::SongSource::Decrypt decrypt);

// The choice set_stage_tour_decrypt_for_test made. A caller reads it on its
// own thread, then hands the value to any worker.
stagetour::SongSource::Decrypt stage_tour_decrypt();

// The sentence that refuses a song id the game does not list.
std::string unlisted_song_sentence(std::string_view song_id);

// The error that refuses a song id the game does not list. Its text is
// unlisted_song_sentence, and its kind (core/error_kind.h) makes
// app::plain_error show that text as the message (kind_sentence in
// app/user_messages.cpp says which kinds do and whether a details line goes
// under it). The Path Builder's open throws it.
KindedError unlisted_song_error(std::string_view song_id);

// The entry in `entries` (a Stage Tour library scan's,
// app::scan_stage_tour_package) whose id is `song_id`, or null when the game
// lists no such song.
const ScanItem* find_listed_song(const std::vector<ScanItem>& entries, std::string_view song_id);

// The Stage Tour song in `file`, a decrypted song file
// (stagetour::SongSource::song_file), read under `settings`:
// read_stagetour_chart with the settings' reading, rules and fill rule.
Song read_stage_tour_song(const std::vector<uint8_t>& file, const AnalysisSettings& settings);

// What analyzes one entry of a Stage Tour run over `source`
// (BatchCallbacks::analyze_item). The entry's id (ScanItem::md5) names its song
// in the package. The song file is taken under `source_lock`, because every
// worker reads the package through the source's one decryptor; it is then read
// by read_stage_tour_song and analyzed by analyze_chart. `source` and
// `source_lock` must outlive the analyzer.
ItemAnalyzer stage_tour_item_analyzer(stagetour::SongSource& source, std::mutex& source_lock);

}  // namespace hydra::app

#endif  // HYDRA_APP_STAGETOUR_SONG_H
