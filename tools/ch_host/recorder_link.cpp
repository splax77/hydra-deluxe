// See launch.h, RecorderLink. Port of tools/ch_mcp/recorder_link.py.
//
// A recorder never harms a run, so nothing here waits except stop(), and a
// write that fails comes back as a line for the reply. ch_machine.exe's
// arguments are the ones recorder_link.py gives machine_recorder.py; R1 owns
// ch_machine.exe and keeps them.

#include <windows.h>

#include <filesystem>
#include <stdexcept>
#include <thread>

#include "launch.h"
#include "waits.h"

namespace fs = std::filesystem;

namespace ch_host {

namespace {

constexpr const char* kLinePrefix = "machine recorder: ";
constexpr const char* kFolderPrefix = "machine-";
constexpr const char* kLogName = "recorder.log";
constexpr const wchar_t* kRecorderExe = L"ch_machine.exe";

fs::path exe_folder() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return fs::path(std::wstring(path, n)).parent_path();
}

std::string num(double v) {
    std::string s = std::to_string(v);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}

}  // namespace

struct RecorderLink::State {
    HANDLE process = nullptr;
    HANDLE stdin_write = nullptr;
    unsigned long pid = 0;
    std::string folder;
    int count = 0;
    std::optional<std::string> said;  // what became of the last recorder

    bool running() const { return process != nullptr && WaitForSingleObject(process, 0) == WAIT_TIMEOUT; }

    DWORD exit_code() const {
        DWORD code = 0;
        GetExitCodeProcess(process, &code);
        return code;
    }

    std::string exited_line() const {
        return std::string(kLinePrefix) + "exited by itself, pid " + std::to_string(pid) + ", exit code " +
               std::to_string(exit_code()) + ", folder " + folder + ", log " +
               (fs::u8path(folder) / kLogName).u8string();
    }

    void close_stdin() {
        if (stdin_write == nullptr) return;
        HANDLE pipe = stdin_write;
        stdin_write = nullptr;
        // A close waits behind a write a hung reader never takes, so it runs
        // on a thread of its own, as recorder_link.py does.
        std::thread([pipe] { CloseHandle(pipe); }).detach();
    }

    // Wait for the process to end, by wait_capped on RECORDER_EXIT_CAP_S.
    WaitResult wait_exit() const {
        // The watcher may outlive this call (it is detached at the cap), so
        // it holds its own copies of the waker and the process handle.
        auto waker = std::make_shared<Waker>();
        HANDLE h = nullptr;
        DuplicateHandle(GetCurrentProcess(), process, GetCurrentProcess(), &h, SYNCHRONIZE, FALSE, 0);
        std::thread watcher([h, waker] {
            WaitForSingleObject(h, INFINITE);
            CloseHandle(h);
            waker->wake();
        });
        HANDLE mine = process;
        WaitResult r = wait_capped(cap("RECORDER_EXIT_CAP_S"),
                                   [mine] { return WaitForSingleObject(mine, 0) == WAIT_OBJECT_0; }, waker.get());
        if (r.capped()) {
            watcher.detach();  // ends with the process, or with the worker
        } else {
            watcher.join();
        }
        return r;
    }
};

RecorderLink::RecorderLink() : state_(std::make_unique<State>()) {}

RecorderLink::~RecorderLink() { stop(); }

