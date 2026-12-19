#include "ui/preview_controller.h"

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "app/config.h"
#include "app/user_messages.h"
#include "audio/device.h"
#include "audio/player.h"
#include "ui/preview_load_job.h"

namespace hydra::ui {

PreviewController::PreviewController(ID3D11Device* device, ID3D11DeviceContext* context)
    : device_(device), context_(context), volume_pct_(app::Settings{}.preview_volume) {}

bool PreviewController::base_due() const {
    return !base_started_ && !job_ && !notes_job_ && !scene_job_ && !scene_base_ && song_ &&
           !song_->is_empty();
}

bool PreviewController::busy() const {
    return job_ || notes_job_ || base_job_ || scene_job_ || !retired_scene_jobs_.empty() ||
           !retired_base_jobs_.empty() || !retired_notes_jobs_.empty() || base_due();
}

bool PreviewController::threads_running() const {
    const auto running = [](const auto& job) { return job && !job->finished(); };
    return running(job_) || running(notes_job_) || running(base_job_) || running(scene_job_) ||
           retired_scene_jobs_.any_unfinished() || retired_base_jobs_.any_unfinished() ||
           retired_notes_jobs_.any_unfinished();
}

namespace {

// Moves a running job to `retired` after cancelling it, so poll() drops it
// once its thread ends and the UI thread never waits on it.
template <typename Job>
void retire(std::unique_ptr<Job>& job, ParkedJobs<Job>& retired) {
    if (!job) return;
    job->cancel();
    retired.park(std::move(job));
}

}  // namespace

PreviewController::~PreviewController() { close(); }

void PreviewController::open(const store::ChartLibraryEntry& entry,
                             const ChartReading& reading, FillDeadlineRule fills,
                             const Path* path, const std::string& path_key, int sp_cap,
                             const core::Rules& rules, bool result_pending) {
    const PreviewSongKey key(entry.md5, reading, fills, app::game_mode());
    // The open song is analyzing again and this chart is on screen: keep the
    // picture, the request behind it and every running job as they are, so
    // the new notes and the new path go up together once the result lands.
    if (result_pending && active_ && open_key_.same_chart(key)) return;
    rules_ = rules;
    if (active_ && open_key_ == key) {
        // Same chart, same overlay: nothing to do, and nothing built.
        if (request_.asks_for(path_key, sp_cap)) return;
        request_.record(path, path_key, sp_cap, ghost_key_);
        rebuild_overlay();
        return;
    }
    // The same chart in another mode or at another song speed, with its audio
    // already loaded: keep the audio and the playhead, and reload only the
    // notes. take_notes_job times the audio to the new notes' speed.
    if (active_ && first_load_done_ && !job_ && open_key_.same_chart(key)) {
        request_.record(path, path_key, sp_cap, ghost_key_);
        start_notes_job(entry, key);
        return;
    }
    close();

    open_key_ = key;
    active_ = true;
    error_.clear();
    error_detail_.clear();
    pro_ = reading.prodrums;
    request_.record(path, path_key, sp_cap, ghost_key_);
    job_path_key_ = request_.key();
    job_ = std::make_unique<PreviewLoadJob>(entry, reading, fills, request_.path(),
                                            request_.sp_cap(), rules, ghost_, finder_for(key));
    job_->start();
    ++full_load_count_;
}

StageTourFinder PreviewController::finder_for(const PreviewSongKey& key) const {
    if (key.game() != app::GameMode::StageTour) return nullptr;
    if (stage_tour_finder_) return stage_tour_finder_;
    // A job reads a Stage Tour song only when it holds a finder, so no finder
    // set is a finder that says so.
    return []() -> StageTourPlace {
        throw std::runtime_error("The Preview has no Stage Tour install to read this song from.");
    };
}

void PreviewController::set_ghost_path(const Path* ghost) {
    if (!active_) return;
    std::string ghost_key = app::path_overlay_key(ghost);
    if (ghost_key == ghost_key_) return;
    ghost_ = ghost ? std::optional<Path>(*ghost) : std::nullopt;
    ghost_key_ = std::move(ghost_key);
    // The request stays as open() last made it; only its key takes the ghost.
    request_.rekey(ghost_key_);
    rebuild_overlay();
}

void PreviewController::rebuild_overlay() {
    // Mid-load the load or notes job is building its own scene; poll()
    // reconciles. Once the song is here, the new overlay builds on a job and
    // poll() swaps it in, which leaves the audio and the playhead alone.
    if (!job_ && !notes_job_ && song_ && !song_->is_empty()) start_scene_job();
}

std::optional<Path> PreviewController::path_to_draw(const std::optional<Path>& stored) const {
    // A changed chart keeps drawing no path, the ghost path included
    // (drawn_path, finding 126).
    const Path* drawn = drawn_path(stored, chart_changed_);
    return drawn ? std::optional<Path>(*drawn) : std::nullopt;
}

void PreviewController::start_notes_job(const store::ChartLibraryEntry& entry,
                                        const PreviewSongKey& key) {
    open_key_ = key;
    // A "no notes in this mode" message goes away when the user switches back.
    error_.clear();
    error_detail_.clear();
    // Nothing built for the old notes may land on the new ones: the overlay,
    // the path-free base and an earlier notes reload are all retired.
    retire(scene_job_, retired_scene_jobs_);
    retire(base_job_, retired_base_jobs_);
    retire(notes_job_, retired_notes_jobs_);
    // The highway on screen is the old notes until the new ones land, so it
    // no longer answers shows_path for any selection.
    shown_.forget_key();
    job_path_key_ = request_.key();
    notes_job_ = std::make_unique<PreviewNotesJob>(entry, key.reading(), key.fills(),
                                                   path_to_draw(request_.path()), request_.sp_cap(),
                                                   rules_, path_to_draw(ghost_), finder_for(key));
    notes_job_->start();
}

void PreviewController::take_notes_job() {
    if (notes_job_->ok()) {
        PreviewNotesJob::Result result = notes_job_->take_result();
        song_ = std::make_shared<const Song>(std::move(result.song));
        flam_chords_ = std::move(result.flam_chords);
        // At another song speed the same audio is played at the new one from
        // the same place in the song (PreviewTransport::set_timing); at the
        // same speed only the length changes.
        try {
            transport_.set_timing(song_->timing().speed_ratio(), result.song_length_ms);
        } catch (const std::exception& e) {
            // The new speed's audio could not be built: still previewable,
            // just muted. A new device would not fix this, so poll() does
            // not try one.
            audio_device_.reset();
            device_failed_ = false;
            audio_warning_ = hydra::app::plain_error_line(e);
        }
        pro_ = notes_job_->pro();
        shown_.show(std::move(result.scene), std::move(result.track_state), result.track_opts,
                    job_path_key_);
        // The path-free base belonged to the old notes; poll() builds the new
        // one as it does after a first load.
        scene_base_.reset();
        base_started_ = false;
    } else {
        error_ = notes_job_->message();
        error_detail_ = notes_job_->error();
        // The panel draws no Play button under an error, so audio left
        // playing would have no way to stop. The playhead stays where it is.
        transport_.pause();
        // Drop the old notes so no later overlay is built on them. The
        // transport stays loaded: switching back reloads only the notes.
        song_.reset();
        flam_chords_.clear();
        transport_.set_song_length_ms(std::nullopt);
        shown_.show({}, std::nullopt, {}, {});
        scene_base_.reset();
        base_started_ = false;
    }
    notes_job_.reset();
    job_path_key_ = {};
}

void PreviewController::start_scene_job() {
    retire(scene_job_, retired_scene_jobs_);
    // The job's own key text is not read: its scene goes up with
    // scene_job_key_, the overlay key it was started for.
    scene_job_key_ = request_.key();
    scene_job_ = std::make_unique<PreviewSceneJob>(
        song_, scene_base_, path_to_draw(request_.path()), request_.sp_cap(), rules_,
        std::string(), track_opts(), transport_.song_length_ms(), path_to_draw(ghost_),
        open_key_.fills(), flam_chords_);
    scene_job_->start();
}

namespace {

// The loading bar's words and length for one moment of a load.
PreviewController::LoadProgress shown_progress(const PreviewLoadJob::Progress& p) {
    return {p.fraction(), p.label(), p.time_left_text()};
}

}  // namespace

PreviewController::LoadProgress PreviewController::load_progress() const {
    if (held_progress_) return *held_progress_;
    if (!job_) return {};
    return shown_progress(job_->progress());
}

void PreviewController::hold_load_progress() {
    if (job_) held_progress_ = load_progress();
}

void PreviewController::close() {
    // Stop the device before the audio it pulls from is destroyed.
    audio_device_.reset();
    device_failed_ = false;
    transport_.unload();
    job_.reset();  // ResultJobBase's shutdown() joins the worker
    notes_job_.reset();
    scene_job_.reset();
    base_job_.reset();
    base_started_ = false;
    first_load_done_ = false;
    held_progress_.reset();
    finished_load_progress_.clear();
    // The parked jobs may still be running; each one's thread is waited for.
    retired_scene_jobs_.join_all();
    retired_base_jobs_.join_all();
    retired_notes_jobs_.join_all();
    // The renderer (if kept) must drop the old chart; render() builds the
    // empty scene's timeline.
    shown_.show({}, std::nullopt, {}, {});
    song_.reset();
    flam_chords_.clear();
    scene_base_.reset();
    request_.reset();
    ghost_.reset();
    ghost_key_.clear();
    job_path_key_ = {};
    scene_job_key_ = {};
    have_frame_ = false;
    // The targets go (D95 call 4); zero sizes make the next render() resize.
    if (renderer_) renderer_->release_targets();
    rt_w_ = 0;
    rt_h_ = 0;
    active_ = false;
    scrubbing_ = false;
    slider_held_ = false;
    timeline_held_ = false;
    resume_after_scrub_ = false;
    open_key_ = PreviewSongKey{};
    error_.clear();
    error_detail_.clear();
    audio_warning_.clear();
    skipped_stems_.clear();
    stopped_stems_.reset();
    stem_labels_.clear();
    song_audio_error_.clear();
    no_chart_audio_ = false;
    chart_changed_ = false;
}

std::vector<std::string> PreviewController::stopped_stem_labels() const {
    if (!stopped_stems_) return {};
    return audio::stopped_stem_labels(*stopped_stems_, stem_labels_);
}

void PreviewController::poll() {
    // Replaced notes, base and overlay builds that have finished can go.
    retired_scene_jobs_.sweep();
    retired_base_jobs_.sweep();
    retired_notes_jobs_.sweep();
    // A new mode's notes are ready: swap them in (or show why not). If the
    // path changed while they were read, its overlay builds next.
    if (notes_job_ && notes_job_->finished()) {
        take_notes_job();
        if (song_ && shown_.key() != request_.key()) start_scene_job();
    }
    // A new selection's overlay is ready: swap it in.
    if (scene_job_ && scene_job_->finished()) {
        if (scene_job_->ok()) {
            PreviewSceneJob::Output out = scene_job_->take_output();
            scene_base_ = std::move(out.base);  // the next path change reuses it
            shown_.show(std::move(out.scene), std::move(out.track_state), out.track_opts,
                        scene_job_key_);
        } else if (error_.empty()) {
            error_ = scene_job_->message();
            error_detail_ = scene_job_->error();
        }
        scene_job_.reset();
    }
    // The path-free base, built once the chart has loaded so even the first
    // path change only lays an overlay over it. A scene job already running
    // without one builds its own, so none is started beside it.
    if (base_job_ && base_job_->finished()) {
        if (base_job_->ok() && !scene_base_) scene_base_ = base_job_->take_base();
        base_job_.reset();
    }
    if (base_due()) {
        base_job_ = std::make_unique<PreviewBaseJob>(song_, track_opts(), transport_.song_length_ms(),
                                                     flam_chords_);
        base_job_->start();
        base_started_ = true;
    }
    // Runs on every call, before the return below.
    keep_sound_on();

    if (!job_ || !job_->finished()) return;

    finished_load_progress_.clear();
    for (const PreviewLoadJob::Progress& p : job_->reported())
        finished_load_progress_.push_back(shown_progress(p));
    const bool ok = job_->ok();
    if (ok) {
        PreviewLoadJob::Result result = job_->take_result();
        song_ = std::make_shared<const Song>(std::move(result.song));
        flam_chords_ = std::move(result.flam_chords);
        chart_changed_ = result.chart_changed;
        // The song's sound failures: a warning shape, never error_, because
        // the chart still plays (the panel names each under the highway).
        skipped_stems_ = std::move(result.skipped_stems);
        stopped_stems_ = std::move(result.stopped_stems);
        stem_labels_ = std::move(result.stem_labels);
        song_audio_error_ = std::move(result.song_audio_error);
        no_chart_audio_ = result.no_chart_audio;
        shown_.show(std::move(result.scene), std::move(result.track_state), result.track_opts,
                    job_path_key_);
        first_load_done_ = true;
        transport_.set_gain(app::Settings::volume_gain(volume_pct_));
        transport_.load(std::make_unique<audio::Playhead>(std::move(result.audio)),
                        result.audio_offset_ms, song_->timing().speed_ratio());
        transport_.set_song_length_ms(result.song_length_ms);
        open_audio_device();
    } else {
        // The job worked out the plain sentence while it still had the
        // exception; the raw text ("StreamMix: ...") is the details line.
        error_ = job_->message();
        error_detail_ = job_->error();
    }
    job_.reset();
    job_path_key_ = {};

    // The Paths tab can change the selection while the load runs, and the job
    // built its scene from the path it was started with.
    if (ok && shown_.key() != request_.key()) start_scene_job();
}

void PreviewController::keep_sound_on() {
    // The sound is brought back, never left silent (the user's ruling,
    // docs/agents/rulings/ui-and-display.md). A held device that stopped
    // without being asked (PreviewAudioDevice::running is miniaudio's answer)
    // counts as a device failure. While the device has failed, every call
    // opens a new one through open_audio_device until one opens.
    if (audio_device_ && !audio_device_->running()) {
        audio_device_.reset();
        device_failed_ = true;
    }
    if (device_failed_) open_audio_device();
}

void PreviewController::open_audio_device() {
    // Open the output device only when there is audio to play; a chart with
    // no locatable stems previews with no sound (the highway still draws),
    // and the panel names that from no_chart_audio (PreviewLoadJob::land).
    if (transport_.has_audio()) {
        AudioSource source = [this](float* out, int64_t frames) {
            return transport_.read_frames(out, frames);
        };
        try {
            audio_device_ =
                device_factory_
                    ? device_factory_(transport_.channels(), transport_.sample_rate(), source)
                    : std::make_unique<audio::PreviewAudioDevice>(
                          transport_.channels(), transport_.sample_rate(), source);
            audio_device_->start();
        } catch (const std::exception& e) {
            // The device would not open or would not start (each throws
            // from PreviewAudioDevice): still previewable, just muted, and
            // poll() tries again. A warning, not error_, which the panel
            // treats as fatal.
            audio_device_.reset();
            device_failed_ = true;
            audio_warning_ = hydra::app::plain_error_line(e);
            return;
        }
        device_failed_ = false;
        audio_warning_.clear();
        // The audio does not move while no device pulls it, so the
        // transport's own seek puts it back at the clock's place.
        transport_.seek_ms(transport_.now_ms());
    } else {
        // A chart with no audio has nothing for a device to play: a failure
        // left from the song before it is over, with its warning.
        device_failed_ = false;
        audio_warning_.clear();
    }
}

ID3D11ShaderResourceView* PreviewController::render(int width, int height) {
    if (width <= 0 || height <= 0)
        return have_frame_ && renderer_ ? renderer_->texture_srv() : nullptr;
    try {
        if (!renderer_) {
            // Authored highway art lives beside the exe, staged by the build
            // (or wherever app::set_path_overrides pointed a harness).
            const std::string asset_dir = hydra::app::asset_dir();
            renderer_ =
                std::make_unique<render::PreviewRenderer>(device_, context_, asset_dir);
        }
        if (width != rt_w_ || height != rt_h_) {
            renderer_->resize(width, height);
            rt_w_ = width;
            rt_h_ = height;
        }
        if (shown_.dirty()) {
            const render::TrackStateOptions opts = track_opts();
            // A job built the scene's timeline on its worker: just move it in.
            // If it was built for other options than the ones drawn now, or
            // there is none (the empty scene after close()), build it here as
            // before.
            if (render::TrackState* built = shown_.track_built_for(opts))
                renderer_->set_scene(shown_.scene(), std::move(*built));
            else
                renderer_->set_scene(shown_.scene(), opts);
            shown_.drawn();
            ++scene_generation_;  // the per-scene caches built before this are stale
        }
        renderer_->render(transport_.tick());
        have_frame_ = true;
        return renderer_->texture_srv();
    } catch (const std::exception& e) {
        if (error_.empty()) {
            error_ = hydra::app::plain_error(e);
            error_detail_ = hydra::app::plain_error_detail(e);
        }
        return nullptr;
    }
}

std::optional<size_t> PreviewController::fill_at_image(render::ImagePoint point, int width,
                                                       int height) const {
    // A scene not yet taken in by render() is not the one on screen, and the
    // renderer's indices are into the one it drew.
    if (!renderer_ || !have_frame_ || shown_.dirty()) return std::nullopt;
    return renderer_->fill_at_image(point, width, height, transport_.now_ms());
}

// ---- transport controls: forwarded to the Transport --------------------

void PreviewController::play() {
    if (!active_ || job_) return;  // nothing loaded yet
    transport_.play();
}

void PreviewController::pause() { transport_.pause(); }

void PreviewController::toggle() {
    if (transport_.playing())
        pause();
    else
        play();
}

bool PreviewController::playing() const { return transport_.playing(); }

double PreviewController::position_ms() const { return transport_.now_ms(); }

// Where playback stops: the song's length, as PreviewTransport::length_ms
// reads it (app::song_length_ms; D255, the user's answer 5). Everything in
// this class that asks where playback ends asks here; the scene jobs take the
// transport's song_length_ms() instead.
double PreviewController::playback_end_ms() const { return transport_.length_ms(); }

void PreviewController::seek_ms(double ms) { transport_.seek_ms(ms); }

void PreviewController::jump_ms(double delta_ms) {
    if (!active_ || job_) return;  // nothing loaded yet
    transport_.seek_ms(transport_.now_ms() + delta_ms);
}

void PreviewController::step_ms(double delta_ms) {
    if (!active_ || job_) return;
    transport_.pause();
    transport_.seek_ms(
        hydra::app::step_shown_ms(transport_.now_ms(), playback_end_ms(), delta_ms));
}

void PreviewController::set_scrubbing(bool held, ScrubHold by) {
    (by == ScrubHold::Slider ? slider_held_ : timeline_held_) = held;
    const bool any_held = slider_held_ || timeline_held_;
    if (any_held == scrubbing_) return;
    scrubbing_ = any_held;
    if (any_held) {
        resume_after_scrub_ = transport_.playing();
        if (resume_after_scrub_) transport_.pause();
    } else if (resume_after_scrub_) {
        resume_after_scrub_ = false;
        transport_.play();
    }
}

bool PreviewController::has_audio() const { return transport_.has_audio(); }

// The volume percent lives here, not on the transport: it is a setting that
// outlives the chart, remembered for the next one opened. Its range and its
// percent-to-gain rule are the setting's (app::Settings, finding 72).
void PreviewController::set_volume(int percent) {
    volume_pct_ = app::Settings::clamp(&app::Settings::preview_volume, percent);
    transport_.set_gain(app::Settings::volume_gain(volume_pct_));
}

hydra::app::PreviewTimeBox PreviewController::time_box() const {
    return hydra::app::build_time_box(scene(), transport_.now_ms(), playback_end_ms());
}

hydra::app::PreviewCountdown PreviewController::countdown() const {
    return hydra::app::build_countdown(scene(), transport_.now_ms(), playback_end_ms());
}

hydra::app::PreviewScoreBox PreviewController::score_box() const {
    return hydra::app::build_score_box(scene(), transport_.now_ms(), playback_end_ms());
}

hydra::app::PreviewDrainBox PreviewController::drain_box() const {
    return hydra::app::build_drain_box(scene(), transport_.now_ms(), playback_end_ms());
}

const std::vector<double>& PreviewController::scrub_marks() const {
    // Placed by the same end the scrubber spans.
    const double length = playback_end_ms();
    if (!cache_fresh(scrub_marks_cache_) || scrub_marks_cache_.length_ms != length) {
        scrub_marks_ = hydra::app::build_scrub_marks(scene(), length);
        stamp(scrub_marks_cache_);
        scrub_marks_cache_.length_ms = length;
    }
    return scrub_marks_;
}

hydra::app::PreviewNextActBox PreviewController::next_act_box() const {
    return hydra::app::build_next_act_box(scene(), transport_.now_ms(), playback_end_ms(), pro_);
}

const std::vector<hydra::app::PreviewNextActBox>& PreviewController::next_act_boxes() const {
    if (!cache_fresh(next_act_boxes_cache_)) {
        next_act_boxes_.clear();
        next_act_boxes_.reserve(scene().activations.size());
        for (const hydra::app::PreviewActivation& a : scene().activations)
            next_act_boxes_.push_back(
                hydra::app::build_next_act_box(scene(), a.ms, playback_end_ms(), pro_));
        stamp(next_act_boxes_cache_);
    }
    return next_act_boxes_;
}

hydra::app::PreviewSoloBox PreviewController::solo_box() const {
    return hydra::app::build_solo_box(scene(), transport_.now_ms(), playback_end_ms());
}

const std::vector<hydra::app::PreviewSoloBox>& PreviewController::solo_boxes() const {
    if (!cache_fresh(solo_boxes_cache_)) {
        solo_boxes_ = hydra::app::build_solo_box_samples(scene());
        stamp(solo_boxes_cache_);
    }
    return solo_boxes_;
}

std::string PreviewController::sp_meter_readout() const {
    return hydra::app::sp_meter_readout(scene().sp_meter, transport_.now_ms());
}

bool PreviewController::has_activations() const {
    return active_ && !job_ && !scene().activations.empty();
}

bool PreviewController::jump_activation(int direction) {
    if (!has_activations()) return false;  // nothing loaded yet, or no path
    const std::optional<double> to =
        hydra::app::activation_jump_ms(scene(), transport_.now_ms(), direction);
    if (!to) return false;
    transport_.seek_ms(*to);
    return true;
}

bool PreviewController::seek_activation(size_t index) {
    if (!has_activations() || index >= scene().activations.size()) return false;
    transport_.seek_ms(scene().activations[index].ms);
    return true;
}

// The renderer's json is the one source of the Preview's numbers; there is no
// default-built struct to fall back on (finding 220).
const render::PreviewConfig& PreviewController::preview_config() const {
    if (!renderer_)
        throw std::logic_error(
            "PreviewController::preview_config: no renderer yet (the first render() builds it)");
    return renderer_->config();
}

double PreviewController::sp_meter_bars() const {
    return hydra::app::sp_meter_bars_at(scene().sp_meter, transport_.now_ms());
}

int PreviewController::sp_meter_cap() const { return scene().sp_meter.cap; }

bool PreviewController::has_sp_gauge() const { return scene().has_sp_gauge(); }

render::TrackStateOptions PreviewController::track_opts() const { return track_options(pro_); }

}  // namespace hydra::ui
