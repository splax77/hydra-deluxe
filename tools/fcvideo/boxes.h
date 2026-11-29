// Which HUD boxes are tried, and in what order: a box typed with --roi, the
// remembered layouts in layouts.json, and when none of those fit, word to the
// caller that the behaviour search should run.
//
// The order is the video-tools README's, "Layouts" and the --roi and
// --no-presets options. The presets' own order is `layout_candidates`'s
// (hud.h), called as it is. Whether a box fits is the caller's check, handed
// in: this file looks at no pixel and compares no number of its own.
#ifndef HYDRA_FCVIDEO_BOXES_H
#define HYDRA_FCVIDEO_BOXES_H

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "decode.h"  // Rect
#include "hud.h"     // Layout, layout_candidates

namespace fcvideo {

// The boxes typed on the command line, each optional.
struct TypedBoxes {
    std::optional<Rect> score;  // --roi score=
    std::optional<Rect> disc;   // --roi disc=
};

// Where an offered score box came from.
enum class BoxSource {
    typed,          // --roi score=
    preset,         // a layouts.json entry of the video's exact size
    scaled_preset,  // a layouts.json entry of the same shape, scaled
};

// One score box offered to the check, with the disc box that goes with it
// (a preset's disc; none for a typed score box).
struct BoxOffer {
    BoxSource source = BoxSource::typed;
    std::string name;  // the preset's name, or the option that typed it
    Rect score;
    std::optional<Rect> disc;
};

// What the caller's check says about one score box. A refusal carries the
// check's own reason.
struct BoxVerdict {
    bool fits = false;
    std::string reason;
};

using BoxCheck = std::function<BoxVerdict(const Rect& score)>;

// One box the check was given, and what it said.
struct BoxTried {
    BoxOffer offer;
    BoxVerdict verdict;
};

// What the chain settled on.
struct BoxPick {
    // The first score box the check accepted. Empty when none did.
    std::optional<BoxOffer> score;

    // The disc box: the typed one, else the disc of the preset whose score
    // box was taken. Empty when neither exists; the caller then runs the disc
    // search or marks the disc unread.
    std::optional<Rect> disc;
    std::string disc_from;  // "--roi disc=", the preset's name, or empty

    // Every score box the check was given, in the order it was given them.
    std::vector<BoxTried> tried;

    // Whether the caller should run the score-box search. False when a score
    // box was typed (a typed box is used alone) or one was accepted.
    bool run_search = false;

    // When `score` is empty: why, in words that name the stage and the option
    // that fixes it.
    std::string why_none;
};

// Offers the score boxes to `fits` in order and stops at the first it
// accepts. A typed score box is the only one offered. Without one, the
// presets are offered in `layout_candidates(presets, width, height)`'s order,
// unless `no_presets` is set. Never throws on a size no preset matches; that
// is reported in `why_none`.
BoxPick pick_boxes(const TypedBoxes& typed, const std::vector<Layout>& presets, int width, int height,
                   bool no_presets, const BoxCheck& fits);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_BOXES_H
