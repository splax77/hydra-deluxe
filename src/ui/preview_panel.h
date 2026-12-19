// The Preview panel: the transport row, the scrubber, the 3D note highway
// with its overlays, and the key bar under it. Hydra's Preview tab and the
// Path Builder both draw it, so the two programs show one Preview. It reads
// only the controller it is handed; whatever belongs to the program around
// it (which path to show, the settings file) stays with the caller.
#pragma once

#include <functional>
#include <optional>
#include <string>

#include "render/overlay_layout.h"  // ImagePoint

namespace hydra::ui {

class PreviewController;

// How far one jump moves the playhead (the -Ns/+Ns buttons and the Left and
// Right keys), in whole seconds so every label prints an integer; and how far
// one step moves it (the step buttons, comma and period), in whole
// milliseconds for the same reason. Every label, tooltip and key-bar word in
// preview_panel.cpp is built from these two. They live here so a test reads
// the real distance.
inline constexpr int kJumpSeconds = 5;
inline constexpr int kStepMs = 10;

// The line the panel draws above the transport while the audio device failed
// (PreviewController::has_audio_warning). It lives here so a test reads the
// real sentence.
inline constexpr const char* kAudioMutedLine =
    "Hydra couldn't use your audio device; the preview is muted.";

// The lines the panel draws under the highway when part or all of the song's
// sound failed: one for each track the song plays without
// (PreviewController::skipped_stems), one for each track that stopped early
// (stopped_stem_labels), and one when the whole song is silent: a Stage Tour
// sound bank that could not be read (song_audio_error, whose reason the line
// shows on hover), or no audio found for the song (no_chart_audio, which
// needs no reason beyond its own line). The first two name the track:
// track_line puts its label where "%s" stands. They live here so a test
// reads the real sentences.
inline constexpr const char* kTrackSkippedLine =
    "Hydra couldn't read the \"%s\" audio track. The rest of the song plays without it.";
inline constexpr const char* kTrackStoppedLine =
    "The \"%s\" audio track is damaged and stopped early. The rest of the song keeps playing.";
inline constexpr const char* kSongAudioUnreadLine =
    "Hydra couldn't read this song's audio, so the preview is silent.";
inline constexpr const char* kNoChartAudioLine =
    "Hydra found no audio for this chart, so the preview is silent.";

// `line` (kTrackSkippedLine or kTrackStoppedLine) with the track's `label`
// in place of its "%s": the text the panel draws.
std::string track_line(const char* line, const std::string& label);

// The jump buttons' labels, built from kJumpSeconds: "-5s" and "+5s".
const std::string& jump_back_label();
const std::string& jump_forward_label();

// A left click on the highway image: where, in the image's own pixels, and
// the image's size, which together are what PreviewController::fill_at_image
// reads.
struct PreviewImageClick {
    render::ImagePoint at;
    int width = 0;
    int height = 0;
};

// What the panel reads from its caller, and what it reports back each frame.
// The caller owns the volume: the panel only shows it and says when the
// slider moved or was let go, and the caller decides what to store.
struct PreviewPanelState {
    // In: the volume the slider shows, in percent.
    int volume_pct = 0;
    // Out, reset at the start of every draw_preview_panel call.
    bool volume_changed = false;    // the slider moved; volume_pct holds where to
    bool volume_committed = false;  // the slider was let go after an edit
    std::optional<PreviewImageClick> image_click;  // a left click on the highway
};

// Draws the panel for a controller that is open, loaded and has no error
// (the caller shows those states itself). `above_transport` runs once, after
// the audio-warning line and before the transport row, for rows the caller
// keeps there; it may be empty.
void draw_preview_panel(PreviewController& controller, PreviewPanelState& state,
                        const std::function<void()>& above_transport);

}  // namespace hydra::ui
