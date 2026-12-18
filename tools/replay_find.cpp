// hydra_replay find (replay_find.h says what it answers and whose answers
// they are).

#include "replay_find.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "app/analysis.h"       // discover_charts, chart_timing_meta
#include "app/config.h"         // db_path, open_store
#include "app/library_query.h"  // parse_library_query, make_searchable, query_matches
#include "core/unknown_option.h"
#include "core/winstr.h"        // parent_folder
#include "parse/chart_files.h"  // is_container, chart_format_of, find_song_ini

namespace hydra {

namespace {

using json = nlohmann::json;

json optional_ms(const std::optional<double>& ms) { return ms ? json(*ms) : json(nullptr); }

json stem_json(const app::PreviewAudioStem& s) {
    return json{{"label", s.label}, {"path", s.path}};
}

json found_chart_json(const FoundChart& c) {
    json stems = json::array();
    for (const app::PreviewAudioStem& s : c.stems) stems.push_back(stem_json(s));
    const store::ChartLibraryEntry& e = c.entry;
    return json{{"md5", e.md5.text()},
                {"title", e.title},
                {"artist", e.artist},
                {"charter", e.charter},
                {"album", e.album},
                {"notespath", e.notespath},
                {"rootfolder", e.rootfolder},
                {"container", c.container},
                {"folder", c.folder},
                {"song_ini", c.song_ini},
                {"stems", std::move(stems)},
                {"length_ms", optional_ms(c.timing.length_ms)},
                {"delay_ms", optional_ms(c.timing.delay_ms)}};
}

}  // namespace

std::vector<store::ChartLibraryEntry> find_library(const std::vector<std::string>& roots,
                                                   const std::string& db) {
    if (!roots.empty()) {
        auto scan = app::discover_charts(roots);
        // A chart the scan could not read is left out, as the app's scan
        // leaves it out; its line goes to stderr.
        for (const std::string& line : scan.second) std::fprintf(stderr, "%s\n", line.c_str());
        return std::move(scan.first);
    }
    std::unique_ptr<store::RecordStore> store = app::open_store(db);
    return store->list_chart_library(0, -1);  // -1 = no limit
}

std::vector<store::ChartLibraryEntry> find_rows(
    const std::vector<store::ChartLibraryEntry>& library, const FindRequest& request) {
    std::vector<store::ChartLibraryEntry> out;
    if (!request.md5.empty()) {
        // Compared as typed: a song id is lowercased only at the leaderboard
        // boundary (the scan row for normalize_chart_hash's callers), and no
        // store::ChartHash maker is for text a person typed, so the entry's
        // id is read out as text.
        for (const store::ChartLibraryEntry& e : library)
            if (e.md5.text() == request.md5) out.push_back(e);
        return out;
    }
    // find has no best path, so the stars: filter is never applied; the game
    // only decides which star words the parser accepts, and the tool is told
    // none, so it names Clone Hero's.
    const app::LibraryQuery q = app::parse_library_query(request.search, kCloneHeroRules);
    if (!q.errors.empty()) throw std::runtime_error(q.errors.front());
    for (const store::ChartLibraryEntry& e : library) {
        // The columns LibraryModel::set_charts hands make_searchable.
        const app::SearchableRow row =
            app::make_searchable(e.title, e.artist, e.charter, e.rootfolder, e.album);
        if (app::query_matches(q, row, app::RowFacts{})) out.push_back(e);
    }
    return out;
}

FoundChart found_chart(store::ChartLibraryEntry entry) {
    FoundChart c;
    c.container = is_container(chart_format_of(entry.notespath));
    c.folder = parent_folder(entry.notespath);
    if (!c.container) {
        c.song_ini = find_song_ini(c.folder);
        c.stems = app::find_loose_audio(c.folder);
    }
    c.timing = app::chart_timing_meta(entry.timing, entry.notespath);
    c.entry = std::move(entry);
    return c;
}

json find_json(const FindRequest& request, const std::vector<FoundChart>& found) {
    json charts = json::array();
    for (const FoundChart& c : found) charts.push_back(found_chart_json(c));
    json out;
    if (!request.md5.empty()) out["md5"] = request.md5;
    else out["search"] = request.search;
    out["charts"] = std::move(charts);
    return out;
}

const char* find_usage() {
    return "  hydra_replay find (--search <text> | --md5 <hash>)\n"
           "                     [--root <folder>]... [--db <file>]\n"
           "                     [--out <json>] [--pretty]\n"
           "find lists the library charts a search means, read the way the\n"
           "library search box reads it, or the charts a hash names. With\n"
           "--root it scans those folders as Scan library does; without, it reads\n"
           "the saved library in --db (default: hydra.db beside the exe). For each\n"
           "chart it gives the notes file, the song.ini, the song stems and the\n"
           "stated length and delay. A .sng or .srb holds its own notes and audio,\n"
           "so it is marked \"container\" and lists no stems.\n";
}

int run_find(const std::vector<std::string>& args, const EmitJson& emit) {
    FindRequest request;
    std::vector<std::string> roots;
    std::optional<std::string> db;
    std::string out;
    bool pretty = false;
    bool search_given = false;
    for (size_t i = 2; i < args.size(); ++i) {
        const std::string& k = args[i];
        if (k == "--pretty") {
            pretty = true;
            continue;
        }
        if (k != "--search" && k != "--md5" && k != "--root" && k != "--db" && k != "--out") {
            std::fprintf(stderr, "%s\n%s", unknown_option_line(k).c_str(), find_usage());
            return 2;
        }
        if (i + 1 >= args.size()) {
            std::fprintf(stderr, "missing value for %s\n", k.c_str());
            return 2;
        }
        const std::string& v = args[++i];
        if (k == "--search") {
            request.search = v;
            search_given = true;
        } else if (k == "--md5") {
            request.md5 = v;
        } else if (k == "--root") {
            roots.push_back(v);
        } else if (k == "--db") {
            db = v;
        } else {
            out = v;
        }
    }
    if (search_given == !request.md5.empty()) {
        std::fprintf(stderr, "find takes one of --search and --md5\n%s", find_usage());
        return 2;
    }
    if (db && !roots.empty()) {
        std::fprintf(stderr, "find takes --root or --db, not both\n%s", find_usage());
        return 2;
    }

    std::vector<FoundChart> found;
    for (store::ChartLibraryEntry& e :
         find_rows(find_library(roots, db ? *db : app::db_path()), request))
        found.push_back(found_chart(std::move(e)));
    emit(find_json(request, found), out, pretty);
    return 0;
}

}  // namespace hydra
