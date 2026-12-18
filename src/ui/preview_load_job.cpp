#include "ui/preview_load_job.h"

#include <algorithm>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"  // chart_changed_since
#include "app/config.h"    // game_rules, game_mode: the step's word for a song
#include "app/display_format.h"  // progress_fraction
#include "app/preview_source.h"
#include "app/preview_view.h"
#include "app/song_length.h"   // preview_song_length_ms
#include "app/stagetour_song.h"  // open_stage_tour_songs
#include "app/user_messages.h"   // kNoChartAudio
#include "audio/song_audio.h"  // map_labelled_stems, open_labelled_stems, mix_labelled_stems
#include "core/model.h"
#include "core/winstr.h"
#include "render/track_state.h"

namespace hydra::ui {

namespace {

// Each step's share of the loading bar, from timing every step on the
// blink-182 Discography chart (the stress case: a 625 MB, 8.6-hour
// song.opus), measured under load with the file already in the OS cache:
//   read + parse notes.mid  55 ms
//   open both stems        569 ms  (the Opus page index is nearly all of it)
//   build the scene         31 ms
//   build the highway       39 ms
// An ordinary 7-stem chart (Kissing the Shadows) splits about the same way:
// parse 10 ms, open audio 57 ms, scene and highway under 1 ms.
constexpr float kReadShare = 0.08f;
constexpr float kOpenShare = 0.82f;
constexpr float kSceneShare = 0.045f;
// The highway's slice is what is left (about 0.055). Progress::fraction gives
// where each step's slice starts, so the bar stops short of full while the
// highway builds.

// Whole megabytes (10^6 bytes, like file sizes), rounded to nearest.
long long whole_mb(uint64_t bytes) {
    return static_cast<long long>((bytes + 500000) / 1000000);
}

// A Preview scene for one mode's notes and one path, and the highway
// timeline built from it on the worker, so the UI thread only uploads it.
struct SceneAndHighway {
    app::PreviewScene scene;
    render::TrackState track_state;
    render::TrackStateOptions track_opts;  // track_options(pro), as the controller draws
};

// The first load and the notes reload both build their scene and highway
// here. `song_length_ms` is the load's Result field of that name.
// `after_scene` runs between the two steps and may throw to stop the build.
// `flam_chords` is the notes' own list (app::PreviewSong::flam_chords). The
// scene is app::build_preview_scene's, built from its two halves so the base
// can take the flam chords.
SceneAndHighway build_scene_and_highway(const Song& song, const Path* path, int sp_cap,
                                        const core::Rules& rules,
                                        std::optional<double> song_length_ms, bool pro,
                                        const Path* ghost, FillDeadlineRule fills,
                                        const std::vector<size_t>& flam_chords,
                                        const std::function<void()>& after_scene) {
    SceneAndHighway built;
    built.scene = app::apply_preview_overlay(app::build_preview_base(song, song_length_ms, flam_chords),
                                             song, path, sp_cap, rules, ghost, fills);
    after_scene();
    built.track_opts = track_options(pro);
    built.track_state = render::build_track_state(built.scene, built.track_opts);
    return built;
}

// What read_preview_notes and read_stagetour_preview_notes do once the notes
// are read: the song's length, and the no-notes error.
PreviewNotes finish_notes(const store::ChartLibraryEntry& entry, app::PreviewSong ps,
                          const ChartReading& reading) {
    // A chart with no charting in this mode would otherwise build an empty
    // scene and the tab would show a blank highway with no reason given.
    // Throwing here surfaces it as "Preview failed: ...", the same wording
    // analysis uses.
    require_notes(ps.song, reading.difficulty, reading.prodrums);
    // The song's length, from the same owner analysis saves through (D255).
    // A song with none, or whose files cannot be read for it, fails here as
    // "Preview failed: ..." (app::preview_song_length_ms).
    const double length = app::preview_song_length_ms(entry.timing, entry.notespath, ps.song);
    return PreviewNotes{std::move(ps), length};
}

// A Stage Tour song's tracks on their way to the stem opener: a rebuilt track
// carries its Ogg file as owned bytes, and one that could not be rebuilt
// carries no bytes and its reason, so audio::open_labelled_stems records it as
// skipped, as it does a Clone Hero stem that will not map.
std::vector<audio::MappedStem> mapped_tracks(std::vector<app::StageTourTrack> tracks) {
    std::vector<audio::MappedStem> out;
    out.reserve(tracks.size());
    for (app::StageTourTrack& t : tracks) {
        audio::MappedStem m;
        m.label = std::move(t.label);
        if (t.error.empty()) {
            m.bytes.emplace();
            m.bytes->owned = std::move(t.ogg);
        } else {
            m.error = std::move(t.error);
        }
        out.push_back(std::move(m));
    }
    return out;
}

}  // namespace

PreviewNotes read_preview_notes(const store::ChartLibraryEntry& entry,
                                const app::SharedBytes& container,
                                const ChartReading& reading, FillDeadlineRule fills,
                                const core::Rules& rules) {
    return finish_notes(entry, app::resolve_preview_song(entry.notespath, container, reading, rules, fills),
                        reading);
}

PreviewNotes read_stagetour_preview_notes(const store::ChartLibraryEntry& entry,
                                          const std::vector<uint8_t>& song_file,
                                          const ChartReading& reading, FillDeadlineRule fills,
                                          const core::Rules& rules) {
    return finish_notes(entry, app::resolve_stagetour_preview_song(song_file, reading, rules, fills), reading);
}

double ByteRateClock::update(double now_s, uint64_t bytes_done, uint64_t bytes_total) {
    return clock_
        .update(now_s, static_cast<double>(bytes_done), static_cast<double>(bytes_total))
        .value_or(-1.0);
}

PreviewLoadJob::PreviewLoadJob(store::ChartLibraryEntry entry, const ChartReading& reading,
                               FillDeadlineRule fills, std::optional<Path> path, int sp_cap,
                               core::Rules rules, std::optional<Path> ghost,
                               StageTourFinder stage_tour)
    : in_{std::move(entry), reading,          fills,           std::move(path),
          sp_cap,           std::move(rules), std::move(ghost), std::move(stage_tour)} {}

void PreviewLoadJob::start() {
    started_ = std::chrono::steady_clock::now();
    report();
    spawn([this] { run(); });
}

audio::OpenedStems PreviewLoadJob::open_audio(app::SharedBytes container, const std::atomic<bool>& stop) {
    auto keep_going = [this, &stop] { return !is_cancelled() && !stop.load(); };
    // Find the stems. A container's audio entries are copied out of the
    // container bytes here, checking for a cancel between entries.
    std::vector<app::PreviewAudioStem> stems =
        app::resolve_preview_stems(in_.entry.notespath, container, keep_going);
    container.reset();  // this branch's hold on the container
    if (!keep_going()) throw JobCancelled{};
    // Map every loose stem first, so the bar's byte total is the size of the
    // bytes the readers will walk (MappedFile::size), read once; a container
    // stem's size is its extracted bytes.
    return open_stems(audio::map_labelled_stems(std::move(stems)), keep_going);
}

audio::OpenedStems PreviewLoadJob::open_stems(std::vector<audio::MappedStem> stems,
                                              const app::KeepGoing& keep_going) {
    bytes_total_.store(audio::stems_total_bytes(stems));
    report();

    // The song's own opener, with the bar's byte counter as its progress.
    audio::OpenedStems opened;
    try {
        opened = audio::open_labelled_stems(std::move(stems), [this, &keep_going](uint64_t done, uint64_t) {
            bytes_done_.store(done);
            report();
            return keep_going();
        });
    } catch (const audio::OpenCancelled&) {
        throw JobCancelled{};
    }
    audio_done_.store(true);
    report();
    return opened;
}

void PreviewLoadJob::run() {
    run_guarded([this] {
        // The note stream and the stems are never stored, so re-read both.
        // Closing the details window joins this thread on the UI thread, so
        // both branches look at the cancel flag often: the audio branch every
        // 4 MB, this one between steps (the parse itself takes about 0.1 s on
        // the largest chart).
        if (in_.stage_tour)
            run_stage_tour();
        else
            run_chart_file();
        return true;
    });
}

void PreviewLoadJob::run_stage_tour() {
    throw_if_cancelled();
    const StageTourPlace place = in_.stage_tour();
    // The install the process holds open (app::open_stage_tour_songs): the
    // song file is read under its lock, and the audio on a decryptor opened
    // for that one read (StageTourSongs::song_audio).
    const std::shared_ptr<app::StageTourSongs> install =
        app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id);
    throw_if_cancelled();
    PreviewNotes notes = read_stagetour_preview_notes(in_.entry, install->song_file(in_.entry.md5.text()), in_.reading,
                                                      in_.fills, in_.rules);
    reading_done_.store(true);
    report();
    throw_if_cancelled();
    // A sound bank that cannot be read leaves no tracks and its reason; the
    // chart still previews, and the Preview names the failure.
    app::StageTourPreviewAudio sound = app::resolve_stagetour_preview_stems(*install, in_.entry.md5.text());
    const app::KeepGoing keep_going = [this] { return !is_cancelled(); };
    if (!keep_going()) throw JobCancelled{};
    audio::OpenedStems opened = open_stems(mapped_tracks(std::move(sound.tracks)), keep_going);
    // A Stage Tour song has no chart file of its own to have changed, so no
    // chart-changed check runs for it.
    land(std::move(notes), std::move(opened), false, std::move(sound.error));
}

