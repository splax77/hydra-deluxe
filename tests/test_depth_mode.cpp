// The score range's mode (DepthMode, search/engine.h) is one type in the
// settings: an integer never passes for it, nor it for one, and the settings
// file and the store keep the integers they have always held.
// app/depth_mode_int.h is the one crossing.

#include "doctest.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <type_traits>
#include <utility>

#include "app/analysis.h"
#include "app/config.h"
#include "core/model.h"
#include "corpus_util.h"   // analyzed
#include "db_file_util.h"  // exec_on_file, scalar_on_file
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "search/engine.h"
#include "store/record_store.h"
#include "store_fixtures.h"  // at4, fixture_chart, store_fixture_settings
#include "temp_util.h"

using namespace hydra;
using namespace hydra::store;
using hydra::app::GameMode;
using hydra::app::Settings;
using hydra::test::at4;
using hydra::test::exec_on_file;
using hydra::test::scalar_on_file;

namespace {

// Whether `a == b` compiles for an A and a B.
template <typename A, typename B, typename = void>
struct EqualityComparable : std::false_type {};
template <typename A, typename B>
struct EqualityComparable<A, B, std::void_t<decltype(std::declval<A>() == std::declval<B>())>>
    : std::true_type {};

}  // namespace

// Promise M10: neither way converts, an enum class is not built from an
// integer by parentheses, and an integer does not compare with the mode.
static_assert(!std::is_convertible_v<int, DepthMode>);
static_assert(!std::is_convertible_v<DepthMode, int>);
static_assert(!std::is_constructible_v<DepthMode, int>);
static_assert(!EqualityComparable<int, DepthMode>::value);
static_assert(!EqualityComparable<DepthMode, int>::value);
// The check above can see a comparison that does compile.
static_assert(EqualityComparable<DepthMode, DepthMode>::value);

namespace {

// The fixture's profile with the lens Settings::lens files `mode` under, and
// nothing else changed.
Profile profile_with_mode(DepthMode mode) {
    Settings s;
    s.depth_mode = mode;
    Profile profile = at4();
    LensTestDoor::depth_mode(ProfileTestDoor::lens(profile)) = s.lens().depth_unit();
    return profile;
}

// The fixture chart really analyzed under `mode`.
const HydraRecord& record_under_mode(DepthMode mode) {
    app::AnalysisSettings settings = hydra::test::store_fixture_settings(4);
    settings.depth_mode = mode;
    return corpus::analyzed(hydra::test::fixture_chart(), settings);
}

// The other mode: the one a row must not be found under.
DepthMode other_mode(DepthMode mode) {
    return mode == DepthMode::Points ? DepthMode::Scores : DepthMode::Points;
}

// The depth_mode line a settings file holds after `text` is loaded and saved
// back under Clone Hero.
std::string mode_line_after_round_trip(const char* tag, const std::string& text) {
    const testtemp::ScopedFile in(std::string(tag) + "_in", ".ini");
    const testtemp::ScopedFile out(std::string(tag) + "_out", ".ini");
    {
        std::ofstream f(in.path, std::ios::trunc);
        f << text;
    }
    const Settings loaded = Settings::load_file(in.path, GameMode::CloneHero);
    REQUIRE(loaded.save_file(out.path, GameMode::CloneHero));
    std::ifstream f(out.path);
    std::string found;
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("depth_mode=", 0) == 0) found = line;
    }
    return found;
}

}  // namespace

// Promise M11, written through the store and read with plain SQL.
TEST_CASE("the store writes points as 1 and scores as 0 in the depth_mode column") {
    const struct {
        DepthMode mode;
        int64_t column;
    } cases[] = {{DepthMode::Points, 1}, {DepthMode::Scores, 0}};
    for (const auto& c : cases) {
        CAPTURE(c.column);
        const std::string path = testtemp::temp_path("depth_mode_write", ".db");
        std::remove(path.c_str());
        {
            RecordStore store = RecordStoreTestDoor::open(path);
            store.save(prepare_record(ChartHash::from_digest_hex("h"), profile_with_mode(c.mode),
                                      record_under_mode(c.mode)));
        }
        CHECK(scalar_on_file(path, "SELECT COUNT(*) FROM profiles") == 1);
        CHECK(scalar_on_file(path, "SELECT depth_mode FROM profiles") == c.column);
        std::remove(path.c_str());
    }
}

// Promise M11, written with plain SQL and read through the store.
TEST_CASE("the store reads 1 in the depth_mode column as points and 0 as scores") {
    // Each row is saved under the other mode, then its column is set by plain
    // SQL, so only the integer written by hand can make the lookup find it.
    const struct {
        const char* sql;
        DepthMode mode;
    } cases[] = {{"UPDATE profiles SET depth_mode = 1", DepthMode::Points},
                 {"UPDATE profiles SET depth_mode = 0", DepthMode::Scores}};
    for (const auto& c : cases) {
        CAPTURE(c.sql);
        const std::string path = testtemp::temp_path("depth_mode_read", ".db");
        std::remove(path.c_str());
        const DepthMode saved_under = other_mode(c.mode);
        const ChartHash id = ChartHash::from_digest_hex("h");
        {
            RecordStore store = RecordStoreTestDoor::open(path);
            store.save(prepare_record(id, profile_with_mode(saved_under), record_under_mode(saved_under)));
        }
        exec_on_file(path, c.sql);
        {
            RecordStore reopened = RecordStoreTestDoor::open(path);
            CHECK(reopened.lookup_one(id, profile_with_mode(c.mode)).status == RecordStatus::Ready);
            CHECK(reopened.lookup_one(id, profile_with_mode(saved_under)).status ==
                  RecordStatus::NotAnalyzed);
        }
        std::remove(path.c_str());
    }
}

// Promise M13: the key and its value text come back unchanged, for each mode.
TEST_CASE("A settings file's depth_mode line keeps its key and value through a load and a save") {
    for (const char* line : {"depth_mode=0", "depth_mode=1"}) {
        CAPTURE(line);
        CHECK(mode_line_after_round_trip("depth_mode", std::string(line) + "\n") == line);
    }
}

TEST_CASE("The depth_mode line's 1 loads as points and its 0 as scores") {
    const testtemp::ScopedFile points("depth_mode_points", ".ini");
    const testtemp::ScopedFile scores("depth_mode_scores", ".ini");
    std::ofstream(points.path, std::ios::trunc) << "depth_mode=1\n";
    std::ofstream(scores.path, std::ios::trunc) << "depth_mode=0\n";
    CHECK(Settings::load_file(points.path, GameMode::CloneHero).depth_mode == DepthMode::Points);
    CHECK(Settings::load_file(scores.path, GameMode::CloneHero).depth_mode == DepthMode::Scores);
}
