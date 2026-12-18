// The fill version on disk (plan T1, promise M11): the store keeps it in the
// profiles table's legacy_fills column as the integer it has always held, so
// a library written before the fill version became one type reads the same.
// The store's one encode and one decode are in store/record_store.cpp.

#include "doctest.h"

#include <cstdio>
#include <string>

#include "app/analysis.h"
#include "core/fill_rule.h"
#include "core/model.h"
#include "corpus_util.h"   // analyzed
#include "db_file_util.h"  // exec_on_file, scalar_on_file
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "store/record_store.h"
#include "store_fixtures.h"  // at4, fixture_chart, store_fixture_settings
#include "temp_util.h"

using namespace hydra;
using namespace hydra::store;
using hydra::test::at4;
using hydra::test::exec_on_file;
using hydra::test::scalar_on_file;

namespace {

// The fixture's profile with `rule` in its lens and nothing else changed.
Profile profile_under(FillDeadlineRule rule) {
    Profile profile = at4();
    LensTestDoor::fill_rule(ProfileTestDoor::lens(profile)) = rule;
    return profile;
}

// The fixture chart really analyzed under `rule`, so its record carries the
// rule the profile names.
const HydraRecord& record_under_rule(FillDeadlineRule rule) {
    app::AnalysisSettings settings = hydra::test::store_fixture_settings(4);
    settings.fill_rule = rule;
    return corpus::analyzed(hydra::test::fixture_chart(), settings);
}

// The other rule: the one a row must not be found under.
FillDeadlineRule other_rule(FillDeadlineRule rule) {
    return rule == FillDeadlineRule::Ch10 ? FillDeadlineRule::Ch11 : FillDeadlineRule::Ch10;
}

}  // namespace

TEST_CASE("the store writes Clone Hero 1.0 as 1 and 1.1 as 0 in the legacy_fills column") {
    const struct {
        FillDeadlineRule rule;
        int64_t column;
    } cases[] = {{FillDeadlineRule::Ch10, 1}, {FillDeadlineRule::Ch11, 0}};
    for (const auto& c : cases) {
        CAPTURE(c.column);
        const std::string path = testtemp::temp_path("fill_version_write", ".db");
        std::remove(path.c_str());
        {
            RecordStore store = RecordStoreTestDoor::open(path);
            store.save(prepare_record(ChartHash::from_digest_hex("h"), profile_under(c.rule),
                                      record_under_rule(c.rule)));
        }
        CHECK(scalar_on_file(path, "SELECT COUNT(*) FROM profiles") == 1);
        CHECK(scalar_on_file(path, "SELECT legacy_fills FROM profiles") == c.column);
        std::remove(path.c_str());
    }
}

TEST_CASE("the store reads 1 in the legacy_fills column as Clone Hero 1.0 and 0 as 1.1") {
    // Each row is saved under the other rule, then its column is set by plain
    // SQL, so only the integer written by hand can make the lookup find it.
    const struct {
        const char* sql;
        FillDeadlineRule rule;
    } cases[] = {{"UPDATE profiles SET legacy_fills = 1", FillDeadlineRule::Ch10},
                 {"UPDATE profiles SET legacy_fills = 0", FillDeadlineRule::Ch11}};
    for (const auto& c : cases) {
        CAPTURE(c.sql);
        const std::string path = testtemp::temp_path("fill_version_read", ".db");
        std::remove(path.c_str());
        const FillDeadlineRule saved_under = other_rule(c.rule);
        const ChartHash id = ChartHash::from_digest_hex("h");
        {
            RecordStore store = RecordStoreTestDoor::open(path);
            store.save(prepare_record(id, profile_under(saved_under), record_under_rule(saved_under)));
        }
        exec_on_file(path, c.sql);
        {
            RecordStore reopened = RecordStoreTestDoor::open(path);
            CHECK(reopened.lookup_one(id, profile_under(c.rule)).status == RecordStatus::Ready);
            CHECK(reopened.lookup_one(id, profile_under(saved_under)).status ==
                  RecordStatus::NotAnalyzed);
        }
        std::remove(path.c_str());
    }
}
