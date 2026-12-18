// PreviewController — owns the live 3D Preview for one open chart.
//
// The details modal's Preview tab drives this. It ties together an async
// PreviewLoadJob (re-parse + decode + build scene), the offscreen
// PreviewRenderer (the Onyx port, docs/adr/0008), a PreviewTransport over the
// mixed audio, and a PreviewAudioDevice that plays it. The Transport owns the
// play/pause/seek rules and the master display clock, as in Onyx: the highway
// is drawn at transport_.tick() each frame, and on play the audio is seeked to
// that time and then follows. A chart with no audio still plays and scrubs.
//
// One controller lives on AppState, created on first use with the GUI's shared
// D3D11 device. It is opened for the selected chart, torn down when the modal
// or selection changes, and only renders + decodes while the Preview tab shows
// — so a library browse never spins up a GPU scene or an audio device.

#ifndef HYDRA_UI_PREVIEW_CONTROLLER_H
#define HYDRA_UI_PREVIEW_CONTROLLER_H

#include <memory>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/config.h"  // GameMode
#include "app/preview_view.h"
#include "audio/song_audio.h"   // SkippedStem
#include "audio/stream_mix.h"   // StemsStopped
#include "core/model.h"  // Path
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "render/preview_renderer.h"
#include "store/record_store.h"  // ChartLibraryEntry
#include "ui/preview_load_job.h"  // StageTourFinder
#include "ui/preview_transport.h"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;

namespace hydra::audio {
class PreviewAudioDevice;
}  // namespace hydra::audio

namespace hydra::ui {

class PreviewLoadJob;
class PreviewNotesJob;
class PreviewSceneJob;
class PreviewBaseJob;
struct PreviewSceneBase;

// What the Preview calls the same song: one chart (its md5) of one game
// under one ChartReading and one fill rule. A Stage Tour song's md5 is its
// song id; the game keeps it apart from a Clone Hero chart's file hash.
// Another reading, or another fill rule (the
// kLegacyFillsName setting, which picks the game version's fill generator), is
// another song and loads its own notes (D48, Q22; D104 item 1). On a chart
// whose first load finished, only the notes reload: the audio and the
// playhead stay, and a new song speed only plays the same audio at the new
// speed from the same place (see PreviewController::open).
struct PreviewSongKey {
    // Every part is named: a key built without its fill rule or its game
    // does not compile.
    PreviewSongKey() = default;
    PreviewSongKey(store::ChartHash md5_in, const ChartReading& reading_in, FillDeadlineRule fills_in,
                   app::GameMode game_in)
        : md5(std::move(md5_in)), reading(reading_in), fills(fills_in), game(game_in) {}

    store::ChartHash md5;
    ChartReading reading;
    FillDeadlineRule fills = FillDeadlineRule::Ch11;  // only an empty key's
    app::GameMode game = app::GameMode::CloneHero;    // only an empty key's

    // The same chart of the same game, in any mode.
    bool same_chart(const PreviewSongKey& o) const { return md5 == o.md5 && game == o.game; }
    bool operator==(const PreviewSongKey& o) const {
        return same_chart(o) && reading == o.reading && fills == o.fills;
    }
    bool operator!=(const PreviewSongKey& o) const { return !(*this == o); }
};

class PreviewController {
public:
    PreviewController(ID3D11Device* device, ID3D11DeviceContext* context);
    ~PreviewController();

    PreviewController(const PreviewController&) = delete;
    PreviewController& operator=(const PreviewController&) = delete;

