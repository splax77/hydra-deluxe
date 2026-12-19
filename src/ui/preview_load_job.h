// PreviewLoadJob: the one background job behind the details modal's 3D
// Preview tab. Read by ui/preview_controller.{h,cpp}, which owns the job,
// pulls its finished scene + audio source, and hands the source to the audio
// device — nothing else in the UI touches it.

#ifndef HYDRA_UI_PREVIEW_LOAD_JOB_H
#define HYDRA_UI_PREVIEW_LOAD_JOB_H

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "app/job_base.h"
#include "app/preview_source.h"
#include "app/preview_view.h"
#include "app/time_left.h"
#include "audio/song_audio.h"  // OpenedStems, SkippedStem, MappedStem
#include "audio/stem_reader.h"
#include "audio/stream_mix.h"
#include "core/audio_time.h"  // AudioOffsetMs
#include "core/model.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "render/track_state.h"
#include "stagetour/song_file.h"  // Decrypt
#include "store/record_store.h"

namespace hydra::ui {

// A Stage Tour install to read songs from: the install folder, how its songs
// are decrypted (stagetour::Decrypt), and the install's Steam build id
// (stagetour::InstallSearch::build_id). All three are what
// app::open_stage_tour_songs takes, as the key of the install it holds. The Preview, the
// app's scan, batch and click, and the Path Builder all name an install this
// way.
struct StageTourPlace {
    std::string folder;
    stagetour::Decrypt decrypt = stagetour::Decrypt::Dll;
    std::string build_id;
};

// Finds the install a Stage Tour song is read from. A load calls it on its
// worker, so the search never holds the UI thread, and whatever it throws is
// the Preview's error.
using StageTourFinder = std::function<StageTourPlace()>;

// The path a Preview scene draws over the notes: none when the chart file
// changed since its record was analyzed, because the record's path belongs to
// the old notes (finding 126). The first load and every later overlay ask here.
inline const Path* drawn_path(const std::optional<Path>& path, bool chart_changed) {
    return path && !chart_changed ? &*path : nullptr;
}

// The one place the Preview's view settings become highway options: the
// pro-drums setting that picked the drum track also picks how the pads draw
// (cymbals, or all toms). The load job, the controller and the tests build
// their options here and compare them whole (finding R7.16).
inline render::TrackStateOptions track_options(bool pro) {
    render::TrackStateOptions opts;
    opts.pro = pro;
    return opts;
}

// One chart's notes in one mode, as the Preview reads them: the parsed song
// with where chart time 0 sits in the audio, and the song's length.
struct PreviewNotes {
    app::PreviewSong ps;
    // app::preview_song_length_ms (D255). A song with no length never
    // reaches here: the read fails with the reason instead.
    double song_length_ms = 0.0;
};

// Reads `entry`'s notes under one ChartReading and fill rule from
// `container`, app::read_preview_container's bytes for the same chart (null
// for a loose chart). The first load and the notes reload both read through
// here. Throws require_notes' error when the chart has no notes in this
// reading, so the Preview says why instead of drawing a blank highway.
PreviewNotes read_preview_notes(const store::ChartLibraryEntry& entry,
                                const app::SharedBytes& container,
                                const ChartReading& reading, FillDeadlineRule fills,
                                const core::Rules& rules);

// read_preview_notes for a Stage Tour song, whose library entry's md5 is its
// song id. `song_file` is that song's decrypted file
// (StageTourSongs::song_file), read by
// app::resolve_stagetour_preview_song, so the flam chords come along. The
// length and the no-notes error are read_preview_notes' own.
PreviewNotes read_stagetour_preview_notes(const store::ChartLibraryEntry& entry,
                                          const std::vector<uint8_t>& song_file,
                                          const ChartReading& reading, FillDeadlineRule fills,
                                          const core::Rules& rules);

// The loading bar's time left, in bytes: app::TimeLeftClock over the last
// second of the load's own progress.
class ByteRateClock {
public:
    // `now_s` is seconds since the load started. Returns the seconds left at
    // the current rate, or -1 while the rate is not known yet.
    double update(double now_s, uint64_t bytes_done, uint64_t bytes_total);

private:
    app::TimeLeftClock clock_ = app::TimeLeftClock::over_last_second();
};

// What PreviewLoadJob and PreviewNotesJob both read a chart's notes with and
// draw over them, as their constructors take it.
struct PreviewJobInputs {
    store::ChartLibraryEntry entry;
    ChartReading reading;     // which notes to read, handed to the loader
    FillDeadlineRule fills;   // which game version's fills, handed to the loader
    std::optional<Path> path;
    int sp_cap;               // the record's SP cap, used only to scale the SP meter
    core::Rules rules;        // copied: the job outlives the caller's settings
    std::optional<Path> ghost;
    // Set for a Stage Tour song, whose entry's md5 is its song id: where the
    // job reads it from. Empty for a Clone Hero chart, read from its file.
    StageTourFinder stage_tour;
};

// Prepares a chart for the 3D Preview off the render thread, on the same job
// base as ViewJob. Two branches run at once:
//   (a) parse the chart, build the PreviewScene, and build the highway
//       timeline (render::TrackState) from it;
//   (b) find every audio stem and open it (audio::open_labelled_stems). An
//       open reads the compressed file's layout, not its audio, so even an
//       8-hour stem opens in well under a second.
// Once both are done the readers are mixed by audio::mix_labelled_stems into a
// stream that plays them straight from the compressed bytes. The controller
// pulls the finished
// scene, timeline and mix, hands the timeline to the renderer and the mix to
// an audio::Playhead. None of this runs on-frame. A stem that is skipped, or
// that stops early while the mix plays, is kept in the result by its label,
// so the Preview can name it.
//
// `ghost` (may be empty) is the second path drawn faintly beside `path`
// (app::apply_preview_overlay's ghost_path). Every job below takes one the
// same way, and with none the scene is the one built before ghosts existed.
//
// A Stage Tour song (`stage_tour` set, PreviewJobInputs::stage_tour) has no
// file: the job finds the install, asks app::open_stage_tour_songs for the
// install the process holds open, reads the song file under that handle's
// lock, then reads the audio (app::resolve_stagetour_preview_stems) on a
// decryptor opened for that one read. Its tracks open
// through the same opener as a Clone Hero chart's stems. It has no chart file
// to have changed, so chart_changed stays false.
class PreviewLoadJob : public ResultJobBase {
public:
    PreviewLoadJob(store::ChartLibraryEntry entry, const ChartReading& reading,
                   FillDeadlineRule fills, std::optional<Path> path, int sp_cap,
                   core::Rules rules = core::default_rules(),
                   std::optional<Path> ghost = std::nullopt,
                   StageTourFinder stage_tour = nullptr);
    ~PreviewLoadJob() { shutdown(); }

