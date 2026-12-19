// Tests for audio/player: the Playhead that serves frames to the device
// callback. No device is opened — read_frames() is exactly what the callback
// calls, so the playhead is exercised directly with known PCM.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

#include "audio/decode.h"
#include "audio/frames.h"
#include "audio/player.h"
#include "audio_util.h"
#include "core/audio_time.h"

using namespace hydra::audio;
using testaudio::ramp_source;

// Compile checks for core/audio_time.h's types (the plan's promise M10). A
// type that gains a conversion still builds, and the mix-up it was made to
// stop compiles again with no error anywhere, so these lines stay. They sit
// in this file because its test cases use the same types: the shard check
// (tools/check_shards.ps1) fails when a test file has no case, so a file with
// cases is the one place the build is known to have read them.
namespace {

// A plain number, audio file time and played time do not convert to each
// other in any direction. Chart time is the plain number.
static_assert(!std::is_convertible_v<double, AudioFileMs>);
static_assert(!std::is_convertible_v<double, PlayedMs>);
static_assert(!std::is_convertible_v<AudioFileMs, double>);
static_assert(!std::is_convertible_v<PlayedMs, double>);
static_assert(!std::is_constructible_v<double, AudioFileMs>);
static_assert(!std::is_constructible_v<double, PlayedMs>);
static_assert(!std::is_convertible_v<AudioFileMs, PlayedMs>);
static_assert(!std::is_convertible_v<PlayedMs, AudioFileMs>);
static_assert(!std::is_constructible_v<AudioFileMs, PlayedMs>);
static_assert(!std::is_constructible_v<PlayedMs, AudioFileMs>);

// The offset is neither of them, nor a plain number.
static_assert(!std::is_convertible_v<double, AudioOffsetMs>);
static_assert(!std::is_constructible_v<double, AudioOffsetMs>);
static_assert(!std::is_constructible_v<AudioFileMs, AudioOffsetMs>);
static_assert(!std::is_constructible_v<AudioOffsetMs, AudioFileMs>);
static_assert(!std::is_constructible_v<PlayedMs, AudioOffsetMs>);
static_assert(!std::is_constructible_v<AudioOffsetMs, PlayedMs>);

// The offset does not add to a plain number, in either order.
static_assert(!std::is_invocable_v<std::plus<>, AudioOffsetMs, double>);
static_assert(!std::is_invocable_v<std::plus<>, double, AudioOffsetMs>);
static_assert(!std::is_invocable_v<std::minus<>, double, AudioOffsetMs>);
static_assert(!std::is_invocable_v<std::minus<>, AudioOffsetMs, double>);

// A frame count does not multiply or divide into milliseconds, and is not a
// plain number either way.
static_assert(!std::is_invocable_v<std::multiplies<>, Frames, double>);
static_assert(!std::is_invocable_v<std::multiplies<>, double, Frames>);
static_assert(!std::is_invocable_v<std::multiplies<>, Frames, int>);
static_assert(!std::is_invocable_v<std::divides<>, Frames, double>);
static_assert(!std::is_invocable_v<std::divides<>, Frames, int>);
static_assert(!std::is_invocable_v<std::divides<>, double, Frames>);
static_assert(!std::is_convertible_v<Frames, int64_t>);
static_assert(!std::is_convertible_v<Frames, double>);
static_assert(!std::is_convertible_v<int64_t, Frames>);
static_assert(!std::is_constructible_v<double, Frames>);
static_assert(!std::is_constructible_v<AudioFileMs, Frames>);
static_assert(!std::is_constructible_v<PlayedMs, Frames>);

}  // namespace

TEST_CASE("Playhead starts paused at the start with the mix's format") {
    Playhead t(ramp_source(4800));
    CHECK_FALSE(t.playing());
    CHECK(t.position_frames() == 0);
    CHECK(t.length_frames() == 4800);
    CHECK(t.channels() == 2);
    CHECK(t.sample_rate() == 48000);
    CHECK(t.length_ms().ms() == doctest::Approx(100.0));  // 4800 / 48000 s
    CHECK(t.position_ms().ms() == doctest::Approx(0.0));
}

// The one frames-and-ms conversion (audit finding 182). Frames to ms is exact
// division; a rate of 0 (no audio) reads as 0 ms. Ms to frames rounds to the
// nearest frame, a half away from zero.
TEST_CASE("ms_of_frames and frames_of_ms convert at the sample rate") {
    CHECK(ms_of_frames<PlayedMs>(Frames{4800}, 48000).ms() == 100.0);
    CHECK(ms_of_frames<PlayedMs>(Frames{240000}, 48000).ms() == 5000.0);
    CHECK(ms_of_frames<PlayedMs>(Frames{4800}, 0).ms() == 0.0);
    CHECK(frames_of_ms(PlayedMs{100.0}, 48000).count() == 4800);
    CHECK(frames_of_ms(PlayedMs{2.5}, 1000).count() == 3);
    CHECK(frames_of_ms(PlayedMs{2.4}, 1000).count() == 2);
    CHECK(frames_of_ms(PlayedMs{-2.5}, 1000).count() == -3);
    // One second is `rate` frames at any rate, both ways.
    for (const int rate : {48000, 44100}) {
        CAPTURE(rate);
        CHECK(frames_of_ms(PlayedMs{1000.0}, rate).count() == rate);
        CHECK(ms_of_frames<PlayedMs>(Frames{rate}, rate).ms() == 1000.0);
    }
}