    // (Re)start the preview for `entry`. Called every frame the Preview tab is
    // shown. `path` (may be null) supplies the path overlay; it is copied, so
    // the caller's Path need not outlive the call. `path_key` is
    // app::path_overlay_key(path), which the caller builds once per selection
    // (it is too heavy to build per frame). Already open for the same song
    // (PreviewSongKey), path key and SP cap: a no-op. Same song, different
    // path or cap: the new overlay is built on a background job off the
    // retained song and swapped in by a later poll() — no re-parse, no audio
    // re-decode, playback position untouched; the old overlay stays up until
    // then. Same chart in another mode or at another song speed, once its
    // first load has finished: only the notes reload, on a PreviewNotesJob.
    // The audio keeps playing (or stays paused), the playhead stays put, and
    // the old highway stays up until poll() swaps the new notes in. At a new
    // speed the audio then plays at that speed from the same place in the
    // song, playing on if it was playing (PreviewTransport::set_timing). If
    // the new mode has no notes, the Preview pauses where it is and shows the
    // error. Another chart, or the same chart while its first load runs or
    // after it failed: a fresh load from the start. `fills` is the fill rule
    // the notes are read under
    // (search/graph.h's fill_rule_for turns the setting into it).
    // The open game (app::game_mode) says what `entry` is. Under Stage Tour
    // its md5 is the song id, read from the install set_stage_tour_finder
    // names; it has no chart file, so the "chart changed" check is skipped.
    // `result_pending` is the Preview tab's AppState::view_holds_space: the
    // open song is analyzing again after its result was shown. While it is
    // set and this chart (PreviewSongKey::same_chart) is open, open() keeps
    // everything as it is: the picture, the request behind it and every
    // running job, which poll() still lands. The first open() after the
    // result lands carries the new reading and the new path together, so
    // they go up in one swap. With no picture of this chart, open() loads
    // as it would without it.
    void open(const store::ChartLibraryEntry& entry, const ChartReading& reading,
              FillDeadlineRule fills, const Path* path, const std::string& path_key, int sp_cap,
              const core::Rules& rules = core::default_rules(), bool result_pending = false);
    // Stop audio, drop the scene/transport, and join the load thread. Keeps the
    // renderer for reuse but frees its size-dependent targets (D95 call 4);
    // the next render() makes them again. Safe to call when nothing is open.
    // ImGui holds only a raw pointer to the texture render() returned until
    // the frame is drawn, so close() must not run between the Preview's
    // ImGui::Image and the end of that frame.
    void close();

    // Draw `ghost` (may be null for none) faintly beside the path open() got:
    // its fills become the scene's ghost_fills (app::apply_preview_overlay).
    // It is copied. A changed ghost rebuilds only the overlay, on the same
    // background job a path change uses, and the old overlay stays up until
    // poll() swaps the new one in. Does nothing while no chart is open;
    // close() drops it, and with none set the Preview is what it was before
    // ghosts existed.
    void set_ghost_path(const Path* ghost);

    bool active() const { return active_; }
    // The drawn overlay's identity: the path and the ghost path it was built
    // from (app::path_overlay_key) plus the SP cap its meter was scaled to, in
    // the one string open() compares. Empty until something has loaded. Treat
    // the exact spelling as opaque: a test may compare two of these whole,
    // but "is this my path" is shows_path's to answer.
    const std::string& overlay_path_key() const { return scene_path_key_; }
    // The drawn overlay was built from `path_key` (app::path_overlay_key),
    // whatever ghost path it carries and whatever SP cap its meter was scaled
    // to. False until something has loaded.
    bool shows_path(const std::string& path_key) const;
    // The scene drawn now: the last one a load or overlay build landed, or
    // the empty scene after close(). Tests read it.
    const hydra::app::PreviewScene& scene() const { return scene_; }

    // Advance the async load; once finished, build the transport and open the
    // audio device (open_audio_device). On every call it also keeps the sound
    // on (keep_sound_on).
    // Call once per frame while the Preview tab is shown.
    void poll();
    // Asks the held device whether it is still running, and drops it when it
    // is not. While the device has failed (device_failed_), every call tries a
    // new one through open_audio_device, until one opens. Lands no job. poll()
    // calls it, and while a mode switch waits the Preview tab calls it alone,
    // so a playing Preview keeps its sound while nothing new lands
    // (render_preview_panel).
    void keep_sound_on();

    // Bars of SP banked at the transport's current time, and the meter's
    // ceiling — what the panel's gauge draws.
    double sp_meter_bars() const;
    int sp_meter_cap() const;
    // The scene has a gauge to draw, empty on a chart with no Star Power
    // (app::PreviewScene::has_sp_gauge, which the drain box asks too).
    bool has_sp_gauge() const;

