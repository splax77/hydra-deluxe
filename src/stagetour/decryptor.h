// Decrypting Stage Tour's manifest and a song's chart and audio. The cipher sits inside the
// game's own AssetLoading.dll, which a code protector keeps unreadable, so
// Hydra never decrypts by itself: it loads the user's own copy of that DLL
// from their install and makes the calls the game makes, with the arguments
// the game passes (docs/stage-tour/README.md, "Decryption"). Hydra ships no
// copy of the DLL.
//
// One interface, two implementations. DllDecryptor is the real one. The
// pass-through one hands back each blob's bytes as the package holds them, so
// a test can send its own bytes through the same interface.

#ifndef HYDRA_STAGETOUR_DECRYPTOR_H
#define HYDRA_STAGETOUR_DECRYPTOR_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/winstr.h"           // ByteSource
#include "stagetour/key_assets.h"  // KeyAsset
#include "stagetour/package.h"     // PackageSong, Md5

namespace hydra::stagetour {

// One song's audio, opened for reading in pieces. The game reads it the same
// way: FMOD asks its read callback for bytes, and the callback asks the DLL
// (BankSongAudio.ReadCallback).
class AudioStream {
public:
    virtual ~AudioStream() = default;
    // Up to `count` decrypted bytes starting at byte `position` of the stream,
    // into `buffer`. Returns how many it wrote. Fewer than `count` means the
    // stream ends there, as the game's read callback takes it. Throws
    // std::runtime_error when the read fails.
    virtual int read(int position, uint8_t* buffer, int count) = 0;
};

// Every byte of `stream`, read from its start in pieces sized as
// next_piece_read (core/winstr.h) sizes them, until a read comes back short.
// `limit` caps how many bytes are asked for in all, so the read always ends;
// callers pass the blob's encrypted length. A stream that has not ended by
// `limit` is checked for one more byte, and throws std::runtime_error when it
// has one, so a stream longer than its blob is never cut short in silence.
std::vector<uint8_t> read_whole_stream(AudioStream& stream, int32_t limit);

// The blob's encrypted bytes as `package` holds them, whole. `id` is the
// song's id, named in what is thrown. Throws std::runtime_error when the
// blob's position or length is below zero, or the package ends before the
// blob does.
std::vector<uint8_t> blob_bytes(const ByteSource& package, const PackageBlob& blob, const std::string& id);

class Decryptor {
public:
    virtual ~Decryptor() = default;

    // The package's manifest, decrypted whole: the JSON text the game hands to
    // its JSON reader (SongContainer.LoadSongs parses all of it). `index`
    // says where the encrypted manifest sits and which salt it takes; `key` is
    // the asset whose MD5 the header names (index.manifest_key_asset_md5).
    // Throws std::runtime_error when decrypting fails.
    virtual std::vector<uint8_t> manifest(const PackageIndex& index, const KeyAsset& key) = 0;

    // The song's chart blob, decrypted whole: a song file (STSG). `key` is the
    // song's key asset (song_key_assets). Throws std::runtime_error, naming
    // the song, when decrypting fails.
    virtual std::vector<uint8_t> chart(const PackageSong& song, const KeyAsset& key) = 0;

    // The song's audio blob, opened for reading in pieces. The stream must not
    // outlive this decryptor. Throws std::runtime_error, naming the song, when
    // it cannot be opened.
    virtual std::unique_ptr<AudioStream> open_audio(const PackageSong& song, const KeyAsset& key) = 0;

    // The song's whole decrypted audio stream in memory: open_audio, then
    // read_whole_stream up to the audio blob's encrypted length.
    std::vector<uint8_t> audio(const PackageSong& song, const KeyAsset& key);
};

// The pass-through decryptor, for tests: each blob comes back as the package
// holds it, unchanged. `package` must outlive the decryptor.
class PassThroughDecryptor : public Decryptor {
public:
    explicit PassThroughDecryptor(const ByteSource& package);
    std::vector<uint8_t> manifest(const PackageIndex& index, const KeyAsset& key) override;
    std::vector<uint8_t> chart(const PackageSong& song, const KeyAsset& key) override;
    std::unique_ptr<AudioStream> open_audio(const PackageSong& song, const KeyAsset& key) override;

private:
    const ByteSource& package_;
};

// The real decryptor: the user's own AssetLoading.dll, loaded from
// `dll_path_utf8`, with the package at `package_path_utf8` opened through the
// DLL's OpenPackageFile, as the game opens it. Throws std::runtime_error with a
// plain message when the DLL cannot be loaded, lacks one of the calls, or
// cannot open the package. Windows x64 only, as the DLL is.
class DllDecryptor : public Decryptor {
public:
    DllDecryptor(const std::string& dll_path_utf8, const std::string& package_path_utf8);
    ~DllDecryptor() override;
    DllDecryptor(const DllDecryptor&) = delete;
    DllDecryptor& operator=(const DllDecryptor&) = delete;

    std::vector<uint8_t> manifest(const PackageIndex& index, const KeyAsset& key) override;
    std::vector<uint8_t> chart(const PackageSong& song, const KeyAsset& key) override;
    std::unique_ptr<AudioStream> open_audio(const PackageSong& song, const KeyAsset& key) override;

    struct Calls;  // the DLL's entry points, defined in decryptor.cpp

private:
    std::string package_path_;  // UTF-8; the manifest's bytes are read from it
    void* module_ = nullptr;   // the loaded DLL (an HMODULE)
    void* package_ = nullptr;  // OpenPackageFile's handle
    std::unique_ptr<Calls> calls_;
};

// The 16 bytes the game passes as a song's iv, and as the chart's xor mask:
// the MD5 of the song id and the package version, as ASCII text
// (docs/stage-tour/README.md, "Decryption"). Throws std::runtime_error for an
// id with a byte outside ASCII: how the game hashes such an id was not read.
Md5 song_id_hash(const std::string& song_id);

// The 16 bytes the game passes as the manifest's iv: the MD5 of the text
// "songs.manifest" and the package version, as ASCII. The text is the game's
// string literal at 0x7BA2F20 (the il2cpp dump's stringliteral.json); the
// decompiler's symbol for it, Str_songs_manifest, spells its dot as an
// underscore, and an iv made from that spelling garbles the manifest's first
// 16 bytes.
Md5 manifest_iv();

// Loads the game's own DLL at `dll_path_utf8` and returns its HMODULE. Throws
// std::runtime_error naming the DLL and the Windows error when it cannot be
// loaded. The one place a game DLL is loaded: DllDecryptor and FmodDecoder both
// load through it.
void* load_dll(const std::string& dll_path_utf8);

// The address of the call `name` in the loaded DLL `module` (an HMODULE) that
// was read from `dll_path`. Throws std::runtime_error naming the DLL and the
// call when the DLL has none. The one place a game DLL's call is looked up:
// DllDecryptor and FmodDecoder both bind through bind_call.
void* dll_call_address(void* module, const char* name, const std::string& dll_path);

// Points `*slot`, a pointer to a function pointer, at the call `name`.
template <typename Fn>
void bind_call(void* module, const char* name, Fn* slot, const std::string& dll_path) {
    *slot = reinterpret_cast<Fn>(dll_call_address(module, name, dll_path));
}

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_DECRYPTOR_H
