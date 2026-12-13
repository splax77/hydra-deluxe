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
#include "core/winstr.h"
#include "stagetour/decryptor.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour_bytes.h"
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

TEST_CASE("stage tour list: every scanned song is its own row, told apart by its song id") {
    const std::vector<hydra::store::ChartLibraryEntry> entries = stage_tour_scan_entries();
    REQUIRE(entries.size() == 3);
    LibraryModel model;
    model.set_charts(entries);
    std::set<std::string> keys;
    for (const LibraryRow& row : model.rows()) {
        // A scanned song has no chart file, so its key is its song id.
        CHECK(row.entry.notespath.empty());
        CHECK(hydra::ui::row_key(row.entry) == row.entry.md5);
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
        REQUIRE(entry != nullptr);
        REQUIRE(entry->timing.has_value());
        if (entry->timing->length_ms)
            CHECK(hydra::ui::length_line(row) == app::format_duration(*entry->timing->length_ms / 1000.0));
        else
            CHECK(hydra::ui::length_line(row).empty());
    }
}

TEST_CASE("stage tour list: the heading counts the game's songs, and Clone Hero's still counts charts") {
    const hydra::GameRules& stage_tour = app::game_rules(app::GameMode::StageTour);
    const hydra::GameRules& clone_hero = app::game_rules(app::GameMode::CloneHero);
    // Stage Tour's heading, in the words the plan's player-visible list
    // quotes. It fails if the heading stops reading the game's song words or
    // its name.
    CHECK(hydra::ui::library_heading_count(95, 95, stage_tour) == "95 songs from Stage Tour");
    CHECK(hydra::ui::library_heading_count(5, 95, stage_tour) == "5 of 95 songs from Stage Tour");
    CHECK(hydra::ui::library_heading_count(1, 1, stage_tour) == "1 song from Stage Tour");
    // Clone Hero's heading, typed out as it has always read: it names no game
    // and counts charts. It fails if one character of it changes.
    CHECK(hydra::ui::library_heading_count(95, 95, clone_hero) == "95 charts");
    CHECK(hydra::ui::library_heading_count(5, 95, clone_hero) == "5 of 95 charts");
    CHECK(hydra::ui::library_heading_count(1, 1, clone_hero) == "1 chart");
}

TEST_CASE("stage tour list: the search hint leaves out the folder Stage Tour songs do not have") {
    CHECK(hydra::ui::library_search_hint(true).find("folder") == std::string::npos);
    CHECK(hydra::ui::library_search_hint(false).find("folder") != std::string::npos);
    CHECK(hydra::ui::library_search_hint(true).find("charter") != std::string::npos);
}
