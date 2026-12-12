#include "stagetour/package.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>

#include "core/bounds.h"
#include "core/little_endian.h"

namespace hydra::stagetour {

namespace {

// The package's numbers and strings, read in order from a ByteSource. Reads
// come in pieces sized by kFirstPieceRead and next_piece_read, so reading the
// index of a 3 GB package reads only the bytes before and around it.
class PackageReader {
public:
    explicit PackageReader(const ByteSource& src) : src_(src) {}

    void seek(uint64_t pos) {
        pos_ = pos;
        buf_.clear();
        buf_start_ = pos;
    }

    // `n` bytes at the cursor, which moves past them. Throws when the package
    // ends first.
    const uint8_t* take(uint64_t n, const char* what) {
        const uint64_t at = pos_ - buf_start_;
        if (!core::fits(buf_, at, n)) {
            // Checked before reading, so a damaged length never asks for more
            // bytes than the package holds.
            if (!core::fits(src_.size, pos_, n)) throw ends_early(what);
            const size_t piece = last_piece_ == 0 ? kFirstPieceRead : next_piece_read(last_piece_);
            last_piece_ = std::max<size_t>(piece, static_cast<size_t>(n));
            buf_ = src_.read(pos_, last_piece_);
            buf_start_ = pos_;
            // A short read means the source ends there (the ByteSource rule).
            if (buf_.size() < n) throw ends_early(what);
        }
        const uint8_t* p = buf_.data() + (pos_ - buf_start_);
        pos_ += n;
        return p;
    }

    uint32_t u32(const char* what) { return core::read_le_u32(take(4, what)); }
    int32_t i32(const char* what) { return static_cast<int32_t>(u32(what)); }
    int64_t i64(const char* what) { return static_cast<int64_t>(core::read_le_u64(take(8, what))); }

    std::array<uint8_t, 16> bytes16(const char* what) {
        std::array<uint8_t, 16> out{};
        std::memcpy(out.data(), take(16, what), out.size());
        return out;
    }

    // A string as the game's StreamExtensions.ReadString reads it: its byte
    // length in 7-bit groups, lowest first, each byte's top bit saying another
    // follows (at most five bytes, the fifth holding only the top four bits of
    // a 32-bit length), then that many UTF-8 bytes.
    std::string text(const char* what) {
        uint32_t length = 0;
        int shift = 0;
        for (;;) {
            const uint8_t b = *take(1, what);
            if (shift == 28) {
                if (b > 0x0F) throw damaged(std::string(what) + " has a length too large to be one");
                length |= static_cast<uint32_t>(b) << shift;
                break;
            }
            length |= static_cast<uint32_t>(b & 0x7F) << shift;
            if (b < 0x80) break;
            shift += 7;
        }
        if (length == 0) return {};
        const uint8_t* p = take(length, what);
        return std::string(reinterpret_cast<const char*>(p), length);
    }

    uint64_t pos() const { return pos_; }

    static std::runtime_error damaged(const std::string& detail) {
        return std::runtime_error("The Stage Tour song package is damaged: " + detail + ".");
    }

private:
    static std::runtime_error ends_early(const char* what) {
        return std::runtime_error(std::string("The Stage Tour song package ends early, in ") + what +
                                  ".");
    }

    const ByteSource& src_;
    std::vector<uint8_t> buf_;
    uint64_t buf_start_ = 0;
    uint64_t pos_ = 0;
    size_t last_piece_ = 0;
};

// A package mark as text: its four bytes as letters when each one is a
// printable ASCII character, otherwise as hex.
std::string mark_text(uint32_t mark) {
    std::vector<uint8_t> bytes;
    core::append_le_u32(bytes, mark);  // the mark's bytes in file order
    std::string letters;
    for (const uint8_t b : bytes) {
        if (!std::isprint(b)) {
            char hex[16];
            std::snprintf(hex, sizeof(hex), "0x%08X", mark);
            return hex;
        }
        letters += static_cast<char>(b);
    }
    return "\"" + letters + "\"";
}

PackageBlob read_blob(PackageReader& r, const char* what) {
    PackageBlob b;
    b.salt = r.bytes16(what);
    b.position = r.i64(what);
    b.cipher_length = r.i32(what);
    return b;
}

}  // namespace

PackageIndex read_package_index(const ByteSource& src) {
    PackageReader r(src);
    const uint32_t magic = r.u32("its header");
    const uint32_t version = r.u32("its header");
    if (magic != kPackageMagic || version != kPackageVersion) {
        throw std::runtime_error(
            "Hydra cannot read this Stage Tour song package. It is version " +
            std::to_string(version) + " (mark " + mark_text(magic) +
            "), and Hydra reads version " + std::to_string(kPackageVersion) + " (mark " +
            mark_text(kPackageMagic) + "). A game update may have changed the package.");
    }

    PackageIndex out;
    out.manifest_key_asset_md5 = r.bytes16("its header");
    out.manifest_salt = r.bytes16("its header");
    out.manifest_length = r.i32("its header");
    if (out.manifest_length < 0) throw PackageReader::damaged("its manifest length is below zero");
    out.manifest_position = r.pos();
    r.seek(out.manifest_position + static_cast<uint64_t>(out.manifest_length));

    const int32_t count = r.i32("its song count");
    if (count < 0) throw PackageReader::damaged("its song count is below zero");
    for (int32_t i = 0; i < count; ++i) {
        PackageSong s;
        s.id = r.text("its song index");
        s.key_asset_md5 = r.bytes16("its song index");
        s.chart = read_blob(r, "its song index");
        s.audio = read_blob(r, "its song index");
        out.songs.push_back(std::move(s));
    }
    return out;
}

PackageIndex read_package_index_file(const std::string& utf8_path) {
    return read_package_index(file_byte_source(utf8_path));
}

}  // namespace hydra::stagetour
