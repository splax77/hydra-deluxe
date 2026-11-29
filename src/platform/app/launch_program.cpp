#include "app/launch_program.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "core/winstr.h"

namespace hydra::app {

std::wstring quote_argument(const std::wstring& arg) {
    // A run of backslashes is literal unless a quote follows it, so the run
    // is doubled before a quote inside the argument (and that quote gets one
    // more) and before the closing quote; anywhere else it stays as it is.
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (const wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
        } else {
            out.append(backslashes, L'\\');
        }
        out.push_back(c);
        backslashes = 0;
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

std::wstring command_line(const std::wstring& exe, const std::vector<std::wstring>& args) {
    // The program's own name is split by a different rule: everything between
    // its quotes is taken as written, backslashes included. A path holds no
    // quote, so plain quotes are all it needs.
    std::wstring cmd = L"\"" + exe + L"\"";
    for (const std::wstring& arg : args) cmd += L" " + quote_argument(arg);
    return cmd;
}

namespace {

// Throws Windows' reason for `code`. Some of Windows' reasons name the program
// as "%1" ("%1 is not a valid Win32 application."); its path goes there.
[[noreturn]] void throw_start_failure(DWORD code, const std::wstring& exe) {
    std::string reason = std::system_category().message(static_cast<int>(code));
    const size_t at = reason.find("%1");
    if (at != std::string::npos) reason.replace(at, 2, wide_to_utf8(exe));
    throw std::runtime_error(reason);
}

// The attribute list that limits what a child inherits to exactly `handles`.
// Owns its storage; empty when Windows refuses to make one.
class InheritList {
public:
    explicit InheritList(std::vector<HANDLE> handles) : handles_(std::move(handles)) {
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        storage_.resize(size);
        auto* attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data());
        if (!InitializeProcThreadAttributeList(attrs, 1, 0, &size)) {
            error_ = GetLastError();
            return;
        }
        if (!UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles_.data(),
                                       handles_.size() * sizeof(HANDLE), nullptr, nullptr)) {
            error_ = GetLastError();
            DeleteProcThreadAttributeList(attrs);
            return;
        }
        attrs_ = attrs;
    }
    ~InheritList() {
        if (attrs_) DeleteProcThreadAttributeList(attrs_);
    }
    InheritList(const InheritList&) = delete;
    InheritList& operator=(const InheritList&) = delete;

    LPPROC_THREAD_ATTRIBUTE_LIST get() const { return attrs_; }
    DWORD error() const { return error_; }

private:
    std::vector<HANDLE> handles_;
    std::vector<unsigned char> storage_;
    LPPROC_THREAD_ATTRIBUTE_LIST attrs_ = nullptr;
    DWORD error_ = 0;
};

}  // namespace

void* start_child_process(const std::wstring& exe, const std::vector<std::wstring>& args,
                          const ChildStdio* stdio) {
    std::wstring cmd = command_line(exe, args);
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof si.StartupInfo;
    BOOL inherit = FALSE;
    DWORD flags = 0;
    std::optional<InheritList> list;
    if (stdio) {
        std::vector<HANDLE> handles{stdio->in, stdio->out};
        if (stdio->err != stdio->out) handles.push_back(stdio->err);
        list.emplace(std::move(handles));
        if (!list->get()) throw_start_failure(list->error(), exe);
        si.StartupInfo.cb = sizeof si;
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = stdio->in;
        si.StartupInfo.hStdOutput = stdio->out;
        si.StartupInfo.hStdError = stdio->err;
        si.lpAttributeList = list->get();
        inherit = TRUE;
        flags = CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT;
    }
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, inherit, flags, nullptr, nullptr,
                        &si.StartupInfo, &pi))
        throw_start_failure(GetLastError(), exe);
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

void launch_program(const std::wstring& exe, const std::vector<std::wstring>& args) {
    CloseHandle(static_cast<HANDLE>(start_child_process(exe, args)));
}

MinimizedStart start_minimized_program(const std::wstring& exe, const std::vector<std::wstring>& args,
                                       const std::wstring& folder, bool suspended) {
    std::wstring cmd = command_line(exe, args);
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE null_in = CreateFileW(win32_path(std::wstring(L"NUL")).c_str(), GENERIC_READ,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
    HANDLE null_out = CreateFileW(win32_path(std::wstring(L"NUL")).c_str(), GENERIC_WRITE,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_SHOWMINNOACTIVE;
    si.hStdInput = null_in;
    si.hStdOutput = null_out;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, suspended ? CREATE_SUSPENDED : 0,
                                   nullptr, folder.empty() ? nullptr : folder.c_str(), &si, &pi);
    const DWORD error = ok ? 0 : GetLastError();
    if (null_in != INVALID_HANDLE_VALUE) CloseHandle(null_in);
    if (null_out != INVALID_HANDLE_VALUE) CloseHandle(null_out);
    if (!ok) throw_start_failure(error, exe);
    MinimizedStart started;
    started.pid = pi.dwProcessId;
    started.process = pi.hProcess;
    if (suspended) {
        started.thread = pi.hThread;
    } else {
        CloseHandle(pi.hThread);
    }
    return started;
}

namespace {

struct HandleCloser {
    void operator()(HANDLE h) const {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
};
using OwnedHandle = std::unique_ptr<void, HandleCloser>;

// A pipe whose reading end stays here and whose writing end the child
// inherits.
struct Pipe {
    OwnedHandle read, write;
};

Pipe make_pipe(SECURITY_ATTRIBUTES* sa, bool child_reads, const std::wstring& exe) {
    HANDLE r = nullptr, w = nullptr;
    if (!CreatePipe(&r, &w, sa, 0)) throw_start_failure(GetLastError(), exe);
    Pipe p{OwnedHandle(r), OwnedHandle(w)};
    // The end that stays here is not inherited.
    SetHandleInformation(child_reads ? w : r, HANDLE_FLAG_INHERIT, 0);
    return p;
}

void read_to_end(HANDLE h, std::string& into) {
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof buf, &got, nullptr) && got > 0) into.append(buf, got);
}

}  // namespace

ProgramOutput run_program(const std::wstring& exe, const std::vector<std::wstring>& args, bool merge_error) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    Pipe in = make_pipe(&sa, true, exe);
    in.write.reset();
    Pipe out = make_pipe(&sa, false, exe);
    std::optional<Pipe> err;
    if (!merge_error) err = make_pipe(&sa, false, exe);
    const ChildStdio stdio{in.read.get(), out.write.get(), err ? err->write.get() : out.write.get()};
    OwnedHandle process(static_cast<HANDLE>(start_child_process(exe, args, &stdio)));
    // Only the child holds the writing ends now, so each read ends when the
    // child (and any program it handed them to) exits.
    in.read.reset();
    out.write.reset();
    if (err) err->write.reset();

    ProgramOutput result;
    // The error is read on its own thread so a program that fills one pipe
    // never blocks while the other is read.
    std::thread err_reader;
    if (err) err_reader = std::thread(read_to_end, err->read.get(), std::ref(result.err));
    read_to_end(out.read.get(), result.out);
    if (err_reader.joinable()) err_reader.join();
    WaitForSingleObject(process.get(), INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.get(), &code);
    result.exit_code = code;
    return result;
}

}  // namespace hydra::app
