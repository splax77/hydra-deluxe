// The one reader and writer of Clone Hero's own files and its Rewired
// registry key (Safety rules S1, S3 and S4 on docs/agents/clone-hero-mcp.md).
//
// No file in the game's folders is backed up, restored, moved or deleted.
// The only file written is settings.ini, and only the value of one line of
// its [game] section at a time. The registry key is exported into a backup
// folder before a run and put back after it.
//
// Port of tools/ch_mcp/game_files.py (removed; git show b205e16ed:tools/ch_mcp/game_files.py) (task NP-CH1-H1).

#pragma once

#include <functional>
#include <optional>
#include <utility>
#include <stdexcept>
#include <string>
#include <vector>

#include "waits.h"

namespace ch_host::game_files {

// The game's names. Names, not numbers: run_limits.json holds the numbers.
inline constexpr const char* kSettings = "settings.ini";
inline constexpr const char* kScorestats = "scorestats.json";
inline constexpr const char* kGameSection = "game";
inline constexpr const char* kVideoSection = "video";
inline constexpr const char* kPauseOnFocusLost = "pause_on_focus_lost";
inline constexpr const char* kPauseOnFocusLostRunValue = "0";
inline constexpr const char* kFrameMultiplier = "simulated_frame_multiplier";
inline constexpr const char* kFramerate = "framerate";
inline constexpr const char* kVsync = "vsync";
inline constexpr const char* kVsyncOff = "0";
inline constexpr const char* kSongIni = "song.ini";
inline constexpr const char* kSongSection = "song";
inline constexpr const char* kSongTitleKey = "name";

// Where Rewired saves the bindings. The key has a dot in "Inc.".
inline constexpr const char* kRegistryKey = "HKCU\\Software\\srylain Inc.\\Clone Hero";
inline constexpr const char* kRegistryBackup = "rewired.reg";
inline constexpr const char* kRegistryCheckSuffix = ".check";
inline constexpr const char* kAfterRunSuffix = ".after-run";
inline constexpr const char* kRegistryLineName = "rewired registry";
inline constexpr const char* kBackupPrefix = "backup-";
inline constexpr const char* kBackupManifest = "backup.json";

// No single `key = value` line for the key in the section.
struct SettingNotFound : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The registry key could not be put back. `name` is its backup entry's name.
struct RestoreError : std::runtime_error {
    RestoreError(std::string entry, const std::string& error);
    std::string name;
};

// The value of the one `key = value` line in [game], spacing stripped.
// Throws SettingNotFound for none or several, std::runtime_error when the
// file cannot be read.
std::string get_game_setting(const std::string& path, const std::string& key);
// The same for [video], but nullopt when the section has no such line.
std::optional<std::string> get_video_setting(const std::string& path, const std::string& key);
// Rewrite the value of the one `key = value` line in [game]. Every other byte
// of the file stays as it was, the line's own spacing and ending included.
void set_game_setting(const std::string& path, const std::string& key, const std::string& value);

// Replace the title in a song folder's song.ini with `title_for` of it. A
// title line with no title, or a file with no title line, gives `title_for`
// an empty string. Every title line in the song section changes, because the
// readers disagree on which of two wins. A file with no title line gets one,
// under its [song] header when it has one. Every other byte stays. Throws
// SettingNotFound when the file has no song section, std::runtime_error when
// it cannot be read or written. Port of tools/ch_mcp/game_files.py (removed; git show b205e16ed:tools/ch_mcp/game_files.py)'s
// set_song_title.
void set_song_title(const std::string& folder, const std::function<std::string(const std::string&)>& title_for);

// Why ch_start refuses to set the multiplier to `value`, or nullopt. A value
// outside the game's range (FRAME_MULTIPLIER_MIN and _MAX in run_limits.json),
// a settings.ini with no multiplier line, and one whose vsync line does not
// read kVsyncOff are refused. The file is only read.
std::optional<std::string> frame_multiplier_refusal(const std::string& settings_path, long long value);

// ch_start's one write to the game's files: settings.ini's pause line set to
// its run value and, with `frame_multiplier`, the multiplier's line. Nothing
// puts either back. Returns the reply's lines. A pause line that cannot be
// set is a line, and the run goes on; a multiplier line that cannot be set
// throws, so the launch stops rather than run at a multiplier nobody asked for.
std::vector<std::string> set_run_settings(const std::string& documents_dir,
                                          std::optional<long long> frame_multiplier);

// The frame settings as settings.ini holds them now: framerate and vsync from
// [video], the multiplier from [game]. A value that cannot be read is nullopt.
struct FrameSettings {
    std::optional<std::string> framerate;
    std::optional<std::string> vsync;
    std::optional<std::string> frame_multiplier;
};
FrameSettings frame_settings(const std::string& settings_path);

// The session folder's record of a start's frame settings.
inline constexpr const char* kFrameSettingsFile = "frame-settings.json";
// Write kFrameSettingsFile into `session_dir`: framerate and vsync read now,
// and the multiplier as `before` held it (read before set_run_settings) and
// as the file holds it now. Returns the one reply line saying what it holds.
// A record that cannot be written is that line, and the run goes on. The
// frame step a run really gets is measured on the frames, not taken from here.
std::string record_frame_settings(const std::string& session_dir, const std::string& settings_path,
                                  const FrameSettings& before);

// Runs reg.exe with the arguments after the program name; throws
// std::runtime_error naming the command when it exits non-zero, and when
// REG_CAP_S (run_limits.json) passes first.
using RegRunner = std::function<void(const std::vector<std::string>& args)>;
void run_reg(const std::vector<std::string>& args);

// What a program printed, its output and error in one, and the code it
// exited with.
struct ProgramRun {
    std::string said;
    unsigned long exit_code = 0;
};

// Run `program` with `args`, its output and error in one pipe and its input
// closed, under the run_limits.json cap named `cap_name`. Returns what it
// printed and its exit code, whatever the code. Throws std::runtime_error
// naming the command when it cannot start or the cap passes first (it is then
// terminated).
ProgramRun run_program_exit(const std::string& program, const std::vector<std::string>& args,
                            const std::string& cap_name);

// run_program_exit for a program whose non-zero exit is a failure: returns
// what it printed, and throws std::runtime_error naming the command, its exit
// code and its lines when it exits non-zero.
std::string run_program(const std::string& program, const std::vector<std::string>& args,
                        const std::string& cap_name);

// Wait for the process `process` (a process handle) to exit, under `cap`. It
// is wait_capped with the exit for its condition, woken by Windows the moment
// the process exits, so it ends then and not at a poll. Throws
// std::runtime_error when Windows will not watch the handle.
WaitResult wait_for_exit(void* process, const Cap& cap);

// Hydra's own program, beside ch_host.exe in the build folder.
inline constexpr const char* kReplayExe = "hydra_replay.exe";

// The song's facts, from `hydra_replay limits --song <folder>`. The host reads
// no chart: the notes file, Pro Drums, the id and the song end are Hydra's
// answers, and so are the game's speed limits.
struct SongLimits {
    long long min_speed_percent = 0;
    long long max_speed_percent = 0;
    long long normal_speed_percent = 0;
    std::string notes_file;
    bool pro_drums = false;
    std::string hyhash;
    std::optional<long long> song_length_ms;  // nullopt when Hydra finds no song end
};
// Throws std::runtime_error when hydra_replay fails, passes REPLAY_CAP_S, or
// prints no JSON with every field.
SongLimits song_limits(const std::string& song_folder);

// Why ch_start may not set `song_speed`, or nullopt. Only a human launch with
// a song folder loads the launch agent, the one thing that sets it, and the
// value must lie inside `limits`' range. `limits` is null with no song.
std::optional<std::string> song_speed_refusal(std::optional<long long> song_speed, bool human,
                                              bool has_song, const SongLimits* limits);

// Make a new dated folder under `backup_root`, export `key` into it as
// kRegistryBackup and write the manifest. No file is copied. Throws on any
// failure, so a failed backup stops the launch. Returns the folder.
std::string backup(const std::string& backup_root, const std::string& key = kRegistryKey,
                   const RegRunner& reg = run_reg);

// Put back the key the manifest of `backup_dir` names, and return its one
// line: "rewired registry: unchanged" or "rewired registry: restored".
// Throws RestoreError named kRegistryBackup when the key still differs after
// the import or reg.exe fails or passes its cap.
std::vector<std::string> restore_registry(const std::string& backup_dir,
                                          const RegRunner& reg = run_reg);

// A file's size and write time, or nullopt when it does not exist, so a
// change is seen even when the size stays.
std::optional<std::pair<long long, long long>> file_state(const std::string& path);

// ch_wait_stats' wait: up to `cap_s` seconds, polling every STATS_POLL_S
// (run_limits.json), for `scorestats_path` to differ from `before` and parse
// as JSON, then copy it into `out_dir` as scorestats-<song folder name>-<stamp>.json.
// Returns the copy, or nullopt when the cap passes first; `lines` gets what
// happened either way.
std::optional<std::string> wait_stats(const std::string& scorestats_path, const std::string& song_folder,
                                      const std::string& out_dir, double cap_s,
                                      const std::optional<std::pair<long long, long long>>& before,
                                      std::vector<std::string>& lines);

// ch_stats' reply: every field of a stats copy as `name: value` lines in the
// file's order, each player's record under its own heading.
std::string stats_text(const std::string& path);

// The last stats copy ch_wait_stats made, for ch_status; nullopt before the first.
std::optional<std::string> last_stats_copy();

}  // namespace ch_host::game_files
