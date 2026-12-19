// Tests for the library screen's Stage Tour words that Clone Hero shares: the
// Search tips' squeeze meanings (app::search_tips), and the batch confirm's
// and settings button's fill
// lines (batch_settings_summary, settings_changes_summary), the cap's name and
// value (app::cap_name, app::cap_value_text), and the Album and Charter
// cells. Each Stage Tour answer is checked through its owner, and each Clone
// Hero answer is checked to be what it was.

#include "doctest.h"

#include <string>
#include <vector>

#include <cstdint>

#include "app/config.h"         // GameMode, game_rules, cap_name, cap_value_text
#include "app/library_query.h"  // search_tips, SearchTip
#include "app/path_view.h"      // power_short
#include "core/model.h"         // has_early_fill, is_clone_hero_cap
#include "scoped_game_mode.h"
#include "stagetour/package.h"
#include "stagetour_bytes.h"
#include "stagetour_scan.h"
#include "ui/app_state.h"
#include "ui/library_model.h"  // LibraryModel, library_cell_text, kColumnAlbum
#include "ui/library_parts.h"

namespace app = hydra::app;
namespace detail = hydra::ui::detail;

namespace {

using app::GameMode;

bool mentions(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

// The words a meaning uses for an early fill.
constexpr const char* kEarlyFillWords = "early fill";

}  // namespace

TEST_CASE("stage tour library: the search tips name early fills only in a game that has them") {
    const std::vector<app::SearchTip>& clone_hero = app::search_tips();
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        const std::vector<app::SearchTip>& tips = app::search_tips(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        // Every game has the same keys in the same order, with the same
        // examples but for stars:, which asks for the game's highest count.
        CHECK(tips.size() == clone_hero.size());
        if (tips.size() != clone_hero.size()) continue;
        bool names_early_fill = false;
        for (size_t i = 0; i < tips.size(); ++i) {
            INFO(tips[i].example << ": " << tips[i].meaning);
            if (clone_hero[i].example.substr(0, 6) == "stars:") {
                const app::LibraryQuery q =
                    app::parse_library_query(tips[i].example, app::game_rules(game));
                CHECK(q.errors.empty());
                CHECK(q.stars == std::optional<int>(app::game_rules(game).star_count));
                // Only a game with gold stars words the tip with them.
                CHECK(mentions(std::string(tips[i].meaning), "gold stars") ==
                      hydra::has_gold_stars(app::game_rules(game)));
                continue;
            }
            CHECK(tips[i].example == clone_hero[i].example);
            const bool names_it = mentions(std::string(tips[i].meaning), kEarlyFillWords);
            names_early_fill = names_early_fill || names_it;
            // A meaning differs from Clone Hero's only where Clone Hero's names
            // an early fill the game does not have.
            if (!mentions(std::string(clone_hero[i].meaning), kEarlyFillWords) || early_fills)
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
        CHECK_FALSE(mentions(std::string(tip.meaning), kEarlyFillWords));
    }
}

TEST_CASE("stage tour library: the batch confirm lists fill lines only in a game with early fills") {
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        const detail::BatchSettingsSummary d = detail::batch_settings_summary(app::Settings{});
        INFO("Stage Tour: " << (game == GameMode::StageTour));
        // The box's lines hold the Fills line exactly where the game has early fills.
        bool fills_line = false;
        for (const detail::BatchConfirmLine& line : detail::batch_confirm_lines(app::Settings{}, game))
            fills_line = fills_line || line.setting == app::AnalysisSetting::Fills;
        CHECK(fills_line == early_fills);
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

TEST_CASE("stage tour library: the batch confirm names 2x Bass and Note Shuffle only in a game that offers them") {
    app::Settings s;
    s.view_prodrums = true;
    s.view_bass2x = true;
    s.view_noteshuffle = true;
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const bool offered = app::game_rules(game).chart_modifier_rows;
        const std::string difficulty = detail::batch_settings_summary(s).difficulty;
        INFO(difficulty);
        CHECK(mentions(difficulty, detail::kBass2xName) == offered);
        CHECK(mentions(difficulty, detail::kNoteShuffleName) == offered);
        // A switch every game has is still named.
        CHECK(mentions(difficulty, detail::kProDrumsName));
    }
}

TEST_CASE("stage tour library: the settings summary names a changed fill setting only in a game with early fills") {
    app::Settings s;
    s.fill_rule = app::Settings{}.fill_rule == hydra::FillDeadlineRule::Ch10 ? hydra::FillDeadlineRule::Ch11
                                                                             : hydra::FillDeadlineRule::Ch10;
    s.early_fill_window_ms = app::Settings{}.early_fill_window_ms + 1;
    s.view_prodrums = !app::Settings{}.view_prodrums;
    s.view_bass2x = !app::Settings{}.view_bass2x;
    s.view_noteshuffle = !app::Settings{}.view_noteshuffle;
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const bool early_fills = hydra::has_early_fill(app::game_rules(game));
        // 2x Bass and Note Shuffle are named only in a game that offers
        // them, as the batch confirm names them.
        const bool chart_modifiers = app::game_rules(game).chart_modifier_rows;
        const std::string summary = detail::settings_changes_summary(s);
        INFO(summary);
        CHECK(mentions(summary, detail::kLegacyFillsName) == early_fills);
        CHECK(mentions(summary, detail::kEarlyFillWindowName) == early_fills);
        CHECK(mentions(summary, detail::kBass2xName) == chart_modifiers);
        CHECK(mentions(summary, detail::kNoteShuffleName) == chart_modifiers);
        // A setting every game has is still named.
        CHECK(mentions(summary, detail::kProDrumsName));
    }
}

TEST_CASE("stage tour library: the cap row, the settings summary and the cap's name follow the game") {
    const int game_cap = app::Settings{}.sp_cap;
    REQUIRE(hydra::is_clone_hero_cap(game_cap));
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        ScopedGameMode mode(game);
        const std::string other_game = app::game_name(
            game == GameMode::StageTour ? GameMode::CloneHero : GameMode::StageTour);
        const std::string rule = std::string(app::game_name(game)) + "'s rule";
        // The cap is named by the game's meter, as the path report names it.
        const std::string name = app::cap_name(game);
        CHECK(name.rfind(app::power_short(game), 0) == 0);
        CHECK(mentions(name, "cap"));
        // The confirm's row at the game's own cap: its bars and the game's rule.
        const detail::BatchSettingsSummary d = detail::batch_settings_summary(app::Settings{});
        const detail::BatchConfirmLine* cap_line = nullptr;
        const std::vector<detail::BatchConfirmLine> lines = detail::batch_confirm_lines(app::Settings{}, game);
        for (const detail::BatchConfirmLine& line : lines)
            if (line.setting == app::AnalysisSetting::SpCap) cap_line = &line;
        REQUIRE(cap_line != nullptr);
        INFO(cap_line->name << ": " << cap_line->value);
        CHECK(cap_line->name == name);
        CHECK(cap_line->value == d.sp_cap);
        CHECK(cap_line->value.rfind(std::to_string(game_cap) + " bars", 0) == 0);
        CHECK(mentions(cap_line->value, rule));
        CHECK_FALSE(mentions(cap_line->value, other_game));
        // Any other cap is a what-if in either game, and names no game's rule.
        app::Settings what_if;
        what_if.sp_cap = game_cap + 1;
        const detail::BatchSettingsSummary w = detail::batch_settings_summary(what_if);
        CHECK(w.sp_cap.rfind(std::to_string(what_if.sp_cap) + " bars", 0) == 0);
        CHECK(mentions(w.sp_cap, "what-if"));
        CHECK_FALSE(mentions(w.sp_cap, "rule"));
        // The settings summary names a changed cap by the same name.
        CHECK(mentions(detail::settings_changes_summary(what_if), name + " " + app::bars_text(what_if.sp_cap)));
    }
    // The two games' names differ, so Stage Tour's row never reads Clone Hero's.
    CHECK(app::cap_name(GameMode::StageTour) != app::cap_name(GameMode::CloneHero));
}