void PreviewLoadJob::run_chart_file() {
    throw_if_cancelled();
    // A .sng or .srb is read from disk once; both branches share the bytes.
    app::SharedBytes container = app::read_preview_container(read_file_bytes, in_.entry.notespath);
    throw_if_cancelled();

    // Has the chart changed since it was analyzed (finding 126)? First the
    // rescan's own shortcut: when app::chart_changed_since says no change, the
    // files still have the scan's md5, so nothing is read.
    // Otherwise the file is hashed with the scan's own rule, so the two
    // can never disagree, on a thread of its own beside both branches: a
    // .sng's hash covers all its audio, so in front of the stem open it
    // would add to the load. A hash that is not the record's means the
    // chart changed. An empty hash (an unreadable file) is not a change:
    // the parse error speaks for that. The future waits for the hash if
    // this job throws.
    std::future<bool> changed_check = std::async(std::launch::async, [this] {
        const std::optional<app::ChartNow> now = app::chart_changed_since(in_.entry.notespath, in_.entry.sig);
        return now && now->differs_from(in_.entry.md5);
    });

    // Branch (b) on its own thread. If this branch throws, `stop` tells it
    // to give up and the guard waits for it, so it never outlives the job.
    std::atomic<bool> stop{false};
    std::future<audio::OpenedStems> audio_branch =
        std::async(std::launch::async, [this, container, &stop] { return open_audio(container, stop); });
    struct JoinGuard {
        std::atomic<bool>& stop;
        std::future<audio::OpenedStems>& f;
        ~JoinGuard() {
            stop.store(true);
            if (f.valid()) f.wait();
        }
    } guard{stop, audio_branch};

    // Branch (a) here: the notes.
    PreviewNotes notes = read_preview_notes(in_.entry, container, in_.reading, in_.fills, in_.rules);
    container.reset();
    reading_done_.store(true);
    report();
    throw_if_cancelled();

    // Both branches done. get() rethrows the audio branch's cancel.
    audio::OpenedStems opened = audio_branch.get();
    const bool chart_changed = changed_check.get();
    // A Clone Hero chart has no sound bank: a missing stem is a skipped one.
    land(std::move(notes), std::move(opened), chart_changed, std::string());
}

