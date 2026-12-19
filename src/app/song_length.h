// How long a song is (D75, as amended by D255): the one owner,
// song_length_ms, and the rules it is built from. The Paths timeline, the
// Preview's scrub bar and its SP meter all show this one length. Nothing
// stores it: a click works it out through app::analysis_song_length (D87).
//
// No audio is opened here, and nothing measured from audio is an input. The
// length comes from the chart's own metadata, read by the library scan with
// the names (store::ChartTimingMeta), and from three facts the parsers store
// on the Song: the end event (Song::counted_end_event_ms), the last note's end
// over every instrument (Song::last_note_end_ms) and the tempo map. Clone Hero
// works out a song's end from the same facts, with the audio's length where
// Hydra uses the stated length (D255).

#ifndef HYDRA_APP_SONG_LENGTH_H
#define HYDRA_APP_SONG_LENGTH_H

#include <optional>
#include <string>
#include <string_view>

#include "parse/song.h"
#include "store/record_store.h"  // ChartTimingMeta

namespace hydra::app {

// A length the metadata states (D75 item 1): `raw_ms` when has_song_length
// (app/preview_view.h) accepts it, else none. Every format's number comes
// through here: a .srb's field as it is, song.ini's and a .sng's text through
// stated_length_ms_of_text.
std::optional<double> stated_length_ms(std::optional<double> raw_ms);

// stated_length_ms of a metadata value written as text, read by
// core/strutil.h parse_finite_number.
std::optional<double> stated_length_ms_of_text(std::string_view text);

// The time Clone Hero adds after a song's end before its results screen
// (D255, the user's answer 2), in the audio file's time. song_length_ms adds
// it last, through the song speed (CR-46 on docs/clone-hero/01-reading-a-chart.md).
inline constexpr double kSongEndPadMs = 1000.0;

// The time Stage Tour adds after its audio's length before it ends a run:
// GameplayManager's END_DELAY, Microseconds.FromSeconds of the double 2.0 at
// RVA 0x6105E80 (docs/stage-tour/README.md, "What ends the song").
inline constexpr double kStageTourEndDelayMs = 2000.0;

// The song's one length, in chart time (D255, amending D75 items 1 and 2).
// Three candidates:
// - the stated length, `meta.length_ms` through stated_length_ms, moved from
//   audio time into chart time by the chart's delay or Offset and the song
//   speed (preview_audio_offset_ms with `meta.delay_ms` and
//   `song.chart_offset_s`, then app/preview_source.h chart_ms_of_audio_ms at
//   the timing's SongTiming::speed_ratio). It is dropped when it ends before
//   the last note's end;
// - the end event, when it counts (Song::counted_end_event_ms);
// - the last note's end (Song::last_note_end_ms).
// Which one wins is the user's answer 1 in D255; the code below is its one
// statement. kSongEndPadMs is then added, through the same speed ratio, as
// the game's clock divides it (CR-46). Empty when no candidate gives a
// length has_song_length accepts (app/preview_view.h); the Preview asks
// preview_song_length_ms, which refuses such a song.
//
// A song whose game ends it by its stated audio (Song::game_rules, field
// song_length, is SongLengthRule::StatedAudioPlusEndDelay: Stage Tour's)
// ends by the game's own rule instead: the audio's length plus
// kStageTourEndDelayMs. The game takes the audio's length from the manifest's
// SongLength, not from the audio (BankSongAudio.Load hands it to the SongAudio
// constructor), and the library scan stores that number as `meta.length_ms`
// (app/stagetour_library.h). The end event and the last note play no part,
// so notes past the end are not played, as in the game. That end, in the
// audio's time, is moved into chart time by the sync rule (chart_ms_of_audio_ms
// with kStageTourAudioOffsetMs). Empty when the manifest states no length.
//
// `song` may be parsed at any difficulty and with any drum options: none of
// the facts read here depends on them. The song speed does: the length is in
// the chart time of the speed `song` was timed at. A song with a stated
// length, an end event or a note must have its timing built, as every parser
// builds it.
std::optional<double> song_length_ms(const store::ChartTimingMeta& meta, const Song& song);

// The length the Preview plays to: song_length_ms over the library row's
// timing `scanned`, or over the chart's own files at `notespath` when the row
// holds none (app::chart_timing_meta). The Preview's clock, its seek bar and
// every box it shows need a length, so a song with none is refused here with
// KindedError(ErrorKind::NoSongLength), whose text says why, rather than
// played with its boxes held at the start. A failed read of the chart's files
// leaves with its own error. A Stage Tour song has no chart files, so a row
// with no timing is refused without a read.
double preview_song_length_ms(const std::optional<store::ChartTimingMeta>& scanned,
                              const std::string& notespath, const Song& song);

}  // namespace hydra::app

#endif  // HYDRA_APP_SONG_LENGTH_H
