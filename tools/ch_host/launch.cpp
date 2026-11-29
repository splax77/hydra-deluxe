// See launch.h.

#include "launch.h"

#include <windows.h>

#include <filesystem>
#include <stdexcept>

namespace ch_host {

namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// One argument quoted the way CommandLineToArgvW reads it back.
std::wstring quote_arg(const std::wstring& arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
    std::wstring out = L"\"";
    size_t slashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        out += c;
    }
    out.append(slashes * 2, L'\\');
    return out + L"\"";
}

struct WindowSearch {
    DWORD pid;
    HWND found;
};

BOOL CALLBACK find_window(HWND hwnd, LPARAM param) {
    auto* search = reinterpret_cast<WindowSearch*>(param);
    DWORD owner = 0;
    GetWindowThreadProcessId(hwnd, &owner);
    if (owner != search->pid || GetWindow(hwnd, GW_OWNER) != nullptr || !IsWindowVisible(hwnd))
        return TRUE;
    search->found = hwnd;
    return FALSE;
}

}  // namespace

Started::Started(Started&& other) noexcept : pid(other.pid), process(other.process) {
    other.pid = 0;
    other.process = nullptr;
}

Started& Started::operator=(Started&& other) noexcept {
    if (this != &other) {
        if (process != nullptr) CloseHandle(process);
        pid = other.pid;
        process = other.process;
        other.pid = 0;
        other.process = nullptr;
    }
    return *this;
}

Started::~Started() {
    if (process != nullptr) CloseHandle(process);
}

bool Started::running() const {
    return process != nullptr && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
}

Started start_minimized(const std::vector<std::string>& command, bool suspended) {
    if (command.empty()) throw std::runtime_error("start_minimized: no program given");
    std::wstring line;
    for (const std::string& part : command) {
        if (!line.empty()) line += L' ';
        line += quote_arg(widen(part));
    }
    const std::filesystem::path program = std::filesystem::u8path(command[0]);
    const std::wstring folder = program.parent_path().wstring();

    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE null_in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                 OPEN_EXISTING, 0, nullptr);
    HANDLE null_out = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                  OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_SHOWMINNOACTIVE;
    si.hStdInput = null_in;
    si.hStdOutput = null_out;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi{};
    // S6: see start_minimized in launch.h for why the foreground is locked
    // and why a failed lock is not an error.
    LockSetForegroundWindow(LSFW_LOCK);
    const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                                   suspended ? CREATE_SUSPENDED : 0, nullptr,
                                   folder.empty() ? nullptr : folder.c_str(), &si, &pi);
    const DWORD error = ok ? 0 : GetLastError();
    if (null_in != INVALID_HANDLE_VALUE) CloseHandle(null_in);
    if (null_out != INVALID_HANDLE_VALUE) CloseHandle(null_out);
    if (!ok) throw std::runtime_error("could not start " + command[0] + ": Windows error " + std::to_string(error));
    CloseHandle(pi.hThread);
    Started started;
    started.pid = pi.dwProcessId;
    started.process = pi.hProcess;
    return started;
}

void* main_window(unsigned long pid) {
    WindowSearch search{pid, nullptr};
    EnumWindows(find_window, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

}  // namespace ch_host
