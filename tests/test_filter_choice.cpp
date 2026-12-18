// The choice a report window's filter dropdown has picked
// (report_view::FilterChoice, app/report_view.h). A plain number never turns
// into one by itself, so a window can't hold or reset its choice as a bare
// index; the build fails here if a conversion is added. A new one picks each
// report's every-row choice.

#include "doctest.h"

#include <initializer_list>
#include <type_traits>

#include "app/dm_report_view.h"
#include "app/path_report_view.h"
#include "app/report_view.h"

namespace {

using hydra::app::report_view::FilterChoice;

// An integer cannot make a FilterChoice, implicitly or by construction, nor
// be assigned to one.
static_assert(!std::is_convertible_v<int, FilterChoice>);
static_assert(!std::is_constructible_v<FilterChoice, int>);
static_assert(!std::is_assignable_v<FilterChoice&, int>);
// Nor does a FilterChoice pass for an integer.
static_assert(!std::is_convertible_v<FilterChoice, int>);

}  // namespace

TEST_CASE("filter choice: a new one and every_row keep every row in both reports") {
    namespace path_view = hydra::app::path_report_view;
    namespace dm_view = hydra::app::dm_report_view;
    const auto timing = path_view::timing_choices();
    const auto status = dm_view::status_choices();
    // A window starts on a new choice and resets to every_row().
    for (const FilterChoice choice : {FilterChoice(), FilterChoice::every_row()}) {
        REQUIRE(choice.index() < timing.size());
        REQUIRE(choice.index() < status.size());
        CHECK_FALSE(timing[choice.index()].tier.has_value());
        CHECK_FALSE(status[choice.index()].status.has_value());
    }
}