    // The first load is still running: what the panel's progress bar means.
    // A notes reload is not a load here: the old highway stays on screen.
    bool loading() const { return job_ != nullptr; }
    // How many full loads (PreviewLoadJob) open() has started since this
    // controller was made. Tests read it to tell a full load from a notes
    // reload.
    int full_load_count() const { return full_load_count_; }
    // How many times show_scene has put a scene on screen since this
    // controller was made. Tests read it to count the swaps a change makes.
    int scene_swap_count() const { return scene_swap_count_; }
    // Any Preview job is still running or waiting for poll() to take it in:
    // the first load, a notes reload, the base build (or one poll() is about
    // to start), the overlay build, or a replaced notes, base or overlay
    // build still finishing. False means every Preview thread is done
    // (finding 109).
    bool busy() const;
    // Any Preview job's thread is still working. Unlike busy(), a finished job
    // that waits for poll() does not count: poll() runs only while the
    // Preview is drawn, so with its tab hidden busy() can stay true for good.
    bool threads_running() const;
    // Only meaningful while loading(); the load's current step and how far
    // through the audio it is.
    struct LoadProgress {
        float fraction = 0.0f;  // 0..1 estimate
        std::string label;      // "Opening audio: 312 of 625 MB"
        std::string detail;     // time left ("about 0:40 left"), or ""
    };
    LoadProgress load_progress() const;
    // Every label the last full load to finish reported, oldest first, as
    // load_progress words them. Empty until one finishes, and after close().
    // Tests read it to check a load they need not catch running.
    const std::vector<LoadProgress>& finished_load_progress() const {
        return finished_load_progress_;
    }
    // From now until close(), load_progress gives what it gives now, though
    // the load runs on: a mode switch's click calls it, so a loading
    // Preview's bar stays as it was drawn until the swap closes it
    // (AppState::begin_mode_switch). Does nothing when no load runs.
    void hold_load_progress();
    // Why the Preview failed: the sentence app::plain_error gives for the
    // failure's kind (the panel prints it after "Preview failed: "), with the
    // details line beside it (app::plain_error_detail, empty when the
    // sentence already quotes it).
    bool has_error() const { return !error_.empty(); }
    const std::string& error() const { return error_; }
    const std::string& error_detail() const { return error_detail_; }

    // Set when the audio output device failed (the catch in open_audio_device
    // decides that, for a first load and for a reopen alike), or when a new
    // song speed's audio could not be built (take_notes_job). Not an error:
    // the chart still loads, draws and plays on the
    // clock, just muted. The panel shows one warning line and keeps drawing;
    // the device's own words (app::plain_error_line) are its hover text.
    // A device failure's warning goes when poll()'s retry opens a device.
    bool has_audio_warning() const { return !audio_warning_.empty(); }
    const std::string& audio_warning() const { return audio_warning_; }

    // The song's own sound failures, which the panel names under the
    // highway. None of them is an error: the chart still loads, draws and
    // plays, with the rest of its sound. They belong to the song, so a new
    // load and close() clear them; a notes reload keeps the same audio and
    // keeps them. A device failure is audio_warning's, not these.
    //
    // The stems the song plays without, each with its label and its reason
    // (audio::SkippedStem, from the load's audio::open_labelled_stems).
    const std::vector<hydra::audio::SkippedStem>& skipped_stems() const { return skipped_stems_; }
    // The labels of the stems that have stopped early so far while the song
    // played (audio::stopped_stem_labels over the mix's own record), read
    // fresh on each call, since the audio thread sets them as it plays.
    std::vector<std::string> stopped_stem_labels() const;
    // Why a Stage Tour song's sound bank gave no tracks at all, as its one
    // plain line (app::StageTourPreviewAudio::error). Empty otherwise.
    const std::string& song_audio_error() const { return song_audio_error_; }

    // Whether an output device is held. open_audio_device is the one place a
    // device is opened. False after a device failure, until a retry opens one.
    bool has_audio_device() const { return audio_device_ != nullptr; }

