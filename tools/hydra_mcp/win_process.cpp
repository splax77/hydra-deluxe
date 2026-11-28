#include "win_process.h"

#include <functional>
#include <memory>
#include <thread>

namespace hydra_mcp {

namespace fs = std::filesystem;

std::wstring widen(std::string_view utf8) {
    if (utf8.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                                      nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

std::string narrow(std::wstring_view wide) {
    if (wide.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                      nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), n,
                        nullptr, nullptr);
    return out;
}

std::string path_utf8(const fs::path& p) { return narrow(p.native()); }
fs::path utf8_path(std::string_view utf8) { return fs::path(widen(utf8)); }

namespace {

// The length of the valid UTF-8 sequence starting at s[i], or 0.
std::size_t sequence_length(std::string_view s, std::size_t i) {
    const auto b = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char c = b(i);
    if (c < 0x80) return 1;
    std::size_t len = 0;
    unsigned lo = 0x80, hi = 0xBF;
    if (c >= 0xC2 && c <= 0xDF) len = 2;
    else if (c == 0xE0) { len = 3; lo = 0xA0; }
    else if (c >= 0xE1 && c <= 0xEC) len = 3;
    else if (c == 0xED) { len = 3; hi = 0x9F; }
    else if (c >= 0xEE && c <= 0xEF) len = 3;
    else if (c == 0xF0) { len = 4; lo = 0x90; }
    else if (c >= 0xF1 && c <= 0xF3) len = 4;
    else if (c == 0xF4) { len = 4; hi = 0x8F; }
    else return 0;
    if (i + len > s.size()) return 0;
    if (b(i + 1) < lo || b(i + 1) > hi) return 0;
    for (std::size_t k = 2; k < len; ++k)
        if (b(i + k) < 0x80 || b(i + k) > 0xBF) return 0;
    return len;
}

}  // namespace

std::string valid_utf8(std::string_view bytes) {
    std::string out;
    out.reserve(bytes.size());
    for (std::size_t i = 0; i < bytes.size();) {
        const std::size_t len = sequence_length(bytes, i);
        if (len == 0) {
            out += "\xEF\xBF\xBD";
            ++i;
        } else {
            out.append(bytes.substr(i, len));
            i += len;
        }
    }
    return out;
}

std::size_t code_points(std::string_view utf8) {
    std::size_t n = 0;
    for (unsigned char c : utf8)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}

std::string first_code_points(std::string_view utf8, std::size_t n) {
    std::size_t seen = 0;
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        if ((static_cast<unsigned char>(utf8[i]) & 0xC0) != 0x80) {
            if (seen == n) return std::string(utf8.substr(0, i));
            ++seen;
        }
    }
    return std::string(utf8);
}

std::wstring command_line(const std::vector<std::wstring>& argv) {
    std::wstring cmd;
    for (const std::wstring& arg : argv) {
        if (!cmd.empty()) cmd += L' ';
        if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
            cmd += arg;
            continue;
        }
        cmd += L'"';
        std::size_t backslashes = 0;
        for (wchar_t ch : arg) {
            if (ch == L'\\') {
                ++backslashes;
                continue;
            }
            if (ch == L'"') cmd.append(backslashes * 2 + 1, L'\\');
            else cmd.append(backslashes, L'\\');
            backslashes = 0;
            cmd += ch;
        }
        cmd.append(backslashes * 2, L'\\');
        cmd += L'"';
    }
    return cmd;
}

namespace {

std::string windows_error(DWORD code) {
    wchar_t* text = nullptr;
    const DWORD n = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr);
    std::wstring msg = n ? std::wstring(text, n) : L"Windows error " + std::to_wstring(code);
    if (text) LocalFree(text);
    while (!msg.empty() && (msg.back() == L'\n' || msg.back() == L'\r' || msg.back() == L' '))
        msg.pop_back();
    return narrow(msg);
}

HANDLE inheritable_null(DWORD access) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    return CreateFileW(L"NUL", access, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0,
                       nullptr);
}

struct HandleCloser {
    void operator()(HANDLE h) const {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
};
using Handle = std::unique_ptr<void, HandleCloser>;

// CreateProcessW with exactly `inherit` passed down, and no console window.
// Fills `pi`; returns the Windows error code, 0 on success.
DWORD create_process(const std::vector<std::wstring>& argv, HANDLE in, HANDLE out, HANDLE err,
                     PROCESS_INFORMATION& pi) {
    std::vector<HANDLE> inherit{in, out};
    if (err != out) inherit.push_back(err);
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> storage(size);
    auto* attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(attrs, 1, 0, &size)) return GetLastError();
    if (!UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit.data(),
                                   inherit.size() * sizeof(HANDLE), nullptr, nullptr)) {
        const DWORD e = GetLastError();
        DeleteProcThreadAttributeList(attrs);
        return e;
    }
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = in;
    si.StartupInfo.hStdOutput = out;
    si.StartupInfo.hStdError = err;
    si.lpAttributeList = attrs;
    std::wstring cmd = command_line(argv);
    const BOOL ok = CreateProcessW(argv[0].c_str(), cmd.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                   nullptr, &si.StartupInfo, &pi);
    const DWORD e = ok ? 0 : GetLastError();
    DeleteProcThreadAttributeList(attrs);
    return e;
}

}  // namespace

Child::~Child() {
    if (process_) CloseHandle(process_);
}