    void start();

    struct Result {
        app::PreviewScene scene;
        // Every stem that opened, mixed while it plays and played at the
        // song's speed (audio::SongMix::mix).
        std::unique_ptr<audio::MixSource> audio;
        // Where chart time 0 sits in `audio` (audio::SongMix::audio_offset_ms).
        audio::AudioOffsetMs audio_offset_ms;
        // The song's length (app::song_length_ms, D255), worked out from
        // the chart's metadata and its parsed facts with no audio read. The
        // scene's SP meter closes at it, its beat lines stop at it (D266),
        // the scrubber ends at it, and the controller hands it to every later
        // base build. Empty when the owner gives none.
        std::optional<double> song_length_ms;
        // The parsed song the scene was built from. The controller keeps it so
        // a later path selection can rebuild the overlay without re-parsing.
        Song song;
        // The highway timeline built from `scene` on the worker, and its
        // options (build_scene_and_highway in the .cpp), so the UI thread
        // only moves it into the renderer.
        render::TrackState track_state;
        render::TrackStateOptions track_opts;
        // The chart file's hash (app::hash_chart_file, the scan's rule) is not
        // the entry's md5: the chart changed since its record was analyzed.
        // The file is hashed only when app::chart_changed_since finds the
        // entry's sig out of date.
        // The scene was then built with no path, as for an unanalyzed chart.
        bool chart_changed = false;
        // The song's flam chords (app::PreviewSong::flam_chords), which the
        // scene's notes were marked from. The controller hands them to every
        // later base build. Empty for a Clone Hero chart.
        std::vector<size_t> flam_chords;
        // The stems the song plays without (audio::OpenedStems::skipped), in
        // the stems' order. A Stage Tour track that could not be rebuilt is
        // one of them.
        std::vector<audio::SkippedStem> skipped_stems;
        // Which stems have stopped early while `audio` plays, and each flag's
        // stem label (audio::SongMix::stopped and labels). Read on any thread.
        std::shared_ptr<const audio::StemsStopped> stopped_stems;
        std::vector<std::string> stem_labels;
        // Why the whole song is silent: a Stage Tour song's sound bank that
        // gave no tracks at all (app::StageTourPreviewAudio::error). Empty
        // otherwise.
        std::string song_audio_error;
        // The load found no audio for the song at all: no track opened, none
        // was skipped and no sound bank failed (set in land). The Preview
        // names this on its own line, since nothing failed to read.
        bool no_chart_audio = false;
    };