    // The chart file is not the one its record was analyzed from: its hash
    // (app::hash_chart_file, the scan's rule) differs from the entry's md5.
    // The Preview then draws no path, overlay or score, as for an unanalyzed
    // chart, and the panel shows one warning line (D51 call 18). Cleared by
    // close().
    bool chart_changed() const { return chart_changed_; }

    // What opens the output device. Empty (the default) opens the real one; a
    // test installs a factory that throws, standing in for a PC with no audio
    // device.
    using AudioSource = std::function<int64_t(float* out, int64_t frames)>;
    using AudioDeviceFactory = std::function<std::unique_ptr<hydra::audio::PreviewAudioDevice>(
        int channels, int sample_rate, AudioSource source)>;
    void set_audio_device_factory(AudioDeviceFactory factory) {
        device_factory_ = std::move(factory);
    }

    // Where a Stage Tour song is read from: the install the app already found
    // (a test names the one it wrote). With none set, a Stage Tour song's
    // load fails with a plain Preview error. Read by the next load or notes
    // reload.
    void set_stage_tour_finder(StageTourFinder finder) { stage_tour_finder_ = std::move(finder); }

    // Draw the highway at the current playhead into a width x height offscreen
    // target; returns its shader-resource view for ImGui::Image (null until the
    // first successful render). Resizes the target when the region changes.
    ID3D11ShaderResourceView* render(int width, int height);

    // The fill under `point` on the width x height image render() drew, as
    // its index into scene().fills (PreviewRenderer::fill_at_image at the
    // transport's position). None before the first render, while the scene
    // drawn is not scene() yet, or where no fill is lit.
    std::optional<size_t> fill_at_image(render::ImagePoint point, int width, int height) const;

    // Transport controls, driven by the display clock; audio (when any)
    // follows. Safe before the chart has loaded (nothing to move yet).
    void play();
    void pause();
    void toggle();
    bool playing() const;
    double position_ms() const;
    // The playhead's place in the audio file and where chart time 0 sits in
    // the loaded audio (PreviewTransport::file_ms, audio_offset_ms). Tests
    // read them to check a reload at another speed kept the place.
    audio::AudioFileMs file_position_ms() const { return transport_.file_ms(); }
    audio::AudioOffsetMs audio_offset_ms() const { return transport_.audio_offset_ms(); }
    // Where the Preview ends: the song's length (PreviewTransport::length_ms;
    // D255, the user's answer 5), or 0 when the song has none and the clock
    // runs free. Play, the clock, jumps, the time box, the scrubber and its
    // gold marks all end here.
    double playback_end_ms() const;
    void seek_ms(double ms);
    // Move the playhead by `delta_ms` (the kJumpSeconds buttons, Left/Right).
    // Playing stays playing; the transport stops it at 0 and at
    // playback_end_ms().
    void jump_ms(double delta_ms);
    // Pause, then move the playhead `delta_ms` from the moment the time box
    // shows (the kStepMs buttons, comma and period; app::step_shown_ms).
    // A step of 0 snaps onto the displayed moment.
    void step_ms(double delta_ms);
    bool has_audio() const;

    // The scrubber is being held (mouse down on it). As in Onyx, playback
    // pauses for the hold and resumes on release if it was playing; the
    // highway still follows the seeks. Call every frame with the slider's
    // active state. Without this the clock kept running under the held
    // slider and the audio was re-seeked to the held time every frame —
    // heard as a buzz. Each control that can hold the song reports for itself
    // (ScrubHold), so one letting go never ends the other's hold: the song is
    // held while any of them holds it.
    enum class ScrubHold { Slider, Timeline };
    void set_scrubbing(bool held, ScrubHold by = ScrubHold::Slider);

    // Playback volume in percent, clamped to the preview_volume setting's
    // range (app::Settings::clamp); applied to the audio as it is served, and
    // remembered for the next chart opened. Starts at the setting's default.
    void set_volume(int percent);
    int volume_percent() const { return volume_pct_; }

