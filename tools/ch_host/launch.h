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

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "quiet.h"
#include "recorder_link.h"

namespace ch_host {

// A program this host started. Closing it does not end the program.
struct Started {
    unsigned long pid = 0;
    void* process = nullptr;  // the process handle, owned
    Started() = default;
    Started(const Started&) = delete;
    Started& operator=(const Started&) = delete;
    Started(Started&& other) noexcept;
    Started& operator=(Started&& other) noexcept;
    ~Started();

    bool running() const;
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
// holds. The lock is left in place: Windows itself lifts it when the user
// presses ALT or clicks another window (LockSetForegroundWindow, Remarks).
// When this host is not the foreground process the lock call fails, and the
// program it starts has no right inherited from it either.
Started start_minimized(const std::vector<std::string>& command, bool suspended = false);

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
