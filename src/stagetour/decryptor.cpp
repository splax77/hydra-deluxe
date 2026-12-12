#include "stagetour/decryptor.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "core/md5.h"

namespace hydra::stagetour {

// ---- reading a stream whole -------------------------------------------------

std::vector<uint8_t> read_whole_stream(AudioStream& stream, int32_t limit) {
    if (limit < 0) throw std::runtime_error("An audio blob's encrypted length is below zero.");
    const size_t cap = static_cast<size_t>(limit);
    std::vector<uint8_t> out;
    size_t piece = kFirstPieceRead;
    while (out.size() < cap) {
        const size_t at = out.size();
        const int ask = static_cast<int>(std::min(piece, cap - at));
        out.resize(at + static_cast<size_t>(ask));
        const int got = stream.read(static_cast<int>(at), out.data() + at, ask);
        if (got < 0 || got > ask)
            throw std::runtime_error("An audio read gave back " + std::to_string(got) + " bytes when " +
                                     std::to_string(ask) + " were asked for.");
        out.resize(at + static_cast<size_t>(got));
        if (got < ask) return out;  // a short read: the stream ends here
        piece = next_piece_read(piece);
    }
    uint8_t extra = 0;
    if (stream.read(limit, &extra, 1) != 0)
        throw std::runtime_error("An audio stream goes on past its blob's encrypted length of " +
                                 std::to_string(limit) + " bytes.");
    return out;
}

std::vector<uint8_t> Decryptor::audio(const PackageSong& song, const KeyAsset& key) {
    std::unique_ptr<AudioStream> stream = open_audio(song, key);
    return read_whole_stream(*stream, song.audio.cipher_length);
}

// ---- the id hash --------------------------------------------------------------

Md5 song_id_hash(const std::string& song_id) {
    for (char c : song_id) {
        if (static_cast<unsigned char>(c) > 0x7F)
            throw std::runtime_error("Song id " + song_id +
                                     " has a letter outside ASCII; how the game hashes such an id was not read.");
    }
    const std::string text = song_id + std::to_string(kPackageVersion);
    Md5Provider provider;
    Md5Hash hash(provider);
    hash.feed(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    return hash.digest();
}

Md5 manifest_iv() {
    const std::string text = "songs.manifest" + std::to_string(kPackageVersion);
    Md5Provider provider;
    Md5Hash hash(provider);
    hash.feed(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    return hash.digest();
}

namespace {

// The encrypted manifest's bytes as the package holds them. Throws when the
// package ends before the manifest does.
std::vector<uint8_t> manifest_bytes(const ByteSource& package, const PackageIndex& index) {
    if (index.manifest_length < 0) throw std::runtime_error("The package's manifest length is below zero.");
    std::vector<uint8_t> bytes = package.read(index.manifest_position, static_cast<size_t>(index.manifest_length));
    if (bytes.size() != static_cast<size_t>(index.manifest_length))
        throw std::runtime_error("The package ends before its manifest does.");
    return bytes;
}

}  // namespace

// ---- the pass-through decryptor ------------------------------------------------

namespace {

// The blob's bytes as the package holds them. Throws when the package ends
// before the blob does.
std::vector<uint8_t> blob_bytes(const ByteSource& package, const PackageBlob& blob, const std::string& id) {
    if (blob.position < 0 || blob.cipher_length < 0)
        throw std::runtime_error("Song " + id + ": a blob's position or length is below zero.");
    std::vector<uint8_t> bytes =
        package.read(static_cast<uint64_t>(blob.position), static_cast<size_t>(blob.cipher_length));
    if (bytes.size() != static_cast<size_t>(blob.cipher_length))
        throw std::runtime_error("Song " + id + ": the package ends before the blob does.");
    return bytes;
}

class PassThroughStream : public AudioStream {
public:
    PassThroughStream(const ByteSource& package, const PackageBlob& blob) : package_(package), blob_(blob) {}

    int read(int position, uint8_t* buffer, int count) override {
        if (position < 0 || count < 0) throw std::runtime_error("An audio read asked for a place below zero.");
        if (position >= blob_.cipher_length) return 0;
        const int n = std::min(count, blob_.cipher_length - position);
        std::vector<uint8_t> bytes =
            package_.read(static_cast<uint64_t>(blob_.position) + static_cast<uint64_t>(position),
                          static_cast<size_t>(n));
        std::copy(bytes.begin(), bytes.end(), buffer);
        return static_cast<int>(bytes.size());
    }

private:
    const ByteSource& package_;
    PackageBlob blob_;
};

}  // namespace

PassThroughDecryptor::PassThroughDecryptor(const ByteSource& package) : package_(package) {}

std::vector<uint8_t> PassThroughDecryptor::manifest(const PackageIndex& index, const KeyAsset&) {
    return manifest_bytes(package_, index);
}

std::vector<uint8_t> PassThroughDecryptor::chart(const PackageSong& song, const KeyAsset&) {
    return blob_bytes(package_, song.chart, song.id);
}

std::unique_ptr<AudioStream> PassThroughDecryptor::open_audio(const PackageSong& song, const KeyAsset&) {
    return std::make_unique<PassThroughStream>(package_, song.audio);
}

// ---- the real decryptor: the user's AssetLoading.dll ---------------------------

// The DLL's calls, as the game declares them (RebirthClient.Common.Song.
// AssetLoading) and the work folder's stdecrypt makes them. Windows x64 has one
// calling convention, so these plain pointers match the DLL's exports. A .NET
// bool is one byte, as a C++ bool is here; a .NET string marshalled as ANSI is
// a char pointer in the system code page.
struct DllDecryptor::Calls {
    void* (*open_package_file)(const char* path) = nullptr;
    void (*close_package_file)(void* file) = nullptr;
    void (*free_asset)(void* ptr, int len) = nullptr;
    bool (*decrypt)(uint8_t* buffer, int cipher_length, int* file_length, uint8_t* salt, uint8_t* iv,
                    uint8_t* xor_mask, uint8_t* asset_data, int asset_length, int package_magic,
                    int package_version, bool* cancellation) = nullptr;
    void* (*decrypt_fresh)(void* file_stream, int64_t position, int cipher_length, int* file_length,
                           uint8_t* salt, uint8_t* iv, uint8_t* xor_mask, uint8_t* asset_data,
                           int asset_length, int package_magic, int package_version,
                           bool* cancellation) = nullptr;
    void* (*init_reencryption_stream)(void* file_stream, int64_t position, int cipher_length, uint8_t* salt,
                                      uint8_t* iv, uint8_t* asset_data, int asset_length,
                                      const char* encryption_key, int key_length, int package_magic,
                                      int package_version, bool* cancellation) = nullptr;
    void (*close_reencryption)(void* reencryption) = nullptr;
    int (*read_reencryption)(void* reencryption, int* position, uint8_t* buffer, int count) = nullptr;
};

namespace {

// A UTF-8 path in the system's ANSI code page, as .NET marshals a string for
// a call declared CharSet.Ansi. Throws when the path holds a letter that code
// page lacks, rather than letting Windows swap in a look-alike.
std::string ansi_path(const std::string& utf8_path) {
    const std::wstring wide = win32_path(utf8_path);
    if (wide.empty()) return {};
    BOOL used_default = FALSE;
    const int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), static_cast<int>(wide.size()),
                                      nullptr, 0, nullptr, &used_default);
    if (n <= 0 || used_default)
        throw std::runtime_error("The path " + utf8_path +
                                 " has a letter this system's code page cannot spell, so the game's DLL cannot open it.");
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), static_cast<int>(wide.size()), out.data(), n,
                        nullptr, nullptr);
    return out;
}

