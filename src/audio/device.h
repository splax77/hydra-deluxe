// The output-device half of the Preview player.
//
// The audio playhead (audio/player.h) is pure and device-free; this wraps a
// miniaudio playback device around a pull callback that supplies frames on
// miniaudio's audio thread. The device knows nothing about what it pulls from
// and holds no lock of its own: the lock lives in the Transport that supplies
// the source (src/ui/preview_transport.h), which takes it inside the callback.
// The device is torn down (stopped, so the callback has returned) before the
// source it calls may be destroyed, so destroy the device first.
//
// miniaudio's device API lives only here, kept private to hydra_audio like the
// decoders; the header stays free of miniaudio via a pImpl.

#ifndef HYDRA_AUDIO_DEVICE_H
#define HYDRA_AUDIO_DEVICE_H

#include <cstdint>
#include <functional>

namespace hydra::audio {

// Process-wide switch for harnesses with no sound card (the GUI test runner):
// when set, PreviewAudioDevice opens nothing and start() only tracks state,
// so Play/Pause stays testable without touching a real device. Returns the
// value it replaces, so a caller can put it back.
bool set_headless(bool headless);

// Test-only switch: when set, every PreviewAudioDevice::start() fails as if
// miniaudio's start step had, so a test can reach that failure without a
// broken sound card. Returns the value it replaces, like set_headless.
bool set_start_fails(bool fails);

class PreviewAudioDevice {
public:
    // Fills `out` with `frame_count` interleaved f32 frames and returns the
    // count of real audio frames written (the rest being silence).
    using Source = std::function<int64_t(float* out, int64_t frame_count)>;

    // Opens a playback device with `channels` channels at `sample_rate` (f32
    // samples) that pulls through `source`. Throws std::runtime_error if the
    // device won't open.
    PreviewAudioDevice(int channels, int sample_rate, Source source);
    ~PreviewAudioDevice();

    PreviewAudioDevice(const PreviewAudioDevice&) = delete;
    PreviewAudioDevice& operator=(const PreviewAudioDevice&) = delete;

    // Starts the device. Throws std::runtime_error if it won't start; the
    // caller drops the device then, as when the constructor throws.
    void start();

    // Whether the device is running now. On a real device this is miniaudio's
    // own answer (ma_device_is_started; its meaning is miniaudio's), read live,
    // so it turns false when miniaudio stops the device by itself. Headless,
    // where no miniaudio device exists, it is the state start() and
    // stop_for_test() track.
    bool running() const;

    // Test-only: stops the device the way miniaudio does when Windows takes it
    // away (ma_device_stop on a real device; headless, the tracked state), so a
    // test can force a mid-play stop instead of waiting for a real one.
    void stop_for_test();

private:
    struct Impl;
    Impl* impl_;
};

}  // namespace hydra::audio

#endif  // HYDRA_AUDIO_DEVICE_H
