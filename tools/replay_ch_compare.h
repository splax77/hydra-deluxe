// hydra_replay ch-compare, ch-sp-compare and ch-hit-report: a Clone Hero run
// folder read beside Hydra's own answers for the same chart and path.
//
// Each command reads files a run wrote raw (the game's stats file, the kit's
// press log, the Star Power watch, the hit and miss traces) and files
// hydra_replay itself wrote (score and schedule), and prints what they hold
// side by side. The game's values are read as the files hold them. Hydra's
// values are the engine's, carried in the score and schedule files their
// writers in tools/replay.cpp and tools/replay_schedule.cpp fill from the
// engine's owners. Nothing here works a game rule out.
//
// What decides a pass is D354 item 6 in docs/audit/2026-10-03-fix-decisions.md;
// which chord a Star Power flag belongs to is D354 item 4. Activations and
// paths are numbered from 1 (D354 item 5).

#ifndef HYDRA_TOOLS_REPLAY_CH_COMPARE_H
#define HYDRA_TOOLS_REPLAY_CH_COMPARE_H

#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace hydra::ch_compare {

// One CSV file the run wrote: its header and its rows, each cell as the file
// holds it. Throws std::runtime_error when the file cannot be read or a row
// has a different number of cells from the header.
struct CsvTable {
    std::string path;
    std::vector<std::string> header;
    std::vector<std::vector<std::string>> rows;
    // The position of a header column; throws naming the file when it has none.
    size_t column(const std::string& name) const;
};
CsvTable read_csv(const std::string& path);

// One row of the press log: the chord it was sent for (the schedule's chord
// index), the song time the game judged it at as the kit agent recorded it
// (judged_ms; unset when the row has none) and the frame it went down on
// (down_frame; unset when the row has none).
struct LoggedPress {
    int chord = 0;
    std::optional<double> judged_ms;
    std::optional<long long> down_frame;
};
std::vector<LoggedPress> read_press_log(const std::string& path);

// The earliest judged time of each chord's presses, by chord index, in chord
// order. A chord whose rows carry no judged time has no entry: no flag can
// belong to it.
struct FirstPress {
    int chord = 0;
    double ms = 0.0;
};
std::vector<FirstPress> first_presses(const std::vector<LoggedPress>& presses);

// The earliest time each chord's presses were planned to be judged at, by
// chord index, in chord order, read from the `presses` list of the schedule
// at `schedule_path`: a press's own judge target, or for a press with no aim
// the front of its band (tools/replay_schedule.h says what each field means).
// ch-sp-compare reads these when no press log is given. Throws, naming the
// file, for a press that names a chord the file does not hold or lacks a
// field it reads.
std::vector<FirstPress> planned_first_presses(const std::string& schedule_path);

// One of Hydra's activations as the score file holds it (tools/replay.cpp
// writes it from the engine): its activation tick and deactivation node, and
// the index of the score's chord at that tick, unset when no chord of the
// score sits there. `number` is app::activation_number of its place.
struct HydraActivation {
    int number = 0;
    long long act_tick = 0;
    std::optional<int> chord;
    double deact_ms = 0.0;
};
// The score file's activations, in order. Throws naming the file for a field
// it lacks.
std::vector<HydraActivation> score_activations(const std::string& score_path);

// The chord a game event at `at_ms` belongs to: the latest chord, in chart
// order, whose first press is at or before the event (D354 item 4). Unset when
// no chord was pressed at or before it. `firsts` is first_presses' answer.
std::optional<FirstPress> landing_chord(const std::vector<FirstPress>& firsts, double at_ms);

// A run of Star Power watch rows with the flag set: the first row with it set,
// entered from a row with it clear (or the watch's first row), and the first
// row after it with the flag clear, unset when it never cleared. `number` is
// app::activation_number (app/activation_number.h) of its place in the order the game
// made them, so it reads the way Hydra numbers its own activations.
struct GameActivation {
    int number = 0;
    size_t flip_row = 0;
    std::optional<size_t> drop_row;
};
// The watch's flag column, read the way the watch writes it (sp_active_byte).
std::vector<GameActivation> game_activations(const CsvTable& watch);
// A watch row's song clock in ms (its clock_s column).
double watch_clock_ms(const CsvTable& watch, size_t row);

// The number a run tool's line gives the path at `index` of a dump's "paths"
// array: counted from 1, the user's answer 4 of the CH1 plan
// (docs/plans/2026-11-28-clone-hero-in-cpp.md, "path 1").
int path_number(int index);

// The word a clue line gives after "(clue): ": whether the game's count
// equals Hydra's, or that the run folder cannot say. A clue decides nothing
// (D354 item 6), so these words are its own, not a pass or a fail, and not
// the fill page's row statuses (app/fill_report.h) either.
inline constexpr const char* kClueSame = "equal";
inline constexpr const char* kClueDiffers = "differs";
inline constexpr const char* kClueUnknown = "unknown";

// The commands. `args` is the whole command line (args[1] is the command).
// Each writes its report to `out` and returns the exit code: ch-compare 0 for
// a pass and 1 for a fail; the others 0 once the report printed, whatever it
// holds. All of them return 2 for a bad argument or a file that could not be
// read, with the reason as the last line. ch-sp-compare's first line names
// which press times it used: the press log's judged times, or the schedule's
// planned ones when no press log is given.
int run_ch_compare(const std::vector<std::string>& args, std::ostream& out);
int run_ch_sp_compare(const std::vector<std::string>& args, std::ostream& out);
int run_ch_hit_report(const std::vector<std::string>& args, std::ostream& out);
// A note trace's counts against the note window (ch_host's ch_notes prints
// them): how many calls from --since on have a note within the window, and
// how many notes have no call within it. The notes are a probe song's
// manifest (--manifest) or a `hydra_replay score` file's chords (--score).
int run_ch_note_counts(const std::vector<std::string>& args, std::ostream& out);

const char* ch_compare_usage();

}  // namespace hydra::ch_compare

#endif  // HYDRA_TOOLS_REPLAY_CH_COMPARE_H
