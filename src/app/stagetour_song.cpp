#include "app/stagetour_song.h"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

#include "parse/stagetour_chart.h"  // read_stagetour_chart
#include "search/graph.h"           // fill_rule_for
#include "search/pather.h"          // analyze_chart

namespace hydra::app {

namespace {

stagetour::SongSource::Decrypt g_stage_tour_decrypt = stagetour::SongSource::Decrypt::Dll;

// The install open_stage_tour_songs holds, with the three values it was opened
// with. Guarded by its own lock, which an open holds while it reads, so two
// readers asking at once share one open.
struct HeldInstall {
    std::mutex lock;
    std::string folder;
    stagetour::SongSource::Decrypt decrypt = stagetour::SongSource::Decrypt::Dll;
    std::string build_id;
    std::shared_ptr<StageTourSongs> songs;
};

HeldInstall& held_install() {
    static HeldInstall held;
    return held;
}

}  // namespace

void set_stage_tour_decrypt_for_test(stagetour::SongSource::Decrypt decrypt) {
    g_stage_tour_decrypt = decrypt;
    release_stage_tour_songs();
}

stagetour::SongSource::Decrypt stage_tour_decrypt() { return g_stage_tour_decrypt; }

stagetour::InstallSearch find_stage_tour_install() {
    return stagetour::find_user_install(path_overrides().stagetour_install_folder);
}

stagetour::InstallSearch require_stage_tour_install() {
    stagetour::InstallSearch found = find_stage_tour_install();
    if (!found.found()) throw std::runtime_error(found.reason);
    return found;
}

std::string unlisted_song_sentence(std::string_view song_id) {
    return "The game lists no song with the id \"" + std::string(song_id) + "\".";
}

KindedError unlisted_song_error(std::string_view song_id) {
    return KindedError(ErrorKind::AlreadyPlain, unlisted_song_sentence(song_id));
}

const ScanItem* find_listed_song(const std::vector<ScanItem>& entries, std::string_view song_id) {
    const auto it = std::find_if(entries.begin(), entries.end(),
                                 [&](const ScanItem& e) { return e.md5 == song_id; });
    return it == entries.end() ? nullptr : &*it;
}

Song read_stage_tour_song(const std::vector<uint8_t>& file, const AnalysisSettings& settings) {
    return stagetour::read_stagetour_chart(file, settings.reading(), settings.rules,
                                           fill_rule_for(settings.legacy_fills))
        .song;
}

namespace {

// An entry's analysis from its decrypted song file: read_stage_tour_song, then
// analyze_chart. Both analyzers below end here.
AnalysisResult analyze_song_file(const std::vector<uint8_t>& file, const AnalysisSettings& settings,
                                 const std::function<void(float)>& on_progress) {
    Song song = read_stage_tour_song(file, settings);
    HydraRecord record = analyze_chart(song, settings, on_progress);
    return AnalysisResult{std::move(record), std::move(song)};
}

}  // namespace

ItemAnalyzer stage_tour_item_analyzer(stagetour::SongSource& source, std::mutex& source_lock) {
    return [&source, &source_lock](const ScanItem& item, const AnalysisSettings& settings,
                                   const std::function<void(float)>& on_progress) {
        std::vector<uint8_t> file;
        {
            const std::lock_guard<std::mutex> hold(source_lock);
            file = source.song_file(item.md5);
        }
        return analyze_song_file(file, settings, on_progress);
    };
}

StageTourSongs::StageTourSongs(const std::string& folder, stagetour::SongSource::Decrypt decrypt,
                               std::string build_id)
    : build_id_(std::move(build_id)), decrypt_(decrypt), install_(stagetour::read_install_index(folder)) {}

std::vector<uint8_t> StageTourSongs::song_file(std::string_view song_id) {
    const std::lock_guard<std::mutex> hold(lock_);
    std::vector<uint8_t> out;
    stagetour::with_package_open(install_.files, decrypt_,
                                 [&](const ByteSource&, stagetour::Decryptor& decryptor) {
                                     out = stagetour::read_song_file(install_.index, install_.keys, decryptor,
                                                                     song_id);
                                 });
    return out;
}

std::vector<uint8_t> StageTourSongs::song_audio(std::string_view song_id) const {
    std::vector<uint8_t> out;
    stagetour::with_package_open(install_.files, decrypt_,
                                 [&](const ByteSource&, stagetour::Decryptor& decryptor) {
                                     out = stagetour::read_song_audio(install_.index, install_.keys, decryptor,
                                                                      song_id);
                                 });
    return out;
}

StageTourScan StageTourSongs::scan() {
    const std::lock_guard<std::mutex> hold(lock_);
    StageTourScan out;
    stagetour::with_package_open(install_.files, decrypt_,
                                 [&](const ByteSource& package, stagetour::Decryptor& decryptor) {
                                     out = scan_stage_tour_package(package, install_.keys, decryptor, build_id_);
                                 });
    return out;
}

std::shared_ptr<StageTourSongs> open_stage_tour_songs(const std::string& folder,
                                                      stagetour::SongSource::Decrypt decrypt,
                                                      const std::string& build_id) {
    HeldInstall& held = held_install();
    const std::lock_guard<std::mutex> hold(held.lock);
    if (held.songs && held.folder == folder && held.decrypt == decrypt && held.build_id == build_id)
        return held.songs;
    // Another install: the old one goes once its last holder drops it.
    held.songs.reset();
    auto songs = std::make_shared<StageTourSongs>(folder, decrypt, build_id);
    held.folder = folder;
    held.decrypt = decrypt;
    held.build_id = build_id;
    held.songs = songs;
    return songs;
}

void release_stage_tour_songs() {
    HeldInstall& held = held_install();
    const std::lock_guard<std::mutex> hold(held.lock);
    held.songs.reset();
}

ItemAnalyzer stage_tour_item_analyzer(std::shared_ptr<StageTourSongs> songs) {
    return [songs = std::move(songs)](const ScanItem& item, const AnalysisSettings& settings,
                                      const std::function<void(float)>& on_progress) {
        return analyze_song_file(songs->song_file(item.md5), settings, on_progress);
    };
}

}  // namespace hydra::app
