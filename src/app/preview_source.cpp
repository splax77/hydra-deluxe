// See preview_source.h. The container walks mirror the note loaders in
// parse/song.cpp (the .sng file table) and parse/srb.h (the DEFLATE stream
// chain), reading the audio entries those loaders skip.

#include "app/preview_source.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

#include "app/analysis.h"
#include "app/user_messages.h"  // plain_error_line
#include "core/audio_sniff.h"
#include "core/bounds.h"
#include "core/little_endian.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "parse/chart_files.h"
#include "parse/srb.h"
#include "parse/sng.h"
#include "parse/stagetour_chart.h"
#include "stagetour/fsb5_reader.h"  // read_fsb5_streams
#include "stagetour/fsb5_vorbis.h"  // fsb5_stream_ogg_vorbis
#include "app/stagetour_song.h"     // StageTourSongs

namespace hydra::app {

namespace {

// Filename after the last '/' or '\\'.
std::string base_name(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// Base filename without its extension.
std::string stem_of(const std::string& filename) {
    std::string b = base_name(filename);
    size_t dot = b.find_last_of('.');
    return dot == std::string::npos ? b : b.substr(0, dot);
}

// AES-128-CFB decryption for SRB audio blobs.  CFB decryption is: for each
// block, ECB-encrypt the previous ciphertext block (starting from the IV) to
// get the keystream, then XOR.  We batch all ECB encryptions into one call so
// the cost is a single BCrypt round-trip per blob rather than one per 16 bytes.
bool srb_decrypt_blob(const uint8_t* enc, size_t len, const uint8_t* header16,
                      std::vector<uint8_t>& out) {
    if (len == 0) return true;

    static const uint8_t kSrbAesKey[16] = {
        0xbf, 0xfe, 0x5f, 0xcb, 0xf7, 0x9e, 0x74, 0x60,
        0x57, 0xab, 0xab, 0xf6, 0xce, 0x2f, 0xac, 0x14};

    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(
            &alg, BCRYPT_AES_ALGORITHM, nullptr, 0)))
        return false;

    // Default chaining mode is CBC; we need ECB (independent blocks).
    if (!BCRYPT_SUCCESS(BCryptSetProperty(
            alg, BCRYPT_CHAINING_MODE,
            (PUCHAR)BCRYPT_CHAIN_MODE_ECB,
            static_cast<ULONG>(sizeof(BCRYPT_CHAIN_MODE_ECB)), 0))) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return false;
    }

    BCRYPT_KEY_HANDLE key = nullptr;
    if (!BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(
            alg, &key, nullptr, 0,
            const_cast<PUCHAR>(kSrbAesKey), sizeof(kSrbAesKey), 0))) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return false;
    }

    // Build the ECB input: [IV, enc[0..16], enc[16..32], ...].
    // Block i's keystream = AES_ECB_encrypt(ecb_buf block i).
    size_t n_blocks = (len + 15) / 16;
    size_t ecb_len = n_blocks * 16;
    std::vector<uint8_t> ecb_buf(ecb_len);

    // First block's input is the IV (header halves swapped).
    std::memcpy(ecb_buf.data(), header16 + 8, 8);
    std::memcpy(ecb_buf.data() + 8, header16, 8);
    // Remaining blocks' inputs are the ciphertext shifted back by one block.
    size_t copy_len = (n_blocks - 1) * 16;
    if (copy_len > 0)
        std::memcpy(ecb_buf.data() + 16, enc, copy_len);

    // One ECB encrypt to produce all keystream blocks at once.
    ULONG written = 0;
    bool ok = BCRYPT_SUCCESS(BCryptEncrypt(
        key, ecb_buf.data(), static_cast<ULONG>(ecb_len), nullptr,
        nullptr, 0, ecb_buf.data(), static_cast<ULONG>(ecb_len), &written, 0));

    BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return false;

    // XOR the keystream with the ciphertext.
    out.resize(len);
    for (size_t i = 0; i < len; ++i)
        out[i] = enc[i] ^ ecb_buf[i];
    return true;
}

// A delay in milliseconds, or nullopt when the text is not one finite number
// (the one chart-number rule, core/strutil). Shared by song.ini's delay and a
// .sng's metadata delay.
std::optional<double> parse_delay_ms(const std::string& text) {
    return parse_finite_number(text);
}