// Both games' settings columns offer the cap row: Stage Tour's by the user's
// choice, "Add the row" (session d2769b92-e6a3-4d40-ad44-aed1ea565fb4).
TEST_CASE("stage tour library: the settings column offers the cap row in both games") {
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        INFO("Stage Tour: " << (game == GameMode::StageTour));
        CHECK(detail::game_offers_setting(app::AnalysisSetting::SpCap, game));
    }
}

namespace {

namespace st = hydra::stagetour;

// Two listed songs whose album and charters the game's song list names, each
// one apart from the song's title and artist, so a cell filled from another
// field reads wrong. song_b's charters are a list, which the scan joins.
const char* kAlbumCharterManifest = R"({
  "Songs": {
    "song_a": { "Song": { "Name": "First Song", "Artist": "Band A", "Album": "Night Tapes" },
                "Chart": { "Author": "Pat Example" } },
    "song_b": { "Song": { "Name": "Second Song", "Artist": "Band B", "Album": "Day Tapes" },
                "Chart": { "Author": ["Sam Example", "Lee Example"] } }
  }
})";

// The scan owner's entries for a package whose manifest is
// kAlbumCharterManifest: the song list as the library reads it.
std::vector<hydra::store::ChartLibraryEntry> album_charter_entries() {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    const std::string manifest = kAlbumCharterManifest;
    p.manifest.assign(manifest.begin(), manifest.end());
    p.songs.push_back({"song_a", stbytes::bytes16(0x30), {stbytes::bytes16(0x40), 4096, 64}, {stbytes::bytes16(0x50), 8192, 64}});
    p.songs.push_back({"song_b", stbytes::bytes16(0x30), {stbytes::bytes16(0x41), 12288, 64}, {stbytes::bytes16(0x51), 16384, 64}});
    return stscan::scan_test_package(p);
}

}  // namespace

TEST_CASE("stage tour library: the Album and Charter cells are what the game's song list names") {
    const std::vector<hydra::store::ChartLibraryEntry> entries = album_charter_entries();
    REQUIRE(entries.size() == 2);
    hydra::ui::LibraryModel model;
    model.set_charts(entries);
    REQUIRE(model.rows().size() == entries.size());
    for (const hydra::ui::LibraryRow& row : model.rows()) {
        const hydra::store::ChartLibraryEntry* listed = nullptr;
        for (const hydra::store::ChartLibraryEntry& e : entries)
            if (e.md5 == row.entry.md5) listed = &e;
        CHECK(listed != nullptr);
        if (listed == nullptr) continue;
        INFO(listed->md5.text());
        // The song list names both, so an empty cell is a miss, not a match.
        CHECK_FALSE(listed->album.empty());
        CHECK_FALSE(listed->charter.empty());
        CHECK(hydra::ui::library_cell_text(row, hydra::ui::kColumnAlbum) == listed->album);
        CHECK(hydra::ui::library_cell_text(row, hydra::ui::kColumnCharter) == listed->charter);
        // And the song list's own words, not only what the scan returned.
        if (listed->title == "First Song") {
            CHECK(listed->album == "Night Tapes");
            CHECK(listed->charter == "Pat Example");
        } else {
            CHECK(listed->album == "Day Tapes");
            CHECK(listed->charter.find("Sam Example") != std::string::npos);
            CHECK(listed->charter.find("Lee Example") != std::string::npos);
        }
    }
}