    // The time box the panel draws over the highway (Onyx's top-left text).
    hydra::app::PreviewTimeBox time_box() const;

    // The break countdown the panel draws over the highway
    // (app::build_countdown).
    hydra::app::PreviewCountdown countdown() const;

    // The score box the panel draws under the time box.
    hydra::app::PreviewScoreBox score_box() const;

    // The SP drain box the panel draws beside the gauge.
    hydra::app::PreviewDrainBox drain_box() const;

    // The drawn path's activations on the scrubber, as fractions of
    // playback_end_ms() (app::build_scrub_marks). Empty until a path's scene is in.
    // Built once per scene and length, then cached (see SceneCache below);
    // the reference holds until the next call.
    const std::vector<double>& scrub_marks() const;

    // The next-activation box the panel draws under the drain box
    // (app::build_next_act_box).
    hydra::app::PreviewNextActBox next_act_box() const;

    // Every box that one shows over the drawn path, one per activation: what
    // it reads with the playhead on each activation in turn. The panel fits
    // the text scale to all of them at once, so it holds still during play.
    // Built once per scene, then cached, like scrub_marks().
    const std::vector<hydra::app::PreviewNextActBox>& next_act_boxes() const;

    // The solo box the panel draws right of the highway (app::build_solo_box).
    hydra::app::PreviewSoloBox solo_box() const;

    // The scene's solo boxes at their widest (app::build_solo_box_samples),
    // which the panel reserves room for. Built once per scene, then cached,
    // like next_act_boxes().
    const std::vector<hydra::app::PreviewSoloBox>& solo_boxes() const;

    // The number under the SP gauge, "2.5/4" (app::sp_meter_readout).
    std::string sp_meter_readout() const;

    // Can the activation jumps move the playhead? True when the drawn path
    // has activations and no load is running, the same gate jump_activation
    // and seek_activation apply. The "< Act" and "Act >" buttons grey on it
    // (D114 item 22).
    bool has_activations() const;

    // Move the playhead to the previous (-1) or next (+1) activation of the
    // drawn path (app::activation_jump_ms). Playing stays playing, as with
    // jump_ms. False when there is none that way or nothing is loaded.
    bool jump_activation(int direction);

    // Move the playhead to activation `index` (0-based) of the drawn path,
    // for "Show in Preview". False when nothing is loaded or the drawn path
    // has no such activation.
    bool seek_activation(size_t index);

    // The text overlays' scale the panel last drew at (1 = full size). The
    // panel sets it each frame; only the GUI test reads it back.
    void set_overlay_scale(float scale) { overlay_scale_ = scale; }
    float overlay_scale() const { return overlay_scale_; }

    // The Preview's look, as read from 3d-config.json by the renderer. There
    // is no second source: only the first render() builds the renderer, and
    // asking before that throws std::logic_error.
    const render::PreviewConfig& preview_config() const;

private:
    // What the panel reads every frame but only changes with the scene:
    // the scrub marks (which also move with the song length), the
    // next-activation boxes and the solo boxes. Every change to scene_ sets scene_dirty_, and
    // render() is the one place that clears it, counting a new scene
    // generation as it does. So a cache is good only if it was built while
    // the flag was clear and in the current generation. One built while the
    // flag is set is never trusted, which keeps it right even before the
    // first render() (or in a test that never renders): it is rebuilt on
    // every call until render() takes the scene in.
    struct SceneCache {
        bool trusted = false;
        uint64_t generation = 0;
        double length_ms = 0.0;  // scrub marks only
    };
    bool cache_fresh(const SceneCache& c) const {
        return c.trusted && !scene_dirty_ && c.generation == scene_generation_;
    }
    void stamp(SceneCache& c) const {
        c.trusted = !scene_dirty_;
        c.generation = scene_generation_;
    }
    uint64_t scene_generation_ = 0;  // bumped by render() as it takes in a new scene_
    mutable SceneCache scrub_marks_cache_;
    mutable std::vector<double> scrub_marks_;
    mutable SceneCache next_act_boxes_cache_;
    mutable std::vector<hydra::app::PreviewNextActBox> next_act_boxes_;
    mutable SceneCache solo_boxes_cache_;
    mutable std::vector<hydra::app::PreviewSoloBox> solo_boxes_;

