// Tests for Stage Tour's own words on screens Clone Hero shares: the meter's
// name (power_name, power_short), the path report's columns and empty-page
// sentence and the opened row's hover hints. Each Clone Hero text is checked
// to be what it was; each Stage Tour text is checked against what the code
// works out.

#include "doctest.h"

#include <string>
#include <vector>

#include "app/config.h"
#include "app/library_query.h"
#include "app/path_report_view.h"
#include "app/path_view.h"
#include "app/report.h"
#include "core/model.h"  // the game rules tables (core/game_rules.h)
#include "ui/library_parts.h"  // shown_search_tips

namespace app = hydra::app;

namespace {

using app::GameMode;

bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("stage tour words: the path report's Stage Tour columns drop Early fill and never say SP") {
    const auto ch = app::path_report_view::path_columns(GameMode::CloneHero);
    const auto stour = app::path_report_view::path_columns(GameMode::StageTour);
    const auto has_column = [](const auto& cols, const std::string& id) {
        for (const auto& c : cols)
            if (c.id == id) return true;
        return false;
    };
    // Clone Hero keeps every column; Stage Tour has no early fill to show.
    CHECK(has_column(ch, "efill"));
    CHECK_FALSE(has_column(stour, "efill"));
    CHECK(stour.size() + 1 == ch.size());
    // Clone Hero's columns are the open mode's by default, so the window's
    // call with no mode is unchanged for Clone Hero.
    REQUIRE(app::game_mode() == GameMode::CloneHero);
    const auto open = app::path_report_view::path_columns();
    REQUIRE(open.size() == ch.size());
    for (size_t i = 0; i < ch.size(); ++i) {
        CHECK(open[i].title == ch[i].title);
        CHECK(open[i].definition == ch[i].definition);
    }
    // Stage Tour's help texts name the meter its way and drop every fill
    // deadline and early fill clause; the Charter column stays.
    CHECK(has_column(stour, "charter"));
    bool names_meter = false;
    for (const auto& c : stour) {
        INFO(c.id << ": " << c.definition);
        CHECK_FALSE(has(c.definition, "SP "));
        CHECK_FALSE(has(c.definition, app::power_name(GameMode::CloneHero)));
        CHECK_FALSE(has(c.definition, "early fill"));
        CHECK_FALSE(has(c.definition, "deadline"));
        names_meter = names_meter || has(c.definition, app::power_name(GameMode::StageTour));
    }
    CHECK(names_meter);
}

TEST_CASE("stage tour words: the empty page's sentence names Stage Tour's cap and no fill rule") {
    const std::string ch =
        app::report::nothing_under_settings("drums", 4, "CH 1.1 fills", GameMode::CloneHero);
    const std::string stour =
        app::report::nothing_under_settings("drums", 4, std::string(), GameMode::StageTour);
    CHECK(has(ch, app::power_short(GameMode::CloneHero) + " cap"));
    CHECK(has(stour, app::power_short(GameMode::StageTour) + " cap"));
    CHECK_FALSE(has(stour, "fills"));
    CHECK(app::power_short(GameMode::StageTour) != app::power_short(GameMode::CloneHero));
}

TEST_CASE("stage tour words: Clone Hero's path report columns still say Star Power, SP and early fill") {
    // The Clone Hero words are the contract: a Stage Tour change must not move them.
    for (const auto& c : app::path_report_view::path_columns(GameMode::CloneHero)) {
        INFO(c.id << ": " << c.definition);
        if (c.id == "acts") CHECK(has(c.definition, "Star Power"));
        if (c.id == "sqin" || c.id == "sqout") CHECK(has(c.definition, "SP phrase notes"));
        if (c.id == "efill") CHECK(has(c.definition, "early fill"));
    }
}

TEST_CASE("stage tour words: the Average multiplier help follows whether the game counts solo bonuses") {
    // The text follows GameRules::average_multiplier_counts_solo, the field
    // average_multiplier_score reads, so each game's table is checked first.
    REQUIRE_FALSE(hydra::kCloneHeroRules.average_multiplier_counts_solo);
    REQUIRE(hydra::kStageTourRules.average_multiplier_counts_solo);
    auto mult_definition = [](GameMode game) -> std::string {
        for (const auto& c : app::path_report_view::path_columns(game))
            if (c.id == "mult") return c.definition;
        FAIL("no mult column");
        return std::string();
    };
    // Clone Hero's words, typed out, are unchanged.
    CHECK(mult_definition(GameMode::CloneHero) ==
          "Average multiplier: the score without solo bonuses divided by the base score "
          "(every note at 1x).");
    CHECK(mult_definition(GameMode::StageTour) ==
          "Average multiplier: the score, solo bonuses included, divided by the base score "
          "(every note at 1x).");
}

TEST_CASE("stage tour words: Search tips lose only the folder row in Stage Tour") {
    const auto& all = app::search_tips();
    const auto ch = hydra::ui::detail::shown_search_tips(GameMode::CloneHero);
    const auto stour = hydra::ui::detail::shown_search_tips(GameMode::StageTour);
    // Clone Hero shows every tip, in order.
    REQUIRE(ch.size() == all.size());
    for (size_t i = 0; i < all.size(); ++i) CHECK(ch[i].example == all[i].example);
    // Stage Tour's list is Clone Hero's less the tip the parser reads as the folder field.
    REQUIRE(stour.size() + 1 == all.size());
    for (const app::SearchTip& tip : stour)
        for (const app::QueryTerm& term :
             app::parse_library_query(tip.example, hydra::kStageTourRules).terms)
            CHECK(term.field != app::QueryField::Folder);
}

TEST_CASE("stage tour words: the hover hints keep Clone Hero's text and name Stage Tour's meter") {
    // Clone Hero's two hints, typed out word for word, so a Stage Tour change
    // cannot move them.
    CHECK(app::transfer_scale_hint(GameMode::CloneHero) ==
          "Star Power length is counted in measures, not milliseconds. Where measures at the SP end "
          "last a different time than at the activation, only part of your activation timing carries "
          "to the SP end. Hitting the activation 50 ms late might move the SP end only 25 ms. Early "
          "and late hits can scale differently when the activation or the SP end sits right on a "
          "tempo or time signature change.");
    CHECK(app::overfill_hint(GameMode::CloneHero) ==
          "A phrase collected during Star Power would have pushed the meter past the SP cap, so the "
          "cap cut the SP end short. The note that filled the meter now moves the SP end, instead of "
          "the activation. The ms figures are still measured at the SP end. Only the note whose "
          "timing moves them changes.");
    for (const std::string& hint :
         {app::transfer_scale_hint(GameMode::StageTour), app::overfill_hint(GameMode::StageTour)}) {
        INFO(hint);
        CHECK(has(hint, app::power_name(GameMode::StageTour)));
        CHECK_FALSE(has(hint, "SP "));
        CHECK_FALSE(has(hint, app::power_name(GameMode::CloneHero)));
    }
}
