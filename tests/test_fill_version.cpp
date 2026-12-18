// The fill version (FillDeadlineRule, core/fill_rule.h) is one type: a
// true/false or a number never passes for it, nor it for them, and the
// settings file keeps its fill line's text through a load and a save.

#include "doctest.h"

#include <fstream>
#include <string>
#include <type_traits>

#include "app/config.h"
#include "core/fill_rule.h"
#include "temp_util.h"

using hydra::FillDeadlineRule;
using hydra::app::GameMode;
using hydra::app::Settings;

// Promise M10: neither way converts, and an enum class is not built from a
// true/false or a number by parentheses either.
static_assert(!std::is_convertible_v<bool, FillDeadlineRule>);
static_assert(!std::is_convertible_v<int, FillDeadlineRule>);
static_assert(!std::is_convertible_v<FillDeadlineRule, bool>);
static_assert(!std::is_convertible_v<FillDeadlineRule, int>);
static_assert(!std::is_constructible_v<FillDeadlineRule, bool>);
static_assert(!std::is_constructible_v<FillDeadlineRule, int>);

namespace {

// The fill line a settings file holds after `text` is loaded and saved back,
// both under Clone Hero, a game with a fill rule.
std::string fill_line_after_round_trip(const char* tag, const std::string& text) {
    const testtemp::ScopedFile in(std::string(tag) + "_in", ".ini");
    const testtemp::ScopedFile out(std::string(tag) + "_out", ".ini");
    {
        std::ofstream f(in.path, std::ios::trunc);
        f << text;
    }
    const Settings loaded = Settings::load_file(in.path, GameMode::CloneHero);
    REQUIRE(loaded.save_file(out.path, GameMode::CloneHero));
    std::ifstream f(out.path);
    const std::string prefix = std::string(hydra::app::kLegacyFillsKey) + "=";
    std::string found;
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind(prefix, 0) == 0) found = line;
    }
    return found;
}

}  // namespace

// Promise M13: the key and its value text come back unchanged, on and off.
TEST_CASE("A settings file's fill line keeps its key and value through a load and a save") {
    const std::string key = hydra::app::kLegacyFillsKey;
    for (const char* value : {"1", "0"}) {
        CAPTURE(value);
        const std::string line = key + "=" + value;
        CHECK(fill_line_after_round_trip("fill_version", line + "\n") == line);
    }
}

TEST_CASE("The fill line's 1 loads as Clone Hero 1.0 and its 0 as 1.1") {
    const std::string key = hydra::app::kLegacyFillsKey;
    const testtemp::ScopedFile on("fill_version_on", ".ini");
    const testtemp::ScopedFile off("fill_version_off", ".ini");
    std::ofstream(on.path, std::ios::trunc) << key << "=1\n";
    std::ofstream(off.path, std::ios::trunc) << key << "=0\n";
    CHECK(Settings::load_file(on.path, GameMode::CloneHero).fill_rule == FillDeadlineRule::Ch10);
    CHECK(Settings::load_file(off.path, GameMode::CloneHero).fill_rule == FillDeadlineRule::Ch11);
}
