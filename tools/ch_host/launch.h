// Starting the game and the programs beside it, for ch_start and ch_stop.
//
// launch.cpp starts a program minimized and not active, so the user's window
// stays in front (Safety rule S6 on docs/agents/clone-hero-mcp.md).
// foreground.cpp counts how often the game's window came to the front anyway;
// the count is information only. recorder_link.cpp starts and ends the
// machine recorder, ch_machine.exe (Safety rule S2).
//
// Port of the launch half of tools/ch_mcp/bot_run.py, of foreground.py and of
// recorder_link.py (task NP-CH1-H1).

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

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

// The machine recorder beside a run (recorder_link.cpp). One at a time.
class RecorderLink {
public:
    RecorderLink();
    ~RecorderLink();

    // Start ch_machine.exe on a new folder machine-N under `session_dir`, not
    // waiting for it. One still running is stopped first. Returns the lines
    // for the reply; throws what the start threw.
    std::vector<std::string> start(const std::string& session_dir, unsigned long worker_pid,
                                   double run_cap_s);
    // Write one line to the recorder's stdin; the reply line when that failed.
    std::optional<std::string> send(const std::string& line);
    bool running() const;
    // Close its stdin, wait RECORDER_EXIT_CAP_S, then terminate it and wait
    // once more. The reply line, or nullopt when there was none.
    std::optional<std::string> stop();
    // The recorder's state, for ch_status and ch_open_items.
    std::string line() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

// The quiet check is R1's library (tools/ch_host/quiet.cpp on claude/ch1-r1),
// not written yet. This declaration is what ch_start calls; R1's header
// replaces it when it lands.
struct QuietReport {
    bool quiet = false;
    std::vector<std::string> lines;  // the report's lines, put first in the reply
    std::string refusal;             // the refusal text when not quiet
};
QuietReport quiet_report();

}  // namespace ch_host
