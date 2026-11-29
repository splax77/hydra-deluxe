// The worker's end of the machine recorder (recorder.h): start it, tell it
// the game's pid and the engine's address, read how far it has got, and end
// it. The recorder owns its sample rate and its own cap.
//
// A recorder never harms a run, so nothing here waits except stop(), and
// nothing here throws: a start or a write that fails comes back as a line for
// the reply, and the run goes on. The caller holds its own lock around these
// calls, so the class takes none.

#ifndef CH_MACHINE_RECORDER_LINK_H
#define CH_MACHINE_RECORDER_LINK_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ch_machine {

// Each recording's folder under the session folder, numbered from 1.
inline constexpr const char* kFolderPrefix = "machine-";
// Where the recorder's standard output and error go, in its folder.
inline constexpr const char* kLogName = "recorder.log";

// What a reply says about a recorder that did not start.
std::string start_failed_line(const std::string& error);

// How far the samples file at `path` has got, with no wait.
std::string samples_text(const std::string& path);

class RecorderLink {
public:
    // `exit_cap_s` is run_limits.json's recorder_exit_cap_s.
    explicit RecorderLink(double exit_cap_s) : exit_cap_s_(exit_cap_s) {}
    ~RecorderLink();
    RecorderLink(const RecorderLink&) = delete;
    RecorderLink& operator=(const RecorderLink&) = delete;

    // Starts `recorder_exe` on a new folder under `session_dir`, not waiting
    // for it, with `run_cap_s` as the run cap it adds its own margin to and
    // `clock_offset` as the song clock's offset from the engine's address.
    // One still running is stopped first. Returns the lines for the reply; a
    // recorder that did not start is one line, and the run goes on.
    std::vector<std::string> start(const std::string& recorder_exe, const std::string& session_dir,
                                   uint32_t worker_pid, double run_cap_s, uint64_t clock_offset);

    // Writes `line` to the recorder's stdin. Returns empty, or the line for
    // the reply when the write failed.
    std::optional<std::string> send(const std::string& line);

    bool running() const;

    // Ends the recorder: closes its stdin on a thread, because a close waits
    // behind a write a hung reader never takes, waits exit_cap_s, then
    // terminates it. Returns the line for the reply, or empty when there was
    // no recorder to stop.
    std::optional<std::string> stop();

    // The recorder's state, for ch_status.
    std::string line() const;

    // How far the recording has got, read from its file with no wait.
    std::string samples_line() const;

    // The recorder's pid, or 0 with none held.
    uint32_t pid() const { return pid_; }
    const std::string& folder() const { return folder_; }

private:
    std::string exited_line() const;
    std::string wait_out();

    double exit_cap_s_;
    void* process_ = nullptr;  // HANDLE
    void* stdin_ = nullptr;    // HANDLE, the write end
    uint32_t pid_ = 0;
    std::string folder_;
    int count_ = 0;
    std::optional<std::string> said_;
};

}  // namespace ch_machine

#endif  // CH_MACHINE_RECORDER_LINK_H
