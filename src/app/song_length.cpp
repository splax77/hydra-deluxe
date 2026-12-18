// See song_length.h.

#include "app/song_length.h"

#include <algorithm>

#include "app/analysis.h"        // chart_timing_meta
#include "app/preview_source.h"  // preview_audio_offset_ms, chart_ms_of_audio_ms
#include "app/preview_view.h"    // has_song_length
#include "core/error_kind.h"     // KindedError
#include "core/strutil.h"        // parse_finite_number

namespace hydra::app {

std::optional<double> stated_length_ms(std::optional<double> raw_ms) {
    if (raw_ms && has_song_length(*raw_ms)) return raw_ms;
    return std::nullopt;
}

std::optional<double> stated_length_ms_of_text(std::string_view text) {
    return stated_length_ms(parse_finite_number(text));
}

namespace {

// Whether `song`'s game ends it by its stated audio (song_length_ms, in the
// header): the one reading of that rule here.
bool ends_by_stated_audio(const Song& song) {
    return song.game_rules->song_length == SongLengthRule::StatedAudioPlusEndDelay;
}

// Stage Tour's end (song_length_ms, in the header).
std::optional<double> stage_tour_song_length_ms(const store::ChartTimingMeta& meta, const Song& song) {
    const std::optional<double> audio_ms = stated_length_ms(meta.length_ms);
    if (!audio_ms) return std::nullopt;
    const double length = chart_ms_of_audio_ms(audio::AudioFileMs{*audio_ms + kStageTourEndDelayMs},
                                               kStageTourAudioOffsetMs, song.timing().speed_ratio());
    if (!has_song_length(length)) return std::nullopt;
    return length;
}

}  // namespace

std::optional<double> song_length_ms(const store::ChartTimingMeta& meta, const Song& song) {
    if (ends_by_stated_audio(song)) return stage_tour_song_length_ms(meta, song);
    const std::optional<double> last_note = song.last_note_end_ms();
    const std::optional<double> end_event = song.counted_end_event_ms();

    // Read only once a candidate needs it, so a song with nothing to measure
    // needs no timing.
    const auto speed_ratio = [&] { return song.timing().speed_ratio(); };
    std::optional<double> stated;
    if (const std::optional<double> raw = stated_length_ms(meta.length_ms)) {
        // A stated length is a place in the audio file.
        const double stated_chart_ms = chart_ms_of_audio_ms(
            audio::AudioFileMs{*raw}, preview_audio_offset_ms(meta.delay_ms, song.chart_offset_s), speed_ratio());
        // A stated length that ends before the last note is wrong (a song.ini
        // that says 6:17 for a 13:41 song), so it is dropped.
        if (!last_note || stated_chart_ms >= *last_note) stated = stated_chart_ms;
    }

    // D255, the user's answer 1: the end event caps a stated length; without
    // one, the end event stands in, then the last note.
    std::optional<double> length;
    if (stated)
        length = end_event ? std::min(*end_event, *stated) : *stated;
    else
        length = end_event ? end_event : last_note;

    if (!length || !has_song_length(*length)) return std::nullopt;
    // The pad is in the file's time, like the stated length, so the clock
    // divides it by the speed too (CR-46 on docs/clone-hero/01-reading-a-chart.md).
    return *length + kSongEndPadMs / speed_ratio();
}

double preview_song_length_ms(const std::optional<store::ChartTimingMeta>& scanned,
                              const std::string& notespath, const Song& song) {
    // A song that ends by its stated audio has no chart files to read it from.
    const bool by_stated_audio = ends_by_stated_audio(song);
    if (by_stated_audio && !scanned) {
        // A row read with no timing is one whose scan stamp this build does
        // not read timing from (store::RecordStore::list_chart_library).
        throw KindedError(ErrorKind::NoSongLength,
                          "The library's saved song list has no length for this song, because the scan "
                          "that saved it is one this version of Hydra does not read lengths from. A "
                          "library scan reads it again.");
    }
    const store::ChartTimingMeta meta = chart_timing_meta(scanned, notespath);
    if (const std::optional<double> length = song_length_ms(meta, song)) return *length;
    if (by_stated_audio && !stated_length_ms(meta.length_ms))
        // The scan stores the game's SongLength through stated_length_ms
        // (app::stage_tour_library_entries), so a row with none is a song the
        // game's song list gave no length Hydra can use.
        throw KindedError(ErrorKind::NoSongLength,
                          "The library's saved song list has no length for this song: the game's song "
                          "list states none Hydra can use.");
    if (by_stated_audio)
        throw KindedError(ErrorKind::NoSongLength,
                          "The song's stated length, plus the game's end delay, ends before the song "
                          "starts.");
    throw KindedError(ErrorKind::NoSongLength,
                      "The chart states no usable length, and neither its end event nor its last note "
                      "gives one.");
}

}  // namespace hydra::app
