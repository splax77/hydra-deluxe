// .sng container reading and writing: the one owner of the layout. The note
// loader (parse/song.cpp), the Preview's audio extractor
// (app/preview_source.cpp) and the library scan's metadata reader
// (app/analysis.cpp) read through here; sng_write writes one.
//
//   offset 0..9    prefix: kSngTag, then kSngVersion (never needed for reading)
//   offset 10..25  a 16-byte XOR mask
//   offset 26      u64 LE: the metadata block's length
//   offset 34      the metadata block: u64 pair count, then pairs of
//                  (u32 LE length + bytes) key and value strings
//   after it       u64 LE: the file section's length (not needed: entries
//                  carry absolute offsets), u64 LE file count, then entries
//                  of u8 name length + name, u64 LE length, u64 LE offset
//
// A file's byte i is stored XORed with mask[i % 16] ^ (i & 0xff), counting i
// from the file's own start. Every read is bounds-checked: truncated input
// stops early and never reads past the buffer.

#ifndef HYDRA_PARSE_SNG_H
#define HYDRA_PARSE_SNG_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/winstr.h"          // ByteSource
#include "parse/chart_files.h"  // ChartFormat

namespace hydra {

constexpr size_t kSngXorMaskOffset = 10;
constexpr size_t kSngXorMaskSize = 16;
constexpr size_t kSngMetadataLenOffset = kSngXorMaskOffset + kSngXorMaskSize;  // 26
constexpr size_t kSngMetadataOffset = kSngMetadataLenOffset + 8;               // 34

// The prefix the mask follows: the tag, then the version as a u32 LE. Their
// source is CR-09 on docs/clone-hero/01-reading-a-chart.md. The readers skip
// the prefix; sng_write writes it.
constexpr std::string_view kSngTag = "SNGPKG";
constexpr uint32_t kSngVersion = 1;
static_assert(kSngTag.size() + sizeof(kSngVersion) == kSngXorMaskOffset,
              "the mask starts right after the prefix");

// The mask sng_write stores every file under. It is fixed, so the same input
// always gives the same bytes. Any 16 bytes would read back the same; these
// are not all zero, so a file's stored bytes are not its plain bytes.
constexpr std::array<uint8_t, kSngXorMaskSize> kSngWriteMask = [] {
    std::array<uint8_t, kSngXorMaskSize> mask{};
    for (size_t i = 0; i < mask.size(); ++i) mask[i] = static_cast<uint8_t>(0x30 + i * 7);
    return mask;
}();

struct SngFileEntry {
    std::string name;
    uint64_t length = 0;
    uint64_t offset = 0;  // absolute, from the start of the file
};

// The metadata pairs in file order, keys as stored (callers fold case).
// Stops at the first pair that does not fit.
std::vector<std::pair<std::string, std::string>> sng_read_metadata(const std::vector<uint8_t>& buf);

// The file table. Stops at the first entry that does not fit and returns the
// entries before it.
std::vector<SngFileEntry> sng_read_file_table(const std::vector<uint8_t>& buf);

// One file's decoded bytes, unmasked straight into `out` (resized to the
// entry's length): one allocation, no extra copy. False, with `out`
// untouched, when the entry's range is outside the buffer.
bool sng_decode_file_into(const std::vector<uint8_t>& buf, const SngFileEntry& entry,
                          std::vector<uint8_t>& out);

// ---- reading a .sng in pieces ---------------------------------------------
//
// A container is mostly audio; the note loader needs only the header and the
// notes entry. These read just those from `src`.

// The file's leading bytes through the end of its file table: a first read
// of kFirstPieceRead, grown by next_piece_read (or to what the table is known
// to need, if more) until the table fits or the whole file is in hand.
// sng_read_metadata and sng_read_file_table read it exactly as they read the
// whole file.
std::vector<uint8_t> sng_read_head(const ByteSource& src);

// One file's decoded bytes, read on their own; `head` is sng_read_head's
// result (it holds the XOR mask). nullopt when the entry runs past the end of
// the file, by the same rule sng_decode_file_into uses for the whole file.
std::optional<std::vector<uint8_t>> sng_read_file(const ByteSource& src,
                                                  const std::vector<uint8_t>& head,
                                                  const SngFileEntry& entry);

// The notes file inside a .sng: its decoded bytes and its format (Mid or
// Chart). pick_notes_file says which entry it is. The note loader reads its
// notes here, and the scan reads the song's id from these same bytes
// (song_id_read in app/analysis.cpp), so both take the same file.
// Throws KindedError(ChartUnreadable) when the table names no notes file or
// the entry runs past the end of the file.
struct SngNotes {
    std::vector<uint8_t> bytes;
    ChartFormat format = ChartFormat::None;
};
SngNotes sng_read_notes(const ByteSource& src, const std::vector<uint8_t>& head);

// ---- writing a .sng --------------------------------------------------------

// A whole .sng holding `metadata` and `files`, each in the order given, in the
// layout above: the prefix, kSngWriteMask, the metadata block, the file table,
// then each file's bytes, masked, one straight after another. The same input
// always gives the same bytes. Throws std::invalid_argument when a file name,
// key or value is too long for its length field.
std::vector<uint8_t> sng_write(
    const std::vector<std::pair<std::string, std::string>>& metadata,
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files);

}  // namespace hydra

#endif  // HYDRA_PARSE_SNG_H
