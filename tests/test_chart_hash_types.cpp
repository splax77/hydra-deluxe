// Compile checks for the chart fingerprint type (store/chart_fingerprint.h).
// The build fails if the type gains a conversion it exists to stop.

#include <string>
#include <string_view>
#include <type_traits>

#include "store/chart_fingerprint.h"

namespace {

using hydra::store::ChartFingerprint;

// Promise M10: plain text does not become a fingerprint, in either form, and
// a fingerprint does not become plain text. from_text is the one maker.
static_assert(!std::is_convertible_v<std::string, ChartFingerprint>);
static_assert(!std::is_convertible_v<const char*, ChartFingerprint>);
static_assert(!std::is_convertible_v<std::string_view, ChartFingerprint>);
static_assert(!std::is_constructible_v<ChartFingerprint, std::string>);
static_assert(!std::is_constructible_v<ChartFingerprint, const char*>);
static_assert(!std::is_convertible_v<ChartFingerprint, std::string>);

// Promise M10: the fingerprint has no empty(), so sig_can_show_unchanged is
// the only emptiness test. The same check on std::string shows it can say yes.
constexpr auto calls_empty = [](const auto& value) -> decltype(value.empty(), void()) {};
static_assert(std::is_invocable_v<decltype(calls_empty), const std::string&>);
static_assert(!std::is_invocable_v<decltype(calls_empty), const ChartFingerprint&>);

// Nor is it compared with plain text, which would be a second emptiness test
// (`sig == ""`).
constexpr auto equals_text = [](const auto& value, const char* text) -> decltype(value == text) {
    return value == text;
};
static_assert(std::is_invocable_v<decltype(equals_text), const std::string&, const char*>);
static_assert(!std::is_invocable_v<decltype(equals_text), const ChartFingerprint&, const char*>);

}  // namespace
