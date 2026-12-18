// PreviewOverlayKey: what the Preview's path overlay was built from. A ghost
// or SP cap change rebuilds the scene just like a path change, so the path's
// overlay key (app::path_overlay_key), the ghost path's and the cap all sit in
// the one key the controller compares. An empty key means nothing has loaded.
//
// The key holds no text to read back. It answers two things: whether it is
// another key (equality), and whether it was built from a path (shows_path),
// whatever ghost it carries and whatever cap its meter was scaled to.

#ifndef HYDRA_UI_PREVIEW_OVERLAY_KEY_H
#define HYDRA_UI_PREVIEW_OVERLAY_KEY_H

#include <string>
#include <utility>

namespace hydra::ui {

class PreviewOverlayKey {
public:
    // The empty key: nothing has loaded.
    PreviewOverlayKey() = default;
    PreviewOverlayKey(std::string path_key, int sp_cap, std::string ghost_key)
        : set_(true), path_key_(std::move(path_key)), sp_cap_(sp_cap), ghost_key_(std::move(ghost_key)) {}

    bool empty() const { return !set_; }
    // Built from the path whose app::path_overlay_key is `path_key`. False for
    // the empty key.
    bool shows_path(const std::string& path_key) const { return set_ && path_key_ == path_key; }

    bool operator==(const PreviewOverlayKey& o) const {
        return set_ == o.set_ && path_key_ == o.path_key_ && sp_cap_ == o.sp_cap_ &&
               ghost_key_ == o.ghost_key_;
    }
    bool operator!=(const PreviewOverlayKey& o) const { return !(*this == o); }

private:
    bool set_ = false;
    std::string path_key_;
    int sp_cap_ = 0;
    std::string ghost_key_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_OVERLAY_KEY_H
