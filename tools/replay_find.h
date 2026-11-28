// hydra_replay find: which library chart a typed search or a hash means, and
// which files of its song folder are its notes file and its song stems.
//
// Every answer here comes from the owner that already gives it to the app:
// the library search box's rules (app/library_query.h), the library scan's
// notes-file pick and song.ini read (app/analysis.h, parse/chart_files.h) and
// the Preview's song-stem test (app/preview_source.h). This file only carries
// their answers out as JSON, for a tool that cannot open a chart itself.

#ifndef HYDRA_TOOLS_REPLAY_FIND_H
#define HYDRA_TOOLS_REPLAY_FIND_H

#include <functional>
#include <string>
#include <vector>

#include "json.hpp"

#include "app/preview_source.h"
#include "store/record_store.h"

namespace hydra {

// What `find` looks for: a typed search, read the way the library search box
// reads it, or a chart hash. Exactly one is set.
struct FindRequest {
    std::string search;
    std::string md5;
};

// One library row `find` matched, with what its song folder holds.
struct FoundChart {
    store::ChartLibraryEntry entry;  // the row as the scan or the store gave it
    bool container = false;          // a .sng or .srb: its notes and audio are inside it
    std::string folder;              // the folder the chart file sits in
    std::string song_ini;            // the folder's song.ini, "" for a container or none
    std::vector<app::PreviewAudioStem> stems;  // the folder's song stems; none for a container
    store::ChartTimingMeta timing;   // the stated length and delay
};

// The library `find` searches: a scan of `roots` (discover_charts) when any
// are given, else the saved library in the store at `db`.
std::vector<store::ChartLibraryEntry> find_library(const std::vector<std::string>& roots,
                                                   const std::string& db);

// The rows of `library` that `request` means: for a search, every row the
// library search box shows for that text; for a hash, every row carrying it
// exactly as typed.
// It reads no analysis records, so it hands query_matches no best-path facts.
// Throws std::runtime_error with the search box's own sentences when the
// search has a bad filter value.
std::vector<store::ChartLibraryEntry> find_rows(
    const std::vector<store::ChartLibraryEntry>& library, const FindRequest& request);

// One matched row with its folder's notes file, song.ini, stems and timing.
FoundChart found_chart(store::ChartLibraryEntry entry);

// `find`'s JSON: the request and one object per found chart.
nlohmann::json find_json(const FindRequest& request, const std::vector<FoundChart>& found);

// How hydra_replay writes a JSON answer: to `out`, or to stdout when it is
// empty, pretty-printed when asked.
using EmitJson = std::function<void(const nlohmann::json&, const std::string& out, bool pretty)>;

// The `find` command: reads its own flags from `args` (args[1] is "find"),
// finds the charts, and writes find_json through `emit`. Returns the exit
// code: 0 when it ran, 2 for a bad argument. Throws when a chart's files or
// the store cannot be read, or the search has a bad filter value (find_rows).
int run_find(const std::vector<std::string>& args, const EmitJson& emit);

// The usage lines for `find`.
const char* find_usage();

}  // namespace hydra

#endif  // HYDRA_TOOLS_REPLAY_FIND_H
