// Tests for app/stagetour_chart_store, Hydra's store of decrypted Stage Tour
// charts: one .sng per chart, named by the chart's fingerprint. This is not
// the Stage Tour results database (test_stagetour_store.cpp).
#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/report_files.h"  // replacing_temp_path
#include "app/stagetour_chart_store.h"
#include "core/winstr.h"  // file_byte_source, read_file_bytes, join_folder, os_path
#include "parse/sng.h"
#include "stagetour/package.h"
#include "stagetour/song_file.h"
#include "stagetour_install.h"  // write_install, snare_song_file
#include "temp_util.h"

using namespace hydra;

// Each test writes a made-up install (stinstall::write_install), reads its one
// song through the real index reader and the pass-through decryptor, and keeps
// its stored charts in a fresh scratch folder whose name holds a non-ASCII
// letter, as a user's exe folder can.

namespace chart_store {

namespace fs = std::filesystem;

// A fresh scratch folder for one test, removed again when the test ends.
struct Scratch {
    std::string root;
    explicit Scratch(const std::string& tag) : root(testtemp::non_ascii_dir(tag)) {}
    ~Scratch() { testtemp::remove_dir(root); }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    std::string sub(const std::string& name) const { return hydra::join_folder(root, name); }
};

// One song of a written install: the song as the index reader gives it, its
// chart blob's bytes as the package holds them, and its song file as the
// pass-through decrypt gives it.
struct OneSong {
    stagetour::PackageSong song;
    std::vector<uint8_t> encrypted;
    std::vector<uint8_t> song_file;
};

OneSong write_one_song(const std::string& install_folder) {
    stinstall::write_install(install_folder, stinstall::snare_song_file());
    const stagetour::InstallIndex install = stagetour::read_install_index(install_folder);
    REQUIRE(install.index.songs.size() == 1);
    OneSong out;
    out.song = install.index.songs[0];
    {
        const hydra::ByteSource package = hydra::file_byte_source(install.files.package);
        out.encrypted = package.read(static_cast<uint64_t>(out.song.chart.position),
                                     static_cast<size_t>(out.song.chart.cipher_length));
    }
    REQUIRE(out.encrypted.size() == static_cast<size_t>(out.song.chart.cipher_length));
    stagetour::with_package_open(install.files, stagetour::Decrypt::PassThrough,
                                 [&](const hydra::ByteSource&, stagetour::Decryptor& decryptor) {
                                     out.song_file = stagetour::read_song_file(install.index, install.keys,
                                                                               decryptor, out.song.id);
                                 });
    REQUIRE_FALSE(out.song_file.empty());
    return out;
}

std::string fingerprint_of(const stagetour::PackageSong& song, const std::vector<uint8_t>& encrypted,
                           uint32_t package_version = stagetour::kPackageVersion,
                           stagetour::Decrypt decrypt = stagetour::Decrypt::PassThrough) {
    return app::stage_tour_chart_fingerprint(song, package_version, encrypted, decrypt);
}

std::string fingerprint_of(const OneSong& s) { return fingerprint_of(s.song, s.encrypted); }

bool on_disk(const std::string& utf8_path) { return fs::exists(hydra::os_path(utf8_path)); }

}  // namespace chart_store

TEST_CASE("stage tour chart store: a stored song file reads back byte for byte, from a .sng holding it and "
          "the song's id") {
    using namespace chart_store;
    Scratch scratch("ststore_roundtrip");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string fp = fingerprint_of(s);
    REQUIRE_FALSE(on_disk(folder));  // the write makes the folder

    app::store_stage_tour_chart(folder, fp, s.song.id, s.song_file);

    const std::optional<std::vector<uint8_t>> back = app::read_stored_stage_tour_chart(folder, fp);
    REQUIRE(back.has_value());
    CHECK(*back == s.song_file);

    // The stored file is the existing container, read by the existing reader.
    const std::vector<uint8_t> raw = hydra::read_file_bytes(app::stage_tour_stored_chart_path(folder, fp));
    const std::vector<hydra::SngFileEntry> table = hydra::sng_read_file_table(raw);
    REQUIRE(table.size() == 1);
    std::vector<uint8_t> inside;
    REQUIRE(hydra::sng_decode_file_into(raw, table[0], inside));
    CHECK(inside == s.song_file);
    const std::vector<std::pair<std::string, std::string>> pairs = hydra::sng_read_metadata(raw);
    CHECK(std::find(pairs.begin(), pairs.end(), std::make_pair(std::string(app::kStoredSongIdKey), s.song.id)) !=
          pairs.end());
}

