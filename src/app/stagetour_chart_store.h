// Hydra's own store of decrypted Stage Tour charts: one .sng per chart in one
// folder, named by the chart's fingerprint. This is the one owner of what a
// fingerprint covers, of the stored files' names and layout, and of which
// files a clean-up removes. Which folder holds the store is config's
// question; when a chart is read or stored is StageTourSongs' (both T3 of
// docs/plans/2026-12-13-stage-tour-chart-cache.md).
//
// Each function opens what it needs and closes it before it returns, so
// nothing stays open between calls.

#ifndef HYDRA_APP_STAGETOUR_CHART_STORE_H
#define HYDRA_APP_STAGETOUR_CHART_STORE_H

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "stagetour/package.h"    // PackageSong
#include "stagetour/song_file.h"  // Decrypt

namespace hydra::app {

// What a stored .sng holds: one file, the song file, under this name, and one
// name and value pair, this key with the song's id, so a person or a tool can
// tell which song a stored file is.
constexpr std::string_view kStoredSongFileName = "song.stsg";
constexpr std::string_view kStoredSongIdKey = "stage_tour_song_id";

// The fingerprint of one song's chart: the hex MD5 (core/md5.h) over every
// input that decides what decrypting the chart gives. A chart whose
// fingerprint is unchanged decrypts to the same song file, so a stored copy
// under that name is current. `encrypted_chart` is the chart blob's bytes as
// the package holds them at `song.chart`; `package_version` is the one the
// package was read under (stagetour::kPackageVersion); `decrypt` is how the
// read decrypts. Where the chart sits in the package is not an input, because
// moving the same bytes does not change what they decrypt to.
std::string stage_tour_chart_fingerprint(const stagetour::PackageSong& song, uint32_t package_version,
                                         const std::vector<uint8_t>& encrypted_chart,
                                         stagetour::Decrypt decrypt);

// The path of the stored chart named `fingerprint` in the store folder
// `folder_utf8`, UTF-8. Nothing is read. Owned here so a caller or a test
// asks for the name instead of spelling it.
std::string stage_tour_stored_chart_path(const std::string& folder_utf8, std::string_view fingerprint);

// The song file stored under `fingerprint`, byte for byte as it was stored.
// Nothing when there is no current stored copy: the folder or the file is
// missing, cannot be opened, or is not a .sng the reader gets the song file
// out of (cut short, for one). Never throws for any of those.
std::optional<std::vector<uint8_t>> read_stored_stage_tour_chart(const std::string& folder_utf8,
                                                                 std::string_view fingerprint);

// Stores `song_file`, the decrypted song file of the song `song_id`, under
// `fingerprint`: a .sng (parse/sng.h, sng_write) that holds the song file and
// the song's id, written through app::write_file_replacing (report_files.h),
// so a half-written file never carries the fingerprint's name. Makes the
// folder when it is missing. Throws std::runtime_error naming the file when
// the folder cannot be made or the file cannot be written.
void store_stage_tour_chart(const std::string& folder_utf8, std::string_view fingerprint,
                            const std::string& song_id, const std::vector<uint8_t>& song_file);

// Removes every file of the store's own in `folder_utf8` (a stored chart, or
// one left under write_file_replacing's temporary name) whose fingerprint is
// not in `keep`. A file of any other kind is left alone, and so is a folder.
// Returns how many files it removed. A folder that does not exist has none.
// A file that cannot be removed (another process holds it open) is skipped:
// no fingerprint in `keep` names it, so no read returns it, and the next
// clean-up tries it again.
size_t remove_stale_stage_tour_charts(const std::string& folder_utf8, const std::set<std::string>& keep);

}  // namespace hydra::app

#endif  // HYDRA_APP_STAGETOUR_CHART_STORE_H
