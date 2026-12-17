// The Stage Tour chart reader: a decrypted song file (the bytes
// stagetour::DllDecryptor::chart returns) becomes a Hydra Song.
//
// The layout is the one the game's SongFile.ReadHeader, Chart.LoadCompiled
// and FourLaneDrumTrack.LoadFromDat read (docs/stage-tour/README.md, section
// 2, "The chart"). The drum notes then go through what the game's
// DrumTrack.Create does, in its order (README section 2, "What loading does
// to the drum notes"): kicks, disco flips, the four-lane fold, then the
// activation, which place_authored_fills (parse/song.h) lands, and the roll
// lanes, which light_drum_lanes (parse/song.h) picks. Every chord is built
// under kStageTourRules, and so is the song.

#ifndef HYDRA_PARSE_STAGETOUR_CHART_H
#define HYDRA_PARSE_STAGETOUR_CHART_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/rules.h"
#include "core/song.h"
#include "parse/chart_reading.h"

namespace hydra::stagetour {

// The song file's and the compiled chart's magic and version, the values the
// game's SongFile.ReadHeader (0x4C48CA0) and Chart.LoadCompiled (0x4C385A0)
// accept. The one home of these four numbers: a chart with another version is
// refused by name.
inline constexpr uint32_t kSongFileMagic = 0x47535453;  // "STSG"
inline constexpr uint32_t kSongFileVersion = 26071401;
inline constexpr uint32_t kChartMagic = 0x74635453;  // "STct"
inline constexpr uint32_t kChartVersion = 26110701;
// Each of the compiled chart's ten tracks starts with this magic ("STtk").
inline constexpr uint32_t kTrackMagic = 0x6B745453;

// A read Stage Tour chart: the song, and what the Preview needs that a Song
// does not hold.
struct StageTourChart {
    Song song;
    // The indexes in song.sequence of the chords the chart marks as flams.
    // A flam stays one note (its second press scores nothing in the game), so
    // nothing in the search reads this; the Preview draws the mark from it.
    std::vector<size_t> flam_chords;
};

// Reads `song_file`, a whole decrypted STSG song file, as `reading` asks:
// its difficulty (any of the six Difficulty values; Beginner reads the Easy
// notes and Expert+ the Expert notes with Expert+'s kicks) and its Pro Drums
// switch (off is the game's four-lane drums). `rules` and `fills` are what
// every loader takes (parse/song.h): the fill-landing slop and the fill rule
// place_authored_fills and Song::check_activations are called with.
// reading.bass2x is not read: Stage Tour's kicks follow the difficulty
// (Expert or Expert+), not a 2x Bass choice.
//
// Throws ChartFileError when `reading` asks for Note Shuffle (the game has
// none), when the file is not a song file of the version the game reads
// (naming both versions when a version differs), when a count in the file is
// more than the bytes left could hold, and when a track the reader decodes
// (the sync track, the sections and the drums) has bytes left over, or there
// are bytes after the last track.
StageTourChart read_stagetour_chart(const std::vector<uint8_t>& song_file, const ChartReading& reading,
                                    const core::Rules& rules, FillDeadlineRule fills);

// A note's time in microseconds as a tick: the game's
// Tempo.MicrosecondsToQuarterTickOffset (0x4C4C090), whose rounding sends a
// half to the even whole number (README section 2). `exact_ticks` is the
// unrounded offset in ticks from the tempo's start. Exposed for the tests.
double round_half_to_even(double exact_ticks);

}  // namespace hydra::stagetour

#endif  // HYDRA_PARSE_STAGETOUR_CHART_H
