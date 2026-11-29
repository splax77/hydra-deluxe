// Starting the game and the programs beside it, for ch_start and ch_stop.
//
// launch.cpp starts a program minimized and not active, so the user's window
// stays in front (Safety rule S6 on docs/agents/clone-hero-mcp.md).
// foreground.cpp counts how often the game's window came to the front anyway;
// the count is information only. ch_machine's recorder_link.cpp starts and
// ends the machine recorder, ch_machine.exe (Safety rule S2).
//
// Port of the launch half of tools/ch_mcp/bot_run.py and of foreground.py
// (task NP-CH1-H1).

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"
#include "quiet.h"
#include "recorder_link.h"
#include "session.h"
#include "waits.h"

namespace ch_host {

class ForegroundLockHold;

// A program this host started. Closing it does not end the program.
struct Started {
    unsigned long pid = 0;
    void* process = nullptr;  // the process handle, owned
    Started();
    Started(const Started&) = delete;
    Started& operator=(const Started&) = delete;
    Started(Started&& other) noexcept;
    Started& operator=(Started&& other) noexcept;
    ~Started();

    bool running() const;
    // Resume the main thread of a program started suspended, then start the
    // wait that releases the foreground lock (see start_minimized). Throws
    // std::runtime_error when it was not started suspended, was already
    // resumed, or Windows refuses.
    void resume();

    // Whether this start's foreground lock is still held: taken before the
    // start and not yet released.
    bool foreground_lock_held() const;
    // How the lock's release wait ended (ready when the program showed its
    // window or ended, capped when FOREGROUND_LOCK_CAP_S ended it); nullopt
    // while the lock is held, or when the lock was never taken.
    std::optional<WaitResult> foreground_lock_release() const;
    // Whether the lock call before the start succeeded (it fails when this
    // host is not the foreground process).
    bool foreground_lock_taken = false;