TEST_CASE("play, pause, and toggle drive the playhead state") {
    Playhead t(ramp_source(10));
    t.play();
    CHECK(t.playing());
    t.pause();
    CHECK_FALSE(t.playing());
    t.toggle();
    CHECK(t.playing());
    t.toggle();
    CHECK_FALSE(t.playing());
}

TEST_CASE("read_frames while paused writes silence and does not advance") {
    Playhead t(ramp_source(10));
    std::vector<float> out(8, -1.0f);  // 4 stereo frames, sentinel-filled
    int64_t got = t.read_frames(out.data(), 4);
    CHECK(got == 0);
    CHECK(t.position_frames() == 0);
    for (float v : out) CHECK(v == 0.0f);
}

TEST_CASE("read_frames while playing copies frames and advances the clock") {
    Playhead t(ramp_source(5));
    t.play();

    constexpr int64_t kAsked = 3;
    std::vector<float> out(static_cast<std::size_t>(kAsked * t.channels()), -1.0f);
    int64_t got = t.read_frames(out.data(), kAsked);
    CHECK(got == kAsked);
    CHECK(t.position_frames() == kAsked);
    const float expect[] = {0, 0.5f, 1, 1.5f, 2, 2.5f};
    for (int i = 0; i < 6; ++i) CHECK(out[i] == doctest::Approx(expect[i]));
    // The clock reads the frames served, at the mix's own rate, through the
    // one frames-to-ms conversion.
    CHECK(t.position_ms() == ms_of_frames<PlayedMs>(Frames{kAsked}, t.sample_rate()));
}

TEST_CASE("read_frames past the end zero-fills, auto-pauses, clamps position") {
    Playhead t(ramp_source(5));
    t.play();
    t.seek_frames(3);  // two frames left

    std::vector<float> out(8, -1.0f);  // ask for 4 frames
    int64_t got = t.read_frames(out.data(), 4);
    CHECK(got == 2);  // only frames 3 and 4 are real audio
    // frames 3,4 then silence
    const float expect[] = {3, 3.5f, 4, 4.5f, 0, 0, 0, 0};
    for (int i = 0; i < 8; ++i) CHECK(out[i] == doctest::Approx(expect[i]));
    CHECK(t.position_frames() == 5);  // clamped to length
    CHECK_FALSE(t.playing());         // auto-paused at the end
}

namespace {
// A 10-frame stereo source at 48 kHz that hands back at most 2 frames per
// read, each frame {L=7, R=7}, as a stream that comes up short would.
class ShortSource : public MixSource {
public:
    int channels() const override { return 2; }
    int sample_rate() const override { return 48000; }
    int64_t length_frames() const override { return 10; }
    int64_t read(float* out, int64_t frames) override {
        const int64_t got = frames < 2 ? frames : 2;
        for (int64_t i = 0; i < got * 2; ++i) out[i] = 7.0f;
        return got;
    }
    void seek(int64_t) override {}
};
}  // namespace

TEST_CASE("read_frames counts only the frames a short source really gave") {
    Playhead t(std::make_unique<ShortSource>());
    t.play();
    std::vector<float> out(8, -1.0f);  // ask for 4 frames; the source gives 2
    CHECK(t.read_frames(out.data(), 4) == 2);
    CHECK(t.position_frames() == 4);  // the clock still moves the full 4
    const float expect[] = {7, 7, 7, 7, 0, 0, 0, 0};  // the rest is silence
    for (int i = 0; i < 8; ++i) CHECK(out[i] == expect[i]);
    CHECK(t.playing());
}

TEST_CASE("seek clamps to the valid range in both frames and ms") {
    Playhead t(ramp_source(100));
    t.seek_frames(40);
    CHECK(t.position_frames() == 40);
    t.seek_frames(-10);
    CHECK(t.position_frames() == 0);
    t.seek_frames(999);
    CHECK(t.position_frames() == 100);  // clamped to length
    t.seek_ms(PlayedMs{0.5});           // 0.5 ms at 48 kHz = 24 frames
    CHECK(t.position_frames() == 24);
}

TEST_CASE("Playhead applies the output gain to served frames") {
    Playhead t(ramp_source(100));
    CHECK(t.gain() == doctest::Approx(1.0f));
    t.set_gain(0.25f);
    CHECK(t.gain() == doctest::Approx(0.25f));
    t.play();
    std::vector<float> out(8 * 2);
    CHECK(t.read_frames(out.data(), 8) == 8);
    CHECK(out[2] == doctest::Approx(1.0f * 0.25f));   // frame 1, L
    CHECK(out[3] == doctest::Approx(1.5f * 0.25f));   // frame 1, R
    CHECK(out[14] == doctest::Approx(7.0f * 0.25f));  // frame 7, L
    t.set_gain(-1.0f);  // clamps to silence, never inverts
    CHECK(t.gain() == doctest::Approx(0.0f));
    CHECK(t.read_frames(out.data(), 4) == 4);
    CHECK(out[0] == doctest::Approx(0.0f));
    CHECK(out[3] == doctest::Approx(0.0f));
}
