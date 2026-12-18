// Clone Hero bundled-song (.srb) container reading.
//
// The 30 songs that ship with Clone Hero (Clone Hero_Data/StreamingAssets/
// songs/*.srb) use an undocumented container. Reverse-engineered and verified
// against all of them, the layout is a 16-byte header followed by back-to-back
// raw DEFLATE streams (no zlib/gzip framing):
//
//   offset 0..11   12 bytes that vary per file (never needed for reading)
//   offset 12..15  u32 LE, purpose unknown (never needed for reading)
//   offset 16      stream 1: metadata block
//   right after    stream 2: the notes file bytes (a standard notes.mid or
//                  notes.chart); streams 3 and 4 are JPEG art, ignored here.
//                  The audio is not a DEFLATE stream: it follows the chain in
//                  an encrypted section (see extract_srb_audio in
//                  app/preview_source.cpp).
//
// Decompressed, stream 1 is a 4-byte prefix ("4b4\x01" in every known file,
// the format version 20210228 as a u32) followed by eight length-prefixed
// strings (u32 LE length + UTF-8 bytes) in a fixed order: notes filename,
// name, artist, album, genre, charter, year, description. Binary fields
// follow; srb_parse_metadata reads them as far as the song's stated length
// (D75) and the checksum after it (the song's id), and says which ones it
// walks past.
//
// DEFLATE streams do not encode their own compressed length, so finding
// stream 2 requires inflating stream 1 while tracking consumed input — which
// is why srb_inflate_stream reports an end offset.

#ifndef HYDRA_PARSE_SRB_H
#define HYDRA_PARSE_SRB_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/winstr.h"  // ByteSource

namespace hydra {

// Whether a file of `size` bytes holds anything past the header, so that
// stream 1 can start. srb_read_metadata asks it before reading, and so does
// the Preview's audio walk. The header's size is private to srb.cpp.
bool srb_longer_than_header(uint64_t size);

// The header's size, closed to everything but its one friend, the test door
// in tests/doors/srb_header_door.h. Code outside srb.cpp asks
// srb_longer_than_header or srb_read_metadata instead.
class SrbHeader {
    static size_t size();
    friend struct SrbHeaderTestDoor;
};

// A metadata block is a few hundred bytes in practice; a megabyte is far
// beyond any legitimate block and bounds hostile input.
constexpr size_t kSrbMaxMetadata = 1 << 20;

// The cap on any stream after the metadata (the notes file, and the audio or
// art streams that follow it). A notes file inflates to well under a hundred
// MB even for mega-charts; 1 GB exists only to bound hostile input.
constexpr size_t kSrbMaxStream = size_t{1} << 30;

// Inflate the raw-deflate stream starting at data[offset]. Returns the
// decompressed bytes; if end_offset is non-null it receives the offset of the
// first byte past the stream's compressed data (i.e. where the next stream
// starts). Throws std::runtime_error on corrupt data, a truncated stream, or
// output larger than max_out.
std::vector<uint8_t> srb_inflate_stream(const uint8_t* data, size_t size,
                                        size_t offset, size_t max_out,
                                        size_t* end_offset);

// srb_inflate_stream over a file read in pieces, for a container too large to
// read whole: reads start at kFirstPieceRead and grow by next_piece_read, so
// little more than the stream's own compressed bytes is read. Same result,
// end offset and errors as srb_inflate_stream on the whole file.
std::vector<uint8_t> srb_inflate_stream_reading(const ByteSource& src, uint64_t offset,
                                                size_t max_out, uint64_t* end_offset);

// The 16-byte checksum a metadata block stores after the song length.
using SrbChecksum = std::array<uint8_t, 16>;

// The fields of a metadata block Hydra reads, in file order.
struct SrbMetadata {
    std::string notes_filename;
    std::string name;
    std::string artist;
    std::string album;
    std::string genre;
    std::string charter;
    std::string year;
    std::string description;
    // The song's length in ms as the file states it, raw: 0 in two of the 30
    // shipped files. app::stated_length_ms decides which values count (D75).
    // Empty when the block ends before the field.
    std::optional<int32_t> song_length_ms;
    // Clone Hero's id for the song: the game, its song cache and
    // dmleaderboards all key the song by these bytes. It is usually the MD5
    // of the notes stream, but not always (4 of the 30 shipped files differ),
    // so song_id_read (app/analysis.cpp) reads it and never recomputes it.
    // Empty when the block ends before it.
    std::optional<SrbChecksum> checksum;
};

// Parse a decompressed metadata block: its string table, then the binary
// fields after it as far as the checksum. Returns false if the block is too
// short to even hold the prefix; a block that truncates part way keeps the
// fields read so far and leaves the rest empty.
bool srb_parse_metadata(const std::vector<uint8_t>& meta, SrbMetadata& out);

// What the metadata stream holds, and where the stream after it starts.
struct SrbMetadataRead {
    SrbMetadata fields;
    bool parsed = false;        // srb_parse_metadata's answer on the block
    uint64_t notes_offset = 0;  // the first byte of stream 2, the notes file
};

// The one reader of stream 1: inflates the metadata block just past the
// header, parses its string table and says where the notes stream starts. A
// caller holding only the head bytes reads them through memory_byte_source.
// Throws std::runtime_error("Truncated SRB file.")
// when srb_longer_than_header says no, and whatever
// srb_inflate_stream_reading throws on a corrupt or truncated block.
SrbMetadataRead srb_read_metadata(const ByteSource& src);

}  // namespace hydra

#endif  // HYDRA_PARSE_SRB_H
