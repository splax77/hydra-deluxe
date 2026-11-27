// Tests for audio/device: the one place Hydra opens a real output device.
// miniaudio is built with only its WASAPI backend (CMakeLists.txt), so this
// proves that backend still opens, starts and plays the default device. It
// needs a machine with an audio output, which every Hydra dev machine has.

#include "doctest.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>

#include "audio/device.h"
#include "wait_util.h"

using namespace hydra::audio;

TEST_CASE("PreviewAudioDevice opens and starts the default output device") {
    // The real device, whatever an earlier case set; the guard puts the old
    // value back when the case ends.
    struct HeadlessRestore {
        bool old;
        ~HeadlessRestore() { set_headless(old); }
    } restore{set_headless(false)};

    std::atomic<int64_t> pulls{0};
    std::unique_ptr<PreviewAudioDevice> device;
    REQUIRE_NOTHROW(device = std::make_unique<PreviewAudioDevice>(
                        2, 48000, [&pulls](float* out, int64_t frames) {
                            std::fill(out, out + frames * 2, 0.0f);
                            pulls.fetch_add(1);
                            return int64_t{0};
                        }));
    REQUIRE_NOTHROW(device->start());  // throws if the device won't start
    REQUIRE(device->running());

    // A capped wait for the device thread's first pull. The 2 s cap is the
    // plan's recommendation (D297, the plan's item 7): a hang detector, not
    // a timing test.
    testwait::wait_until([&pulls] { return pulls.load() != 0; },
                         "the device thread to pull audio (it never did)",
                         std::chrono::seconds(2));

    // A stop the device did not ask for, as when Windows takes the device
    // away: running() must follow miniaudio's live state, not remember that
    // start() once succeeded.
    device->stop_for_test();
    CHECK_FALSE(device->running());

    device.reset();  // destroying a device that has already stopped
}

TEST_CASE("PreviewAudioDevice headless runs and stops without a real device") {
    struct HeadlessRestore {
        bool old;
        ~HeadlessRestore() { set_headless(old); }
    } restore{set_headless(true)};

    std::atomic<int64_t> pulls{0};
    std::unique_ptr<PreviewAudioDevice> device;
    // Headless opens nothing, so this cannot throw even on a machine with no
    // sound card.
    REQUIRE_NOTHROW(device = std::make_unique<PreviewAudioDevice>(
                        2, 48000, [&pulls](float* out, int64_t frames) {
                            std::fill(out, out + frames * 2, 0.0f);
                            pulls.fetch_add(1);
                            return int64_t{0};
                        }));
    CHECK_FALSE(device->running());
    REQUIRE_NOTHROW(device->start());
    CHECK(device->running());

    device->stop_for_test();
    CHECK_FALSE(device->running());

    device.reset();
    // No device thread ever existed to pull from the source.
    CHECK(pulls.load() == 0);
}
