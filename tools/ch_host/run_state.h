// The one place a tool file of ch_host.exe reads the open run's state.
//
// A run is the game ch_start launched (or a game the host adopted from a
// marker), with its backup, its session folder and its song. ch_start and
// ch_stop (run_state.cpp) are the only writers; every other tool file reads
// through the functions below and adds its clean-up with add_stop_hook.
//
// Every function here takes the run's lock itself, so a caller never holds it.
//
// Port of the run half of tools/ch_mcp/game_tools.py (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)'s GameTools (task
// NP-CH1-H1).

#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <utility>
#include <string>
#include <vector>

#include "game_files.h"

namespace ch_host {
struct HumanLaunch;  // launch.h
}

namespace ch_host::run_state {

using Clock = std::chrono::steady_clock;

// Whether a game the host launched (or adopted) is open now.
bool launched();
// When the host launched the open run's game; nullopt when it did not start
// the game, or no run is open.
std::optional<Clock::time_point> launched_at();
// The open run's game pid; nullopt with no run.
std::optional<unsigned long> pid();
// The open run's session folder (the scratch folder that holds its logs and
// its recorder's files); nullopt with no run.
std::optional<std::string> session_dir();
// The length of the open run's song from `hydra_replay limits`, in ms;
// nullopt with no run or no song.
std::optional<long long> song_length_ms();
// The song speed the open run's launch set, in percent; nullopt with no run
// or when the launch set none.
std::optional<long long> song_speed();
// Whether the open run's launch armed the hold of its song at its first frame;
// false with no run. The hold's own state (held, released) is the launch
// agent's, read through its status.
bool song_held();

// The wall-time cap for a run of a song whose Hydra song end is `length_ms`:
// the song plus RUN_CAP_EXTRA_S (run_limits.json), or RUN_CAP_S when no end
// is known. Every run cap the host picks comes through here, the play
// message's too (play_message.cpp's read_play_limits). The length is taken as
// the fraction the schedule gives. Throws std::runtime_error when the limits
// file lacks the number it needs.
double cap_for_end(std::optional<double> length_ms);
// The same, read from the limits file at `run_limits`.
double cap_for_end(std::optional<double> length_ms, const std::string& run_limits);
// The same with the song's margin made of the run_limits.json entries named
// in `margins`, added in turn, in place of RUN_CAP_EXTRA_S. The note trace's
// song cap and wall cap come through here (trace_tools.cpp).
double cap_for_end(std::optional<double> length_ms, const std::string& run_limits,
                   const std::vector<std::string>& margins);

// Make sure the Rewired key is backed up before a tool changes anything the
// backup covers: the open run's backup when one exists, else a new one for
// the game the host did not start (adopted). Returns the reply lines it adds
// (none when a backup already existed). Throws std::runtime_error when the
// backup fails, so the caller changes nothing.
std::vector<std::string> ensure_backup();

// The backup folder ensure_backup made or the run holds; nullopt with none.
std::optional<std::string> backup_dir();

// The foreground watch's count line (launch.h's ForegroundWatch::line);
// nullopt when no watch runs, because the host did not start the game. It
// takes only the watch's own lock, never the run tools' lock, so a tool that
// holds its own lock (as ch_stop's stop hooks are run under the run tools'
// lock) may call it.
std::optional<std::string> foreground_line();

// Whether the open run's game is a human launch (launch.h's launch_human),
// whose launch agent stays attached; false for a bot launch, a menu launch,
// an adopted game or no run. ch_run_chart's builds record names the launch
// agent only then, as the Python's run_agent_paths did.
bool human_launch();
// Run `use` on the open run's human launch under the run tools' lock, and
// return true; return false, running nothing, when there is none. `use` must
// not call another function of this file, which takes the same lock.
// ch_run_chart reads and releases the hold through it (launch.h's hold_state
// and request_release).
bool with_human_launch(const std::function<void(HumanLaunch&)>& use);
// Send `line` to the open run's machine recorder (ch_machine's
// RecorderLink::send): nullopt when it went, or the line for the reply when
// the write failed or no recorder was started.
std::optional<std::string> tell_recorder(const std::string& line);
// The recorder's samples line (RecorderLink::samples_line), or the line
// saying none was started.
std::string recorder_samples_line();

// What ch_stop runs, before it closes the game, for one tool file's clean-up
// (the kit, a play session, a trace). It returns its reply lines. A hook that
// throws becomes one line naming its error, and the rest still run.
using StopHook = std::function<std::vector<std::string>()>;
// Add a hook; ch_stop runs every hook in the order they were added. `name`
// labels the hook's error line. Call it from a ToolFile's function.
void add_stop_hook(std::string name, StopHook hook);
// Run every hook in order and return their lines joined (run_state.cpp's
// ch_stop calls this; another file has no reason to).
std::vector<std::string> run_stop_hooks();

// ---- The writers: run_state.cpp's ch_start and ch_stop only. ----

// What ch_start records once the game is up.
struct Run {
    unsigned long pid = 0;
    std::optional<Clock::time_point> launched_at;  // nullopt for an adopted game
    std::string session_dir;
    std::string backup_dir;                        // empty until a backup exists
    std::optional<long long> song_length_ms;
    // scorestats.json's size and write time just before the launch; nullopt
    // when the file did not exist. ch_wait_stats waits for it to change.
    std::optional<std::pair<long long, long long>> stats_before;
    std::optional<std::string> song_folder;  // nullopt when the game opened at its menu
    // The song speed, in percent, the launch agent set in the game's memory;
    // nullopt when the launch set none (the game runs at its own speed).
    std::optional<long long> song_speed;
    // Whether the launch armed the launch agent's hold, which holds the song
    // at its first frame until a release (the human launch with hold).
    bool song_held = false;
};
// Record the open run, replacing none. Throws std::logic_error when one is open.
void open_run(Run run);
// Forget the open run; does nothing with none.
void close_run();
// A copy of the open run; nullopt with none.
std::optional<Run> current();
// How ensure_backup makes a backup when the run has none: run_state.cpp sets
// it once, at registration. Returns the new backup folder.
void set_backup_maker(std::function<std::string()> make);
// Hold `folder` as the backup of a game the host did not start, so ch_stop
// restores from it. A run opened later takes it as its own backup.
void adopt_backup(std::string folder);

// ---- ch_start's names and checks (run_state.cpp registers the tools) ----

// The game's program and process name, and the bot's default player.
inline constexpr const char* kGameExe = "C:\\Clone Hero\\1.1 june\\Clone Hero\\Clone Hero.exe";
inline constexpr const char* kProcessName = "Clone Hero.exe";
inline constexpr const char* kDefaultPlayer = "Drums,Expert";
inline constexpr const char* kProDrumsInstrument = "ProDrums";
// The machine recorder, beside ch_host.exe in the build folder.
inline constexpr const char* kRecorderExe = "ch_machine.exe";
// The marker under the temp folder that names an open backup, so the next
// worker adopts it when this one is killed, and the session folders' prefix.
inline constexpr const char* kOpenRunMarker = "ch_open_run.json";
inline constexpr const char* kSessionPrefix = "ch_live_";

struct StartRequest {
    std::optional<std::string> song_folder;  // absolute; none opens the menu
    std::string player = kDefaultPlayer;
    std::optional<std::string> profile;
    bool human = false;
    std::optional<long long> frame_multiplier;
    std::optional<long long> song_speed;
    // Arm the launch agent's hold at the song's first frame; only a human
    // launch with a song folder loads that agent, so only it holds.
    bool hold = true;
};

// The launch agent and the patch file the human launch loads.
std::string launch_agent_path();
std::string launch_patch_path();

// Why ch_start refuses `request` before it stops an open run, checks the
// machine, backs up or launches anything, or nullopt. With a song folder it
// fills `limits` from hydra_replay limits. It writes no file.
std::optional<std::string> start_refusal(const StartRequest& request, const std::string& documents_dir,
                                         std::optional<game_files::SongLimits>* limits);

// ch_start's quiet check (ch_machine::quiet_report): the refusal text for a
// machine that is not quiet, or nullopt with the report's lines put in
// `quiet_lines`. ch_start runs it after start_refusal and before the session
// folder, the backup or the launch.
std::optional<std::string> quiet_refusal(std::vector<std::string>* quiet_lines);

// The game's whole command line. With no song folder it gets no flags, the
// way the user starts it by hand.
std::vector<std::string> launch_command(const std::string& exe, const StartRequest& request);

}  // namespace ch_host::run_state
