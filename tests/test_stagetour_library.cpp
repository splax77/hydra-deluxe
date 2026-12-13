// Tests for app/stagetour_library: the Stage Tour library scan. No Stage Tour
// file ships in the repo (GC4), so each test writes its own package with
// stagetour_bytes.h, with a manifest of its own as the package's manifest
// bytes, and reads it through the pass-through decryptor, which hands the
// manifest back as the package holds it.

#include "doctest.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/analysis.h"  // save_scan_as_library
#include "app/song_length.h"
#include "app/stagetour_library.h"
#include "core/winstr.h"
#include "parse/stagetour_chart.h"
#include "stagetour/decryptor.h"
#include "stagetour/key_assets.h"
#include "stagetour/package.h"
#include "stagetour_bytes.h"
#include "store/record_store.h"
#include "store/stored_versions.h"
#include "temp_util.h"

namespace st = hydra::stagetour;
namespace app = hydra::app;
namespace store = hydra::store;

namespace {

// Three songs: one listed with every field, one tutorial the manifest hides,
// and one listed song whose manifest entry leaves out its album and says
// Hidden false. The index holds a fourth song the manifest does not list.
// Author comes in both of the game's forms: a list of names, as the real
// manifest gives its listed songs, and a lone name as text, as it gives its
// hidden ones.
const char* kScanManifest = R"({
  "Source": "Base",
  "Songs": {
    "song_b": {
      "Song": { "Name": "Second Song", "Artist": "Band B", "SongLength": 180500 },
      "Chart": { "Author": "Charter B", "Hidden": false }
    },
    "tut_basics": {
      "Song": { "Name": "Tutorial", "Artist": "Teacher", "Album": "Lessons", "SongLength": 60000 },
      "Chart": { "Author": "Charter T", "Hidden": true }
    },
    "song_a": {
      "Song": { "Name": "First Song", "Artist": "Band A", "Album": "Album A", "SongLength": 245153 },
      "Chart": { "Author": ["Charter A", "Charter Z"] },
      "Credits": { "Publisher": "P", "Writer": "W" }
    }
  }
})";

stbytes::Package library_package(const std::string& manifest) {
    stbytes::Package p;
    p.magic = st::kPackageMagic;
    p.version = st::kPackageVersion;
    p.manifest_key_asset_md5 = stbytes::bytes16(0x10);
    p.manifest_salt = stbytes::bytes16(0x20);
    p.manifest.assign(manifest.begin(), manifest.end());
    p.songs.push_back({"song_a", stbytes::bytes16(0x30), {stbytes::bytes16(0x40), 4096, 64}, {stbytes::bytes16(0x50), 8192, 64}});
    p.songs.push_back({"tut_basics", stbytes::bytes16(0x30), {stbytes::bytes16(0x41), 12288, 64}, {stbytes::bytes16(0x51), 16384, 64}});
    p.songs.push_back({"unlisted", stbytes::bytes16(0x30), {stbytes::bytes16(0x42), 20480, 64}, {stbytes::bytes16(0x52), 24576, 64}});
    p.songs.push_back({"song_b", stbytes::bytes16(0x30), {stbytes::bytes16(0x43), 28672, 64}, {stbytes::bytes16(0x53), 32768, 64}});
    return p;
}

// The key asset the package's header names for its manifest.
st::KeyAssets manifest_key(const stbytes::Package& p) {
    st::KeyAsset key;
    key.name = "manifest key";
    key.data = {1, 2, 3};
    key.md5 = p.manifest_key_asset_md5;
    st::KeyAssets keys;
    keys.assets.push_back(key);
    return keys;
}

// The pass-through decryptor, counting what the scan asks it to decrypt.
class CountingDecryptor : public st::Decryptor {
public:
    explicit CountingDecryptor(const hydra::ByteSource& package) : pass_(package) {}
    std::vector<uint8_t> manifest(const st::PackageIndex& index, const st::KeyAsset& key) override {
        ++manifests;
        return pass_.manifest(index, key);
    }
    std::vector<uint8_t> chart(const st::PackageSong& song, const st::KeyAsset& key) override {
        ++charts;
        return pass_.chart(song, key);
    }
    std::unique_ptr<st::AudioStream> open_audio(const st::PackageSong& song, const st::KeyAsset& key) override {
        ++audios;
        return pass_.open_audio(song, key);
    }
    int manifests = 0;
    int charts = 0;
    int audios = 0;

private:
    st::PassThroughDecryptor pass_;
};

}  // namespace

TEST_CASE("stagetour library: a scan files one entry per listed song, in index order, with the manifest's fields") {
    const stbytes::Package p = library_package(kScanManifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);

    const app::StageTourScan scan =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");

    // The tutorial is hidden and "unlisted" is not in the manifest, so two
    // entries are left, in the index's order (song_a before song_b).
    REQUIRE(scan.entries.size() == 2);
    const store::ChartLibraryEntry& a = scan.entries[0];
    const store::ChartLibraryEntry& b = scan.entries[1];
    CHECK(a.md5 == p.songs[0].id);  // the index's text id, never a hash
    CHECK(b.md5 == p.songs[3].id);
    CHECK(a.title == "First Song");
    CHECK(a.artist == "Band A");
    CHECK(a.album == "Album A");
    CHECK(a.charter == "Charter A, Charter Z");  // a list's names, in the manifest's order
    REQUIRE(a.timing.has_value());
    CHECK(a.timing->length_ms == app::stated_length_ms(245153.0));
    CHECK_FALSE(a.timing->delay_ms.has_value());
    CHECK(b.title == "Second Song");
    CHECK(b.album.empty());  // the manifest names no album for it
    CHECK(b.charter == "Charter B");  // a lone name, as text
    REQUIRE(b.timing.has_value());
    CHECK(b.timing->length_ms == app::stated_length_ms(180500.0));
    for (const store::ChartLibraryEntry& e : scan.entries) CHECK(e.md5 != "tut_basics");
}