    float overlay_scale_ = 1.0f;
    ID3D11Device* device_;
    ID3D11DeviceContext* context_;

    std::unique_ptr<render::PreviewRenderer> renderer_;  // created on first render
    int rt_w_ = 0;
    int rt_h_ = 0;
    bool have_frame_ = false;

    std::unique_ptr<PreviewLoadJob> job_;
    int full_load_count_ = 0;  // see full_load_count()
    int scene_swap_count_ = 0;  // see scene_swap_count()
    hydra::app::PreviewScene scene_;
    bool scene_dirty_ = true;  // scene_ changed since the renderer last saw it
    bool pro_ = true;          // the pro-drums setting the drawn notes were read with
    // The highway options drawn with: track_options(pro_).
    render::TrackStateOptions track_opts() const;
    // The highway timeline a job built from scene_ on its worker, waiting for
    // render() to move it into the renderer, plus the options it was built
    // with. Set by show_scene together with scene_; empty when there is none
    // (then render() builds the timeline itself, as for the empty scene after
    // close()). Dropped after the upload.
    std::optional<render::TrackState> pending_track_;
    render::TrackStateOptions pending_track_opts_;
    // The one place scene_ changes: the scene, the timeline a job built from
    // it (or none), that timeline's options and the overlay key the scene was
    // built for are swapped in together, and render() is told. Each landing
    // job and each drop of the scene calls it.
    void show_scene(hydra::app::PreviewScene scene, std::optional<render::TrackState> track,
                    render::TrackStateOptions track_opts, std::string path_key);
    int sp_cap_ = kCloneHeroSpCap;  // the SP meter's ceiling the scene was built with
    // The rules the running score is priced under: the user's
    // hydra_rules.ini, as the panel passes it to every open().
    core::Rules rules_ = core::default_rules();