void PreviewLoadJob::land(PreviewNotes notes, audio::OpenedStems opened, bool chart_changed,
                          std::string song_audio_error) {
    throw_if_cancelled();
    app::PreviewSong& ps = notes.ps;
    // A song whose load found no audio at all (no track opened and none
    // skipped) plays silent; the Preview says so on the line it keeps for
    // the whole song's sound, with the reason. A skipped track already has
    // its own line, so this is only the case nothing names.
    if (song_audio_error.empty() && opened.readers.empty() && opened.skipped.empty())
        song_audio_error = app::kNoChartAudio;
    // The skipped stems leave with the result; the readers go to the mix.
    std::vector<audio::SkippedStem> skipped = std::move(opened.skipped);
    // The song's own mix step: what plays, with each stem's stopped-early flag.
    audio::SongMix song_mix =
        audio::mix_labelled_stems(std::move(opened), ps.audio_offset_ms, ps.song.timing().speed_ratio());

    // A changed chart is drawn with no path and no ghost path, as an
    // unanalyzed one is (drawn_path).
    SceneAndHighway built = build_scene_and_highway(
        ps.song, drawn_path(in_.path, chart_changed), in_.sp_cap, in_.rules, notes.song_length_ms,
        in_.reading.prodrums, drawn_path(in_.ghost, chart_changed), in_.fills, ps.flam_chords, [this] {
            scene_done_.store(true);
            report();
            throw_if_cancelled();
        });
    highway_done_.store(true);

    result_ = Result{std::move(built.scene),   std::move(song_mix.mix),       song_mix.audio_offset_ms,
                     notes.song_length_ms,     std::move(ps.song),            std::move(built.track_state),
                     built.track_opts,         chart_changed,                 std::move(ps.flam_chords)};
    result_->skipped_stems = std::move(skipped);
    result_->stopped_stems = std::move(song_mix.stopped);
    result_->stem_labels = std::move(song_mix.labels);
    result_->song_audio_error = std::move(song_audio_error);
}