// The audio entries of an already-read .sng, XOR-demasked straight into each
// stem's own buffer. `keep_going` (if set) is asked before each entry.
std::vector<PreviewAudioStem> sng_audio_from(const std::vector<uint8_t>& buf,
                                             const KeepGoing& keep_going = nullptr) {
    std::vector<PreviewAudioStem> stems;
    for (const SngFileEntry& e : sng_read_file_table(buf)) {
        if (keep_going && !keep_going()) break;
        if (!is_song_stem(e.name)) continue;
        PreviewAudioStem s;
        if (!sng_decode_file_into(buf, e, s.bytes)) continue;  // corrupt entry
        s.label = stem_of(e.name);
        stems.push_back(std::move(s));
    }
    return stems;
}

std::vector<PreviewAudioStem> srb_audio_from(const std::vector<uint8_t>& buf,
                                             const KeepGoing& keep_going = nullptr);

// +1: a positive delay or Offset makes the notes come later than the music,
// so the audio runs ahead of chart time. Confirmed at the game (Thornhill
// "Limbo": delay = 1016 put the notes 1018 ms later; docs/clone-hero/03-timing.md).
constexpr double kOffsetDirection = 1.0;

}  // namespace

bool is_audio_filename(const std::string& filename) {
    for (const audio::AudioExtension& a : audio::kAudioExtensions)
        if (ends_with_ci(filename, a.extension)) return true;
    return false;
}

bool is_song_stem(const std::string& filename) {
    // "preview.*" is a short clip, not part of the song mix.
    return is_audio_filename(filename) && to_lower_ascii(stem_of(filename)) != "preview";
}

bool looks_like_audio(const std::vector<uint8_t>& b) {
    return audio::sniff_format(b) != audio::AudioFormat::Unknown;
}

std::vector<PreviewAudioStem> find_loose_audio(const std::string& folder) {
    std::vector<PreviewAudioStem> stems;
    for (const DirEntry& e : list_dir(folder)) {
        if (e.is_dir || !is_song_stem(e.name)) continue;
        PreviewAudioStem s;
        s.label = stem_of(e.name);
        s.path = join_folder(folder, e.name);
        stems.push_back(std::move(s));
    }
    std::sort(stems.begin(), stems.end(),
              [](const PreviewAudioStem& a, const PreviewAudioStem& b) {
                  return a.label < b.label;
              });
    return stems;
}

std::vector<PreviewAudioStem> extract_sng_audio(const std::string& path) {
    return sng_audio_from(read_file_bytes(path));
}

std::optional<double> sng_delay_ms(const std::vector<uint8_t>& sng_bytes) {
    return sng_metadata_delay_ms(sng_read_metadata(sng_bytes));
}

std::optional<double> sng_metadata_delay_ms(
    const std::vector<std::pair<std::string, std::string>>& pairs) {
    std::optional<double> delay;
    for (const auto& [key, value] : pairs)
        if (to_lower_ascii(key) == "delay") delay = parse_delay_ms(value);
    return delay;
}

std::vector<PreviewAudioStem> extract_srb_audio(const std::string& path) {
    return srb_audio_from(read_file_bytes(path));
}

