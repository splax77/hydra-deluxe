// Tests for hydra_replay find (tools/replay_find.h): on the library find
// scans from testdata\input, its notes file, its stems and its search matches
// are each the answer of the owner the app asks, called here.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/analysis.h"       // read_chart_timing_meta
#include "app/library_query.h"  // parse_library_query, make_searchable, query_matches, search_tips
#include "app/preview_source.h" // is_song_stem
#include "core/stars.h"         // kCloneHeroRules.star_icons: the top of the stars: filter
#include "core/winstr.h"        // list_dir, join_folder
#include "parse/chart_files.h"  // pick_notes_file, find_song_ini
#include "replay_find.h"
#include "testdata_dirs.h"      // corpus::root

using namespace hydra;

namespace {

// find's own scan of the corpus, read once.
const std::vector<store::ChartLibraryEntry>& find_corpus_library() {
    static const std::vector<store::ChartLibraryEntry> rows = find_library({corpus::root()}, "");
    return rows;
}

// The names of the files (not folders) in `folder`, in listing order: the
// listing the library scan hands pick_notes_file.
std::vector<std::string> file_names_in(const std::string& folder) {
    std::vector<std::string> names;
    for (const DirEntry& e : list_dir(folder))
        if (!e.is_dir) names.push_back(e.name);
    return names;
}

bool same_chart(const store::ChartLibraryEntry& a, const store::ChartLibraryEntry& b) {
    return a.notespath == b.notespath;
}

}  // namespace

TEST_CASE("replay find: a folder chart's notes file is the one pick_notes_file takes from its folder") {
    int folder_charts = 0;
    for (const store::ChartLibraryEntry& e : find_corpus_library()) {
        const FoundChart c = found_chart(e);
        if (c.container) continue;
        ++folder_charts;
        CAPTURE(c.entry.notespath);
        const std::vector<std::string> names = file_names_in(c.folder);
        const std::optional<NotesFilePick> pick = pick_notes_file(names);
        CHECK(pick.has_value());
        if (!pick.has_value()) continue;
        CHECK(join_folder(c.folder, names[pick->index]) == c.entry.notespath);
        // The scan takes a folder chart only beside its song.ini.
        CHECK_FALSE(c.song_ini.empty());
        if (c.song_ini.empty()) continue;
        CHECK(find_song_ini(std::vector<DirEntry>{DirEntry{c.song_ini.substr(c.folder.size() + 1)}}) != nullptr);
        CHECK(c.timing == app::read_chart_timing_meta(c.entry.notespath));
    }
    CHECK(folder_charts > 0);
}

TEST_CASE("replay find: a folder chart's stems are exactly the files is_song_stem accepts") {
    for (const store::ChartLibraryEntry& e : find_corpus_library()) {
        const FoundChart c = found_chart(e);
        if (c.container) {
            CHECK(c.stems.empty());
            continue;
        }
        CAPTURE(c.entry.notespath);
        std::set<std::string> want;
        for (const std::string& name : file_names_in(c.folder))
            if (app::is_song_stem(name)) want.insert(join_folder(c.folder, name));
        std::set<std::string> got;
        for (const app::PreviewAudioStem& s : c.stems) got.insert(s.path);
        CHECK(got == want);
        CHECK(got.size() == c.stems.size());  // no stem named twice
    }
}

TEST_CASE("replay find: a search returns the rows the library search box matches") {
    const std::vector<store::ChartLibraryEntry>& library = find_corpus_library();
    REQUIRE_FALSE(library.empty());
    int searched = 0;
    for (const app::SearchTip& tip : app::search_tips()) {
        const std::string text(tip.example);
        const app::LibraryQuery q = app::parse_library_query(text, kCloneHeroRules);
        // The number filters read the best path's facts, which find never has.
        if (q.stars || q.squeeze_max_ms || q.squeeze_min_ms) continue;
        CAPTURE(text);
        std::vector<store::ChartLibraryEntry> want;
        for (const store::ChartLibraryEntry& e : library)
            if (app::query_matches(
                    q, app::make_searchable(e.title, e.artist, e.charter, e.rootfolder, e.album),
                    app::RowFacts{}))
                want.push_back(e);
        const std::vector<store::ChartLibraryEntry> got = find_rows(library, FindRequest{text, ""});
        CHECK(std::equal(got.begin(), got.end(), want.begin(), want.end(), same_chart));
        CHECK_FALSE(got.empty());  // each tip's example matches a corpus row
        ++searched;
    }
    CHECK(searched > 0);

    // Every chart is found by its own title, as the library shows it with its
    // tags stripped, typed as one quoted phrase.
    for (const store::ChartLibraryEntry& e : library) {
        const std::string title = app::strip_rich_tags(e.title);
        if (title.find('"') != std::string::npos) continue;  // a quote would end the phrase
        CAPTURE(e.notespath);
        const std::vector<store::ChartLibraryEntry> by_title =
            find_rows(library, FindRequest{"\"" + title + "\"", ""});
        CHECK(std::any_of(by_title.begin(), by_title.end(),
                          [&](const store::ChartLibraryEntry& f) { return same_chart(f, e); }));
    }
}

TEST_CASE("replay find: a hash returns every row carrying it") {
    const std::vector<store::ChartLibraryEntry>& library = find_corpus_library();
    REQUIRE_FALSE(library.empty());
    for (const store::ChartLibraryEntry& e : library) {
        CAPTURE(e.notespath);
        const std::vector<store::ChartLibraryEntry> got = find_rows(library, FindRequest{"", e.md5.text()});
        CHECK(std::all_of(got.begin(), got.end(),
                          [&](const store::ChartLibraryEntry& f) { return f.md5 == e.md5; }));
        CHECK(std::count_if(library.begin(), library.end(),
                            [&](const store::ChartLibraryEntry& f) { return f.md5 == e.md5; }) ==
              static_cast<std::ptrdiff_t>(got.size()));
        CHECK(std::any_of(got.begin(), got.end(),
                          [&](const store::ChartLibraryEntry& f) { return same_chart(f, e); }));
    }
}

TEST_CASE("replay find: a search with a bad filter value is refused with the search box's sentence") {
    const std::string text = "stars:" + std::to_string(kCloneHeroRules.star_icons + 1);
    const app::LibraryQuery q = app::parse_library_query(text, kCloneHeroRules);
    REQUIRE_FALSE(q.errors.empty());
    CHECK_THROWS_WITH_AS(find_rows(find_corpus_library(), FindRequest{text, ""}),
                         q.errors.front().c_str(), std::runtime_error);
}
