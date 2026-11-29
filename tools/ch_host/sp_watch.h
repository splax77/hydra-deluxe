// The Star Power watch's rows and the questions the tools ask of them,
// ported from tools/ch_mcp/sp_tools.py (removed; git show b205e16ed:tools/ch_mcp/sp_tools.py) and the parts of
// tools/ch_probe/experiments/sp_watch.py (removed; git show b205e16ed:tools/ch_probe/experiments/sp_watch.py) and sp_compare.py (removed; git show b205e16ed:tools/ch_probe/experiments/sp_compare.py) those tools call.
//
// A row is one read of the engine's Star Power fields (GameMemory::sp_read),
// with the wall time it was read at. The watch writes a row only when a field
// changed, so a gap between rows is a stretch with no change. The host prints
// the game's fields as read and compares nothing with Hydra (plan task H2);
// "ready" is the game's own half field against its own meter field (row
// B-O24). ch_sp_compare hands the comparison to hydra_replay ch-sp-compare.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "game_memory.h"

namespace ch_host::sp {

// One watch row: every column the Python's watch wrote (WATCH_COLUMNS in
// tools/ch_probe/experiments/overlay_logs.py (removed; git show b205e16ed:tools/ch_probe/experiments/overlay_logs.py)). Each field carries the CSV
// column it is written under; the width in the name is the width
// GameMemory::sp_read reads.
struct WatchRow {
    double wall_s = 0;              // wall_s: when the row was read
    double clock_s = 0;             // clock_s
    std::uint32_t score = 0;        // score
    std::uint32_t amount_u32 = 0;   // sp_amount_u32
    std::uint64_t amount = 0;       // sp_amount_u64
    std::uint32_t max_u32 = 0;      // sp_max_u32
    std::uint64_t max = 0;          // sp_max_u64
    // sp_half_u64: the game's own half of the meter. Watch files written
    // before the field was read lack the column, and load with none here.
    std::optional<std::uint64_t> half;
    std::uint32_t active = 0;       // sp_active_byte
    std::uint32_t active_u32 = 0;   // sp_active_u32
    std::uint32_t mult_byte = 0;    // sp_mult_byte
    std::uint32_t multiplier = 0;   // sp_mult_u32, the width the Python's lines print
    double end_s = 0;               // sp_end_s
    std::uint32_t overflow = 0;     // sp_overflow_u32
    double round_start_s = 0;       // round_start_s
    // audio_s, raw_s and corr_s: the clock object's fields, NaN when the walk
    // to it found nothing. Watch files written before they were read lack
    // the columns, and load as NaN here.
    double audio_s = 0;
    double raw_s = 0;
    double corr_s = 0;
};

// The columns the watch writes, in order, and load_watch_rows reads.
const std::vector<std::string>& watch_columns();

// The watch file's header line, without the line end.
std::string watch_header();

// A read as a row at wall time `wall_s`.
WatchRow row_of(double wall_s, const SpRead& read);

// Whether two rows would write the same CSV cells apart from the wall time,
// as sp_watch.logged_values compared them (so a NaN equals itself): the watch
// writes a new row only when this is false.
bool same_fields(const WatchRow& a, const WatchRow& b);

// One row as the CSV line the watch writes, without the line end.
std::string csv_line(const WatchRow& row);

// A watch CSV's rows. Throws std::runtime_error naming the file when it
// cannot be read, lacks a column other than sp_half_u64 and the three clock
// object columns, or a cell is not a number.
std::vector<WatchRow> load_watch_rows(const std::string& path);

// Whether the row's meter has reached the game's own half, the comparison the
// game's can-activate test makes (SP-16 in docs/clone-hero/05-star-power.md).
// False with no half column.
bool game_ready(const WatchRow& row);

// Whether the row has the Star Power flag set.
bool is_active(const WatchRow& row);

// A time in ms as the lines print it: one decimal and " ms".
std::string format_ms(double ms);

// One activation as the rows show it: a run of rows with the flag set,
// entered from a row with it clear, or already set at the first row.
struct Activation {
    int number = 0;                  // app::activation_number of its place, in the order the game made them
    std::size_t flip_row = 0;        // the first row with the flag set
    std::optional<std::size_t> drop_row;  // the first row after it with the flag clear
};
std::vector<Activation> find_activations(const std::vector<WatchRow>& rows);
// The activations whose flip row's clock lies in [start_ms, end_ms].
std::vector<Activation> flips_between(const std::vector<WatchRow>& rows, double start_ms, double end_ms);

// One step up of the amount from one row to the next.
struct Rise {
    double ms = 0;  // the clock of the row the new amount shows on
    std::uint64_t before = 0;
    std::uint64_t after = 0;
};
std::vector<Rise> phrase_rises(const std::vector<WatchRow>& rows);

// The gaps in wall time between consecutive rows longer than `gap_ms` (one of
// exactly `gap_ms` does not count). With `song_end_ms`, a gap counts only
// when both its rows' clocks are at or below it (D255).
struct GapSummary {
    int count = 0;
    double longest_ms = 0;  // meaningful only when count > 0
    double from_ms = 0;     // the clock of the row before the first gap
    double to_ms = 0;       // the clock of the row after the last gap
};
GapSummary gap_summary(const std::vector<WatchRow>& rows, double gap_ms, std::optional<long long> song_end_ms);

// The first row with the flag clear whose amount has reached the game's half.
std::optional<std::size_t> first_ready(const std::vector<WatchRow>& rows);

// The text the tools print. sp_lines is ch_sp's read; activation_line is one
// activation; gap_line is the status's gap line at `gap_ms`; between_lines is
// ch_sp_between's reply after its first line.
std::vector<std::string> sp_lines(const WatchRow& row);
std::string activation_line(const std::vector<WatchRow>& rows, const Activation& act);
std::string gap_line(const std::vector<WatchRow>& rows, double gap_ms, std::optional<long long> song_end_ms);
std::vector<std::string> between_lines(const std::vector<WatchRow>& rows, double start_ms, double end_ms);
// ch_sp_watch_status's activation and rise lines from `since_ms` on.
std::vector<std::string> since_lines(const std::vector<WatchRow>& rows, double since_ms);

// Why the clock stopped, ported from live.StoppedCheck: the clock fell back
// by more than JUMP_BACK_S, or held still for over STALL_S once it had moved
// (run_limits.json). The stall counts only after the first move, so a watch
// started on a held song does not end while it waits for the release.
class StoppedCheck {
public:
    StoppedCheck(double raw_s, double now_s, double stall_s, double jump_back_s);
    // nullopt while the song plays; the reason in words once it stopped.
    std::optional<std::string> check(double raw_s, double now_s);

private:
    double last_raw_s_;
    double last_move_s_;
    bool moved_ = false;
    double stall_s_;
    double jump_back_s_;
};

// The engine search a run's watch uses: the live engine's address, or a
// GameMemoryError when it finds none. ch_run_chart passes the attached
// engine for a held song, whose clock stands still.
using EngineSearch = std::function<std::uint64_t()>;

// What watch_for_run started: the engine's address and the watch's CSV line,
// or no engine and why the watch failed.
struct RunWatch {
    std::optional<std::uint64_t> engine;
    std::string text;
};

// Start the watch for ch_run_chart with `find_engine` as its search and wait
// for that search, so the auto-player uses the same engine; ported from
// SpTools.watch_for_run in tools/ch_mcp/sp_tools.py (removed; git show b205e16ed:tools/ch_mcp/sp_tools.py). `cap_s` is the watch's
// run cap. The wait ends when the search does; its cap is
// ENGINE_SEARCH_CAP_S plus READ_CAP_S (run_limits.json). `song_end_ms` is the
// song's end for the gap line; with none the open run's length is used.
RunWatch watch_for_run(double cap_s, EngineSearch find_engine, std::optional<long long> song_end_ms);

// Tell the Star Power watch to stop, then return how it ended and its CSV:
// ch_sp_watch_stop's reply. ch_run_chart calls it when a part after the watch
// fails, as the Python's ch_run_chart called ch_sp_watch_stop.
std::string watch_stop();

}  // namespace ch_host::sp
