#include "stagetour/song_file.h"

#include <stdexcept>
#include <utility>

#include "stagetour/steam_folder.h"

namespace hydra::stagetour {

InstallSearch find_user_install() {
    const SteamFolderSearch steam = steam_folder();
    if (!steam.found()) {
        InstallSearch none;
        none.reason = steam.reason;
        return none;
    }
    return find_install(steam.folder);
}

InstallFiles install_files(const std::string& install_folder_utf8) {
    const std::string data = join_folder(install_folder_utf8, "StageTour_Data");
    InstallFiles out;
    out.package = join_folder(join_folder(data, "StreamingAssets"), "songs.pac");
    out.data_folder = data;
    const std::string plugins = join_folder(join_folder(data, "Plugins"), "x86_64");
    out.decryptor_dll = join_folder(plugins, "AssetLoading.dll");
    out.fmod_dll = join_folder(plugins, "fmodstudio.dll");
    return out;
}

const PackageSong& find_package_song(const PackageIndex& index, std::string_view song_id) {
    for (const PackageSong& song : index.songs)
        if (song.id == song_id) return song;
    throw std::runtime_error("The game's song package holds no song with the id \"" + std::string(song_id) + "\".");
}

namespace {

// The key asset that decrypts `song`, found in `keys` by the MD5 the index
// names. `song_id` is only for the message.
const KeyAsset& song_key(const KeyAssets& keys, const PackageSong& song, std::string_view song_id) {
    const KeyAsset* key = find_key_asset(keys, song.key_asset_md5);
    if (key == nullptr)
        throw std::runtime_error("None of the game's key assets decrypts the song \"" + std::string(song_id) + "\".");
    return *key;
}

}  // namespace

std::vector<uint8_t> read_song_file(const PackageIndex& index, const KeyAssets& keys, Decryptor& decryptor,
                                    std::string_view song_id) {
    const PackageSong& song = find_package_song(index, song_id);
    return decryptor.chart(song, song_key(keys, song, song_id));
}

std::vector<uint8_t> read_song_audio(const PackageIndex& index, const KeyAssets& keys, Decryptor& decryptor,
                                     std::string_view song_id) {
    const PackageSong& song = find_package_song(index, song_id);
    return decryptor.audio(song, song_key(keys, song, song_id));
}

SongSource::SongSource(const std::string& install_folder_utf8, Decrypt decrypt) {
    const InstallFiles files = install_files(install_folder_utf8);
    package_ = file_byte_source(files.package);
    index_ = read_package_index_file(files.package);
    keys_ = read_key_assets_files(files.data_folder);
    if (decrypt == Decrypt::PassThrough)
        decryptor_ = std::make_unique<PassThroughDecryptor>(package_);
    else
        decryptor_ = std::make_unique<DllDecryptor>(files.decryptor_dll, files.package);
}

SongSource::~SongSource() = default;

std::vector<uint8_t> SongSource::song_file(std::string_view song_id) {
    return read_song_file(index_, keys_, *decryptor_, song_id);
}

std::vector<uint8_t> SongSource::song_audio(std::string_view song_id) {
    return read_song_audio(index_, keys_, *decryptor_, song_id);
}

}  // namespace hydra::stagetour