std::optional<std::string> Child::start(const std::vector<std::wstring>& argv,
                                        const fs::path& output_file) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    Handle out(CreateFileW(output_file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (out.get() == INVALID_HANDLE_VALUE)
        return "could not create " + path_utf8(output_file) + ": " + windows_error(GetLastError());
    Handle in(inheritable_null(GENERIC_READ));
    if (in.get() == INVALID_HANDLE_VALUE)
        return "could not open the null device: " + windows_error(GetLastError());
    PROCESS_INFORMATION pi{};
    const DWORD e = create_process(argv, in.get(), out.get(), out.get(), pi);
    if (e != 0) return "could not start " + narrow(argv[0]) + ": " + windows_error(e);
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    pid_ = pi.dwProcessId;
    return std::nullopt;
}

std::optional<DWORD> Child::poll() const { return wait(0); }

std::optional<DWORD> Child::wait(DWORD ms) const {
    if (!process_) return std::nullopt;
    if (WaitForSingleObject(process_, ms) != WAIT_OBJECT_0) return std::nullopt;
    DWORD code = 0;
    GetExitCodeProcess(process_, &code);
    return code;
}

void Child::kill() const {
    if (process_) TerminateProcess(process_, 1);
}

Captured run_capture(const std::vector<std::wstring>& argv, DWORD cap_ms) {
    Captured c;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE out_r = nullptr, out_w = nullptr, err_r = nullptr, err_w = nullptr;
    if (!CreatePipe(&out_r, &out_w, &sa, 0) || !CreatePipe(&err_r, &err_w, &sa, 0)) {
        c.start_error = windows_error(GetLastError());
        for (HANDLE h : {out_r, out_w, err_r, err_w})
            if (h) CloseHandle(h);
        return c;
    }
    Handle or_(out_r), ow(out_w), er(err_r), ew(err_w);
    SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_r, HANDLE_FLAG_INHERIT, 0);
    Handle in(inheritable_null(GENERIC_READ));
    PROCESS_INFORMATION pi{};
    const DWORD e = create_process(argv, in.get(), out_w, err_w, pi);
    ow.reset();
    ew.reset();
    if (e != 0) {
        c.start_error = windows_error(e);
        return c;
    }
    c.started = true;
    CloseHandle(pi.hThread);
    Handle process(pi.hProcess);
    const auto drain = [](HANDLE h, std::string& into) {
        char buf[4096];
        DWORD n = 0;
        while (ReadFile(h, buf, sizeof(buf), &n, nullptr) && n > 0) into.append(buf, n);
    };
    std::string out, err;
    std::thread t_out(drain, out_r, std::ref(out));
    std::thread t_err(drain, err_r, std::ref(err));
    if (WaitForSingleObject(pi.hProcess, cap_ms) != WAIT_OBJECT_0) {
        c.timed_out = true;
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, INFINITE);
    }
    // A grandchild that kept the write ends open would hold the readers; the
    // reads end once every holder exits.
    t_out.join();
    t_err.join();
    GetExitCodeProcess(pi.hProcess, &c.exit_code);
    c.out = valid_utf8(out);
    c.err = valid_utf8(err);
    return c;
}

PipeClient::~PipeClient() {
    close();
    if (event_) CloseHandle(event_);
}

bool PipeClient::open(const std::wstring& name) {
    close();
    HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OVERLAPPED, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    pipe_ = h;
    if (!event_) event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    buf_.clear();
    return true;
}

void PipeClient::close() {
    if (pipe_ != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe_);
        pipe_ = INVALID_HANDLE_VALUE;
    }
}

PipeClient::Read PipeClient::read_line(std::string& line, DWORD ms) {
    const ULONGLONG deadline = GetTickCount64() + ms;
    while (true) {
        const std::size_t nl = buf_.find('\n');
        if (nl != std::string::npos) {
            line = buf_.substr(0, nl);
            buf_.erase(0, nl + 1);
            return Read::line;
        }
        if (!is_open()) return Read::closed;
        char chunk[65536];
        OVERLAPPED ov{};
        ResetEvent(event_);
        ov.hEvent = event_;
        DWORD n = 0;
        if (!ReadFile(pipe_, chunk, sizeof(chunk), &n, &ov)) {
            const DWORD e = GetLastError();
            if (e != ERROR_IO_PENDING) return Read::closed;
            const ULONGLONG now = GetTickCount64();
            const DWORD left = now >= deadline ? 0 : static_cast<DWORD>(deadline - now);
            if (WaitForSingleObject(event_, left) != WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                // The read may have finished while it was being cancelled;
                // keep what it brought.
                if (GetOverlappedResult(pipe_, &ov, &n, TRUE) && n > 0) {
                    buf_.append(chunk, n);
                    continue;
                }
                return Read::timed_out;
            }
            if (!GetOverlappedResult(pipe_, &ov, &n, FALSE)) return Read::closed;
        }
        if (n == 0) return Read::closed;
        buf_.append(chunk, n);
    }
}

bool PipeClient::write(std::string_view bytes, DWORD ms) {
    while (!bytes.empty()) {
        if (!is_open()) return false;
        OVERLAPPED ov{};
        ResetEvent(event_);
        ov.hEvent = event_;
        DWORD n = 0;
        if (!WriteFile(pipe_, bytes.data(), static_cast<DWORD>(bytes.size()), &n, &ov)) {
            if (GetLastError() != ERROR_IO_PENDING) return false;
            if (WaitForSingleObject(event_, ms) != WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                GetOverlappedResult(pipe_, &ov, &n, TRUE);
                return false;
            }
            if (!GetOverlappedResult(pipe_, &ov, &n, FALSE)) return false;
        }
        bytes.remove_prefix(n);
    }
    return true;
}

}  // namespace hydra_mcp