// Every call into the game's DLL decryptor holds this, so two DllDecryptors
// (a replaced Preview reload still decrypting beside the next job, or the
// batch beside the Preview) never call the DLL together: nothing shows the DLL
// allows it. It is a leaf lock: no code runs under it but one DLL call, and
// the DLL never calls back, so it cannot wait on anything that waits on it.
// The batch's own lock around its source (src/cli/batch.cpp) is taken first
// and this one inside it, never the other way round.
std::mutex dll_call_lock;

class DllAudioStream : public AudioStream {
public:
    DllAudioStream(const DllDecryptor::Calls& calls, void* reencryption)
        : calls_(calls), reencryption_(reencryption) {}
    ~DllAudioStream() override {
        const std::lock_guard<std::mutex> hold(dll_call_lock);
        calls_.close_reencryption(reencryption_);
    }
    DllAudioStream(const DllAudioStream&) = delete;
    DllAudioStream& operator=(const DllAudioStream&) = delete;

    // The game's read callback hands the DLL a pointer to its own read place,
    // which its seek callback sets (BankSongAudio.ReadCallback and
    // SeekCallback). Hydra sets that place to `position` before each read, as
    // a seek would, so the answer does not hang on whether the DLL moves it.
    int read(int position, uint8_t* buffer, int count) override {
        int place = position;
        int got = 0;
        {
            const std::lock_guard<std::mutex> hold(dll_call_lock);
            got = calls_.read_reencryption(reencryption_, &place, buffer, count);
        }
        if (got == -1) throw std::runtime_error("ReadReencryption failed.");
        return got;
    }

private:
    const DllDecryptor::Calls& calls_;
    void* reencryption_;
};

}  // namespace