PreviewLoadJob::Result PreviewLoadJob::take_result() { return std::move(*result_); }

PreviewLoadJob::Progress PreviewLoadJob::progress_now() const {
    Progress p;
    if (!reading_done_.load())
        p.step = Step::Reading;
    else if (!audio_done_.load())
        p.step = Step::Opening;
    else if (!scene_done_.load())
        p.step = Step::Building;
    else
        p.step = Step::Highway;
    p.bytes_total = bytes_total_.load();
    p.bytes_done = std::min(bytes_done_.load(), p.bytes_total);
    p.elapsed_s =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count();
    return p;
}

void PreviewLoadJob::report() {
    std::lock_guard<std::mutex> lock(reported_mutex_);
    Progress p = progress_now();
    if (reported_.empty() || reported_.back().label() != p.label()) reported_.push_back(p);
}

std::vector<PreviewLoadJob::Progress> PreviewLoadJob::reported() const {
    std::lock_guard<std::mutex> lock(reported_mutex_);
    return reported_;
}

PreviewLoadJob::Progress PreviewLoadJob::progress() const {
    Progress p = progress_now();
    if (p.step == Step::Opening) {
        std::lock_guard<std::mutex> lock(clock_mutex_);
        p.time_left_s = clock_.update(p.elapsed_s, p.bytes_done, p.bytes_total);
    }
    return p;
}

float PreviewLoadJob::Progress::fraction() const {
    switch (step) {
        case Step::Reading: return 0.0f;
        case Step::Opening:
            // The audio slice's fill is the shared progress bar rule: a zero
            // total (no stems, empty files) reads empty, "nothing reported
            // yet", so the bar stays at the slice's start.
            return kReadShare + kOpenShare * app::progress_fraction(static_cast<double>(bytes_done),
                                                                    static_cast<double>(bytes_total));
        case Step::Building: return kReadShare + kOpenShare;
        case Step::Highway: return kReadShare + kOpenShare + kSceneShare;
    }
    return 0.0f;
}

std::string PreviewLoadJob::Progress::label() const {
    switch (step) {
        case Step::Reading: return std::string("Reading ") + app::game_rules(app::game_mode()).song_word;
        case Step::Opening: {
            // Under half a megabyte in all would read "0 of 0 MB"; just the name.
            const long long total = whole_mb(bytes_total);
            if (total <= 0) return "Opening audio";
            const long long done = std::min(whole_mb(std::min(bytes_done, bytes_total)), total);
            return "Opening audio: " + std::to_string(done) + " of " + std::to_string(total) +
                   " MB";
        }
        case Step::Building: return "Building scene";
        case Step::Highway: return "Building highway";
    }
    return "";
}

// Only the Preview's own step check lives here: opening audio is the one step
// with a byte rate. The gate check and the words are app::time_left_line's.
std::string PreviewLoadJob::Progress::time_left_text() const {
    if (step != Step::Opening) return "";
    return app::time_left_line(elapsed_s, time_left_s);
}

PreviewNotesJob::PreviewNotesJob(store::ChartLibraryEntry entry, const ChartReading& reading,
                                 FillDeadlineRule fills, std::optional<Path> path, int sp_cap,
                                 core::Rules rules, std::optional<Path> ghost,
                                 StageTourFinder stage_tour)
    : in_{std::move(entry), reading,          fills,           std::move(path),
          sp_cap,           std::move(rules), std::move(ghost), std::move(stage_tour)} {}

void PreviewNotesJob::start() { spawn([this] { run(); }); }

PreviewNotes PreviewNotesJob::read_notes() {
    if (in_.stage_tour) {
        // PreviewLoadJob's Stage Tour read, on the install the process holds
        // open (app::open_stage_tour_songs).
        const StageTourPlace place = in_.stage_tour();
        const std::shared_ptr<app::StageTourSongs> install =
            app::open_stage_tour_songs(place.folder, place.decrypt, place.build_id);
        throw_if_cancelled();
        return read_stagetour_preview_notes(in_.entry, install->song_file(in_.entry.md5.text()), in_.reading, in_.fills,
                                            in_.rules);
    }
    // A .sng or .srb is read whole: its notes live inside it. Its audio is
    // not needed here, and the bytes go when this returns.
    const app::SharedBytes container = app::read_preview_container(read_file_bytes, in_.entry.notespath);
    throw_if_cancelled();
    return read_preview_notes(in_.entry, container, in_.reading, in_.fills, in_.rules);
}

