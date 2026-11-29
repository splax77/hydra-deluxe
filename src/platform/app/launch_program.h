// Starting a program with CreateProcessW: the one place a command line is
// quoted and the one place a program is started. It sits in hydra_platform
// (CMakeLists.txt), beside winstr, so a tool that links no other Hydra library
// starts its programs here too. app/launch.h adds Hydra's own sibling exes on
// top.

#ifndef HYDRA_APP_LAUNCH_PROGRAM_H
#define HYDRA_APP_LAUNCH_PROGRAM_H

#include <string>
#include <vector>

namespace hydra::app {

// One argument written so the program's own split of its command line
// (CommandLineToArgvW, split_command_line_utf8 in core/winstr.h) reads it back
// whole: always in double quotes, with the backslashes and quotes inside it
// escaped by that split's rules.
std::wstring quote_argument(const std::wstring& arg);

// A whole command line: the program's path, then each argument, each quoted
// by quote_argument and one space apart.
std::wstring command_line(const std::wstring& exe, const std::vector<std::wstring>& args);

// Where a started program's standard input, output and error go: three
// Win32 HANDLEs (void* here so this header needs no windows.h), each made
// inheritable by the caller. The program inherits these three and no other
// handle, and opens no console window.
struct ChildStdio {
    void* in = nullptr;
    void* out = nullptr;
    void* err = nullptr;
};

// Starts `exe` with `args` and returns at once, without waiting for it. With
// `stdio`, the program's standard handles are those; without, it inherits
// nothing. Returns the process HANDLE, which the caller closes. Throws
// std::runtime_error carrying Windows' reason when it cannot start; a screen
// shows it through plain_error_line (app/user_messages.h).
// (report_files.h's start_program is a different start: through the shell,
// for a program Hydra hands over to.)
void* start_child_process(const std::wstring& exe, const std::vector<std::wstring>& args,
                          const ChildStdio* stdio = nullptr);

// start_child_process without stdio, for a program nobody waits on: the
// handle is closed at once. Throws as start_child_process does.
void launch_program(const std::wstring& exe, const std::vector<std::wstring>& args);

// A program started for a caller that watches it: its process id, its process
// HANDLE and, when it started suspended, its main thread's HANDLE (null
// otherwise). The caller closes both handles.
struct MinimizedStart {
    unsigned long pid = 0;
    void* process = nullptr;
    void* thread = nullptr;
};

// Starts `exe` with `args` minimized, without taking the focus, in `folder`
// (this program's own working folder when empty), with its main thread
// suspended when `suspended` is set. Its standard input and output go to NUL
// and its standard error is this program's. Throws as start_child_process
// does.
MinimizedStart start_minimized_program(const std::wstring& exe, const std::vector<std::wstring>& args,
                                       const std::wstring& folder, bool suspended);

// What a finished program printed, and its exit code.
struct ProgramOutput {
    std::string out;  // its standard output, as bytes
    std::string err;  // its standard error; empty when merged into `out`
    unsigned long exit_code = 0;
};

// Starts `exe` through start_child_process, reads its output and its error to
// their ends, waits for it to exit and returns what it printed. Its input is a
// pipe already closed, so a read of its input ends at once. With
// `merge_error`, the error goes to the same pipe as the output and arrives in
// `out`, in the order the program wrote them. No time limit: it waits as long
// as the program runs. Throws std::runtime_error when the pipes cannot be made
// or the program cannot start, as start_child_process does.
ProgramOutput run_program(const std::wstring& exe, const std::vector<std::wstring>& args,
                          bool merge_error = false);

}  // namespace hydra::app

#endif  // HYDRA_APP_LAUNCH_PROGRAM_H