TEST_CASE("stagetour library: a scan decrypts the manifest once and reads no chart, on every scan") {
    const stbytes::Package p = library_package(kScanManifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);

    const app::StageTourScan first =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");
    const app::StageTourScan second =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");

    CHECK(decryptor.manifests == 2);
    CHECK(decryptor.charts == 0);
    CHECK(decryptor.audios == 0);
    REQUIRE(first.entries.size() == second.entries.size());
    for (size_t i = 0; i < first.entries.size(); ++i) CHECK(first.entries[i].md5 == second.entries[i].md5);
}

TEST_CASE("stagetour library: the results stamp holds the package version, the chart version and the build id") {
    const stbytes::Package p = library_package(kScanManifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);

    const app::StageTourScan before =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");
    const app::StageTourScan after =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27300001");

    // A game update changes Steam's build id, so its rows no longer match.
    CHECK(before.results_stamp != after.results_stamp);
    CHECK(before.results_stamp ==
          store::stage_tour_install_stamp(st::kPackageVersion, st::kChartVersion, "27266962"));
    // Each of the three parts changes the stamp on its own.
    const std::string base = store::stage_tour_install_stamp(1, 2, "3");
    CHECK(store::stage_tour_install_stamp(9, 2, "3") != base);
    CHECK(store::stage_tour_install_stamp(1, 9, "3") != base);
    CHECK(store::stage_tour_install_stamp(1, 2, "9") != base);
}

TEST_CASE("stagetour library: a scan with no build id is refused") {
    const stbytes::Package p = library_package(kScanManifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);
    CHECK_THROWS_AS(app::scan_stage_tour_package(src, manifest_key(p), decryptor, ""),
                    std::runtime_error);
}

TEST_CASE("stagetour library: a manifest song the package index lacks is refused by name") {
    const std::string manifest = R"({"Songs": {"song_a": {"Song": {"Name": "A"}}, "ghost": {"Song": {"Name": "G"}}}})";
    const stbytes::Package p = library_package(manifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);
    try {
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");
        FAIL("the scan took a song the index lacks");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("ghost") != std::string::npos);
    }
}

// The game's own reader refuses an Author list that holds anything but text,
// and an Author that is neither text nor a list, so the scan does too.
TEST_CASE("stagetour library: an Author that is not text or a list of text is refused by song") {
    for (const char* author : {R"(["Charter A", 7])", R"(7)", R"({"Name": "Charter A"})"}) {
        const std::string manifest =
            std::string(R"({"Songs": {"song_a": {"Song": {"Name": "A"}, "Chart": {"Author": )") + author + "}}}}";
        const stbytes::Package p = library_package(manifest);
        const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
        const hydra::ByteSource src = hydra::memory_byte_source(bytes);
        CountingDecryptor decryptor(src);
        INFO("Author: " << author);
        try {
            app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");
            FAIL("the scan took an Author it cannot show");
        } catch (const std::runtime_error& e) {
            CHECK(std::string(e.what()).find("song_a") != std::string::npos);
        }
    }
}

TEST_CASE("stagetour library: text that is not JSON is refused") {
    const stbytes::Package p = library_package("\x01\x02 not json");
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);
    CHECK_THROWS_AS(app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962"),
                    std::runtime_error);
}

TEST_CASE("stagetour library: the Stage Tour database files the entries under their text ids") {
    const stbytes::Package p = library_package(kScanManifest);
    const std::vector<uint8_t> bytes = stbytes::package_bytes(p);
    const hydra::ByteSource src = hydra::memory_byte_source(bytes);
    CountingDecryptor decryptor(src);
    const app::StageTourScan scan =
        app::scan_stage_tour_package(src, manifest_key(p), decryptor, "27266962");

    const std::string dir = testtemp::temp_dir("stagetour_library");
    {
        store::RecordStore db(dir + "/hydra_stagetour.db", hydra::core::default_stamp(), {},
                              store::StoreResults::stage_tour_install(st::kPackageVersion, st::kChartVersion,
                                                                           "27266962"));
        CHECK_FALSE(app::save_scan_as_library(db, scan.entries).has_value());
        const std::vector<store::ChartLibraryEntry> listed = db.list_chart_library(0, -1);  // -1 = no limit
        REQUIRE(listed.size() == scan.entries.size());
        for (const store::ChartLibraryEntry& want : scan.entries) {
            bool found = false;
            for (const store::ChartLibraryEntry& got : listed)
                if (got.md5 == want.md5 && got.title == want.title) found = true;
            CHECK(found);
        }
    }
    testtemp::remove_dir(dir);
}