std::vector<std::string> RecorderLink::start(const std::string& session_dir, unsigned long worker_pid,
                                             double run_cap_s) {
    std::vector<std::string> lines;
    if (std::optional<std::string> stopped = stop()) lines.push_back(*stopped);
    State& s = *state_;
    s.said.reset();
    fs::path folder;
    // The recorder opens its files create-only, so the folder must be new.
    do {
        ++s.count;
        folder = fs::u8path(session_dir) / (kFolderPrefix + std::to_string(s.count));
    } while (fs::exists(folder));
    try {
        fs::create_directories(folder);
        SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
        HANDLE read_end = nullptr, write_end = nullptr;
        if (!CreatePipe(&read_end, &write_end, &inherit, 0)) throw std::runtime_error("no pipe for its stdin");
        SetHandleInformation(write_end, HANDLE_FLAG_INHERIT, 0);
        HANDLE log = CreateFileW((folder / kLogName).wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                                 CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (log == INVALID_HANDLE_VALUE) {
            CloseHandle(read_end);
            CloseHandle(write_end);
            throw std::runtime_error("could not open " + (folder / kLogName).u8string());
        }
        std::wstring line = L"\"" + (exe_folder() / kRecorderExe).wstring() + L"\" --out \"" + folder.wstring() +
                            L"\" --parent " + std::to_wstring(worker_pid) + L" --run-cap-s " +
                            fs::u8path(num(run_cap_s)).wstring();
        STARTUPINFOW si{};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = read_end;
        si.hStdOutput = log;
        si.hStdError = log;
        PROCESS_INFORMATION pi{};
        const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                       nullptr, &si, &pi);
        const DWORD error = ok ? 0 : GetLastError();
        CloseHandle(read_end);
        CloseHandle(log);
        if (!ok) {
            CloseHandle(write_end);
            throw std::runtime_error("Windows error " + std::to_string(error) + " starting ch_machine.exe");
        }
        CloseHandle(pi.hThread);
        s.process = pi.hProcess;
        s.pid = pi.dwProcessId;
        s.stdin_write = write_end;
    } catch (const std::exception& e) {
        s.said = std::string(kLinePrefix) + "not started (" + e.what() + "); the run goes on with no recording";
        throw;
    }
    s.folder = folder.u8string();
    lines.push_back(std::string(kLinePrefix) + "started, pid " + std::to_string(s.pid) + ", folder " + s.folder);
    return lines;
}

std::optional<std::string> RecorderLink::send(const std::string& line) {
    State& s = *state_;
    if (s.process == nullptr || s.stdin_write == nullptr) return std::nullopt;
    const std::string bytes = line + "\n";
    DWORD written = 0;
    if (!WriteFile(s.stdin_write, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
        written != bytes.size())
        return std::string(kLinePrefix) + "\"" + line + "\" not sent (Windows error " +
               std::to_string(GetLastError()) + "); the run goes on";
    return std::nullopt;
}

bool RecorderLink::running() const { return state_->running(); }

std::optional<std::string> RecorderLink::stop() {
    State& s = *state_;
    if (s.process == nullptr) return std::nullopt;
    const bool exited = !s.running();
    std::string said = exited ? s.exited_line() : std::string();
    s.close_stdin();
    if (!exited) {
        const std::string id = "pid " + std::to_string(s.pid);
        WaitResult first = s.wait_exit();
        if (!first.capped()) {
            said = std::string(kLinePrefix) + "stopped, " + id + ", exit code " + std::to_string(s.exit_code()) +
                   ", folder " + s.folder;
        } else {
            const std::string late = std::string(kLinePrefix) + id + " did not exit after its stdin closed: " +
                                     first.cap_line();
            if (!TerminateProcess(s.process, 1)) {
                said = late + "; terminating it failed (Windows error " + std::to_string(GetLastError()) + ")";
            } else if (s.wait_exit().capped()) {
                said = late + "; terminated, but it still runs " + num(first.cap.seconds) + " s later";
            } else {
                said = late + "; terminated, exit code " + std::to_string(s.exit_code()) + ", folder " + s.folder;
            }
        }
    }
    CloseHandle(s.process);
    s.process = nullptr;
    s.said = said;
    return said;
}

std::string RecorderLink::line() const {
    const State& s = *state_;
    if (s.process == nullptr) return s.said.value_or(std::string(kLinePrefix) + "none");
    if (s.running()) return std::string(kLinePrefix) + "running, pid " + std::to_string(s.pid);
    return s.exited_line();
}

}  // namespace ch_host
