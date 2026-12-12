// Running a built tool (hydra_batch, hydra_replay, ...) as a real process from
// a test, and putting a copy of it where it reads no settings of the
// developer's. The tools read hydra_settings.ini and hydra_rules.ini from
// their own folder, so a test copies a tool into a fresh folder first.
//
// Needs doctest.h included first.

#ifndef HYDRA_TESTS_CLI_PROCESS_UTIL_H
#define HYDRA_TESTS_CLI_PROCESS_UTIL_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "core/winstr.h"
#include "wait_util.h"

namespace cliproc {

struct RunResult {
    int exit_code = -1;
    std::string output;  // stdout and stderr, interleaved
};

// Runs `exe` with `args`, waits for it, and captures everything it prints. A
// run past testwait::kWaitCap is killed, and the test fails naming it.
inline RunResult run_exe(const std::filesystem::path& exe, const std::vector<std::string>& args) {
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    for (const std::string& a : args) cmd += L" \"" + hydra::utf8_to_wide(a) + L"\"";

    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE read_end = nullptr, write_end = nullptr;
    REQUIRE(CreatePipe(&read_end, &write_end, &sa, 0));
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = write_end;
    si.hStdError = write_end;
    si.hStdInput = nullptr;
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(write_end);  // the child holds its own copy
    REQUIRE_MESSAGE(started, "could not start " << exe.u8string());

    // The pipe is drained on its own thread: a read blocks until the child
    // writes or exits, so reading here would leave nothing to time the run.
    RunResult r;
    std::thread reader([&r, read_end] {
        char buf[4096];
        DWORD got = 0;
        while (ReadFile(read_end, buf, sizeof(buf), &got, nullptr) && got > 0)
            r.output.append(buf, got);
    });
    const DWORD cap_ms = static_cast<DWORD>(testwait::kWaitCap.count());
    const bool timed_out = WaitForSingleObject(pi.hProcess, cap_ms) == WAIT_TIMEOUT;
    if (timed_out) {
        TerminateProcess(pi.hProcess, 1);
        // Once the child is gone, so is the pipe's only write end, and the
        // reader's ReadFile returns.
        WaitForSingleObject(pi.hProcess, cap_ms);
    }
    reader.join();
    CloseHandle(read_end);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    std::string command = exe.filename().u8string();
    for (const std::string& a : args) command += " " + a;
    REQUIRE_MESSAGE(!timed_out, command << " ran past " << testwait::cap_text(testwait::kWaitCap)
                                        << " and was stopped; it printed:\n"
                                        << r.output);
    r.exit_code = static_cast<int>(code);
    return r;
}

// Copies the built tool at `built` into `dir` and returns the copy's path.
inline std::filesystem::path copy_tool(const std::filesystem::path& dir, const char* built) {
    const std::filesystem::path from = std::filesystem::u8path(built).make_preferred();
    const std::filesystem::path to = dir / from.filename();
    std::filesystem::copy_file(from, to);
    return to;
}

// Copies the DLLs built beside the tool at `built` into `dir`: the tools start
// only with them (see hydra_use_mimalloc in CMakeLists.txt).
inline void copy_tool_dlls(const std::filesystem::path& dir, const char* built) {
    const std::filesystem::path built_dir = std::filesystem::u8path(built).make_preferred().parent_path();
    for (const std::filesystem::directory_entry& e : std::filesystem::directory_iterator(built_dir))
        if (e.path().extension() == ".dll") std::filesystem::copy_file(e.path(), dir / e.path().filename());
}

}  // namespace cliproc

#endif  // HYDRA_TESTS_CLI_PROCESS_UTIL_H
