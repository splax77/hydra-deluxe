#include "stagetour/song_file.h"

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/strutil.h"  // equals_ci
#include "core/winstr.h"   // is_directory_utf8, list_dir
#include "stagetour/steam_folder.h"

namespace hydra::stagetour {

namespace {

// The game's own code, in the install folder's top level. A game update
// replaces it, so its size and last-write time stand in for a build id where
// Steam records none.
constexpr std::string_view kGameAssembly = "GameAssembly.dll";

// A test's install folder as an install: install_files' files must all be
// there.
InstallSearch find_install_in_folder(const std::string& folder) {
    if (!is_directory_utf8(folder))
        return InstallSearch::not_found("The folder " + folder + " was not found.");
    const InstallFiles files = install_files(folder);
    const std::string not_install = "The folder " + folder + " is not a Stage Tour install: ";
    if (!is_directory_utf8(files.data_folder))
        return InstallSearch::not_found(not_install + files.data_folder + " was not found.");
    for (const std::string* file : {&files.package, &files.decryptor_dll, &files.fmod_dll})
        if (!file_exists_utf8(*file))
            return InstallSearch::not_found(not_install + *file + " was not found.");

    InstallSearch out;
    out.folder = folder;
    out.build_id = steam_build_id_for_folder(folder);
    if (!out.build_id.empty()) return out;
    // Outside a Steam library: the fingerprint, from the folder listing's own
    // size and last-write time (DirEntry).
    for (const DirEntry& entry : list_dir(folder)) {
        if (entry.is_dir || !equals_ci(entry.name, kGameAssembly)) continue;
        out.build_id =
            std::string(kGameAssembly) + ":" + std::to_string(entry.size) + ":" + std::to_string(entry.mtime);
        return out;
    }
    return InstallSearch::not_found(not_install + join_folder(folder, std::string(kGameAssembly)) +
                                    " was not found.");
}

}  // namespace

InstallSearch find_user_install(std::string_view test_install_folder) {
    if (!test_install_folder.empty()) return find_install_in_folder(std::string(test_install_folder));
    const SteamFolderSearch steam = steam_folder();
    if (!steam.found()) return InstallSearch::not_found(steam.reason);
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

namespace {

// A decryptor of the kind `decrypt` names on the install's `files`. The
// pass-through one reads `package`, which must outlive it.
std::unique_ptr<Decryptor> open_decryptor(const InstallFiles& files, SongSource::Decrypt decrypt,
                                          const ByteSource& package) {
    if (decrypt == SongSource::Decrypt::PassThrough) return std::make_unique<PassThroughDecryptor>(package);
    return std::make_unique<DllDecryptor>(files.decryptor_dll, files.package);
}

}  // namespace

SongSource::SongSource(const std::string& install_folder_utf8, Decrypt decrypt)
    : files_(install_files(install_folder_utf8)), decrypt_(decrypt) {
    package_ = file_byte_source(files_.package);
    index_ = read_package_index_file(files_.package);
    keys_ = read_key_assets_files(files_.data_folder);
    decryptor_ = open_decryptor(files_, decrypt_, package_);
}

SongSource::~SongSource() = default;

std::vector<uint8_t> SongSource::song_file(std::string_view song_id) {
    return read_song_file(index_, keys_, *decryptor_, song_id);
}

std::vector<uint8_t> SongSource::song_audio(std::string_view song_id) const {
    // The read gets its own open of the package and its own decryptor, so
    // nothing of it is shared with song_file's.
    std::vector<uint8_t> out;
    with_package_open(files_, decrypt_, [&](const ByteSource&, Decryptor& decryptor) {
        out = read_song_audio(index_, keys_, decryptor, song_id);
    });
    return out;
}

InstallIndex read_install_index(const std::string& install_folder_utf8) {
    InstallIndex out;
    out.files = install_files(install_folder_utf8);
    out.index = read_package_index_file(out.files.package);
    out.keys = read_key_assets_files(out.files.data_folder);
    return out;
}

void with_package_open(const InstallFiles& files, SongSource::Decrypt decrypt,
                       const std::function<void(const ByteSource& package, Decryptor& decryptor)>& use) {
    const ByteSource package = file_byte_source(files.package);
    const std::unique_ptr<Decryptor> decryptor = open_decryptor(files, decrypt, package);
    use(package, *decryptor);
}

}  // namespace hydra::stagetour