namespace {

// The audio of an already-read .srb (see extract_srb_audio). `keep_going` (if
// set) is asked before each stream and each encrypted blob.
std::vector<PreviewAudioStem> srb_audio_from(const std::vector<uint8_t>& buf,
                                             const KeepGoing& keep_going) {
    auto stop = [&] { return keep_going && !keep_going(); };
    std::vector<PreviewAudioStem> stems;
    if (!srb_longer_than_header(buf.size())) return stems;

    // Walk the DEFLATE stream chain past metadata (1) and notes (2).  Any
    // trailing stream the decoder would open (looks_like_audio) is kept; this
    // handles synthetic / future SRBs that embed audio in the chain itself.
    // Stream 1's reader says where the notes start; the notes are inflated
    // here only to step past them.
    size_t offset = 0;
    try {
        offset = static_cast<size_t>(
            srb_read_metadata(memory_byte_source(buf)).notes_offset);  // stream 1: metadata
        srb_inflate_stream(buf.data(), buf.size(), offset,
                           kSrbMaxStream, &offset);  // stream 2: notes

        int index = 3;
        while (offset < buf.size()) {
            if (stop()) return stems;
            size_t next = 0;
            std::vector<uint8_t> stream = srb_inflate_stream(
                buf.data(), buf.size(), offset, kSrbMaxStream, &next);
            if (next <= offset) break;
            offset = next;
            if (looks_like_audio(stream)) {
                PreviewAudioStem s;
                s.label = "stream" + std::to_string(index);
                s.bytes = std::move(stream);
                stems.push_back(std::move(s));
            }
            ++index;
        }
    } catch (const std::exception&) {
        // A malformed trailing stream ends the DEFLATE walk.
    }

    // If the DEFLATE chain already yielded audio we're done. A stream counts
    // only when the decoder would open it, so an odd stream with an audio
    // magic but no codec it knows never stops the walk short of the
    // encrypted section below.
    if (!stems.empty()) return stems;

    // Real Clone Hero .srb files store audio in an AES-128-CFB-encrypted
    // section after the DEFLATE chain.  Every blob is
    //   u64 type_id + 16-byte header + u64 size + data[size]
    // Blob 0's type_id is skipped just below, before the loop; each later
    // one is skipped inside the loop.  Across all 30 bundled
    // songs the leading value is 1, 6 or 7 and the later ones 0, 2, 3, 6-12 or
    // all bits set, which is why it is taken as blob 0's tag rather than a
    // count.  Which tag means which instrument is unknown, so stems are
    // labelled by position.
    if (!core::fits(buf, offset, 8)) return stems;
    size_t cursor = offset + 8;  // skip the leading u64

    // Blob 0 has no type prefix; all subsequent blobs do.
    bool first = true;
    int stem_index = 0;
    while (cursor < buf.size()) {
        if (stop()) break;
        if (!first) {
            if (!core::fits(buf, cursor, 8)) break;
            cursor += 8;  // skip the type_id prefix
        }
        if (!core::fits(buf, cursor, 24)) break;

        const uint8_t* header = buf.data() + cursor;
        uint64_t blob_size = core::read_le_u64(buf.data() + cursor + 16);
        cursor += 24;

        if (!core::fits(buf, cursor, blob_size)) break;

        std::vector<uint8_t> plain;
        if (srb_decrypt_blob(buf.data() + cursor, static_cast<size_t>(blob_size),
                             header, plain) &&
            looks_like_audio(plain)) {
            PreviewAudioStem s;
            s.label = first ? "song" : "stem" + std::to_string(stem_index);
            s.bytes = std::move(plain);
            stems.push_back(std::move(s));
        }

        cursor += static_cast<size_t>(blob_size);
        first = false;
        ++stem_index;
    }

    return stems;
}

}  // namespace

std::optional<double> read_ini_delay_ms(const std::string& ini_path) {
    // A song.ini that cannot be read throws its read error: a delay quietly
    // taken as none would play the audio out of step with the notes.
    return ini_delay_ms(read_song_ini_keys(ini_path));
}

std::optional<double> ini_delay_ms(const std::map<std::string, std::string>& ini) {
    const auto it = ini.find("delay");
    if (it == ini.end()) return std::nullopt;
    return parse_delay_ms(it->second);
}

// song.ini's delay replaces the chart's Offset: the delay = 500 copy of
// Lunaris (Offset = 0.25) moved by 496 ms at the game. The original Lunaris
// (delay = 0) still moved by 248 ms, so a delay of 0 counts as unset
// (docs/clone-hero/03-timing.md).
audio::AudioOffsetMs preview_audio_offset_ms(std::optional<double> ini_delay_ms,
                                             std::optional<double> chart_offset_s) {
    const bool delay_wins = ini_delay_ms.has_value() && *ini_delay_ms != 0.0;
    const double ms = delay_wins ? *ini_delay_ms : chart_offset_s.value_or(0.0) * 1000.0;
    return audio::AudioOffsetMs{kOffsetDirection * ms};
}

PreviewSource resolve_preview_source(const std::string& notespath, const ChartReading& reading,
                                     const core::Rules& rules, FillDeadlineRule fills) {
    return resolve_preview_source_reading(read_file_bytes, notespath, reading, rules, fills);
}

PreviewSource resolve_preview_source_reading(const FileBytesReader& read_bytes,
                                             const std::string& notespath,
                                             const ChartReading& reading,
                                             const core::Rules& rules, FillDeadlineRule fills) {
    // A container is read from disk once; the same bytes give the notes, the
    // audio and (for a .sng) the metadata delay.
    const SharedBytes container = read_preview_container(read_bytes, notespath);
    PreviewSong ps = resolve_preview_song(notespath, container, reading, rules, fills);
    PreviewSource src{std::move(ps.song), resolve_preview_stems(notespath, container),
                      ps.audio_offset_ms};
    return src;
}

namespace {
bool is_container_path(const std::string& notespath) {
    return is_container(chart_format_of(notespath));
}
}  // namespace