void PreviewNotesJob::run() {
    run_guarded([this] {
        throw_if_cancelled();  // a newer mode change already replaced this one
        PreviewNotes notes = read_notes();
        throw_if_cancelled();
        SceneAndHighway built = build_scene_and_highway(
            notes.ps.song, in_.path ? &*in_.path : nullptr, in_.sp_cap, in_.rules,
            notes.song_length_ms, in_.reading.prodrums, in_.ghost ? &*in_.ghost : nullptr,
            in_.fills, notes.ps.flam_chords, [this] { throw_if_cancelled(); });
        result_ = Result{std::move(built.scene),       notes.song_length_ms, std::move(notes.ps.song),
                         std::move(built.track_state), built.track_opts,     std::move(notes.ps.flam_chords)};
        return true;
    });
}

PreviewNotesJob::Result PreviewNotesJob::take_result() { return std::move(*result_); }

std::shared_ptr<const PreviewSceneBase> build_scene_base(
    const Song& song, render::TrackStateOptions track_opts,
    std::optional<double> song_length_ms, const std::vector<size_t>& flam_chords,
    const std::function<void()>& check_cancel) {
    auto built = std::make_shared<PreviewSceneBase>();
    built->scene = app::build_preview_base(song, song_length_ms, flam_chords);
    check_cancel();
    built->track_state = render::build_track_state(built->scene, track_opts);
    built->track_opts = track_opts;
    check_cancel();
    return built;
}

PreviewBaseJob::PreviewBaseJob(std::shared_ptr<const Song> song,
                               render::TrackStateOptions track_opts,
                               std::optional<double> song_length_ms,
                               std::vector<size_t> flam_chords)
    : song_(std::move(song)),
      track_opts_(track_opts),
      song_length_ms_(song_length_ms),
      flam_chords_(std::move(flam_chords)) {}

void PreviewBaseJob::start() { spawn([this] { run(); }); }

void PreviewBaseJob::run() {
    run_guarded([this] {
        throw_if_cancelled();
        base_ = build_scene_base(*song_, track_opts_, song_length_ms_, flam_chords_,
                                 [this] { throw_if_cancelled(); });
        return true;
    });
}

PreviewSceneJob::PreviewSceneJob(std::shared_ptr<const Song> song,
                                 std::shared_ptr<const PreviewSceneBase> base,
                                 std::optional<Path> path, int sp_cap, core::Rules rules,
                                 std::string key, render::TrackStateOptions track_opts,
                                 std::optional<double> song_length_ms,
                                 std::optional<Path> ghost, FillDeadlineRule fills,
                                 std::vector<size_t> flam_chords)
    : song_(std::move(song)),
      base_(std::move(base)),
      path_(std::move(path)),
      sp_cap_(sp_cap),
      rules_(std::move(rules)),
      key_(std::move(key)),
      track_opts_(track_opts),
      song_length_ms_(song_length_ms),
      ghost_(std::move(ghost)),
      fill_rule_(fills),
      flam_chords_(std::move(flam_chords)) {}

void PreviewSceneJob::start() { spawn([this] { run(); }); }

void PreviewSceneJob::run() {
    run_guarded([this] {
        throw_if_cancelled();  // a newer selection already replaced this one
        // The path-free half, once per chart: reuse the controller's, or
        // build it here when there is none yet (or it was drawn with other
        // timeline options).
        std::shared_ptr<const PreviewSceneBase> base = base_;
        if (!base || base->track_opts != track_opts_)
            base = build_scene_base(*song_, track_opts_, song_length_ms_, flam_chords_,
                                    [this] { throw_if_cancelled(); });
        // Only the overlay is built per path: the scene's, then the
        // timeline's on a copy of the base timeline, so the swap on the UI
        // thread is only a move.
        app::PreviewScene scene =
            app::apply_preview_overlay(base->scene, *song_, path_ ? &*path_ : nullptr, sp_cap_,
                                       rules_, ghost_ ? &*ghost_ : nullptr, fill_rule_);
        throw_if_cancelled();
        render::TrackState track_state = base->track_state;
        render::rebuild_overlay_fields(track_state, scene);
        output_ = Output{std::move(scene), std::move(track_state), track_opts_, std::move(base)};
        return true;
    });
}

PreviewSceneJob::Output PreviewSceneJob::take_output() { return std::move(*output_); }

}  // namespace hydra::ui
