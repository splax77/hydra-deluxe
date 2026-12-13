#include "app/stagetour_song.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "app/stagetour_chart_store.h"  // the stored charts
#include "core/winstr.h"                // ByteSource, file_byte_source
#include "parse/stagetour_chart.h"      // read_stagetour_chart
#include "stagetour/package.h"          // kPackageVersion, PackageSong
#include "search/graph.h"           // fill_rule_for
#include "search/pather.h"          // analyze_chart

namespace hydra::app {

namespace {

stagetour::Decrypt g_stage_tour_decrypt = stagetour::Decrypt::Dll;

// The install open_stage_tour_songs holds, with the three values it was opened
// with. Guarded by its own lock, which an open holds while it reads, so two
// readers asking at once share one open.
struct HeldInstall {
    std::mutex lock;
    std::string folder;
    stagetour::Decrypt decrypt = stagetour::Decrypt::Dll;
    std::string build_id;
    std::shared_ptr<StageTourSongs> songs;
};

HeldInstall& held_install() {
    static HeldInstall held;
    return held;
}

}  // namespace

void set_stage_tour_decrypt_for_test(stagetour::Decrypt decrypt) {
    g_stage_tour_decrypt = decrypt;
    release_stage_tour_songs();
}

stagetour::Decrypt stage_tour_decrypt() { return g_stage_tour_decrypt; }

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

std::string unscanned_song_sentence(std::string_view song_id) {
    return "Hydra's Stage Tour library has no song with the id \"" + std::string(song_id) +
           "\" yet. Scan the library in Hydra to add it.";
}

KindedError unscanned_song_error(std::string_view song_id) {
    return KindedError(ErrorKind::AlreadyPlain, unscanned_song_sentence(song_id));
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
// analyze_chart.
AnalysisResult analyze_song_file(const std::vector<uint8_t>& file, const AnalysisSettings& settings,
                                 const std::function<void(float)>& on_progress) {
    Song song = read_stage_tour_song(file, settings);
    HydraRecord record = analyze_chart(song, settings, on_progress);
    return AnalysisResult{std::move(record), std::move(song)};
}

}  // namespace

StageTourSongs::StageTourSongs(const std::string& folder, stagetour::Decrypt decrypt,
                               std::string build_id)
    : build_id_(std::move(build_id)), decrypt_(decrypt), install_(stagetour::read_install_index(folder)) {}

namespace {

// The chart blob's bytes as `package` holds them at `song.chart`, encrypted.
// Throws std::runtime_error naming the song when the blob's numbers are below
// zero or the package ends before the blob does.
std::vector<uint8_t> encrypted_chart(const ByteSource& package, const stagetour::PackageSong& song) {
    if (song.chart.position < 0 || song.chart.cipher_length < 0)
        throw std::runtime_error("Song " + song.id + ": its chart's position or length is below zero.");
    std::vector<uint8_t> bytes =
        package.read(static_cast<uint64_t>(song.chart.position), static_cast<size_t>(song.chart.cipher_length));
    if (bytes.size() != static_cast<size_t>(song.chart.cipher_length))
        throw std::runtime_error("Song " + song.id + ": the package ends before its chart does.");
    return bytes;
}

// The fingerprint of `song`'s chart as `package` holds it now, read the way
// `decrypt` says.
std::string chart_fingerprint(const ByteSource& package, const stagetour::PackageSong& song,
                              stagetour::Decrypt decrypt) {
    return stage_tour_chart_fingerprint(song, stagetour::kPackageVersion, encrypted_chart(package, song), decrypt);
}

}  // namespace

void StageTourSongs::with_decryptor(
    const std::function<void(const ByteSource& package, stagetour::Decryptor& decryptor)>& use) const {
    stagetour::with_package_open(install_.files, decrypt_,
                                 [&](const ByteSource& package, stagetour::Decryptor& decryptor) {
                                     ++decryptor_opens_;  // counted once the open has worked
                                     use(package, decryptor);
                                 });
}

std::vector<uint8_t> StageTourSongs::song_file(std::string_view song_id) {
    const std::lock_guard<std::mutex> hold(lock_);
    const stagetour::PackageSong& song = stagetour::find_package_song(install_.index, song_id);
    const std::string folder = stage_tour_chart_folder();
    std::string fingerprint;
    {
        // The package as a plain file, closed again before anything else.
        const ByteSource package = file_byte_source(install_.files.package);
        fingerprint = chart_fingerprint(package, song, decrypt_);
    }
    if (std::optional<std::vector<uint8_t>> stored = read_stored_stage_tour_chart(folder, fingerprint))
        return std::move(*stored);

    // New, changed, or its stored copy is missing or unreadable.
    std::vector<uint8_t> out;
    with_decryptor([&](const ByteSource& package, stagetour::Decryptor& decryptor) {
        out = stagetour::read_song_file(install_.index, install_.keys, decryptor, song_id);
        ++charts_decrypted_;
        // From the package this decrypt read, so the copy is named by the
        // bytes it was made from.
        fingerprint = chart_fingerprint(package, song, decrypt_);
    });
    store_stage_tour_chart(folder, fingerprint, song.id, out);
    return out;
}

std::vector<uint8_t> StageTourSongs::song_audio(std::string_view song_id) const {
    std::vector<uint8_t> out;
    with_decryptor([&](const ByteSource&, stagetour::Decryptor& decryptor) {
        out = stagetour::read_song_audio(install_.index, install_.keys, decryptor, song_id);
    });
    return out;
}

StageTourScan StageTourSongs::scan() {
    const std::lock_guard<std::mutex> hold(lock_);
    const std::string folder = stage_tour_chart_folder();
    StageTourScan out;
    with_decryptor([&](const ByteSource& package, stagetour::Decryptor& decryptor) {
        out = scan_stage_tour_package(package, install_.keys, decryptor, build_id_);
        std::set<std::string> current;
        for (const stagetour::PackageSong& song : install_.index.songs) {
            try {
                const std::string fingerprint = chart_fingerprint(package, song, decrypt_);
                current.insert(fingerprint);
                if (read_stored_stage_tour_chart(folder, fingerprint)) continue;
                const std::vector<uint8_t> file =
                    stagetour::read_song_file(install_.index, install_.keys, decryptor, song.id);
                ++charts_decrypted_;
                store_stage_tour_chart(folder, fingerprint, song.id, file);
            } catch (const std::exception&) {
                // Left unstored: song_file decrypts it on its next read and
                // throws there, as a read did before the store.
            }
        }
        remove_stale_stage_tour_charts(folder, current);
    });
    return out;
}

std::shared_ptr<StageTourSongs> open_stage_tour_songs(const std::string& folder,
                                                      stagetour::Decrypt decrypt,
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
