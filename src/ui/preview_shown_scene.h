// PreviewShownScene: the scene the Preview draws now, and what goes with it.
// It holds the scene, the highway timeline a job built from it on its worker
// (or none) with the options it was built with, and the overlay key the scene
// was built for. show() is the one place they change, all together; each
// landing job and each drop of the scene calls it. The scene stays new until
// render() takes it in (drawn()).

#ifndef HYDRA_UI_PREVIEW_SHOWN_SCENE_H
#define HYDRA_UI_PREVIEW_SHOWN_SCENE_H

#include <optional>
#include <utility>

#include "app/preview_view.h"
#include "render/track_state.h"
#include "ui/preview_overlay_key.h"

namespace hydra::ui {

class PreviewShownScene {
public:
    // Put `scene` on screen, with the timeline a job built for it under
    // `track_opts` (none: render() builds it) and the overlay key it was
    // built for. Counts one swap.
    void show(app::PreviewScene scene, std::optional<render::TrackState> track,
              render::TrackStateOptions track_opts, PreviewOverlayKey key) {
        scene_ = std::move(scene);
        track_ = std::move(track);
        track_opts_ = track_opts;
        key_ = std::move(key);
        dirty_ = true;
        ++swaps_;
    }
    // The scene stays drawn, but it no longer answers for any overlay: a
    // notes reload is building the next one (PreviewController's
    // start_notes_job).
    void forget_key() { key_ = PreviewOverlayKey(); }

    // The timeline a job built for this scene, if it was built with `opts`;
    // null when there is none or it was built for other options.
    render::TrackState* track_built_for(const render::TrackStateOptions& opts) {
        return track_ && track_opts_ == opts ? &*track_ : nullptr;
    }
    // render() has taken the scene in: the job's timeline goes, and the scene
    // is no longer new.
    void drawn() {
        track_.reset();
        dirty_ = false;
    }

    const app::PreviewScene& scene() const { return scene_; }
    const PreviewOverlayKey& key() const { return key_; }
    // The scene changed since render() last took one in.
    bool dirty() const { return dirty_; }
    // How many times show() has put a scene on screen.
    int swap_count() const { return swaps_; }

private:
    app::PreviewScene scene_;
    std::optional<render::TrackState> track_;
    render::TrackStateOptions track_opts_;
    PreviewOverlayKey key_;
    bool dirty_ = true;
    int swaps_ = 0;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_SHOWN_SCENE_H
