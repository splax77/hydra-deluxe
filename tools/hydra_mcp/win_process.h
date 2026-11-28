// Windows plumbing for hydra_mcp: text conversion, starting a child process,
// capturing a short command's output, and a named pipe read by line with a
// time cap. None of it knows what Hydra is or what a command means. The text
// conversion, long paths and starting a program are hydra_platform's owners
// (core/winstr.h, app/launch_program.h); this file calls them.

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hydra_mcp {

// hydra::utf8_to_wide and hydra::wide_to_utf8, taking views. widen is for
// text that is not a path, such as a variable name or a command-line word.
std::wstring widen(std::string_view utf8);
std::string narrow(std::wstring_view wide);
std::string path_utf8(const std::filesystem::path& p);
// A UTF-8 path as hydra::os_path makes it, the form a Windows file call takes.
// A message shows the UTF-8 text the path came from, as Hydra's own messages do.
std::filesystem::path utf8_path(std::string_view utf8);

// `bytes` with every byte sequence that is not UTF-8 replaced by U+FFFD, so
// the text can go into a JSON string.
std::string valid_utf8(std::string_view bytes);

// The number of code points in a UTF-8 string, and its first `n` code points.
std::size_t code_points(std::string_view utf8);
std::string first_code_points(std::string_view utf8, std::size_t n);

// A process the helper started. Owns its handle.
class Child {
public:
    Child() = default;
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
    ~Child();

    // Start argv[0] with stdin on the null device and stdout and stderr both
    // written to `output_file` (created fresh). The child inherits no other
    // handle and opens no console window. Returns the Windows error text on
    // failure, nothing on success.
    std::optional<std::string> start(const std::vector<std::wstring>& argv,
                                     const std::filesystem::path& output_file);

    DWORD pid() const { return pid_; }
    // The exit code, or nothing while it runs.
    std::optional<DWORD> poll() const;
    // Wait up to `ms`; the exit code, or nothing if it still runs.
    std::optional<DWORD> wait(DWORD ms) const;
    void kill() const;

private:
    HANDLE process_ = nullptr;
    DWORD pid_ = 0;
};

struct Captured {
    bool started = false;
    std::string start_error;  // when !started
    bool timed_out = false;   // the process was killed at the cap
    DWORD exit_code = 0;
    std::string out;          // stdout, made valid UTF-8
    std::string err;          // stderr, made valid UTF-8
};

// Run argv to the end with stdin on the null device, capturing stdout and
// stderr apart. A run past `cap_ms` is killed and reported as timed_out.
Captured run_capture(const std::vector<std::wstring>& argv, DWORD cap_ms);

// The client end of a named pipe, read by line. Lines are framed by "\n".
class PipeClient {
public:
    PipeClient() = default;
    PipeClient(const PipeClient&) = delete;
    PipeClient& operator=(const PipeClient&) = delete;
    ~PipeClient();

    // One try at opening the pipe; false while it does not exist yet.
    bool open(const std::wstring& name);
    bool is_open() const { return pipe_ != INVALID_HANDLE_VALUE; }
    void close();

    enum class Read { line, timed_out, closed };
    // One line (without its "\n") into `line`, waiting at most `ms`.
    Read read_line(std::string& line, DWORD ms);
    // Write all of `bytes`, waiting at most `ms`; false when the pipe is gone
    // or the write did not finish in time.
    bool write(std::string_view bytes, DWORD ms);

private:
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE event_ = nullptr;
    std::string buf_;
};

}  // namespace hydra_mcp