    // Valid once finished() && ok(); moves the result out (call once).
    Result take_result();

    // Where the load is, for the Preview tab's loading bar. The steps are
    // shown in this order, and the step shown is the first one not yet done.
    // Opening audio runs beside reading the chart; the scene and the highway
    // are built once both are done.
    enum class Step { Reading, Opening, Building, Highway };
    struct Progress {
        Step step = Step::Reading;
        // Compressed audio bytes processed so far, out of all stems' bytes.
        uint64_t bytes_done = 0;
        uint64_t bytes_total = 0;
        // Seconds since the load started.
        double elapsed_s = 0.0;
        // Seconds left at the measured byte rate (ByteRateClock); < 0 while
        // not known.
        double time_left_s = -1.0;
        // Overall 0..1. Each step owns a slice of the bar sized by its
        // measured cost; Opening audio fills its slice by bytes. Never NaN.
        float fraction() const;
        // "Reading chart", "Opening audio: 312 of 625 MB", "Building scene",
        // "Building highway".
        std::string label() const;
        // "about 0:40 left" / "about 3:05 left", or "" when the load is
        // under 3 s old, the rate isn't known, or the step isn't Opening audio.
        std::string time_left_text() const;
    };
    Progress progress() const;
    // Every label the load has reported so far, oldest first, each with the
    // progress it came from (no time left: that is progress()'s own). The
    // workers add to it as they go, so it is whole however fast the load ran.
    std::vector<Progress> reported() const;

private:
    void run();
    // Where the load is now, without the time left.
    Progress progress_now() const;
    // Adds progress_now() to reported_ when its label is a new one. A worker
    // calls it after each change to the fields progress_now reads.
    void report();
    // A Clone Hero chart: the two branches above, side by side.
    void run_chart_file();
    // A Stage Tour song: the held install (app::open_stage_tour_songs), the
    // notes then the audio.
    void run_stage_tour();
    // Branch (b): find and open every stem. Throws JobCancelled when the job
    // is cancelled or `stop` is set (branch (a) failed).
    audio::OpenedStems open_audio(app::SharedBytes container, const std::atomic<bool>& stop);
    // Opens the stems found, counting their bytes for the loading bar. Throws
    // JobCancelled once `keep_going` says stop.
    audio::OpenedStems open_stems(std::vector<audio::MappedStem> stems, const app::KeepGoing& keep_going);
    // Both halves done: mix the readers, build the scene and the highway for
    // `notes`, and keep the result with the skipped stems and
    // `song_audio_error` (Result's fields).
    void land(PreviewNotes notes, audio::OpenedStems opened, bool chart_changed,
              std::string song_audio_error);