void* load_dll(const std::string& dll_path_utf8) {
    HMODULE module = LoadLibraryExW(win32_path(dll_path_utf8).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module)
        throw std::runtime_error("Could not load the game's DLL " + dll_path_utf8 + " (Windows error " +
                                 std::to_string(GetLastError()) + ").");
    return module;
}

void* dll_call_address(void* module, const char* name, const std::string& dll_path) {
    FARPROC p = GetProcAddress(static_cast<HMODULE>(module), name);
    if (!p) throw std::runtime_error("The game's DLL " + dll_path + " has no call named " + name + ".");
    return reinterpret_cast<void*>(p);
}

DllDecryptor::DllDecryptor(const std::string& dll_path_utf8, const std::string& package_path_utf8)
    : package_path_(package_path_utf8), calls_(std::make_unique<Calls>()) {
    HMODULE module = static_cast<HMODULE>(load_dll(dll_path_utf8));
    module_ = module;
    try {
        bind_call(module, "OpenPackageFile", &calls_->open_package_file, dll_path_utf8);
        bind_call(module, "ClosePackageFile", &calls_->close_package_file, dll_path_utf8);
        bind_call(module, "FreeAsset", &calls_->free_asset, dll_path_utf8);
        bind_call(module, "Decrypt", &calls_->decrypt, dll_path_utf8);
        bind_call(module, "DecryptFresh", &calls_->decrypt_fresh, dll_path_utf8);
        bind_call(module, "InitReencryptionStream", &calls_->init_reencryption_stream, dll_path_utf8);
        bind_call(module, "CloseReencryption", &calls_->close_reencryption, dll_path_utf8);
        bind_call(module, "ReadReencryption", &calls_->read_reencryption, dll_path_utf8);
        const std::string ansi = ansi_path(package_path_utf8);
        {
            const std::lock_guard<std::mutex> hold(dll_call_lock);
            package_ = calls_->open_package_file(ansi.c_str());
        }
        if (!package_)
            throw std::runtime_error("The game's DLL could not open the package " + package_path_utf8 + ".");
    } catch (...) {
        FreeLibrary(module);
        module_ = nullptr;
        throw;
    }
}

