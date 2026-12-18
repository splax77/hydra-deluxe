// Tests for the Stage Tour side of ui/library_model: the rows a Stage Tour
// scan makes, as the library list shows them. No Stage Tour file ships in the
// repo, so the test writes its own package with stagetour_bytes.h and scans it
// through the pass-through decryptor, as test_stagetour_library.cpp does; the
// rows come from that real scan.

#include "doctest.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "app/config.h"          // game_rules, GameMode
#include "app/display_format.h"  // format_duration: the length line's owner
#include "app/stagetour_library.h"
#include "core/model.h"    // counted, group_thousands: the heading's count writers
#include "core/strutil.h"  // ends_with
#include "core/winstr.h"
#include "stagetour/decryptor.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour_bytes.h"
#include "stagetour_scan.h"
#include "ui/library_model.h"

namespace st = hydra::stagetour;
namespace app = hydra::app;
using hydra::ui::LibraryModel;
using hydra::ui::LibraryRow;

namespace {

// Three listed songs, one of them with no SongLength, so the list has a row
// with no length to show.
const char* kListedSongsManifest = R"({
  "Source": "Base",
  "Songs": {
    "song_a": { "Song": { "Name": "First Song", "Artist": "Band A", "Album": "Album A", "SongLength": 245153 },
                "Chart": { "Author": "Charter A" } },
    "song_b": { "Song": { "Name": "Second Song", "Artist": "Band B", "SongLength": 180500 },
                "Chart": { "Author": "Charter B" } },
    "song_c": { "Song": { "Name": "Third Song", "Artist": "Band C" },
                "Chart": { "Author": "Charter C" } }
  }
})";

std::vector<hydra::store::ChartLibraryEntry> stage_tour_scan_entries() {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    const std::string manifest = kListedSongsManifest;
    p.manifest.assign(manifest.begin(), manifest.end());
    p.songs.push_back({"song_a", stbytes::bytes16(0x30), {stbytes::bytes16(0x40), 4096, 64}, {stbytes::bytes16(0x50), 8192, 64}});
    p.songs.push_back({"song_b", stbytes::bytes16(0x30), {stbytes::bytes16(0x41), 12288, 64}, {stbytes::bytes16(0x51), 16384, 64}});
    p.songs.push_back({"song_c", stbytes::bytes16(0x30), {stbytes::bytes16(0x42), 20480, 64}, {stbytes::bytes16(0x52), 24576, 64}});
    return stscan::scan_test_package(p);
}

}  // namespace

TEST_CASE("stage tour list: every scanned song is its own row, told apart by its song id") {
    const std::vector<hydra::store::ChartLibraryEntry> entries = stage_tour_scan_entries();
    REQUIRE(entries.size() == 3);
    LibraryModel model;
    model.set_charts(entries);
    std::set<std::string> keys;
    for (const LibraryRow& row : model.rows()) {
        // A scanned song has no chart file, so its key is its song id.
        CHECK(row.entry.notespath.empty());
        CHECK(hydra::ui::row_key(row.entry) == row.entry.md5.text());
        keys.insert(hydra::ui::row_key(row.entry));
    }
    CHECK(keys.size() == model.rows().size());
    // The store's entry and the list's row of one song give the same key, so
    // a click's entry finds its row.
    for (const hydra::store::ChartLibraryEntry& e : entries) CHECK(keys.count(hydra::ui::row_key(e)) == 1);
}

TEST_CASE("stage tour list: the line under a title is the scanned length, and blank with none") {
    const std::vector<hydra::store::ChartLibraryEntry> entries = stage_tour_scan_entries();
    LibraryModel model;
    model.set_charts(entries);
    for (const LibraryRow& row : model.rows()) {
        const hydra::store::ChartLibraryEntry* entry = nullptr;
        for (const hydra::store::ChartLibraryEntry& e : entries)
            if (e.md5 == row.entry.md5) entry = &e;
        CHECK(entry != nullptr);
        if (entry == nullptr) continue;
        CHECK(entry->timing.has_value());
        if (!entry->timing.has_value()) continue;
        if (entry->timing->length_ms)
            CHECK(hydra::ui::length_line(row) == app::format_duration(*entry->timing->length_ms / 1000.0));
        else
            CHECK(hydra::ui::length_line(row).empty());
    }
}

TEST_CASE("stage tour list: the heading is the count alone, in each game's own words") {
    // Both games' headings are the count in the game's song words (counted,
    // the one count writer) and nothing after it; a narrowed list puts the
    // shown number and " of " in front. Stage Tour's fails if a game name
    // or any other tail follows the count.
    // A whole list of several rows, a narrowed one, and a list of one row.
    const size_t total = 95;
    const size_t shown = 5;
    const size_t one = 1;
    for (const app::GameMode mode : {app::GameMode::StageTour, app::GameMode::CloneHero}) {
        const hydra::GameRules& game = app::game_rules(mode);
        CAPTURE(game.game_name);
        const std::string whole = hydra::counted(static_cast<int64_t>(total), game.song_word, game.songs_word);
        const std::string heading = hydra::ui::library_heading_count(total, total, game);
        CHECK(heading == whole);
        CHECK(hydra::ui::library_heading_count(shown, total, game) ==
              hydra::group_thousands(static_cast<int64_t>(shown)) + " of " + whole);
        CHECK(hydra::ui::library_heading_count(one, one, game) ==
              hydra::counted(static_cast<int64_t>(one), game.song_word, game.songs_word));
        // The count's word is still the game's own: the heading ends with it,
        // and names no game.
        CHECK(hydra::ends_with(heading, game.songs_word));
        CHECK(heading.find(game.game_name) == std::string::npos);
    }
}

TEST_CASE("stage tour list: the search hint leaves out the folder Stage Tour songs do not have") {
    CHECK(hydra::ui::library_search_hint(true).find("folder") == std::string::npos);
    CHECK(hydra::ui::library_search_hint(false).find("folder") != std::string::npos);
    CHECK(hydra::ui::library_search_hint(true).find("charter") != std::string::npos);
}
