// Builds made-up Stage Tour files in memory, for the tests to hand to the real
// readers: a song package (songs.pac) and the two game files that hold the key
// assets (globalgamemanagers and resources.assets). Nothing here comes from
// the game; every byte is one a test chose (GC4: no Stage Tour data in the
// repo). The layouts are the ones src/stagetour/package.h and key_assets.h
// name as their sources.

#ifndef HYDRA_TESTS_STAGETOUR_BYTES_H
#define HYDRA_TESTS_STAGETOUR_BYTES_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bytes_util.h"

namespace stbytes {

using Bytes16 = std::array<uint8_t, 16>;

// Sixteen bytes counting up from `first`, so each salt or hash a test writes
// differs from the others.
inline Bytes16 bytes16(uint8_t first) {
    Bytes16 out{};
    for (size_t i = 0; i < out.size(); ++i) out[i] = static_cast<uint8_t>(first + i);
    return out;
}

inline void put_bytes(std::vector<uint8_t>& out, const uint8_t* p, size_t n) {
    out.insert(out.end(), p, p + n);
}
inline void put_bytes(std::vector<uint8_t>& out, const Bytes16& b) { put_bytes(out, b.data(), b.size()); }
inline void put_text(std::vector<uint8_t>& out, const std::string& s) {
    put_bytes(out, reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

// A string as .NET's BinaryWriter writes one: its byte length in 7-bit
// groups, lowest first, then its bytes.
inline void put_string7(std::vector<uint8_t>& out, const std::string& s) {
    uint32_t n = static_cast<uint32_t>(s.size());
    while (n >= 0x80) {
        out.push_back(static_cast<uint8_t>(n | 0x80));
        n >>= 7;
    }
    out.push_back(static_cast<uint8_t>(n));
    put_text(out, s);
}

// Zero bytes until the size is a multiple of four.
inline void pad4(std::vector<uint8_t>& out) {
    while (out.size() % 4 != 0) out.push_back(0);
}

// ---- songs.pac -------------------------------------------------------------

struct Blob {
    Bytes16 salt{};
    int64_t position = 0;
    int32_t cipher_length = 0;
};

struct Song {
    std::string id;
    Bytes16 key_asset_md5{};
    Blob chart;
    Blob audio;
};

struct Package {
    uint32_t magic = 0;
    uint32_t version = 0;
    Bytes16 manifest_key_asset_md5{};
    Bytes16 manifest_salt{};
    std::vector<uint8_t> manifest;  // stands in for the encrypted manifest
    std::vector<Song> songs;
};

inline void put_blob(std::vector<uint8_t>& out, const Blob& b) {
    put_bytes(out, b.salt);
    testbytes::put_u64(out, static_cast<uint64_t>(b.position));
    testbytes::put_u32(out, static_cast<uint32_t>(b.cipher_length));
}

// The header, the manifest and the index, in the order the game reads them.
// No chart or audio bytes follow: the index is all a package reader reads.
inline std::vector<uint8_t> package_bytes(const Package& p) {
    std::vector<uint8_t> out;
    testbytes::put_u32(out, p.magic);
    testbytes::put_u32(out, p.version);
    put_bytes(out, p.manifest_key_asset_md5);
    put_bytes(out, p.manifest_salt);
    testbytes::put_u32(out, p.manifest.size());
    put_bytes(out, p.manifest.data(), p.manifest.size());
    testbytes::put_u32(out, p.songs.size());
    for (const Song& s : p.songs) {
        put_string7(out, s.id);
        put_bytes(out, s.key_asset_md5);
        put_blob(out, s.chart);
        put_blob(out, s.audio);
    }
    return out;
}

// ---- globalgamemanagers and resources.assets -------------------------------

// A stored string as the two Unity files hold one: its length, its bytes,
// then zero bytes up to a multiple of four.
inline void put_stored_string(std::vector<uint8_t>& out, const std::string& s) {
    testbytes::put_u32(out, s.size());
    put_text(out, s);
    pad4(out);
}

// A globalgamemanagers stand-in: some other bytes, then a resource list whose
// entries are `testfolder/name` for each of `names` (each followed by a
// 12-byte reference to the asset), with `other_entries` listed before them.
inline std::vector<uint8_t> globalgamemanagers_bytes(const std::vector<std::string>& names,
                                                     const std::vector<std::string>& other_entries) {
    std::vector<uint8_t> out(40, 0xEE);
    testbytes::put_u32(out, names.size() + other_entries.size());
    for (const std::string& e : other_entries) {
        put_stored_string(out, e);
        testbytes::put_u32(out, 1);
        testbytes::put_u64(out, 7);
    }
    for (const std::string& n : names) {
        put_stored_string(out, "testfolder/" + n);
        testbytes::put_u32(out, 1);
        testbytes::put_u64(out, 9);
    }
    return out;
}

struct TextAsset {
    std::string name;
    std::vector<uint8_t> data;
};

// A resources.assets stand-in: each asset as a stored name, then its data
// length and data, with `filler` bytes of other content before each one.
inline std::vector<uint8_t> resources_assets_bytes(const std::vector<TextAsset>& assets,
                                                   size_t filler) {
    std::vector<uint8_t> out;
    for (const TextAsset& a : assets) {
        out.insert(out.end(), filler, 0xAB);
        pad4(out);
        put_stored_string(out, a.name);
        testbytes::put_u32(out, a.data.size());
        put_bytes(out, a.data.data(), a.data.size());
        pad4(out);
    }
    return out;
}

}  // namespace stbytes

#endif  // HYDRA_TESTS_STAGETOUR_BYTES_H
