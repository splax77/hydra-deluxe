// Tests for the library screen's Stage Tour words that Clone Hero shares: the
// scan dialog's title (scan_modal_id), the Search tips' squeeze meanings
// (app::search_tips), and the batch confirm's and settings button's fill
// lines (batch_settings_summary, settings_changes_summary), the cap's name and
// value (app::cap_name, app::cap_value_text), and the Game folder window's
// In the library row (library_row_value, AppState::stage_tour_hidden_songs)
// on an install the test writes (stagetour_install.h). Each Stage Tour
// answer is checked through its owner, and each Clone Hero answer is checked
// to be what it was.

#include "doctest.h"

#include <cstring>
#include <string>
#include <vector>

#include <chrono>
#include <cstdint>
#include <optional>
#include <thread>

#include "app/config.h"         // GameMode, game_rules, cap_name, cap_value_text
#include "app/library_query.h"  // search_tips, SearchTip
#include "app/path_view.h"      // power_short
#include "app/stagetour_library.h"  // scan_stage_tour_package, library_listed_line
#include "app/stagetour_song.h"     // set_stage_tour_decrypt_for_test
#include "core/model.h"         // has_early_fill, is_clone_hero_cap
#include "core/winstr.h"        // join_folder, same_folder
#include "scoped_game_mode.h"
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "stagetour/decryptor.h"   // PassThroughDecryptor
#include "stagetour/key_assets.h"  // KeyAsset, KeyAssets
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_bytes.h"
#include "stagetour_install.h"
#include "stagetour_install_folder.h"
#include "temp_util.h"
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

