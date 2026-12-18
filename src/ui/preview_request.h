// PreviewRequest: what the Preview was last asked to draw over its notes.
// It holds the path open() got (copied, so the caller's Path need not outlive
// the call), that path's app::path_overlay_key as open() got it, the SP cap,
// and the overlay key those make with the ghost path's key. record() is the
// one place they are set, all together; reset() forgets them.

#ifndef HYDRA_UI_PREVIEW_REQUEST_H
#define HYDRA_UI_PREVIEW_REQUEST_H

#include <optional>
#include <string>

#include "core/model.h"  // Path, kCloneHeroSpCap
#include "ui/preview_overlay_key.h"

namespace hydra::ui {

class PreviewRequest {
public:
    // A new request: `path` (may be null) is copied, and the overlay key is
    // built from `path_key`, `sp_cap` and the ghost path's `ghost_key`.
    void record(const Path* path, const std::string& path_key, int sp_cap,
                const std::string& ghost_key) {
        path_ = path ? std::optional<Path>(*path) : std::nullopt;
        sp_cap_ = sp_cap;
        path_key_ = path_key;
        key_ = PreviewOverlayKey(path_key, sp_cap, ghost_key);
    }
    // The same request under another ghost path: only its overlay key changes.
    void rekey(const std::string& ghost_key) {
        key_ = PreviewOverlayKey(path_key_, sp_cap_, ghost_key);
    }
    // Nothing asked for: no path, the default cap and the empty key.
    void reset() { *this = PreviewRequest(); }

    // This request already asks for the path with overlay key `path_key` at
    // `sp_cap`.
    bool asks_for(const std::string& path_key, int sp_cap) const {
        return sp_cap == sp_cap_ && path_key == path_key_;
    }
    const std::optional<Path>& path() const { return path_; }
    int sp_cap() const { return sp_cap_; }
    const PreviewOverlayKey& key() const { return key_; }

private:
    std::optional<Path> path_;
    int sp_cap_ = kCloneHeroSpCap;  // the SP meter's ceiling the scene is built with
    std::string path_key_;          // the path's half of key_, as open() got it
    PreviewOverlayKey key_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_REQUEST_H
