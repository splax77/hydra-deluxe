// Compile checks for core/audio_time.h's types (the plan's promise M10). A
// type that gains a conversion still builds, and the mix-up it was made to
// stop compiles again with no error anywhere, so these lines stay.

#include "doctest.h"

#include <cstdint>
#include <functional>
#include <type_traits>

#include "core/audio_time.h"

namespace {

using hydra::audio::AudioFileMs;
using hydra::audio::AudioOffsetMs;
using hydra::audio::Frames;
using hydra::audio::PlayedMs;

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