TEST_CASE("stage tour library: the scan dialog has its own id in Stage Tour, and Clone Hero keeps its own") {
    // Clone Hero's id is the one the GUI tests and the MCP notes drive.
    CHECK(std::strcmp(detail::scan_modal_id(GameMode::CloneHero), detail::kScanModalId) == 0);
    // Stage Tour's is another window, so it never opens or closes Clone Hero's.
    const std::string stage_tour = detail::scan_modal_id(GameMode::StageTour);
    CHECK(stage_tour == detail::kStageTourScanModalId);
    CHECK(stage_tour != detail::kScanModalId);
    // Its title names songs: Stage Tour has no chart folders.
    CHECK_FALSE(mentions(stage_tour, "chart"));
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
        CHECK(mentions(summary, "fills") == early_fills);
        CHECK(mentions(summary, detail::kEarlyFillWindowName) == early_fills);
        // A setting every game has is still named.
        CHECK(mentions(summary, detail::kNoteShuffleName));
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
        INFO(d.sp_cap_name << ": " << d.sp_cap);
        CHECK(d.sp_cap_name == name);
        CHECK(d.sp_cap.rfind(std::to_string(game_cap) + " bars", 0) == 0);
        CHECK(mentions(d.sp_cap, rule));
        CHECK_FALSE(mentions(d.sp_cap, other_game));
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

TEST_CASE("stage tour library: the Game folder window's In the library row comes from the kept list") {
    // No list kept yet: the row is left out.
    CHECK_FALSE(detail::library_row_value(nullptr, 3).has_value());
    // A read that failed: its sentence.
    hydra::ui::StageTourHiddenSongs failed;
    failed.error = "The manifest could not be read.";
    CHECK(detail::library_row_value(&failed, 3) == failed.error);
    // A list: the library's count and the hidden songs, worded by the scan's owner.
    hydra::ui::StageTourHiddenSongs kept;
    kept.songs = {{"Calibration Track", "Test Band"}};
    CHECK(detail::library_row_value(&kept, 3) == app::library_listed_line(3, kept.songs));
}

namespace {

namespace st = hydra::stagetour;

// An install whose manifest lists "song_a" and hides "song_b" when `hide_b`.
void write_test_install(const std::string& folder, bool hide_b) {
    stinstall::write_install(
        folder, stinstall::snare_song_file(), [&](const std::vector<uint8_t>& song, const stbytes::Bytes16& key) {
            const std::string manifest = stinstall::manifest_listing(
                {{"song_a", "Snare Song", "Test Band"}, {"song_b", "Calibration Track", "Test Band", hide_b}}, song);
            return stinstall::package_with_manifest(manifest, {"song_a", "song_b"}, song, key);
        });
}

// The hidden songs the scan's owner reads from the install in `folder`.
std::vector<app::HiddenSong> owner_hidden(const std::string& folder, const std::string& build_id) {
    st::SongSource source(folder, st::SongSource::Decrypt::PassThrough);
    return app::scan_stage_tour_package(source.package(), source.keys(), source.decryptor(), build_id).hidden;
}

void check_same(const std::vector<app::HiddenSong>& kept, const std::vector<app::HiddenSong>& owner) {
    REQUIRE(kept.size() == owner.size());
    for (size_t i = 0; i < kept.size(); ++i) {
        CHECK(kept[i].title == owner[i].title);
        CHECK(kept[i].artist == owner[i].artist);
    }
}

}  // namespace

TEST_CASE("stage tour library: the store's open and the scan both hand AppState the install's hidden songs") {
    // Both modes are process-wide; Clone Hero comes back however the test ends.
    struct CloneHeroAfter {
        ~CloneHeroAfter() {
            app::set_game_mode(GameMode::CloneHero);
            hydra::ui::remember_game_mode(GameMode::CloneHero);
        }
    } reset;
    ScratchPaths clone_hero("st_lib_hidden");
    const std::string root = testtemp::temp_dir("st_lib_hidden_st");
    ScopedPathOverrides stage_tour_paths([&](app::PathOverrides& o) {
        o.stagetour_db_path = hydra::join_folder(root, "hydra_stagetour.db");
        o.stagetour_ini_path = hydra::join_folder(root, "hydra_stagetour_settings.ini");
    });
    const std::string folder = hydra::join_folder(root, "Stage Tour Copy");
    ScopedHook steam_seam(hydra::ui::set_steam_folder_for_test, hydra::join_folder(root, "No Steam"));
    ScopedHook decrypt_seam(hydra::app::set_stage_tour_decrypt_for_test, st::SongSource::Decrypt::PassThrough);
    stfolder::write_placeholder_install(folder);
    write_test_install(folder, true);

    {
        hydra::ui::AppState app;
        app.wait_store_open();
        REQUIRE(app.set_game_mode(GameMode::StageTour));
        app.tick(0.0);
        // No install yet, so no list.
        CHECK(app.stage_tour_hidden_songs() == nullptr);
        REQUIRE(app.choose_stage_tour_folder(folder));
        app.wait_store_open();
        REQUIRE(app.store_ready());

        // The store's open read the list for the install the app holds.
        const st::InstallSearch& install = app.stage_tour_install();
        const hydra::ui::StageTourHiddenSongs* kept = app.stage_tour_hidden_songs();
        REQUIRE(kept != nullptr);
        CHECK(kept->error.empty());
        CHECK(hydra::same_folder(kept->folder, install.folder));
        CHECK(kept->build_id == install.build_id);
        const std::vector<app::HiddenSong> hidden = owner_hidden(folder, install.build_id);
        CHECK_FALSE(hidden.empty());  // the manifest hides song_b
        check_same(kept->songs, hidden);

        // The package changes under the same install: the scan reads the list again.
        write_test_install(folder, false);
        app.start_scan();
        REQUIRE(app.scan_job != nullptr);
        for (int i = 0; i < 2000 && !app.scan_job->snapshot().finished; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        REQUIRE(app.scan_job->snapshot().finished);
        app.tick_library(0.0);  // collects the finished scan
        kept = app.stage_tour_hidden_songs();
        REQUIRE(kept != nullptr);
        CHECK(kept->error.empty());
        const std::vector<app::HiddenSong> after = owner_hidden(folder, install.build_id);
        CHECK(after.size() != hidden.size());
        check_same(kept->songs, after);
    }
    testtemp::remove_dir(root);
}

namespace {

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
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    st::KeyAsset key;
    key.name = "manifest key";
    key.data = {1, 2, 3};
    key.md5 = p.manifest_key_asset_md5;
    st::KeyAssets keys;
    keys.assets.push_back(key);
    st::PassThroughDecryptor decryptor(src);
    return app::scan_stage_tour_package(src, keys, decryptor, "27266962").entries;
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
        REQUIRE(listed != nullptr);
        INFO(listed->md5);
        // The song list names both, so an empty cell is a miss, not a match.
        REQUIRE_FALSE(listed->album.empty());
        REQUIRE_FALSE(listed->charter.empty());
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