    void* thread = nullptr;  // the main thread's handle, owned, kept only for a suspended start
    std::unique_ptr<ForegroundLockHold> lock_hold;  // the release wait, once it runs
};

// Start `command` (the program, then its arguments) in the program's own
// folder, its window minimized and not active (SW_SHOWMINNOACTIVE). Its stdin
// and stdout go to NUL: the host's own stdin and stdout are the MCP channel.
// `suspended` starts the main thread suspended. Throws std::runtime_error
// naming the command when Windows refuses.
//
// A minimized start alone does not keep the window out of the front: a
// process started by the foreground process may set the foreground window
// (SetForegroundWindow, Remarks, on Microsoft Learn). So before the start,
// when this host is the foreground process, it locks the foreground
// (LockSetForegroundWindow with LSFW_LOCK), which no process can pass while it
// holds. A lock left in place would keep every program on the machine out of
// the front until the user's next ALT press or click (LockSetForegroundWindow,
// Remarks), so a thread of the Started releases it (LSFW_UNLOCK) once the
// program has a visible top-level window (main_window), or has ended, or at
// FOREGROUND_LOCK_CAP_S, whichever comes first. For a suspended start that
// wait begins at resume(); until then the lock holds, and a Started dropped
// before its resume releases it. When this host is not the foreground process
// the lock call fails, and the program it starts has no right inherited from
// it either.
Started start_minimized(const std::vector<std::string>& command, bool suspended = false);

// ---- The human launch (port of tools/ch_mcp/bot_run.py's launch_human) ----

// The `state` words of the launch agent's arm and status replies
// (tools/ch_mcp/agent/launch.ts). Idle means the agent holds no arm, which
// after an arm reply is a fault.
inline constexpr const char* kLaunchIdle = "idle";
inline constexpr const char* kLaunchWaiting = "waiting";
inline constexpr const char* kLaunchPatched = "patched";
inline constexpr const char* kLaunchRefused = "refused";
// launch_patch.json's `launch` value this host builds: start the game
// suspended, then resume its main thread.
inline constexpr const char* kLaunchSuspended = "suspended";
// ch_status's loader line and its three words.
inline constexpr const char* kLoaderLine = "loader ran after patch: ";
inline constexpr const char* kLoaderYes = "yes";
inline constexpr const char* kLoaderNo = "no";
inline constexpr const char* kLoaderNotYet = "not yet";

// A human launch that failed or was refused. Its text says what happened to
// the game (killed, or never started).
class LaunchFailed : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A game started for a human player, with the launch agent still attached.
struct HumanLaunch {
    Started game;
    std::unique_ptr<LiveSession> agent;
    nlohmann::json patch;  // launch_patch.json, whole, as the arm sent it
    std::string form;      // launch_patch.json's `launch`
    // The speed the agent says it set (its speed part's `after`); nullopt
    // when the launch asked for none.
    std::optional<long long> song_speed;
    bool hold = false;  // the arm asked the agent to hold the song at its first frame
};

// launch_patch.json at `path`, with its `launch` form checked. Throws
// LaunchFailed naming the file and what is wrong; nothing was started then.
nlohmann::json read_launch_patch(const std::string& path);

// Start `command` for a human player, in the order the Python's launch_human
// keeps: start it suspended and minimized, attach the launch agent at
// `agent_path` by process id, send arm with the whole `patch`, resume the main
// thread once the arm reply has come, then ask for the status every
// LAUNCH_POLL_S until it says patched (and, with `song_speed`, until the agent
// says the speed is set). The caps are LAUNCH_ATTACH_CAP_S, LAUNCH_ARM_CAP_S
// and LAUNCH_PATCH_CAP_S (from the resume). A refusal, a failure or a cap
// kills the game, detaches the agent and throws LaunchFailed naming it. Each
// step's line goes to `out`; the agent's log goes to `log_path`.
HumanLaunch launch_human(const std::vector<std::string>& command, const std::string& agent_path,
                         const nlohmann::json& patch, const std::string& log_path,
                         std::optional<long long> song_speed, bool hold,
                         const std::function<void(const std::string&)>& out);

// Whether the game's command-line loader ran after the patch: kLoaderYes when
// it ran and read the patch's `write` bytes at its first run, kLoaderNo when
// it read other bytes, kLoaderNotYet when it has not run.
std::string loader_ran(const nlohmann::json& status, const nlohmann::json& patch);
// The launch agent's status reply as reply lines, ending with the loader line.
std::vector<std::string> launch_status_lines(const nlohmann::json& status, const nlohmann::json& patch);
// Ask the launch agent for its status under `cap` and return
// launch_status_lines of it, with a warning after a kLoaderNo, or the one
// line naming the failure.
std::vector<std::string> request_launch_status(HumanLaunch& launch, const Cap& cap);

// ---- The hold (port of bot_run.py's hold_state, request_release, hold_line) ----

// The `state` words of the launch agent's hold part (launch_core.ts, HoldStatus).
inline constexpr const char* kHoldArmed = "armed";
inline constexpr const char* kHoldHeld = "held";
inline constexpr const char* kHoldReleasing = "releasing";
inline constexpr const char* kHoldReleased = "released";
inline constexpr const char* kHoldRefused = "refused";

// The hold part of the launch agent's status, asked under `cap`, or nullopt
// when the launch armed no hold. Throws ReadFailed as the request does, and
// LaunchFailed when an armed hold's status has no hold part.
std::optional<nlohmann::json> hold_state(HumanLaunch& launch, const Cap& cap);
// Ask the launch agent to let a held song go, under `cap`: its reply, whose
// `released` says whether the request was taken. The agent lets go at the next
// GameManager.Update entry; hold_state then says released. Throws ReadFailed
// as the request does.
nlohmann::json request_release(HumanLaunch& launch, const Cap& cap);
// The reply line for the launch agent's hold part.
std::string hold_line(const nlohmann::json& hold);

// The window of process `pid` that Windows shows the user (visible, top
// level, not owned), or nullptr when it has none yet.
void* main_window(unsigned long pid);

// Counts the times the window of process `pid` came to the front. A thread
// of its own reads the front window every FOREGROUND_POLL_S (run_limits.json)
// from construction to stop() (foreground.cpp). It only reads; it never
// changes which window is in front.
class ForegroundWatch {
public:
    explicit ForegroundWatch(unsigned long pid);
    ~ForegroundWatch();
    ForegroundWatch(const ForegroundWatch&) = delete;
    ForegroundWatch& operator=(const ForegroundWatch&) = delete;

    // Stop counting; the count is final once this returns.
    void stop();
    bool running() const;
    // "foreground went to the game N times" for ch_status and ch_stop, with
    // "so far" while it runs and the seconds of each time on a second line.
    // Information only (S6).
    std::string line() const;
    int count() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

// The machine recorder beside a run is ch_machine::RecorderLink
// (tools/ch_machine/recorder_link.h), and the quiet check ch_start runs first
// is ch_machine::quiet_report (tools/ch_machine/quiet.h).
using ch_machine::QuietReport;
using ch_machine::RecorderLink;

}  // namespace ch_host