SharedBytes read_preview_container(const FileBytesReader& read_bytes,
                                   const std::string& notespath) {
    if (!is_container_path(notespath)) return nullptr;
    return std::make_shared<const std::vector<uint8_t>>(read_bytes(notespath));
}

PreviewSong resolve_preview_song(const std::string& notespath, const SharedBytes& container,
                                 const ChartReading& reading, const core::Rules& rules,
                                 FillDeadlineRule fills) {
    const store::ChartHash id = loader_chart_id(notespath, reading, fills);
    PreviewSong out{container ? load_songpath_from_bytes(notespath, *container, reading, rules,
                                                         fills, id.text())
                              : load_songpath(notespath, reading, rules, fills, id.text())};
    out.audio_offset_ms = chart_audio_offset_ms(notespath, container, out.song.chart_offset_s);
    return out;
}

audio::AudioOffsetMs chart_audio_offset_ms(const std::string& notespath, const SharedBytes& container,
                                           std::optional<double> chart_offset_s) {
    std::optional<double> delay;
    if (!container) {
        const std::string ini = hydra::find_song_ini(parent_folder(notespath));
        if (!ini.empty()) delay = read_ini_delay_ms(ini);
    } else if (chart_format_of(notespath) == ChartFormat::Sng) {
        delay = sng_delay_ms(*container);
    }
    // A .srb's metadata has no delay field (parse/srb.h), so only the chart's
    // Offset counts.
    return preview_audio_offset_ms(delay, chart_offset_s);
}

PreviewSong resolve_stagetour_preview_song(const std::vector<uint8_t>& song_file, const ChartReading& reading,
                                           const core::Rules& rules, FillDeadlineRule fills) {
    stagetour::StageTourChart chart = stagetour::read_stagetour_chart(song_file, reading, rules, fills);
    PreviewSong out{std::move(chart.song), kStageTourAudioOffsetMs, std::move(chart.flam_chords)};
    return out;
}

std::vector<StageTourTrack> stagetour_preview_tracks(const std::vector<uint8_t>& bank) {
    const std::vector<stagetour::Fsb5Stream> streams = stagetour::read_fsb5_streams(bank);
    if (streams.empty()) throw std::runtime_error("The song's sound bank holds no tracks.");
    std::vector<StageTourTrack> out;
    out.reserve(streams.size());
    for (const stagetour::Fsb5Stream& stream : streams) {
        StageTourTrack track;
        track.label = stream.name;
        try {
            track.ogg = stagetour::fsb5_stream_ogg_vorbis(bank, stream);
        } catch (const std::runtime_error& e) {
            // This track is skipped; the rest of the bank still plays.
            track.error = plain_error_line(e);
        }
        out.push_back(std::move(track));
    }
    return out;
}

StageTourPreviewAudio resolve_stagetour_preview_stems(const StageTourSongs& install, std::string_view song_id) {
    StageTourPreviewAudio out;
    try {
        out.tracks = stagetour_preview_tracks(install.song_audio(song_id));
    } catch (const std::runtime_error& e) {
        // The chart still previews; the Preview names this failure.
        out.error = plain_error_line(e);
    }
    return out;
}

bool is_crowd_stem(const std::string& label) {
    return to_lower_ascii(label) == "crowd";
}

namespace {

// Every stem the chart has, before the Preview's own choice of what to play.
std::vector<PreviewAudioStem> all_stems(const std::string& notespath, const SharedBytes& container,
                                        const KeepGoing& keep_going) {
    if (!container) return find_loose_audio(parent_folder(notespath));
    if (chart_format_of(notespath) == ChartFormat::Sng)
        return sng_audio_from(*container, keep_going);
    std::vector<PreviewAudioStem> stems = srb_audio_from(*container, keep_going);
    // If decryption fails (wrong key, corrupt file, etc.) fall back to
    // loose audio files beside the .srb, same as a folder chart.
    if (stems.empty()) stems = find_loose_audio(parent_folder(notespath));
    return stems;
}

}  // namespace

std::vector<PreviewAudioStem> resolve_preview_stems(const std::string& notespath,
                                                    const SharedBytes& container,
                                                    const KeepGoing& keep_going) {
    std::vector<PreviewAudioStem> stems = all_stems(notespath, container, keep_going);
    stems.erase(std::remove_if(stems.begin(), stems.end(),
                               [](const PreviewAudioStem& s) { return is_crowd_stem(s.label); }),
                stems.end());
    return stems;
}

}  // namespace hydra::app
