// Compile checks for the chart hash type (store/chart_hash.h) and the chart
// fingerprint type (store/chart_fingerprint.h). The build fails if either
// type gains a conversion it exists to stop.

#include <functional>
#include <string>
#include <string_view>
#include <type_traits>

#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"

namespace {

using hydra::store::ChartFingerprint;
using hydra::store::ChartHash;

// Promise M10: plain text does not become a chart hash, in any form, except
// through one of its named makers, and a chart hash does not become plain text.
static_assert(!std::is_convertible_v<std::string, ChartHash>);
static_assert(!std::is_convertible_v<const char*, ChartHash>);
static_assert(!std::is_convertible_v<std::string_view, ChartHash>);
static_assert(!std::is_constructible_v<ChartHash, std::string>);
static_assert(!std::is_constructible_v<ChartHash, const char*>);
static_assert(!std::is_constructible_v<ChartHash, std::string_view>);
static_assert(!std::is_convertible_v<ChartHash, std::string>);
static_assert(!std::is_convertible_v<ChartHash, std::string_view>);

// Nor is a chart hash compared with plain text: it compares with its own kind
// only. The same check on std::string shows it can say yes.
constexpr auto hash_equals_text = [](const auto& value, const std::string& text)
    -> decltype(value == text) { return value == text; };
static_assert(std::is_invocable_v<decltype(hash_equals_text), const std::string&,
                                  const std::string&>);
static_assert(!std::is_invocable_v<decltype(hash_equals_text), const ChartHash&,
                                   const std::string&>);
static_assert(std::is_invocable_v<std::equal_to<>, const ChartHash&, const ChartHash&>);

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
