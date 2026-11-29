#include "recorder_link.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <thread>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "recorder.h"

namespace ch_machine {

namespace {

const std::string kLinePrefix = "machine recorder: ";

std::string number(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

std::vector<std::string> split(const std::string& row, char sep) {
    std::vector<std::string> out;
    std::string cell;
    for (char c : row) {
        if (c == sep) {
            out.push_back(cell);
            cell.clear();
        } else if (c != '\r') {
            cell += c;
        }
    }
    out.push_back(cell);
    return out;
}

DWORD wait_ms(double seconds) { return static_cast<DWORD>(seconds * 1000); }

}  // namespace

std::string start_failed_line(const std::string& error) {
    return kLinePrefix + "not started (" + error + "); the run goes on with no recording";
}

std::string samples_text(const std::string& path) {
    std::string text;
    try {
        if (!hydra::file_exists_utf8(path)) return "no samples yet in " + path;
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        return "could not read " + path + ": " + e.what();
    }
    // The piece after the last newline is dropped, because the recorder may
    // be writing it now.
    std::vector<std::string> rows = split(text, '\n');
    rows.pop_back();
    if (rows.size() < 2) return "no samples yet in " + path;
    const std::vector<std::string> header = split(rows.front(), ',');
    const std::vector<std::string> last = split(rows.back(), ',');
    for (size_t i = 0; i < header.size(); ++i)
        if (header[i] == kWallColumn && i < last.size())
            return std::to_string(rows.size() - 1) + " samples so far, last at " + last[i];
    return std::to_string(rows.size() - 1) + " samples so far, but no " + kWallColumn + " in the last row of " + path;
}

RecorderLink::~RecorderLink() { stop(); }

std::vector<std::string> RecorderLink::start(const std::string& recorder_exe, const std::string& session_dir,
                                             uint32_t worker_pid, double run_cap_s, uint64_t clock_offset) {
    std::vector<std::string> lines;
    if (const auto stopped = stop()) lines.push_back(*stopped);
    said_.reset();
    // The recorder opens its files create-only, so the folder must be new.
    std::string folder;
    do {
        ++count_;
        folder = hydra::join_folder(session_dir, kFolderPrefix + std::to_string(count_));
    } while (hydra::file_exists_utf8(folder) || hydra::is_directory_utf8(folder));

    char offset[32];
    std::snprintf(offset, sizeof offset, "%#llx", static_cast<unsigned long long>(clock_offset));
    const std::vector<std::wstring> args = {
        L"record", L"--out", hydra::utf8_to_wide(folder), L"--parent", std::to_wstring(worker_pid),
        L"--run-cap-s", hydra::utf8_to_wide(number(run_cap_s)), L"--clock-offset", hydra::utf8_to_wide(offset)};

    HANDLE read_end = nullptr, write_end = nullptr, log = INVALID_HANDLE_VALUE;
    try {
        std::error_code ec;
        if (!std::filesystem::create_directories(hydra::os_path(folder), ec) || ec)
            throw std::runtime_error("could not create " + folder + (ec ? " (" + ec.message() + ")" : ""));
        SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
        // The pipe and the log keep the recorder off the worker's own stdin
        // and stdout, which carry the worker's protocol.
        if (!CreatePipe(&read_end, &write_end, &inherit, 0))
            throw std::runtime_error("CreatePipe failed (error " + std::to_string(GetLastError()) + ")");
        SetHandleInformation(write_end, HANDLE_FLAG_INHERIT, 0);
        log = CreateFileW(hydra::win32_path(hydra::join_folder(folder, kLogName)).c_str(), GENERIC_WRITE,
                          FILE_SHARE_READ, &inherit, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (log == INVALID_HANDLE_VALUE)
            throw std::runtime_error("could not create the log (error " + std::to_string(GetLastError()) + ")");
        hydra::app::ChildStdio stdio{read_end, log, log};
        process_ = hydra::app::start_child_process(hydra::utf8_to_wide(recorder_exe), args, &stdio);
    } catch (const std::exception& e) {
        for (HANDLE h : {read_end, write_end})
            if (h) CloseHandle(h);
        if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
        process_ = nullptr;
        said_ = start_failed_line(e.what());
        lines.push_back(*said_);
        return lines;
    }
    CloseHandle(read_end);
    CloseHandle(log);
    stdin_ = write_end;
    pid_ = GetProcessId(static_cast<HANDLE>(process_));
    folder_ = folder;
    lines.push_back(kLinePrefix + "started, pid " + std::to_string(pid_) + ", folder " + folder);
    return lines;
}

std::optional<std::string> RecorderLink::send(const std::string& line) {
    if (!process_) return std::nullopt;
    const std::string text = line + "\n";
    DWORD wrote = 0;
    if (!stdin_ || !WriteFile(static_cast<HANDLE>(stdin_), text.data(), static_cast<DWORD>(text.size()), &wrote,
                              nullptr) ||
        wrote != text.size())
        return kLinePrefix + "\"" + line + "\" not sent (Windows error " + std::to_string(GetLastError()) +
               "); the run goes on";
    return std::nullopt;
}

bool RecorderLink::running() const {
    return process_ && WaitForSingleObject(static_cast<HANDLE>(process_), 0) == WAIT_TIMEOUT;
}

std::optional<std::string> RecorderLink::stop() {
    if (!process_) return std::nullopt;
    const bool exited = !running();
    std::string said = exited ? exited_line() : std::string();
    if (stdin_) {
        HANDLE pipe = static_cast<HANDLE>(stdin_);
        stdin_ = nullptr;
        std::thread([pipe] { CloseHandle(pipe); }).detach();
    }
    if (!exited) said = wait_out();
    CloseHandle(static_cast<HANDLE>(process_));
    process_ = nullptr;
    said_ = said;
    return said_;
}

std::string RecorderLink::line() const {
    if (!process_) return said_ ? *said_ : kLinePrefix + "none";
    if (running()) return kLinePrefix + "running, pid " + std::to_string(pid_);
    return exited_line();
}

std::string RecorderLink::samples_line() const {
    if (!process_) return said_ ? *said_ : kLinePrefix + "none; this run is not recorded";
    const std::string text = samples_text(hydra::join_folder(folder_, kSamplesFile));
    return running() ? kLinePrefix + text : line() + "; " + text;
}

std::string RecorderLink::exited_line() const {
    DWORD code = 0;
    GetExitCodeProcess(static_cast<HANDLE>(process_), &code);
    return kLinePrefix + "exited by itself, pid " + std::to_string(pid_) + ", exit code " + std::to_string(code) +
           ", folder " + folder_ + ", log " + hydra::join_folder(folder_, kLogName);
}

std::string RecorderLink::wait_out() {
    HANDLE h = static_cast<HANDLE>(process_);
    DWORD code = 0;
    if (WaitForSingleObject(h, wait_ms(exit_cap_s_)) == WAIT_OBJECT_0) {
        GetExitCodeProcess(h, &code);
        return kLinePrefix + "stopped, pid " + std::to_string(pid_) + ", exit code " + std::to_string(code) +
               ", folder " + folder_;
    }
    const std::string late = kLinePrefix + "pid " + std::to_string(pid_) +
                             " did not exit within recorder_exit_cap_s (" + number(exit_cap_s_) +
                             " s) of its stdin closing";
    if (!TerminateProcess(h, 1))
        return late + "; terminating it failed (Windows error " + std::to_string(GetLastError()) + ")";
    if (WaitForSingleObject(h, wait_ms(exit_cap_s_)) != WAIT_OBJECT_0)
        return late + "; terminated, but it still runs " + number(exit_cap_s_) + " s later";
    GetExitCodeProcess(h, &code);
    return late + "; terminated, exit code " + std::to_string(code) + ", folder " + folder_;
}

}  // namespace ch_machine
