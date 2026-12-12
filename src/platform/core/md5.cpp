#include "core/md5.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include "core/error_kind.h"
#include "core/strutil.h"

namespace hydra {

Md5Provider::Md5Provider() {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_MD5_ALGORITHM, nullptr, 0)))
        throw KindedError(ErrorKind::HashFailed, "BCryptOpenAlgorithmProvider(MD5) failed");
    alg_ = alg;
}

Md5Provider::~Md5Provider() {
    if (alg_) BCryptCloseAlgorithmProvider(static_cast<BCRYPT_ALG_HANDLE>(alg_), 0);
}

Md5Hash::Md5Hash(const Md5Provider& provider) {
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (!BCRYPT_SUCCESS(BCryptCreateHash(static_cast<BCRYPT_ALG_HANDLE>(provider.alg_), &hash,
                                         nullptr, 0, nullptr, 0, 0)))
        throw KindedError(ErrorKind::HashFailed, "MD5 hashing failed");
    hash_ = hash;
}

Md5Hash::~Md5Hash() { BCryptDestroyHash(static_cast<BCRYPT_HASH_HANDLE>(hash_)); }

void Md5Hash::feed(const uint8_t* data, size_t n) {
    BCryptHashData(static_cast<BCRYPT_HASH_HANDLE>(hash_), const_cast<PUCHAR>(data),
                   static_cast<ULONG>(n), 0);
}

Md5Digest Md5Hash::digest() {
    Md5Digest out{};
    if (!BCRYPT_SUCCESS(BCryptFinishHash(static_cast<BCRYPT_HASH_HANDLE>(hash_), out.data(),
                                         static_cast<ULONG>(out.size()), 0)))
        throw KindedError(ErrorKind::HashFailed, "MD5 hashing failed");
    return out;
}

std::string Md5Hash::hex() {
    const Md5Digest d = digest();
    return hex_lower(d.data(), d.size());
}

}  // namespace hydra