    PreviewJobInputs in_;
    std::optional<Result> result_;

    // Written by the workers, read by the render thread; each field is its own
    // atomic so a torn read can only be one step stale, never garbage.
    std::atomic<bool> reading_done_{false};
    std::atomic<bool> audio_done_{false};
    std::atomic<bool> scene_done_{false};
    std::atomic<bool> highway_done_{false};
    std::atomic<uint64_t> bytes_done_{0};
    std::atomic<uint64_t> bytes_total_{0};
    std::chrono::steady_clock::time_point started_{};  // set in start(), then read-only

    // report() reads and adds under the one lock, so no entry is older than
    // the one before it.
    mutable std::mutex reported_mutex_;
    std::vector<Progress> reported_;

    // The time-left clock, fed from progress() on the render thread.
    mutable std::mutex clock_mutex_;
    mutable ByteRateClock clock_;
};

// Reloads only the notes of the chart the Preview already has open, for a new
// mode (difficulty, Pro Drums, 2x Bass, Note Shuffle or the fill rule) or a
// new song speed, off the UI thread.
// It reads the notes through read_preview_notes, the first load's own step,
// then builds the scene and the highway for them. It opens no audio and does
// not hash the chart file: the audio and the "chart changed" answer belong to
// the file, not the mode, so the controller keeps the first load's (at a new
// speed it plays that audio at the new one, PreviewTransport::set_timing).
// The audio offset stays the first load's too: the speed never scales it
// (app::audio_ms_of_chart_ms says why). `path` is
// the path to draw (already drawn_path's answer). `ghost` is PreviewLoadJob's.
// `stage_tour` is PreviewLoadJob's too: a Stage Tour song is read through the
// install the process holds open (app::open_stage_tour_songs), with no audio.
class PreviewNotesJob : public ResultJobBase {
public:
    PreviewNotesJob(store::ChartLibraryEntry entry, const ChartReading& reading,
                    FillDeadlineRule fills, std::optional<Path> path, int sp_cap,
                    core::Rules rules, std::optional<Path> ghost = std::nullopt,
                    StageTourFinder stage_tour = nullptr);
    ~PreviewNotesJob() { shutdown(); }

    void start();

    struct Result {
        app::PreviewScene scene;
        // The new mode's song length (read_preview_notes).
        std::optional<double> song_length_ms;
        // The parsed song the scene was built from, kept by the controller
        // for later overlays, as PreviewLoadJob::Result::song.
        Song song;
        // The highway timeline and its options, as PreviewLoadJob::Result's
        // (build_scene_and_highway in the .cpp).
        render::TrackState track_state;
        render::TrackStateOptions track_opts;
        // The new notes' flam chords, as PreviewLoadJob::Result's.
        std::vector<size_t> flam_chords;
    };
    // Valid once finished() && ok(); moves the result out (call once).
    Result take_result();
    // The Pro Drums setting the notes were read with.
    bool pro() const { return in_.reading.prodrums; }

private:
    void run();
    // The notes, from the chart file or from the Stage Tour song.
    PreviewNotes read_notes();

