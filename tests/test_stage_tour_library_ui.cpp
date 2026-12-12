// Tests for the library screen's Stage Tour words that Clone Hero shares: the
// scan dialog's title (scan_modal_id), the Search tips' squeeze meanings
// (app::search_tips), and the batch confirm's and settings button's fill
// lines (batch_settings_summary, settings_changes_summary). Each Stage Tour
// answer is checked through its owner, and each Clone Hero answer is checked
// to be what it was.

#include "doctest.h"

#include <cstring>
#include <string>
#include <vector>

#include "app/config.h"         // GameMode, game_rules
#include "app/library_query.h"  // search_tips, SearchTip
#include "core/model.h"         // has_early_fill
#include "scoped_game_mode.h"
#include "ui/library_parts.h"

namespace app = hydra::app;
namespace detail = hydra::ui::detail;

namespace {

using app::GameMode;

bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

// The words a meaning uses for an early fill.
constexpr const char* kEarlyFillWords = "early fill";

}  // namespace

TEST_CASE("stage tour library: the scan dialog has its own id in Stage Tour, and Clone Hero keeps its own") {
    // Clone Hero's id is the one the GUI tests and the MCP notes drive.
    CHECK(std::strcmp(detail::scan_modal_id(GameMode::CloneHero), detail::kScanModalId) == 0);
    // Stage Tour's is another window, so it never opens or closes Clone Hero's.
    const std::string stage_tour = detail::scan_modal_id(GameMode::StageTour);
    CHECK(stage_tour == detail::kStageTourScanModalId);
    CHECK(stage_tour != detail::kScanModalId);
    // Its title names songs: Stage Tour has no chart folders.
    CHECK_FALSE(has(stage_tour, "chart"));
}

TEST_CASE("stage tour library: the search tips name early fills only in a game that has them") {
    const std::vector<app::SearchTip>& clone_hero = app::search_tips();
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        const std::vector<app::SearchTip>& tips = app::search_tips(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        // Every game has the same keys, with the same examples, in the same order.
        REQUIRE(tips.size() == clone_hero.size());
        bool names_early_fill = false;
        for (size_t i = 0; i < tips.size(); ++i) {
            INFO(tips[i].example << ": " << tips[i].meaning);
            CHECK(tips[i].example == clone_hero[i].example);
            const bool names_it = has(std::string(tips[i].meaning), kEarlyFillWords);
            names_early_fill = names_early_fill || names_it;
            // A meaning differs from Clone Hero's only where Clone Hero's names
            // an early fill the game does not have.
            if (!has(std::string(clone_hero[i].meaning), kEarlyFillWords) || early_fills)
                CHECK(tips[i].meaning == clone_hero[i].meaning);
            else
                CHECK_FALSE(names_it);
        }
        // Clone Hero's squeeze tips still name the early fill; Stage Tour's never do.
        CHECK(names_early_fill == early_fills);
    }
    // Clone Hero's list is the one search_tips() always gave.
    CHECK(&app::search_tips(GameMode::CloneHero) == &clone_hero);
}

TEST_CASE("stage tour library: the Search tips popup shows Stage Tour's own meanings") {
    for (const app::SearchTip& tip : detail::shown_search_tips(GameMode::StageTour)) {
        INFO(tip.example << ": " << tip.meaning);
        CHECK_FALSE(has(std::string(tip.meaning), kEarlyFillWords));
    }
}

TEST_CASE("stage tour library: the batch confirm lists fill lines only in a game with early fills") {
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        const detail::BatchSettingsSummary d = detail::batch_settings_summary(app::Settings{});
        INFO("Stage Tour: " << (game == GameMode::StageTour));
        CHECK(d.fill_lines == early_fills);
        CHECK(d.fills.empty() == !early_fills);
        CHECK(d.early_fill.empty() == !early_fills);
        // The lines every game has stay.
        CHECK_FALSE(d.difficulty.empty());
        CHECK_FALSE(d.speed.empty());
        CHECK_FALSE(d.score_range.empty());
        CHECK_FALSE(d.path_limit.empty());
        CHECK_FALSE(d.safe_paths.empty());
    }
}

TEST_CASE("stage tour library: the settings summary names a changed fill setting only in a game with early fills") {
    app::Settings s;
    s.legacy_fills = !app::Settings{}.legacy_fills;
    s.early_fill_window_ms = app::Settings{}.early_fill_window_ms + 1;
    s.view_noteshuffle = !app::Settings{}.view_noteshuffle;
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        const std::string summary = detail::settings_changes_summary(s);
        INFO(summary);
        CHECK(has(summary, "fills") == early_fills);
        CHECK(has(summary, detail::kEarlyFillWindowName) == early_fills);
        // A setting every game has is still named.
        CHECK(has(summary, detail::kNoteShuffleName));
    }
}
