#include "app/stagetour_store.h"

#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "app/report_files.h"   // write_file_replacing, replacing_temp_path
#include "core/little_endian.h"
#include "core/md5.h"
#include "core/winstr.h"        // ByteSource, file_byte_source, os_path
#include "parse/sng.h"

namespace hydra::app {

namespace {

namespace fs = std::filesystem;

// A stored chart's file ending, and the fingerprint's end in a file's name:
// every file of the store's own is named "<fingerprint>.sng", or that name
// with write_file_replacing's temporary ending after it.
constexpr std::string_view kStoredChartEnding = ".sng";

// The temporary name's ending, asked of its owner rather than spelled here.
std::string temp_ending() { return replacing_temp_path(fs::u8path("x")).extension().u8string(); }

bool ends_with(const std::string& text, std::string_view end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// The fingerprint a file of the store's own carries in `name`, or nothing
// when the file is not one of the store's own.
std::optional<std::string> own_file_fingerprint(const std::string& name, const std::string& temp_end) {
    const size_t dot = name.find('.');
    if (dot == std::string::npos || dot == 0) return std::nullopt;
    std::string fingerprint = name.substr(0, dot);
    const std::string stored = fingerprint + std::string(kStoredChartEnding);
    if (name == stored) return fingerprint;
    // A temporary file: the stored name, a further part, then the ending.
    if (name.size() > stored.size() && name.compare(0, stored.size() + 1, stored + ".") == 0 &&
        ends_with(name, temp_end))
        return fingerprint;
    return std::nullopt;
}

}  // namespace

std::string stage_tour_chart_fingerprint(const stagetour::PackageSong& song, uint32_t package_version,
                                         const std::vector<uint8_t>& encrypted_chart,
                                         stagetour::Decrypt decrypt) {
    // The inputs are the chart decrypt call's (docs/stage-tour/README.md,
    // "Decryption", the Chart row): the song's id and the package version
    // (its iv and xor mask), its key asset (named by its MD5), the chart's
    // salt and its encrypted bytes. The decrypt kind is one more, because a
    // test's pass-through and the game's DLL give different bytes from the
    // same input. Each goes in at a fixed size or after its length, so two
    // different sets of inputs never feed the hash the same bytes.
    std::vector<uint8_t> head;
    core::append_le_u64(head, song.id.size());
    head.insert(head.end(), song.id.begin(), song.id.end());
    core::append_le_u32(head, package_version);
    head.insert(head.end(), song.key_asset_md5.begin(), song.key_asset_md5.end());
    head.insert(head.end(), song.chart.salt.begin(), song.chart.salt.end());
    head.push_back(static_cast<uint8_t>(decrypt));
    core::append_le_u64(head, encrypted_chart.size());

    const Md5Provider provider;
    Md5Hash hash(provider);
    hash.feed(head.data(), head.size());
    hash.feed(encrypted_chart.data(), encrypted_chart.size());
    return hash.hex();
}

std::string stage_tour_stored_chart_path(const std::string& folder_utf8, std::string_view fingerprint) {
    return join_folder(folder_utf8, std::string(fingerprint) + std::string(kStoredChartEnding));
}

std::optional<std::vector<uint8_t>> read_stored_stage_tour_chart(const std::string& folder_utf8,
                                                                 std::string_view fingerprint) {
    // A missing folder or file, or one that will not open, is no stored copy.
    ByteSource src;
    try {
        src = file_byte_source(stage_tour_stored_chart_path(folder_utf8, fingerprint));
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
    const std::vector<uint8_t> head = sng_read_head(src);
    for (const SngFileEntry& entry : sng_read_file_table(head))
        if (entry.name == kStoredSongFileName) return sng_read_file(src, head, entry);
    return std::nullopt;
}

void store_stage_tour_chart(const std::string& folder_utf8, std::string_view fingerprint,
                            const std::string& song_id, const std::vector<uint8_t>& song_file) {
    const std::string path = stage_tour_stored_chart_path(folder_utf8, fingerprint);
    std::error_code ec;
    fs::create_directories(os_path(folder_utf8), ec);
    if (ec)
        throw std::runtime_error("Hydra could not make the folder for its stored Stage Tour charts, " +
                                 folder_utf8 + ": " + ec.message());
    const std::vector<uint8_t> sng =
        sng_write({{std::string(kStoredSongIdKey), song_id}}, {{std::string(kStoredSongFileName), song_file}});
    if (!write_file_replacing(fs::u8path(path), std::string(sng.begin(), sng.end()), LineEnds::AsGiven))
        throw std::runtime_error("Hydra could not write its stored Stage Tour chart " + path);
}

size_t remove_stale_stage_tour_charts(const std::string& folder_utf8, const std::set<std::string>& keep) {
    const std::string temp_end = temp_ending();
    // The listing is taken whole first, so nothing is removed while the
    // folder is still being walked.
    std::vector<fs::path> stale;
    std::error_code ec;
    fs::directory_iterator it(os_path(folder_utf8), ec);
    if (ec) return 0;  // no folder, so no stored chart
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        std::error_code kind_ec;
        if (!it->is_regular_file(kind_ec)) continue;
        const std::optional<std::string> fingerprint =
            own_file_fingerprint(it->path().filename().u8string(), temp_end);
        if (fingerprint && !keep.count(*fingerprint)) stale.push_back(it->path());
    }
    size_t removed = 0;
    for (const fs::path& path : stale) {
        std::error_code remove_ec;
        if (fs::remove(path, remove_ec)) ++removed;
    }
    return removed;
}

}  // namespace hydra::app
