// Finding the two HUD boxes, the score readout and the multiplier disc, and
// the per-frame reading the readings file holds.
//
// Requirements come from the video-tools README, "Layouts" and "Find the two
// HUD boxes", never from the Python's code. The score box is found by
// behaviour: between one quiet stretch of the song and the next, the pixels of
// a digit change exactly when that digit of the shown total changed. The
// shown totals are Hydra's, read from `hydra_replay score`'s file
// (cum_onscreen_total per chord, and the chord's ms); this file only does the
// digit arithmetic that says which places differ, to find pixels. Whether a
// box's readings follow Hydra's curve is Hydra's question, asked by
// `hydra_replay video-check`, not here.
#ifndef HYDRA_FCVIDEO_HUD_H
#define HYDRA_FCVIDEO_HUD_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "decode.h"  // Rect
#include "digits.h"  // Grey
#include "json.hpp"

namespace fcvideo {

// ---- layouts.json: boxes that already worked for a streamer's layout ----

struct Layout {
    std::string name;
    int width = 0, height = 0;
    Rect score, disc;
};

// Reads layouts.json. A missing file, bad JSON or an entry lacking a field
// ends the run with RunError naming the file.
std::vector<Layout> load_layouts(const std::string& path_utf8);

// One pair of boxes to try, and which entry it came from.
struct LayoutCandidate {
    std::string name;
    bool scaled = false;  // boxes scaled by video width / entry width
    Rect score, disc;
};

// The boxes to try on a video of this size, in order: every entry whose size
// matches exactly, as written; then every entry of the same shape (the same
// width to height ratio) at another size, its boxes scaled by video width /
// entry width.
std::vector<LayoutCandidate> layout_candidates(const std::vector<Layout>& layouts, int width, int height);

// ---- the score file Hydra wrote ----

// One chord of `hydra_replay score`'s file: its time in song ms and the
// running total the game's counter shows after it.
struct ShownTotal {
    double ms = 0.0;
    int64_t total = 0;
};

// Reads the "chords" array of `hydra_replay score`'s JSON file, keeping each
// chord's "ms" and "cum_onscreen_total". Chords come out in the file's order,
// which is chart order. A missing file or field ends the run with RunError.
std::vector<ShownTotal> load_shown_totals(const std::string& path_utf8);

// ---- quiet stretches and which digits changed ----

// A stretch of song time with no chord in it, and the total on screen
// throughout it (the last chord's total before it, 0 before the first chord).
struct QuietStretch {
    double start_ms = 0.0, end_ms = 0.0;
    int64_t shown = 0;
};

// How the tool picks quiet stretches. These are the tool's own settings for
// where to look, not facts about the game: a gap between two chords counts
// when it is at least min_gap_ms long, and edge_ms is trimmed from both of its
// ends so the stretch holds only a settled number.
struct QuietOptions {
    double min_gap_ms = 400.0;
    double edge_ms = 100.0;
};

// Every quiet stretch before `until_ms`, in song order. The stretch before the
// first chord counts too, starting at song time 0. The time after the last
// chord is left out: it has no next chord to close it.
std::vector<QuietStretch> quiet_stretches(const std::vector<ShownTotal>& chords, double until_ms,
                                          const QuietOptions& opt);

// The decimal places (bit 0 = ones) whose cell looks different between two
// shown totals: the digit differs, or the place is drawn in one and blank in
// the other. A total has a drawn ones place always, and a higher place only
// when the total reaches it.
uint32_t changed_places(int64_t a, int64_t b);

// ---- the score box search ----

// Per pixel of a search region, how strongly its change between neighbouring
// quiet stretches follows one decimal place's changes, and which place.
struct ScoreActivity {
    int w = 0, h = 0;
    std::vector<float> strength;  // 0 where nothing follows any place
    std::vector<int8_t> place;    // -1 where strength is 0
};

// `means[i]` is the search region's picture averaged over quiet stretch i,
// all the same size. For each place that changed on at least one step and
// stayed on at least one, a pixel's strength is its mean change on the steps
// that place changed minus its mean change on the steps it did not; the
// pixel keeps its strongest place. Fewer than two stretches, or no place that
// both changed and stayed, gives an all-zero map.
ScoreActivity score_activity(const std::vector<Grey>& means, const std::vector<QuietStretch>& stretches);

// The smallest rectangle holding every pixel whose strength is at least
// `fraction` of the map's strongest, in search-region pixels. Empty when the
// map is all zero.
std::optional<Rect> box_from_activity(const ScoreActivity& act, double fraction);

// ---- one frame's reading, as the readings file holds it ----

// What was read off one frame, each value as read. It states no game answer:
// whether Star Power was on, or whether the score is right, is decided on
// Hydra's side.
struct FrameReading {
    double video_s = 0.0;
    double song_ms = 0.0;                    // from the audio alignment
    std::optional<int64_t> score;            // the score box's digits, when all read
    std::optional<int> disc_number;          // the disc's number, when read
    std::optional<std::array<double, 3>> disc_rgb;  // the disc number's colour, 0 to 255
};

nlohmann::json reading_json(const FrameReading& r);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_HUD_H
