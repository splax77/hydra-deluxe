// Stage Tour's song package, songs.pac: the plain part of it. That is the
// header and the index of songs, which say where each encrypted blob sits and
// which key asset and salt it needs. Nothing here decrypts; the blobs are
// read by the decryptor (S3).
//
// The layout is the game's own reader, SongManager.LoadRoutine's
// LoadBuiltInPackageStream and its lambda. docs/stage-tour/README.md, "Where
// everything is", lays it out with the field sizes.

#ifndef HYDRA_STAGETOUR_PACKAGE_H
#define HYDRA_STAGETOUR_PACKAGE_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/winstr.h"  // ByteSource

namespace hydra::stagetour {

// The package's first two numbers, as the game checks them. The game refuses a
// package whose magic or version differs, so Hydra does too.
constexpr uint32_t kPackageMagic = 0x63705453;  // the bytes "STpc"
constexpr uint32_t kPackageVersion = 26101901;

// An MD5 as the package stores it: 16 raw bytes. It names a key asset.
using Md5 = std::array<uint8_t, 16>;
// A blob's 16-byte salt, handed to the decryptor as it is.
using Salt = std::array<uint8_t, 16>;

// One encrypted blob in the package: its salt, where it starts and how many
// encrypted bytes it holds. Both numbers are as the file states them; the
// decryptor is what reads the bytes they point at.
struct PackageBlob {
    Salt salt{};
    int64_t position = 0;
    int32_t cipher_length = 0;
};

// One song of the index, in file order.
struct PackageSong {
    std::string id;     // the song's text id, UTF-8
    Md5 key_asset_md5{};  // the MD5 of the key asset that decrypts both blobs
    PackageBlob chart;
    PackageBlob audio;
};

// The header and the index.
struct PackageIndex {
    Md5 manifest_key_asset_md5{};  // the key asset that decrypts the manifest
    Salt manifest_salt{};
    uint64_t manifest_position = 0;  // the encrypted manifest's first byte
    int32_t manifest_length = 0;
    std::vector<PackageSong> songs;
};

// Reads the header and the index from a package. Throws std::runtime_error
// with a plain message when the magic or version is not the one above (the
// message names the package's version and the one Hydra reads), or when the
// package ends before the index does.
PackageIndex read_package_index(const ByteSource& src);

// read_package_index on the file at `utf8_path`, read in pieces: the index sits
// behind the manifest at the start of a large file, so only those bytes are
// read. Also throws when the file cannot be opened.
PackageIndex read_package_index_file(const std::string& utf8_path);

}  // namespace hydra::stagetour

#endif  // HYDRA_STAGETOUR_PACKAGE_H
