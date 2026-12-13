// Opening one Stage Tour song by its text id. A Stage Tour song has no file of
// its own: it is an encrypted blob inside the game's package, named by the id
// the package index gives it. This is the one place a command-line tool goes
// from an install folder and an id to the decrypted song file that
// read_stagetour_chart (parse/stagetour_chart.h) reads. hydra_replay and
// hydra_batch both open songs through it.

#ifndef HYDRA_STAGETOUR_SONG_FILE_H
#define HYDRA_STAGETOUR_SONG_FILE_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/winstr.h"           // ByteSource
#include "stagetour/decryptor.h"   // Decryptor
#include "stagetour/install.h"     // InstallSearch
#include "stagetour/key_assets.h"  // KeyAssets
#include "stagetour/package.h"     // PackageIndex, PackageSong

namespace hydra::stagetour {

// The files Hydra reads from an install folder: the song package, the folder
// that holds the two key-asset files, the game's own decryptor DLL, and the
// game's own FMOD DLL, which only hydra_stcheck's sound check decodes through
// (tools/stcheck.cpp); the Preview never loads it. docs/stage-tour/README.md,
// "How Hydra will get the songs" and "The audio", names them.
struct InstallFiles {
    std::string package;        // songs.pac
    std::string data_folder;    // holds globalgamemanagers and resources.assets
    std::string decryptor_dll;  // AssetLoading.dll
    std::string fmod_dll;       // fmodstudio.dll
};

// The user's own install. With no `test_install_folder` (UTF-8), it is
// find_install (stagetour/install.h) on the Steam folder steam_folder
// (stagetour/steam_folder.h) reads; when Steam records no folder, the answer
// is not found, with steam_folder's reason. Only a test passes a folder,
// through app::PathOverrides (app::find_stage_tour_install).
//
// With a folder, the install is that folder, when it holds every file
// install_files names; otherwise the answer is not found, naming the folder or
// the first file missing. Its build id is the one Steam's app manifest
// records for it (steam_build_id_for_folder). A folder outside a Steam
// library has none, so its build id is a fingerprint of its GameAssembly.dll
// instead: the file's size and last-write time, which a game update changes.
// A folder with neither is not found. It reads files only.
InstallSearch find_user_install(std::string_view test_install_folder = {});

// The files' paths under the install folder `install_folder_utf8`
// (InstallSearch::folder). Nothing is read.
InstallFiles install_files(const std::string& install_folder_utf8);

// The index's song whose text id is `song_id`. Throws std::runtime_error,
// naming the id, when the index holds no such song.
const PackageSong& find_package_song(const PackageIndex& index, std::string_view song_id);

// The decrypted song file of the song `song_id`: the song found in `index`,
// its key asset found in `keys` by the MD5 the index names, and its chart blob
// decrypted through `decryptor`. Throws std::runtime_error naming the id when
// the index lacks the song or no key asset has its MD5, and whatever the
// decryptor throws.
std::vector<uint8_t> read_song_file(const PackageIndex& index, const KeyAssets& keys, Decryptor& decryptor,
                                    std::string_view song_id);

// The decrypted audio of the song `song_id`, its sound bank before decoding:
// found and keyed as read_song_file does, and decrypted whole through
// `decryptor`. Throws std::runtime_error naming the id when the index lacks the
// song or no key asset has its MD5, and whatever the decryptor throws.
std::vector<uint8_t> read_song_audio(const PackageIndex& index, const KeyAssets& keys, Decryptor& decryptor,
                                     std::string_view song_id);

// What an install holds that a read needs and that stays the same between
// reads: its files' paths, its package index and its key assets. Nothing in
// it holds a file open or a DLL loaded.
struct InstallIndex {
    InstallFiles files;
    PackageIndex index;
    KeyAssets keys;
};

// The install at `install_folder_utf8` (install_files): its package index and
// key assets, read now, with every file closed again when this returns. Throws
// std::runtime_error when a file cannot be read or the package is not one the
// game reads.
InstallIndex read_install_index(const std::string& install_folder_utf8);

// A song's audio read from an install a test opens itself. The app and every
// tool read an install through app::open_stage_tour_songs
// (app/stagetour_song.h), and so do the tests that read a song file or run an
// analysis; Decrypt is the one name every reader uses for how songs are
// decrypted.
class SongSource {
public:
    // How songs are decrypted. Dll is the install's own AssetLoading.dll.
    // PassThrough hands each blob back as the package holds it
    // (PassThroughDecryptor): for files a test wrote, which hold plain bytes.
    enum class Decrypt { Dll, PassThrough };

    // The install at `install_folder_utf8` (read_install_index). Throws what
    // read_install_index throws.
    SongSource(const std::string& install_folder_utf8, Decrypt decrypt);

    // read_song_audio on this install, through a package and a decryptor of
    // the kind `decrypt` names, both opened for this one read and closed after
    // it (with_package_open).
    std::vector<uint8_t> song_audio(std::string_view song_id) const;

private:
    InstallIndex install_;
    Decrypt decrypt_;
};

// Runs `use` with the install's package and a decryptor of the kind `decrypt`
// names, both opened for this one call and closed when it returns, so nothing
// of the game's stays open or loaded between calls. Throws what opening them
// throws, and whatever `use` throws.
void with_package_open(const InstallFiles& files, SongSource::Decrypt decrypt,
                       const std::function<void(const ByteSource& package, Decryptor& decryptor)>& use);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_SONG_FILE_H
