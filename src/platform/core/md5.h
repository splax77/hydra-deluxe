// MD5 through Windows CNG, the one MD5 code in Hydra. What a hash is taken of
// is each caller's rule: a chart's id is song_id_read's (app/analysis.cpp),
// and a Stage Tour key asset's MD5 is read_key_assets' (stagetour/key_assets).
//
// The algorithm is opened once (Md5Provider) and each hash is made from it
// (Md5Hash), so a caller that hashes many files opens CNG once, not once per
// file.

#ifndef HYDRA_CORE_MD5_H
#define HYDRA_CORE_MD5_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace hydra {

// The 16 bytes an MD5 comes to.
using Md5Digest = std::array<uint8_t, 16>;

// CNG's MD5 algorithm, open for as long as this lives. Throws
// KindedError(HashFailed) when CNG cannot open it.
class Md5Provider {
public:
    Md5Provider();
    ~Md5Provider();
    Md5Provider(const Md5Provider&) = delete;
    Md5Provider& operator=(const Md5Provider&) = delete;

private:
    friend class Md5Hash;
    void* alg_ = nullptr;  // a BCRYPT_ALG_HANDLE
};

// One MD5 in progress. `feed` hashes bytes; `digest` or `hex` finishes it, and
// only one of them is called, once. Throws KindedError(HashFailed) when CNG
// cannot make or finish the hash.
class Md5Hash {
public:
    explicit Md5Hash(const Md5Provider& provider);
    ~Md5Hash();
    Md5Hash(const Md5Hash&) = delete;
    Md5Hash& operator=(const Md5Hash&) = delete;

    void feed(const uint8_t* data, size_t n);
    // The finished hash as its 16 bytes.
    Md5Digest digest();
    // The finished hash as hex_lower (core/strutil.h) spells it.
    std::string hex();

private:
    void* hash_ = nullptr;  // a BCRYPT_HASH_HANDLE
};

}  // namespace hydra

#endif  // HYDRA_CORE_MD5_H
