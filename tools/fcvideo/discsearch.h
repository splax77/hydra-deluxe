// Finding the multiplier disc's box by how it behaves: its pixels change at
// the moments its number steps, and sit still between them (the video-tools
// README, "Find the two HUD boxes").
//
// Which moments those are is Hydra's answer, read from `hydra_replay score`'s
// file: each chord's "ms", "multiplier_shown" and "in_sp" (rows M9 and M10 of
// docs/plans/2026-11-28-fcvideo-working.md). This file only keeps the changes
// before the first chord Star Power pays and looks for the pixels that follow
// them. What a number on the disc means is decided on Hydra's side, not here.
#ifndef HYDRA_FCVIDEO_DISCSEARCH_H
#define HYDRA_FCVIDEO_DISCSEARCH_H

#include <optional>
#include <string>
#include <vector>

#include "decode.h"  // Rect
#include "digits.h"  // Grey
#include "hud.h"     // QuietOptions

namespace fcvideo {

// ---- when the disc's number changes ----

// One chord of `hydra_replay score`'s file, as the disc search reads it.
struct DiscChord {
    double ms = 0.0;
    int shown = 0;       // "multiplier_shown"
    bool in_sp = false;  // "in_sp": Star Power paid this chord something
};

// Reads the "chords" array of `hydra_replay score`'s JSON file, keeping each
// chord's "ms", "multiplier_shown" and "in_sp", in the file's order. A missing
// file or field ends the run with RunError naming it.
std::vector<DiscChord> load_disc_chords(const std::string& path_utf8);

// One moment the disc's number is known: a song time and the number Hydra
// says the disc shows from then on.
struct DiscMark {
    double ms = 0.0;
    int shown = 0;
};

// The disc's changes that the search may use.
struct DiscChanges {
    // The first chord's time and number; the disc is not looked at before it.
    // Empty for a file with no chords.
    std::optional<DiscMark> start;
    // Each chord whose number differs from the chord before it, in song
    // order, kept only while it comes before the first chord Star Power pays.
    std::vector<DiscMark> changes;
    // The first chord Star Power pays, when the file has one.
    std::optional<double> sp_ms;
    // Where the kept stretch ends: sp_ms, or the last chord's time when the
    // file has no paid chord.
    double end_ms = 0.0;
    // Empty, or a sentence the disc stage writes about the list, such as that
    // no chord was paid and every change was kept.
    std::string note;

    // The changes' song times alone.
    std::vector<double> times() const;
};

// The changes in `chords`, which are in chart order.
DiscChanges disc_changes(const std::vector<DiscChord>& chords);

// ---- the stretches the search averages ----

// A piece of song time with no disc change in it, and the number Hydra says
// the disc shows throughout.
struct DiscWindow {
    double start_ms = 0.0, end_ms = 0.0;
    int shown = 0;
    // Which run of still time it came from: 0 before the first change, k after
    // the k-th change.
    int run = 0;
};

// The windows to average, in song order, up to `until_ms` and the end of the
// kept stretch. Each run of still time between two changes counts when it is
// at least `opt.min_gap_ms` long; `opt.edge_ms` is trimmed from both its ends
// so it holds a settled disc; and it is split in two halves, so the search
// sees the disc both across a change and across a stretch with none. The
// settings are the score search's own (QuietOptions), not new ones.
std::vector<DiscWindow> disc_windows(const DiscChanges& changes, double until_ms, const QuietOptions& opt);

// ---- the search ----

// How many glyphs a disc box may cut into to pass rule R2 of the plan: the
// disc shows one number, of one digit or two. The plan's check, not a setting.
constexpr size_t kDiscMinGlyphs = 1;
constexpr size_t kDiscMaxGlyphs = 2;

// One cutoff the search tried, and what came of it.
struct DiscTry {
    double cutoff = 0.0;
    std::optional<Rect> box;  // the box this cutoff gave, when it gave one
    std::string reason;       // why it was refused; empty for the one taken
};

// What the search found. `box` is set when a cutoff's box passed; otherwise
// `reason` says why none did and names `--roi disc=`.
struct DiscSearch {
    std::optional<Rect> box;
    std::optional<double> cutoff;
    std::vector<DiscTry> tried;
    std::string reason;
};

// `means[i]` is the picture averaged over windows[i], all the same size. A
// pixel's strength is how much more it changes across a change of the disc's
// number than across a stretch with none (score_activity, the score search's
// own measure). Each of `cutoffs`, strict to loose (rule R7; the caller hands
// in the list), gives the box of the pixels at least that strong
// (box_from_activity); the first box that cuts into kDiscMinGlyphs to
// kDiscMaxGlyphs glyphs on every window after the first change is taken. The
// box is in the pictures' own pixels. Nothing throws: a list with no change,
// pictures that do not match the windows, or no box that passes each give a
// reason instead.
DiscSearch find_disc_box(const std::vector<DiscWindow>& windows, const std::vector<Grey>& means,
                         const std::vector<double>& cutoffs);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_DISCSEARCH_H