DllDecryptor::~DllDecryptor() {
    if (package_) {
        const std::lock_guard<std::mutex> hold(dll_call_lock);
        calls_->close_package_file(package_);
    }
    if (module_) FreeLibrary(static_cast<HMODULE>(module_));
}

// The game reads the encrypted manifest into a buffer, has Decrypt turn it
// into plain text in place, and cuts the buffer to the length Decrypt gives
// back (SongManager.LoadRoutine's LoadBuiltInPackageStream lambda). No xor
// mask is passed.
std::vector<uint8_t> DllDecryptor::manifest(const PackageIndex& index, const KeyAsset& key) {
    std::vector<uint8_t> bytes = manifest_bytes(file_byte_source(package_path_), index);
    Md5 iv = manifest_iv();
    Salt salt = index.manifest_salt;
    std::vector<uint8_t> asset = key.data;
    bool cancel = false;
    int length = 0;
    bool ok = false;
    {
        const std::lock_guard<std::mutex> hold(dll_call_lock);
        ok = calls_->decrypt(bytes.data(), static_cast<int>(bytes.size()), &length, salt.data(), iv.data(), nullptr,
                             asset.data(), static_cast<int>(asset.size()), static_cast<int>(kPackageMagic),
                             static_cast<int>(kPackageVersion), &cancel);
    }
    if (!ok) throw std::runtime_error("Decrypt could not decrypt the package's manifest.");
    if (length < 0 || static_cast<size_t>(length) > bytes.size())
        throw std::runtime_error("Decrypt gave a manifest length of " + std::to_string(length) + " for " +
                                 std::to_string(bytes.size()) + " encrypted bytes.");
    bytes.resize(static_cast<size_t>(length));
    return bytes;
}

std::vector<uint8_t> DllDecryptor::chart(const PackageSong& song, const KeyAsset& key) {
    Md5 id_hash = song_id_hash(song.id);
    Salt salt = song.chart.salt;
    std::vector<uint8_t> asset = key.data;
    bool cancel = false;
    int length = 0;
    // One hold for the whole fetch: the DLL's answer is read out and freed
    // under it.
    std::unique_lock<std::mutex> hold(dll_call_lock);
    void* p = calls_->decrypt_fresh(package_, song.chart.position, song.chart.cipher_length, &length, salt.data(),
                                    id_hash.data(), id_hash.data(), asset.data(), static_cast<int>(asset.size()),
                                    static_cast<int>(kPackageMagic), static_cast<int>(kPackageVersion), &cancel);
    if (!p) throw std::runtime_error("Song " + song.id + ": DecryptFresh gave back nothing for the chart.");
    std::vector<uint8_t> out;
    if (length > 0) {
        const uint8_t* bytes = static_cast<const uint8_t*>(p);
        out.assign(bytes, bytes + length);
    }
    calls_->free_asset(p, length);
    hold.unlock();
    if (length < 0)
        throw std::runtime_error("Song " + song.id + ": DecryptFresh gave a chart length below zero.");
    return out;
}

std::unique_ptr<AudioStream> DllDecryptor::open_audio(const PackageSong& song, const KeyAsset& key) {
    Md5 id_hash = song_id_hash(song.id);  // also refuses an id outside ASCII
    Salt salt = song.audio.salt;
    std::vector<uint8_t> asset = key.data;
    bool cancel = false;
    void* re = nullptr;
    {
        const std::lock_guard<std::mutex> hold(dll_call_lock);
        re = calls_->init_reencryption_stream(
            package_, song.audio.position, song.audio.cipher_length, salt.data(), id_hash.data(), asset.data(),
            static_cast<int>(asset.size()), song.id.c_str(), static_cast<int>(song.id.size()),
            static_cast<int>(kPackageMagic), static_cast<int>(kPackageVersion), &cancel);
    }
    if (!re) throw std::runtime_error("Song " + song.id + ": InitReencryptionStream gave back nothing for the audio.");
    return std::make_unique<DllAudioStream>(*calls_, re);
}

}  // namespace hydra::stagetour
