// Preview source resolution — find a chart's notes and its audio so the Preview
// can draw the highway and play the song.
//
// A stored record keeps only timing and paths, not the note stream (see
// docs/adr and record_store), so the Preview re-parses the chart file here.
// Audio is never stored either: this module locates it. Three sources, matching
// the chart kinds Hydra scans:
//   * a loose folder — audio sits beside the notes file (song.ogg, drums.opus,
//     stems, ...); a standalone preview clip (preview.ogg) is not part of the
//     song, so it is left out here and in a .sng alike (is_song_stem);
//   * a .sng container — audio lives in the same XOR-masked file table the
//     notes come from;
//   * a .srb container — art streams follow the notes stream in the DEFLATE
//     chain; the song audio lives past the chain in a section encrypted with
//     AES-128-CFB (a hardcoded key and a per-blob IV derived from the blob
//     header). extract_srb_audio decrypts these blobs in-memory.
//
// The audio bytes/paths produced here are decoded and mixed by the audio engine
// (src/audio); this module does no decoding.

#ifndef HYDRA_APP_PREVIEW_SOURCE_H
#define HYDRA_APP_PREVIEW_SOURCE_H

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/audio_time.h"
#include "core/rules.h"
#include "parse/chart_reading.h"
#include "parse/song.h"

namespace hydra::app {

class StageTourSongs;  // app/stagetour_song.h

// One audio track for the Preview. A loose track names a file on disk (`path`
// set, `bytes` empty); a container track carries its extracted, decompressed
// bytes (`bytes` set, `path` empty). `label` is a short stem name for display
// and mixing ("song", "drums", or a container stream tag).
struct PreviewAudioStem {
    std::string label;
    std::string path;
    std::vector<uint8_t> bytes;

