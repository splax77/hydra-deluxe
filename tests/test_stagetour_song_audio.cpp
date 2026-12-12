// Tests for stagetour/song_audio's wav_file: a decoded stream wrapped as a
// WAV file must open in Hydra's own stem reader (audio/stem_reader.h) with the
// stream's rate, channels, length and samples. The decoding itself goes
// through the game's FMOD DLL, which no test has; hydra_stcheck checks it on a
// machine with the game installed.

#include "doctest.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "audio/stem_reader.h"
#include "stagetour/song_audio.h"

namespace st = hydra::stagetour;

namespace {

// A stream of `frames` stereo frames whose samples are the given values over
// and over, in the stream's own format.
st::DecodedPcm stereo_stream(st::PcmFormat format, uint64_t frames, const std::vector<float>& values) {
    st::DecodedPcm s;
    s.name = "drums";
    s.sample_rate = 48000;
    s.channels = 2;
    s.format = format;
    s.frames = frames;
    for (uint64_t i = 0; i < frames * s.channels; ++i) {
        const float v = values[i % values.size()];
        if (format == st::PcmFormat::Float32) {
            uint8_t b[4];
            std::memcpy(b, &v, 4);
            s.samples.insert(s.samples.end(), b, b + 4);
        } else {
            const int16_t q = static_cast<int16_t>(v * 32768.0f);
            s.samples.push_back(static_cast<uint8_t>(q & 0xFF));
            s.samples.push_back(static_cast<uint8_t>((q >> 8) & 0xFF));
        }
    }
    return s;
}

}  // namespace

TEST_CASE("stagetour song audio: a float stream's WAV opens with its rate, channels, length and samples") {
    const std::vector<float> values = {0.5f, -0.25f, 0.125f, -1.0f};
    const st::DecodedPcm s = stereo_stream(st::PcmFormat::Float32, 1000, values);
    hydra::audio::StemBytes bytes;
    bytes.owned = st::wav_file(s);
    const std::unique_ptr<hydra::audio::StemReader> r = hydra::audio::open_stem_reader(std::move(bytes));
    REQUIRE(r);
    CHECK(r->sample_rate() == 48000);
    CHECK(r->channels() == 2);
    CHECK(r->length_frames() == static_cast<int64_t>(s.frames));
    std::vector<float> out(static_cast<size_t>(r->length_frames()) * 2);
    CHECK(r->read(out.data(), r->length_frames()) == r->length_frames());
    for (size_t i = 0; i < out.size(); ++i) CHECK(out[i] == values[i % values.size()]);
}

TEST_CASE("stagetour song audio: a 16-bit stream's WAV opens with its rate, channels, length and samples") {
    // Each value is a whole number of 16-bit steps, so the integer samples
    // read back as the same floats.
    const std::vector<float> values = {0.5f, -0.25f, 0.125f, -1.0f};
    const st::DecodedPcm s = stereo_stream(st::PcmFormat::Int16, 777, values);
    hydra::audio::StemBytes bytes;
    bytes.owned = st::wav_file(s);
    const std::unique_ptr<hydra::audio::StemReader> r = hydra::audio::open_stem_reader(std::move(bytes));
    REQUIRE(r);
    CHECK(r->sample_rate() == 48000);
    CHECK(r->channels() == 2);
    CHECK(r->length_frames() == static_cast<int64_t>(s.frames));
    std::vector<float> out(static_cast<size_t>(r->length_frames()) * 2);
    CHECK(r->read(out.data(), r->length_frames()) == r->length_frames());
    for (size_t i = 0; i < out.size(); ++i) CHECK(out[i] == doctest::Approx(values[i % values.size()]));
}