TEST_CASE("stage tour chart store: changing any one input to the chart's decrypt changes its fingerprint") {
    using namespace chart_store;
    Scratch scratch("ststore_inputs");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string base = fingerprint_of(s);
    stagetour::PackageSong song = s.song;
    std::vector<uint8_t> encrypted = s.encrypted;

    SUBCASE("the song's id") {
        song.id += "_b";
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("the package version") {
        CHECK(fingerprint_of(song, encrypted, stagetour::kPackageVersion + 1) != base);
    }
    SUBCASE("the key asset's MD5") {
        song.key_asset_md5[0] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("the chart's salt") {
        song.chart.salt[15] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("one encrypted byte") {
        encrypted[encrypted.size() / 2] ^= 1;
        CHECK(fingerprint_of(song, encrypted) != base);
    }
    SUBCASE("how the chart is decrypted") {
        CHECK(fingerprint_of(song, encrypted, stagetour::kPackageVersion, stagetour::Decrypt::Dll) != base);
    }
}

TEST_CASE("stage tour chart store: moving the chart in the package keeps its fingerprint") {
    using namespace chart_store;
    Scratch scratch("ststore_position");
    const OneSong s = write_one_song(scratch.sub("install"));
    stagetour::PackageSong moved = s.song;
    moved.chart.position += 4096;
    CHECK(fingerprint_of(moved, s.encrypted) == fingerprint_of(s));
}

TEST_CASE("stage tour chart store: a stored file cut short, or left under the temporary name, reads as nothing") {
    using namespace chart_store;
    Scratch scratch("ststore_unreadable");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string fp = fingerprint_of(s);
    app::store_stage_tour_chart(folder, fp, s.song.id, s.song_file);
    const std::string path = app::stage_tour_stored_chart_path(folder, fp);
    const std::vector<uint8_t> whole = hydra::read_file_bytes(path);
    REQUIRE(app::read_stored_stage_tour_chart(folder, fp).has_value());

    SUBCASE("cut short by its last byte") {
        testtemp::write_bytes(path, std::vector<uint8_t>(whole.begin(), whole.end() - 1));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
    SUBCASE("cut short inside its header") {
        testtemp::write_bytes(path, std::vector<uint8_t>(whole.begin(), whole.begin() + hydra::kSngMetadataOffset));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
    SUBCASE("left under the temporary name") {
        const fs::path temp = app::replacing_temp_path(fs::u8path(path));
        testtemp::write_bytes(temp.u8string(), whole);
        REQUIRE(fs::remove(hydra::os_path(path)));
        CHECK_FALSE(app::read_stored_stage_tour_chart(folder, fp).has_value());
    }
}

TEST_CASE("stage tour chart store: a read from a folder that does not exist returns nothing") {
    using namespace chart_store;
    Scratch scratch("ststore_nofolder");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("never_made");
    std::optional<std::vector<uint8_t>> got;
    CHECK_NOTHROW(got = app::read_stored_stage_tour_chart(folder, fingerprint_of(s)));
    CHECK_FALSE(got.has_value());
    CHECK_FALSE(on_disk(folder));
}

TEST_CASE("stage tour chart store: the clean-up removes stored charts not in the set and leaves other files "
          "alone") {
    using namespace chart_store;
    Scratch scratch("ststore_cleanup");
    const OneSong s = write_one_song(scratch.sub("install"));
    const std::string folder = scratch.sub("charts");
    const std::string kept = fingerprint_of(s);
    stagetour::PackageSong changed = s.song;
    changed.chart.salt[0] ^= 1;
    const std::string gone = fingerprint_of(changed, s.encrypted);
    REQUIRE(gone != kept);

    app::store_stage_tour_chart(folder, kept, s.song.id, s.song_file);
    app::store_stage_tour_chart(folder, gone, s.song.id, s.song_file);
    const std::string gone_path = app::stage_tour_stored_chart_path(folder, gone);
    // A file left under the temporary name by a write that stopped.
    const std::string gone_temp = app::replacing_temp_path(fs::u8path(gone_path)).u8string();
    testtemp::write_bytes(gone_temp, hydra::read_file_bytes(gone_path));
    // A file of another kind, even one whose name starts with a fingerprint.
    const std::string other = hydra::join_folder(folder, gone + ".txt");
    testtemp::write_bytes(other, testtemp::bytes_of("not a stored chart"));

    const size_t removed = app::remove_stale_stage_tour_charts(folder, {kept});

    CHECK(removed == 2);
    CHECK_FALSE(on_disk(gone_path));
    CHECK_FALSE(on_disk(gone_temp));
    CHECK(on_disk(other));
    const std::optional<std::vector<uint8_t>> back = app::read_stored_stage_tour_chart(folder, kept);
    REQUIRE(back.has_value());
    CHECK(*back == s.song_file);
}