    bool from_file() const { return !path.empty(); }
};

// A chart resolved for preview: its re-parsed notes and every audio stem found.
// `stems` may be empty — a chart with no locatable audio previews silently.
struct PreviewSource {
    Song song;
    std::vector<PreviewAudioStem> stems;
    // Where chart time 0 sits in the audio (audio_ms_of_chart_ms, below,
    // turns it into a position), from chart_audio_offset_ms.
    audio::AudioOffsetMs audio_offset_ms;
};

// Parse `notespath` (any supported chart kind) and gather its audio.
// `reading` is which notes to read the chart as (ChartReading, in
// parse/chart_reading.h); the analysis's own reading makes the previewed notes
// match the analyzed ones. `rules` and `fills` (the fill rule, as the
// loaders in parse/song.h take it) place the fills the same way analysis
// does. A .sng or .srb is read from disk once and the same bytes feed the
// notes and the audio.
PreviewSource resolve_preview_source(const std::string& notespath, const ChartReading& reading,
                                     const core::Rules& rules, FillDeadlineRule fills);

// Reads a whole file's bytes, like read_file_bytes.
using FileBytesReader = std::function<std::vector<uint8_t>(const std::string&)>;

// resolve_preview_source with the container read going through `read_bytes`
// (resolve_preview_source passes read_file_bytes). Tests pass a counting
// wrapper to prove a .sng/.srb is read once. Loose charts don't use it.
PreviewSource resolve_preview_source_reading(const FileBytesReader& read_bytes,
                                             const std::string& notespath,
                                             const ChartReading& reading,
                                             const core::Rules& rules, FillDeadlineRule fills);

// ---- the two halves, for a load that runs them side by side -------------
//
// resolve_preview_source is these three calls in a row. The Preview load job
// calls them itself so the chart parse and the audio open can run at once:
// read the container (if any) first, then hand the same bytes to both halves.

// A .sng or .srb chart's whole file, read once through `read_bytes` and shared
// read-only by both halves. Null for a loose chart (its halves read their own
// files).
using SharedBytes = std::shared_ptr<const std::vector<uint8_t>>;
SharedBytes read_preview_container(const FileBytesReader& read_bytes,
                                   const std::string& notespath);

// The notes half: the parsed song and where chart time 0 sits in the audio.
struct PreviewSong {
    Song song;
    audio::AudioOffsetMs audio_offset_ms;  // as PreviewSource::audio_offset_ms
    // The indexes in song.sequence of the chords the chart marks as flams,
    // as the Stage Tour reader gives them (stagetour::StageTourChart::
    // flam_chords). Empty for a Clone Hero chart: its reader folds flams.
    std::vector<size_t> flam_chords;
};
// `container` is read_preview_container's result for the same notespath.
// `reading` is which notes to read the chart as (ChartReading, in
// parse/chart_reading.h); `rules` and `fills` are resolve_preview_source's.
PreviewSong resolve_preview_song(const std::string& notespath, const SharedBytes& container,
                                 const ChartReading& reading, const core::Rules& rules,
                                 FillDeadlineRule fills);

// Where chart time 0 sits in the audio of a chart already parsed
// (PreviewSource::audio_offset_ms): the chart's own delay, from its song.ini
// or .sng metadata, against `chart_offset_s` (the parsed Song's
// chart_offset_s), through preview_audio_offset_ms. `container` is
// read_preview_container's result for the same notespath. resolve_preview_song
// asks here.
audio::AudioOffsetMs chart_audio_offset_ms(const std::string& notespath, const SharedBytes& container,
                                           std::optional<double> chart_offset_s);

// The chart sync rule, chart time to audio time, as Clone Hero's clock runs it
// (TM-05 on docs/clone-hero/03-timing.md). `audio_ms` is a position in the
// audio file. `audio_offset_ms` is where chart time 0 sits in the audio
// (app::chart_audio_offset_ms works it out), in the file's own time, so the
// speed never scales it. `speed_ratio` is the song speed the chart is timed at
// (SongTiming::speed_ratio): chart time is played time, so one chart ms covers
// `speed_ratio` ms of the file. chart_ms_of_audio_ms is the same rule run
// backwards.
//
// Chart time stays a plain double; the audio side is core/audio_time.h's
// types, and these functions are where the two meet.
inline audio::AudioFileMs audio_ms_of_chart_ms(double chart_ms, audio::AudioOffsetMs audio_offset_ms,
                                               double speed_ratio) {
    return audio::AudioFileMs{chart_ms * speed_ratio + audio_offset_ms.ms()};
}

inline double chart_ms_of_audio_ms(audio::AudioFileMs audio_ms, audio::AudioOffsetMs audio_offset_ms,
                                   double speed_ratio) {
    return (audio_ms.ms() - audio_offset_ms.ms()) / speed_ratio;
}

// Where the Preview's playhead goes for chart time `chart_ms`: the sync rule's
// file position, counted in played ms. Away from normal speed the playhead
// plays the stretched mix (audio::play_at_speed), which counts played frames;
// audio::StretchSource owns how a played frame maps to a file frame, and this
// is that map run backwards on the sync rule's answer. At a ratio of 1 it is
// audio_ms_of_chart_ms's own answer.
inline audio::PlayedMs played_ms_of_chart_ms(double chart_ms, audio::AudioOffsetMs audio_offset_ms,
                                             double speed_ratio) {
    return audio::PlayedMs{audio_ms_of_chart_ms(chart_ms, audio_offset_ms, speed_ratio).ms() / speed_ratio};
}

// Asked between a container's audio entries; return false to stop early.
using KeepGoing = std::function<bool()>;
// The audio half: every stem the Preview plays, located but not decoded. The
// crowd stem (is_crowd_stem) is left out, so crowd noise or a metronome a
// charter put on it never plays in the Preview. Loose stems carry a path;
// container stems carry their extracted bytes. If `keep_going` returns false,
// extraction stops and the stems found so far come back.
std::vector<PreviewAudioStem> resolve_preview_stems(const std::string& notespath,
                                                    const SharedBytes& container,
                                                    const KeepGoing& keep_going = nullptr);

// ---- a Stage Tour song ---------------------------------------------------
//
// A Stage Tour song has no file of its own. It is opened by its text id (the
// library entry's md5, app/stagetour_library.h) through the install the
// process holds open (app::open_stage_tour_songs, app/stagetour_song.h).

// Where chart time 0 sits in a Stage Tour song's audio. The game plays every
// stem from the song's start with no per-song delay beyond the player's own
// calibration (docs/stage-tour/README.md, "The audio"; the plan's P63).
inline constexpr audio::AudioOffsetMs kStageTourAudioOffsetMs{0.0};

// The notes half for a Stage Tour song: `song_file` is the decrypted song
// file (StageTourSongs::song_file), read with
// stagetour::read_stagetour_chart under `reading`, `rules` and `fills`. The
// flam chords come along; the audio offset is kStageTourAudioOffsetMs.
PreviewSong resolve_stagetour_preview_song(const std::vector<uint8_t>& song_file, const ChartReading& reading,
                                           const core::Rules& rules, FillDeadlineRule fills);

// One track of a Stage Tour song's sound bank, on its way to the Preview: its
// label, and either its rebuilt Ogg Vorbis file or why it has none.
struct StageTourTrack {
    std::string label;         // the track's name in the sound bank
    std::vector<uint8_t> ogg;  // stagetour::fsb5_stream_ogg_vorbis's file; empty when `error` is set
    // Why the track could not be rebuilt: the rebuild's refusal as its one
    // plain line (plain_error_line). Empty when `ogg` holds the file.
    std::string error;
};

// Each track of the sound bank `bank` (StageTourSongs::song_audio's
// bytes), in the bank's order, each rebuilt by
// stagetour::fsb5_stream_ogg_vorbis. A track that cannot be rebuilt does not
// stop the others: it comes back with its reason and no bytes. Throws
// std::runtime_error with a plain message when the bank itself cannot be read
// (stagetour::read_fsb5_streams' refusal) or holds no tracks, since a Stage
// Tour song always ships its sound.
std::vector<StageTourTrack> stagetour_preview_tracks(const std::vector<uint8_t>& bank);

// The audio half for a Stage Tour song, as resolve_stagetour_preview_stems
// gives it. A song's sound can fail two ways, and each is kept for the Preview
// to name: one track that will not rebuild, or the whole sound bank.
struct StageTourPreviewAudio {
    std::vector<StageTourTrack> tracks;  // as stagetour_preview_tracks gives them
    // Set when the sound bank could not be decrypted or read, or holds no
    // tracks, as its one plain line (plain_error_line); `tracks` is then
    // empty. Empty otherwise.
    std::string error;
};

// The audio half for a Stage Tour song: the song `song_id`'s sound bank, from
// the install the process holds open (open_stage_tour_songs,
// app/stagetour_song.h) through StageTourSongs::song_audio, and its tracks
// (stagetour_preview_tracks). It throws nothing for a failure of the sound
// itself: that comes back in the result, and the chart still previews.
StageTourPreviewAudio resolve_stagetour_preview_stems(const StageTourSongs& install, std::string_view song_id);

// ---- pieces, exposed for testing and reuse -------------------------------

// song.ini's `delay` in milliseconds, or nullopt when the key is missing or
// the value is not a number (ini_delay_ms). A file that cannot be read throws
// its read error (read_song_ini_keys).
std::optional<double> read_ini_delay_ms(const std::string& ini_path);

// The same from a song.ini already read (app::read_song_ini_keys): the
// library scan reads the file once for its names, length and delay.
std::optional<double> ini_delay_ms(const std::map<std::string, std::string>& ini);

// A .sng's `delay` from its metadata pairs already read (sng_read_metadata),
// by sng_delay_ms's rule. The library scan reads it beside the names.
std::optional<double> sng_metadata_delay_ms(
    const std::vector<std::pair<std::string, std::string>>& pairs);

// A .sng container's `delay` metadata in milliseconds, the key matched in any
// case (the last one wins, like the library scan's metadata read), or nullopt
// when it is missing or not a number.
std::optional<double> sng_delay_ms(const std::vector<uint8_t>& sng_bytes);

// The Preview's audio offset in ms from the two values Clone Hero reads.
audio::AudioOffsetMs preview_audio_offset_ms(std::optional<double> ini_delay_ms,
                                             std::optional<double> chart_offset_s);

// True if `filename` ends in an audio extension Hydra can decode (the list is
// audio::kAudioExtensions, core/audio_sniff.h), case-insensitive.
bool is_audio_filename(const std::string& filename);

// True if `filename` is a song stem: an audio file (is_audio_filename) whose
// base name is not "preview" in any case. A standalone preview clip is a short
// clip, not part of the song, so every named source (a loose folder, a .sng)
// leaves it out of the mix through this one test.
bool is_song_stem(const std::string& filename);

// True if a stem's label (its file name without the extension) is "crowd" in
// any case. The Preview never plays this stem (resolve_preview_stems). An .srb's
// own stems have no file names, so none of them is ever taken for the crowd.
bool is_crowd_stem(const std::string& label);

// True if the decoder can open `bytes`: it asks the decoder's own rule
// (audio::sniff_format, core/audio_sniff.h), so what the extractor keeps is
// exactly what the decoder can play. Used to pick audio streams out of a .srb's
// unnamed trailing streams and skip album art.
bool looks_like_audio(const std::vector<uint8_t>& bytes);

// Audio files sitting beside a loose notes file: every song stem in `folder`
// (is_song_stem), so a standalone "preview" clip is left out, since it is a
// short clip and not part of the song. Labels are the filename without its
// extension.
std::vector<PreviewAudioStem> find_loose_audio(const std::string& folder);

// Audio blobs embedded in a .sng container: its file table's song stems
// (is_song_stem), XOR-demasked to their original bytes. A standalone "preview"
// clip is left out, as in a loose folder, since it is a short clip and not part
// of the song. Labels are the entries' filenames without their extensions.
std::vector<PreviewAudioStem> extract_sng_audio(const std::string& path);

// Audio from a .srb container's encrypted section.  Walks past the DEFLATE
// chain (metadata, notes, art), then parses and AES-128-CFB-decrypts the
// audio blob chain that follows.  Each decrypted blob that looks_like_audio
// accepts becomes a stem.
std::vector<PreviewAudioStem> extract_srb_audio(const std::string& path);

}  // namespace hydra::app

#endif  // HYDRA_APP_PREVIEW_SOURCE_H