    // The path overlay, kept swappable without touching the audio: the parsed
    // song the load produced, the overlay the panel last asked for, and the one
    // scene_ was actually built with. Each key is the path's and the ghost
    // path's overlay keys plus the SP cap (see overlay_key() in the .cpp), so
    // a ghost or cap change rebuilds the scene the same way a path change
    // does. The two keys differ only while a load is in flight and the Paths
    // tab (or the ghost, or the cap) changed the selection under it; poll()
    // closes the gap.
    std::shared_ptr<const Song> song_;  // shared read-only with scene jobs
    // song_'s flam chords (PreviewLoadJob::Result::flam_chords), handed to
    // every base build so its notes carry the flam mark.
    std::vector<size_t> flam_chords_;
    // set_stage_tour_finder's finder, and the one a job for `key` reads:
    // empty for a Clone Hero chart.
    StageTourFinder stage_tour_finder_;
    StageTourFinder finder_for(const PreviewSongKey& key) const;
    // The song's length (the load's Result::song_length_ms, D255) lives on
    // the transport (PreviewTransport::song_length_ms), which owns the
    // playhead's range; every base's SP meter closes at it and its beat
    // lines stop at it (D266).
    // The song's path-free scene and timeline, shared read-only with scene
    // jobs so a path change builds only the overlay. poll() starts base_job_
    // to build it once the load has landed (a scene job that runs first
    // builds its own and hands it back); dropped with the song.
    std::shared_ptr<const PreviewSceneBase> scene_base_;
    std::unique_ptr<PreviewBaseJob> base_job_;
    // Base builds for notes a notes reload replaced, still finishing. They
    // never land: poll() drops each once done, so the UI thread never joins
    // one.
    std::vector<std::unique_ptr<PreviewBaseJob>> retired_base_jobs_;
    bool base_started_ = false;  // base_job_ ran once for this chart
    // The next poll() starts base_job_: the song is here, nothing else is
    // building a base, and none was built or started yet.
    bool base_due() const;
    std::optional<Path> path_;
    std::string requested_path_key_;  // the path half of path_key_, as open() got it
    std::string path_key_;        // key of path_ + ghost_ + sp_cap_
    // The ghost path set_ghost_path got and its app::path_overlay_key. A
    // changed chart draws no ghost, as it draws no path (path_to_draw).
    // Cleared by close().
    std::optional<Path> ghost_;
    std::string ghost_key_;
    // Every branch of open() remembers the caller's path, cap and path key
    // here, and builds path_key_ from them and ghost_key_. set_ghost_path
    // hands back the request it already holds, so path_key_ is built only
    // here.
    void record_request(const Path* path, const std::string& path_key, int sp_cap);
    // A path, ghost or cap change: start the overlay build now, or leave it
    // to poll() while a load or notes job is building its own scene.
    void rebuild_overlay();
    // The path a new scene or notes build draws (drawn_path's answer for
    // `stored`, path_ or ghost_), copied for the job to own.
    std::optional<Path> path_to_draw(const std::optional<Path>& stored) const;
    // The overlay being built for a new selection, and replaced ones still
    // finishing (dropped by poll() once done, so replacing one never joins
    // its thread on the UI thread).
    std::unique_ptr<PreviewSceneJob> scene_job_;
    std::vector<std::unique_ptr<PreviewSceneJob>> retired_scene_jobs_;
    void start_scene_job();
    // The notes reload for a new mode (see open()), and replaced ones still
    // finishing, dropped by poll() once done like the overlay builds.
    std::unique_ptr<PreviewNotesJob> notes_job_;
    std::vector<std::unique_ptr<PreviewNotesJob>> retired_notes_jobs_;
    void start_notes_job(const store::ChartLibraryEntry& entry, const PreviewSongKey& key);
    void take_notes_job();  // poll()'s half: swap the new notes in, or show the error
    // The first load landed and loaded the transport: a mode change can keep
    // it and reload only the notes. Cleared by close().
    bool first_load_done_ = false;
    // What load_progress gives while hold_load_progress holds it. Cleared by
    // close().
    std::optional<LoadProgress> held_progress_;
    std::vector<LoadProgress> finished_load_progress_;
    std::string job_path_key_;  // key the in-flight load or notes job was started with
    std::string scene_path_key_;  // key scene_'s overlay was built from

    int volume_pct_;  // starts at app::Settings' preview_volume default
    bool chart_changed_ = false;  // see chart_changed()
    bool scrubbing_ = false;
    bool slider_held_ = false;    // ScrubHold::Slider's hold
    bool timeline_held_ = false;  // ScrubHold::Timeline's hold
    bool resume_after_scrub_ = false;

    // Play, pause, seek, the master clock and the audio that follows it.
    // Declared before audio_device_ so the device (whose callback pulls from
    // the transport) is destroyed first.
    PreviewTransport transport_;
    std::unique_ptr<hydra::audio::PreviewAudioDevice> audio_device_;
    // The one place the output device is opened and started, through
    // device_factory_ when a test set one. Opens nothing when the transport
    // has no audio. A device that will not open or start is dropped and sets
    // audio_warning_ and device_failed_. One that opens clears both and moves
    // the audio to the clock's place. poll() calls it after a first load and
    // on every call while device_failed_ is set.
    void open_audio_device();
    // No device is held because the device failed: one would not open or
    // start, or a held one stopped. Not set when a new song speed's audio
    // could not be built, because a new device would not fix that. Cleared
    // by a device that opens and by close().
    bool device_failed_ = false;

    bool active_ = false;
    PreviewSongKey open_key_;  // the song open() last loaded
    std::string error_;
    std::string error_detail_;
    std::string audio_warning_;
    // The first load's sound failures (PreviewLoadJob::Result's fields of
    // these names); see skipped_stems() and the two after it.
    std::vector<hydra::audio::SkippedStem> skipped_stems_;
    std::shared_ptr<const hydra::audio::StemsStopped> stopped_stems_;
    std::vector<std::string> stem_labels_;
    std::string song_audio_error_;
    AudioDeviceFactory device_factory_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_CONTROLLER_H
