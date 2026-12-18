// See song_length.h.

#include "app/song_length.h"

#include <algorithm>

#include "app/preview_source.h"  // preview_audio_offset_ms, chart_ms_of_audio_ms
#include "app/preview_view.h"    // has_song_length
#include "core/strutil.h"        // parse_finite_number

namespace hydra::app {

std::optional<double> stated_length_ms(std::optional<double> raw_ms) {
    if (raw_ms && has_song_length(*raw_ms)) return raw_ms;
    return std::nullopt;
}

std::optional<double> stated_length_ms_of_text(std::string_view text) {
    return stated_length_ms(parse_finite_number(text));
}

bool end_event_counts(const Song& song) {
    if (!song.end_event_tick) return false;
    const int64_t last_note_end = song.last_note_end_tick.value_or(0);
    // The game's beat here is its working resolution cut to a whole number
    // (CR-41 on docs/clone-hero/01-reading-a-chart.md).
    const auto beat = static_cast<int64_t>(song.timing().working_resolution());
    return *song.end_event_tick >= last_note_end + beat;
}

namespace {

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
    if (song.game_rules->song_length == SongLengthRule::StatedAudioPlusEndDelay)
        return stage_tour_song_length_ms(meta, song);
    const auto chart_ms = [&](int64_t tick) { return song.timecode(tick).ms(); };
    const std::optional<double> last_note =
        song.last_note_end_tick ? std::optional<double>(chart_ms(*song.last_note_end_tick))
                                : std::nullopt;
    const std::optional<double> end_event =
        end_event_counts(song) ? std::optional<double>(chart_ms(*song.end_event_tick))
                               : std::nullopt;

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

}  // namespace hydra::app
