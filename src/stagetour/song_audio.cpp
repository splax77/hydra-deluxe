#include "stagetour/song_audio.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmreg.h>  // WAVE_FORMAT_PCM, WAVE_FORMAT_IEEE_FLOAT, PCMWAVEFORMAT

#include <limits>
#include <stdexcept>

#include "stagetour/key_assets.h"  // find_key_asset

namespace hydra::stagetour {

namespace {

void wav_put_tag(std::vector<uint8_t>& out, const char (&tag)[5]) {
    out.insert(out.end(), tag, tag + 4);
}

void wav_put_u16(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void wav_put_u32(std::vector<uint8_t>& out, uint32_t v) {
    wav_put_u16(out, v & 0xFFFF);
    wav_put_u16(out, v >> 16);
}

}  // namespace

std::vector<uint8_t> wav_file(const DecodedPcm& stream) {
    const uint32_t sample_bytes = pcm_sample_bytes(stream.format);
    const uint64_t block = static_cast<uint64_t>(stream.channels) * sample_bytes;
    const uint64_t byte_rate = block * stream.sample_rate;
    // The format chunk's body is PCMWAVEFORMAT (mmreg.h), field for field.
    constexpr uint32_t kFormatBody = sizeof(PCMWAVEFORMAT);
    const uint64_t riff_size = 4 + (8 + uint64_t{kFormatBody}) + (8 + stream.samples.size());
    if (riff_size > std::numeric_limits<uint32_t>::max() || block > std::numeric_limits<uint16_t>::max() ||
        byte_rate > std::numeric_limits<uint32_t>::max())
        throw std::runtime_error("The stream \"" + stream.name + "\" is too long to hold in a WAV file.");

    std::vector<uint8_t> out;
    out.reserve(static_cast<size_t>(riff_size) + 8);
    wav_put_tag(out, "RIFF");
    wav_put_u32(out, static_cast<uint32_t>(riff_size));
    wav_put_tag(out, "WAVE");
    wav_put_tag(out, "fmt ");
    wav_put_u32(out, kFormatBody);
    wav_put_u16(out, stream.format == PcmFormat::Int16 ? WAVE_FORMAT_PCM : WAVE_FORMAT_IEEE_FLOAT);
    wav_put_u16(out, stream.channels);
    wav_put_u32(out, stream.sample_rate);
    wav_put_u32(out, static_cast<uint32_t>(byte_rate));
    wav_put_u16(out, static_cast<uint32_t>(block));
    wav_put_u16(out, sample_bytes * 8);
    wav_put_tag(out, "data");
    wav_put_u32(out, static_cast<uint32_t>(stream.samples.size()));
    out.insert(out.end(), stream.samples.begin(), stream.samples.end());
    return out;
}

std::vector<uint8_t> read_song_audio(SongSource& source, std::string_view song_id) {
    const PackageSong& song = find_package_song(source.index(), song_id);
    const KeyAsset* key = find_key_asset(source.keys(), song.key_asset_md5);
    if (key == nullptr)
        throw std::runtime_error("None of the game's key assets decrypts the song \"" + std::string(song_id) + "\".");
    return source.decryptor().audio(song, *key);
}

std::vector<DecodedStem> decode_song_stems(SongSource& source, const InstallFiles& files, std::string_view song_id) {
    const std::vector<uint8_t> bank = read_song_audio(source, song_id);
    FmodDecoder decoder(files.fmod_dll);
    std::vector<DecodedStem> out;
    for (const DecodedPcm& stream : decoder.decode(bank)) out.push_back({stream.name, wav_file(stream)});
    return out;
}

}  // namespace hydra::stagetour
