// Where Clone Hero 1.0's Note Shuffle gets the chart's id from: the loaders
// take it from their caller (parse/song.h), song_id_read in app/analysis.cpp
// is the one reader, and a load that needs it and has none throws. NL-85 and
// NL-93 in docs/clone-hero/02-note-list.md are the game side.

#include "doctest.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app/analysis.h"
#include "app/preview_source.h"
#include "core/error_kind.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/winstr.h"  // read_file_bytes
#include "midi_util.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "sng_util.h"
#include "song_equal.h"
#include "temp_util.h"

using namespace hydra;

namespace {

uint8_t expert_pitch(NoteColor lane) {
    const int kick = difficulty_chart_codes(Difficulty::Expert).kick_pitch;
    return static_cast<uint8_t>(kick + static_cast<int>(lane) - static_cast<int>(NoteColor::Kick));
}

// Three single notes, red, yellow and blue, a beat apart. No chord holds four
// colours, so neither game's shuffle hangs on it.
std::vector<uint8_t> three_notes_mid() {
    using namespace testmidi;
    std::vector<std::vector<uint8_t>> events{track_name("PART DRUMS")};
    uint32_t gap = 480;
    for (NoteColor lane : {NoteColor::Red, NoteColor::Yellow, NoteColor::Blue}) {
        events.push_back(after(gap, note_on(expert_pitch(lane), 100)));
        events.push_back(after(120, note_off(expert_pitch(lane))));
        gap = 360;
    }
    events.push_back(end_of_track());
    return smf_drums(concat(events));
}

ChartReading shuffled_reading() {
    ChartReading reading;
    reading.prodrums = true;
    reading.noteshuffle = true;
    return reading;
}

// The kind of the error `load` throws, or nothing when it throws none.
template <typename Load>
std::optional<ErrorKind> thrown_kind(Load load) {
    try {
        (void)load();
    } catch (const KindedError& e) {
        return e.kind();
    }
    return std::nullopt;
}

}  // namespace

TEST_CASE("seed source: a 1.0 Note Shuffle load with no id throws, and nothing else needs one") {
    const std::vector<uint8_t> mid = three_notes_mid();
    const ChartReading shuffled = shuffled_reading();
    const core::Rules& rules = core::default_rules();

    // 1.0's shuffle has no seed but the id, so an empty id is refused.
    CHECK(thrown_kind([&] {
              return load_songbytes_mid(mid, shuffled, rules, FillDeadlineRule::Ch10,
                                        std::string_view{});
          }) == std::optional<ErrorKind>(ErrorKind::HashFailed));
    // The .chart reader is refused the same way.
    const std::string text = "[Song]\n{\n  Resolution = 480\n}\n[ExpertDrums]\n{\n  480 = N 1 0\n}\n";
    CHECK(thrown_kind([&] {
              return load_songbytes_chart(std::vector<uint8_t>(text.begin(), text.end()), shuffled,
                                          rules, FillDeadlineRule::Ch10, std::string_view{});
          }) == std::optional<ErrorKind>(ErrorKind::HashFailed));

    // 1.1's shuffle seeds from the notes, so it needs no id; neither does a
    // 1.0 load with Note Shuffle off.
    ChartReading unshuffled = shuffled;
    unshuffled.noteshuffle = false;
    CHECK_NOTHROW(load_songbytes_mid(mid, shuffled, rules, FillDeadlineRule::Ch11, std::string_view{}));
    CHECK_NOTHROW(
        load_songbytes_mid(mid, unshuffled, rules, FillDeadlineRule::Ch10, std::string_view{}));
}

TEST_CASE("seed source: a .sng's id is its notes file's, and the callers pass it") {
    const std::vector<uint8_t> mid = three_notes_mid();
    const std::string dir = testtemp::temp_dir("ch10_seed_source");
    const std::string folder_chart = dir + "\\notes.mid";
    const std::string sng = dir + "\\song.sng";
    testtemp::write_bytes(folder_chart, mid);
    testtemp::write_bytes(sng, testsng::make_sng({{"name", "Song"}}, {{"notes.mid", mid}}));

    // song_id_read's value for the .sng is the id of the same notes bytes as a
    // folder chart. Fails if the .sng's id came from the whole container.
    const store::ChartHash sng_id = app::hash_chart_file(sng);
    REQUIRE_FALSE(sng_id.empty());
    CHECK(sng_id == app::hash_chart_file(folder_chart));

    // The same notes bytes, given that id, read as one song either way.
    const ChartReading shuffled = shuffled_reading();
    const core::Rules& rules = core::default_rules();
    const Song from_sng =
        load_songpath(sng, shuffled, rules, FillDeadlineRule::Ch10, sng_id.text());
    const Song from_folder =
        load_songpath(folder_chart, shuffled, rules, FillDeadlineRule::Ch10, sng_id.text());
    CHECK(testsong::songs_equal(from_sng, from_folder));

    // The callers that load a chart for scoring pass its id: the analysis and
    // the Preview each load the .sng under 1.0's rules with Note Shuffle on,
    // where a missing id would throw.
    app::AnalysisSettings settings;
    settings.reading() = shuffled;
    settings.fill_rule = FillDeadlineRule::Ch10;
    CHECK(thrown_kind([&] { return app::analyze_chart_file(sng, settings).song; }) ==
          std::nullopt);
    const app::SharedBytes container = app::read_preview_container(
        [](const std::string& path) { return read_file_bytes(path); }, sng);
    CHECK(thrown_kind([&] {
              return app::resolve_preview_song(sng, container, shuffled, rules,
                                               FillDeadlineRule::Ch10)
                  .song;
          }) == std::nullopt);
}
