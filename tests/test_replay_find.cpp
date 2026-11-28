// Tests for hydra_replay find (tools/replay_find.h): on a library scanned
// from testdata\input, its notes file, its stems and its search matches are
// each the answer of the owner the app asks, called here.

#include "doctest.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/analysis.h"       // discover_charts, read_chart_timing_meta
#include "app/library_query.h"  // parse_library_query, make_searchable, query_matches, search_tips
#include "app/preview_source.h" // is_song_stem
#include "core/stars.h"         // kMaxStars: the top of the stars: filter
#include "core/winstr.h"        // list_dir, join_folder
#include "parse/chart_files.h"  // pick_notes_file, is_song_ini
#include "replay_find.h"
#include "testdata_dirs.h"      // corpus::root

using namespace hydra;

namespace {

// The rows a library scan of the corpus saves, read once.
const std::vector<store::ChartLibraryEntry>& corpus_library() {
    static const std::vector<store::ChartLibraryEntry> entries = [] {
        auto scan = app::discover_charts({corpus::root()});
        if (!scan.second.empty())
            throw std::runtime_error("corpus scan error: " + scan.second.front());
        return scan.first;
    }();
    return entries;
}

// The names of the files (not folders) in `folder`, in listing order: the
// listing the library scan hands pick_notes_file.
std::vector<std::string> file_names_in(const std::string& folder) {
    std::vector<std::string> names;
    for (const DirEntry& e : list_dir(folder))
        if (!e.is_dir) names.push_back(e.name);
    return names;
}

std::vector<std::string> notespaths_of(const std::vector<store::ChartLibraryEntry>& rows) {
    std::vector<std::string> out;
    for (const store::ChartLibraryEntry& e : rows) out.push_back(e.notespath);
    return out;
}

}  // namespace

TEST_CASE("replay find: a folder chart's notes file is the one pick_notes_file takes from its folder") {
    int folder_charts = 0;
    for (const store::ChartLibraryEntry& e : corpus_library()) {
        const FoundChart c = found_chart(e);
        if (c.container) continue;
        ++folder_charts;
        CAPTURE(c.entry.notespath);
        const std::vector<std::string> names = file_names_in(c.folder);
        const std::optional<NotesFilePick> pick = pick_notes_file(names);
        REQUIRE(pick.has_value());
        CHECK(join_folder(c.folder, names[pick->index]) == c.entry.notespath);
        // The scan takes a folder chart only beside its song.ini.
        REQUIRE_FALSE(c.song_ini.empty());
        CHECK(is_song_ini(c.song_ini.substr(c.folder.size() + 1)));
        CHECK(c.timing == app::read_chart_timing_meta(c.entry.notespath));
    }
    CHECK(folder_charts > 0);
}

TEST_CASE("replay find: a folder chart's stems are exactly the files is_song_stem accepts") {
    for (const store::ChartLibraryEntry& e : corpus_library()) {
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
    const std::vector<store::ChartLibraryEntry>& library = corpus_library();
    REQUIRE_FALSE(library.empty());
    int searched = 0;
    for (const app::SearchTip& tip : app::search_tips()) {
        const std::string text(tip.example);
        const app::LibraryQuery q = app::parse_library_query(text);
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
        CHECK(notespaths_of(got) == notespaths_of(want));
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
        const std::vector<std::string> by_title =
            notespaths_of(find_rows(library, FindRequest{"\"" + title + "\"", ""}));
        CHECK(std::find(by_title.begin(), by_title.end(), e.notespath) != by_title.end());
    }
}

TEST_CASE("replay find: a hash in any letter case returns every row carrying it") {
    const std::vector<store::ChartLibraryEntry>& library = corpus_library();
    REQUIRE_FALSE(library.empty());
    const store::ChartLibraryEntry& first = library.front();
    std::string upper = first.md5;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    const std::vector<store::ChartLibraryEntry> got = find_rows(library, FindRequest{"", upper});
    size_t carrying = 0;
    for (const store::ChartLibraryEntry& e : library) carrying += e.md5 == first.md5 ? 1 : 0;
    CHECK(got.size() == carrying);
    for (const store::ChartLibraryEntry& e : got) CHECK(e.md5 == first.md5);
    const std::vector<std::string> paths = notespaths_of(got);
    CHECK(std::find(paths.begin(), paths.end(), first.notespath) != paths.end());
}

TEST_CASE("replay find: a search with a bad filter value is refused with the search box's sentence") {
    const std::string text = "stars:" + std::to_string(kMaxStars + 1);
    const app::LibraryQuery q = app::parse_library_query(text);
    REQUIRE_FALSE(q.errors.empty());
    CHECK_THROWS_WITH_AS(find_rows(corpus_library(), FindRequest{text, ""}), q.errors.front().c_str(),
                         std::runtime_error);
}
