// hydra_replay far-squeezes: every Star Power phrase one path could still
// squeeze across an SP end, near or far, with the engine's figures for each.
//
// Hydra's search looks for squeezes only inside the squeeze window
// (within_squeeze_window, core/model.h). This command lists past it, by the
// user's rule for this list (session 445c375e, answers "keep it" and "Keep
// 10,000 ms"): a squeeze-out for every phrase the window collected, and a
// squeeze-in for every phrase whose note falls after the SP end and no more
// than the reach after it. Every figure a phrase carries comes from an engine
// owner (the user's answer "Drop it"): the gap (offset_from_sp_end), the
// effective size and its tier (effective_backend_ms, tier_for) and the even
// split (equal_room_lead_ms). The tool works none of them out itself.

#ifndef HYDRA_TOOLS_REPLAY_FAR_H
#define HYDRA_TOOLS_REPLAY_FAR_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

#include "core/model.h"
#include "core/song.h"
#include "core/squeeze_rating.h"  // Press, TransferScale

namespace hydra {

// How far past the SP end a squeeze-in is listed, by default, in ms. The
// user's answer "Keep 10,000 ms" (session 445c375e) set it; --reach changes
// it for one run.
constexpr double kDefaultFarReachMs = 10000.0;

// A squeeze's tier on the report's timing ladder, for an effective size:
// tier_for over timing_tiers, and whether that tier is the open Beyond band
// (beyond_tier), the engine's "impossible".
struct FarTier {
    std::string name;
    std::string tok;
    bool beyond = false;
};
FarTier far_tier(double effective_ms);

// One phrase a path could squeeze across one SP end.
struct FarPhrase {
    SqueezeKind kind = SqueezeKind::SqIn;
    int64_t phrase_tick = 0;  // the chord that awards the phrase (SongTimestamp::flag_sp)
    double phrase_ms = 0.0;
    // The SP end the phrase is squeezed across: for a squeeze-out the end in
    // force before its step (sp_end_steps[step - 1]), for a squeeze-in the
    // deactivation node (the last step's end).
    size_t end_step = 0;
    int64_t end_tick = 0;
    double end_ms = 0.0;
    // For a squeeze-out, the step of sp_end_steps the phrase's collection made.
    std::optional<size_t> step;
    double gap_ms = 0.0;      // offset_from_sp_end(phrase_ms, end_ms)
    bool in_window = false;   // within_squeeze_window(gap_ms)
    int64_t anchor_tick = 0;  // Activation::end_anchor_tick(end_step)
    Press anchor_press = Press::Early;  // squeeze_presses(...).anchor
    // step_transfer_scale(end_step), and its side for the anchor's press.
    // Unset when the engine gives no scale; then nothing below is set either.
    std::optional<TransferScale> scale;
    std::optional<double> ratio;
    std::optional<double> effective_ms;  // effective_backend_ms(gap_ms, ratio)
    std::optional<FarTier> tier;         // far_tier(effective_ms)
    // equal_room_lead_ms of the squeeze's geometry. Unset with no scale, or
    // when the anchor or the phrase has no chord in the song's chord list.
    std::optional<double> even_split_lead_ms;
};

// One activation of the path and its phrases: squeeze-outs in step order,
// then squeeze-ins in chart order.
struct FarActivation {
    int number = 0;  // counted from 1, as the screen counts activations
    int64_t act_tick = 0;
    double act_ms = 0.0;
    std::optional<int64_t> deact_tick;   // Activation::deact_tick
    std::optional<int64_t> squeezed_out_tick;  // Activation::sqout_tick, the path's own squeeze-out
    std::vector<FarPhrase> phrases;
};

// The far list for every activation of `path`, read off what the search
// stored on it (sp_end_steps) and the song's own phrase chords. A squeeze-in
// is listed when after_sp_end holds for it and its gap is no more than
// `reach_ms`. An activation with no stored steps lists nothing.
std::vector<FarActivation> far_squeezes(const Song& song, const Path& path, double reach_ms);

// The command's JSON for one path's far list.
nlohmann::json far_json(const std::vector<FarActivation>& acts);

// How hydra_replay writes a JSON answer: to `out`, or to stdout when it is
// empty, pretty-printed when asked. The same alias replay_find.h declares.
using EmitJson = std::function<void(const nlohmann::json&, const std::string& out, bool pretty)>;

// The `far-squeezes` command: reads its own flags from `args` (args[1] is
// "far-squeezes"), analyzes the chart at the app's default settings, and
// writes the chosen path's far list through `emit`. Returns the exit code: 0
// when it ran, 2 for a bad argument. Throws what analyze_chart_file throws,
// and when --index names no path.
int run_far(const std::vector<std::string>& args, const EmitJson& emit);

// The usage lines for `far-squeezes`.
const char* far_usage();

}  // namespace hydra

#endif  // HYDRA_TOOLS_REPLAY_FAR_H