    PreviewJobInputs in_;
    std::optional<Result> result_;
};

// The path-free half of one chart's Preview: the scene without an overlay
// (app::build_preview_base) and the highway timeline built from it under
// `track_opts`. Built once per open chart, then shared read-only between
// scene jobs, like the song.
struct PreviewSceneBase {
    app::PreviewScene scene;
    render::TrackState track_state;
    render::TrackStateOptions track_opts;
};

// Builds a song's PreviewSceneBase. `song_length_ms` and `flam_chords` are
// the load's Result fields of those names (app::build_preview_base reads
// them). `check_cancel` runs between the steps and may throw to stop the
// build.
std::shared_ptr<const PreviewSceneBase> build_scene_base(
    const Song& song, render::TrackStateOptions track_opts,
    std::optional<double> song_length_ms, const std::vector<size_t>& flam_chords,
    const std::function<void()>& check_cancel);

// Builds the PreviewSceneBase off the UI thread once a chart has loaded, so
// that even the first path change only lays an overlay over it.
// `flam_chords` is the load's Result field of that name.
class PreviewBaseJob : public ResultJobBase {
public:
    PreviewBaseJob(std::shared_ptr<const Song> song, render::TrackStateOptions track_opts,
                   std::optional<double> song_length_ms = std::nullopt,
                   std::vector<size_t> flam_chords = {});
    ~PreviewBaseJob() { shutdown(); }

    void start();
    // Valid once finished() && ok().
    std::shared_ptr<const PreviewSceneBase> take_base() { return std::move(base_); }

private:
    void run();

    std::shared_ptr<const Song> song_;
    render::TrackStateOptions track_opts_;
    std::optional<double> song_length_ms_;
    std::vector<size_t> flam_chords_;
    std::shared_ptr<const PreviewSceneBase> base_;
};

// Rebuilds the Preview for a new path overlay off the UI thread. The song and
// the path-free base are shared with the controller, read-only, so nothing is
// re-parsed, the audio is left alone, and only the overlay is built: the
// scene's overlay (app::apply_preview_overlay) and the timeline's overlay
// fields (render::rebuild_overlay_fields) on a copy of the base timeline.
// `base` may be null, or built for other timeline options: then the job
// builds it first and hands it back in Output::base for the next job. `key`
// is the overlay key the scene is built for; `track_opts` are the timeline
// options the controller draws with (its pro-drums setting); `song_length_ms`
// is the load's Result field, for a base the job has to build. `ghost` is
// PreviewLoadJob's; the timeline's overlay rebuild reads it from the scene.
// `fills` is PreviewLoadJob's too: the fill rule the song was read under,
// which the scene's running score is priced under. `flam_chords` is the
// load's Result field, for a base the job has to build.
class PreviewSceneJob : public ResultJobBase {
public:
    PreviewSceneJob(std::shared_ptr<const Song> song,
                    std::shared_ptr<const PreviewSceneBase> base, std::optional<Path> path,
                    int sp_cap, core::Rules rules, std::string key,
                    render::TrackStateOptions track_opts,
                    std::optional<double> song_length_ms = std::nullopt,
                    std::optional<Path> ghost = std::nullopt,
                    FillDeadlineRule fills = FillDeadlineRule::Ch11,
                    std::vector<size_t> flam_chords = {});
    ~PreviewSceneJob() { shutdown(); }

    void start();

    struct Output {
        app::PreviewScene scene;
        // A copy of the base's timeline with its overlay fields rebuilt
        // (render::rebuild_overlay_fields) on the worker.
        render::TrackState track_state;
        render::TrackStateOptions track_opts;
        // The base this output was built over: the one the job was given, or
        // the one it had to build.
        std::shared_ptr<const PreviewSceneBase> base;
    };
    // Valid once finished() && ok(); moves the output out (call once).
    Output take_output();
    const std::string& key() const { return key_; }

private:
    void run();

    std::shared_ptr<const Song> song_;
    std::shared_ptr<const PreviewSceneBase> base_;
    std::optional<Path> path_;
    int sp_cap_;
    core::Rules rules_;
    std::string key_;
    render::TrackStateOptions track_opts_;
    std::optional<double> song_length_ms_;
    std::optional<Path> ghost_;
    FillDeadlineRule fill_rule_;
    std::vector<size_t> flam_chords_;
    std::optional<Output> output_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_LOAD_JOB_H
