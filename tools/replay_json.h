// The JSON shapes hydra_replay writes and reads: the "paths" array of a `dump`
// or `target` file, one score split, and the windows read back out of a path.
//
// Only hydra_replay and tests/test_replay use them, so they live beside the
// tool. In core/replay.h they would pull the whole JSON library into every
// file that includes the replay, the Preview's among them.

#ifndef HYDRA_TOOLS_REPLAY_JSON_H
#define HYDRA_TOOLS_REPLAY_JSON_H

#include <optional>
#include <vector>

#include "json.hpp"

#include "core/replay.h"
#include "parse/song.h"
#include "search/pather.h"  // search_target, the passed-over list of a typed path
#include "store/record_store.h"  // ChartTimingMeta

namespace hydra {

// The same windows as windows_for_path, read out of a `dump` or `target` JSON
// file instead of a live record. `path` is one entry of that file's top-level
// "paths" array; each of its "activations" carries act_tick, deact_tick,
// sqout_tick (-1 or absent when there is none, or in a dump from before v6),
// and a "sqinouts" list whose SqOut entry holds the squeeze-out's offset in
// ms. A window with an offset but no sqout_tick must go through
// resolve_window_sqout before it is replayed.
//
// This exists because the other way to hand a path to `hydra_replay score` is
// to retype it as an --acts string, where the squeeze-out offset is optional.
// Without the offset the squeezed phrase note is doubled as if it were still
// inside Star Power, so the score comes out high. Reading the file keeps
// every field.
//
// Throws std::runtime_error when the JSON is not that shape: no "activations"
// array, an activation missing act_tick or deact_tick, or a deact_tick of -1,
// which is how a dump writes "this record has no deactivation node" and means
// the path cannot be replayed faithfully.
std::vector<ReplayWindow> windows_from_json(const nlohmann::json& path);

// A typed or dumped window list priced as `hydra_replay score` prices it.
// Neither form says which fills the path passed over, so when
// passed_fill_note_pays_plain says the rule `settings` names charges them,
// the list is the engine's own: passed_fill_ticks of the best path
// search_target finds for the same windows (pinned_windows). `result` is then
// empty when no path realizes the windows, and `found` says which window
// broke. Under a rule that charges nothing, no search runs and `result`
// replays the windows with no list.
struct WindowScore {
    TargetResult found;
    std::vector<int64_t> passed_fills;
    std::optional<ReplayResult> result;
};
WindowScore score_windows(const Song& song, const SearchSettings& settings,
                          const std::vector<ReplayWindow>& windows);

// One score split as JSON, one key per kReplayScoreFields entry. The dump's
// per-path "score" object and the `score` command's totals both use it.
nlohmann::json score_json(const ReplayScore& s);

// The "paths" array of a hydra_replay dump: one object per path in `all`, in
// order, with the score split and every activation's ticks, SP end as played,
// SP meter and bar arrivals, skips, chord and squeezes. windows_from_json
// reads one element of it back.
nlohmann::json paths_json(const std::vector<const Path*>& all, const SongTiming& timing);

// The "result" object `dump` and `target` print: the record's best score and
// best path. The score is HydraRecord::optimal_score's and the path is
// RecordRow::best_path_text's, so a record with no paths has none: "score"
// is null and "bestpath" is "", the way hydra_batch prints "-".
nlohmann::json result_json(const HydraRecord& rec);

// One gem of a chord's "notes" list, as `hydra_replay score` writes it.
nlohmann::json replay_note_json(const ReplayNote& note);

// The build of the code that writes these files: the compile date and time of
// replay_json.cpp. CMake stamps no git hash today, so there is none to add.
// A build that changed only replay.cpp keeps the older stamp: it tells builds
// apart by that file, not by every source. `hydra_replay dump` writes it as
// "hydra_replay_build".
const char* replay_build();

// "song_length_ms" for a chart whose metadata is `meta`: Hydra's one song end,
// app::song_length_ms (D255), or null when it gives none.
nlohmann::json song_length_json(const store::ChartTimingMeta& meta, const Song& song);

}  // namespace hydra

#endif  // HYDRA_TOOLS_REPLAY_JSON_H
