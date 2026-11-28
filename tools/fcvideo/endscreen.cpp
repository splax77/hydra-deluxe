#include "endscreen.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdlib>
#include <sstream>
#include <stdexcept>

#include "app/launch_program.h"
#include "core/winstr.h"

namespace fcvideo {

namespace {

// What a finished program printed on its output and error together, and its
// exit code.
struct Captured {
    std::string output;
    unsigned long exit_code = 0;
};

// Starts `exe` through hydra_platform's one starter, reads everything it
// prints until it closes its output, and waits for it to end.
Captured run_captured(const std::wstring& exe, const std::vector<std::wstring>& args) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE read_end = nullptr, write_end = nullptr;
    if (!CreatePipe(&read_end, &write_end, &sa, 0))
        throw std::runtime_error("could not make a pipe for " + hydra::wide_to_utf8(exe));
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
    // The program's input is a pipe whose writing end is closed at once, so a
    // read of its input ends straight away.
    HANDLE in_read = nullptr, in_write = nullptr;
    if (!CreatePipe(&in_read, &in_write, &sa, 0)) {
        CloseHandle(read_end);
        CloseHandle(write_end);
        throw std::runtime_error("could not make a pipe for " + hydra::wide_to_utf8(exe));
    }
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    CloseHandle(in_write);
    hydra::app::ChildStdio stdio{in_read, write_end, write_end};
    HANDLE process = nullptr;
    try {
        process = static_cast<HANDLE>(hydra::app::start_child_process(exe, args, &stdio));
    } catch (...) {
        CloseHandle(read_end);
        CloseHandle(write_end);
        CloseHandle(in_read);
        throw;
    }
    CloseHandle(write_end);
    CloseHandle(in_read);

    Captured c;
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(read_end, buf, sizeof buf, &got, nullptr) && got > 0) c.output.append(buf, got);
    CloseHandle(read_end);
    WaitForSingleObject(process, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    c.exit_code = code;
    return c;
}

// Windows PowerShell, which carries the Windows Runtime types winocr.ps1
// loads; PowerShell 7 does not.
std::wstring windows_powershell() {
    wchar_t sys[MAX_PATH];
    UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) throw std::runtime_error("could not find the Windows system folder");
    return std::wstring(sys, n) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
}

// A path inside a PowerShell single-quoted string: each quote doubled.
std::wstring ps_single_quoted(const std::wstring& s) {
    std::wstring out = L"'";
    for (wchar_t ch : s) {
        out += ch;
        if (ch == L'\'') out += L'\'';
    }
    return out + L"'";
}

std::string trim_line_end(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

bool starts_with(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }

std::optional<double> number_or_empty(const std::string& s) {
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0') return std::nullopt;
    return v;
}

}  // namespace

EndScreen parse_winocr_output(const std::string& image, const std::string& output, unsigned long exit_code) {
    EndScreen e;
    e.image = image;
    std::vector<std::string> lines;
    {
        std::istringstream in(output);
        std::string line;
        while (std::getline(in, line)) lines.push_back(trim_line_end(line));
    }
    if (exit_code != 0) {
        std::string said;
        for (const std::string& l : lines) {
            if (l.empty()) continue;
            if (!said.empty()) said += " ";
            said += l;
        }
        e.unread_reason = "winocr.ps1 exited " + std::to_string(exit_code) + (said.empty() ? "" : ": " + said);
        return e;
    }
    enum class Part { Head, Text, Lines } part = Part::Head;
    std::string text;
    for (const std::string& l : lines) {
        if (part == Part::Head) {
            if (starts_with(l, "OCR engine source: ")) e.ocr_engine = l.substr(19);
            else if (l == "FullText:") part = Part::Text;
        } else if (part == Part::Text) {
            if (l == "---LINES---") {
                part = Part::Lines;
                continue;
            }
            if (!text.empty()) text += "\n";
            text += l;
        } else {
            if (l.empty()) continue;
            EndScreenLine row;
            size_t close = l.find("] ");
            if (l.front() == '[' && close != std::string::npos) {
                std::string pos = l.substr(1, close - 1);
                size_t comma = pos.find(',');
                if (comma != std::string::npos) {
                    row.x = number_or_empty(pos.substr(0, comma));
                    row.y = number_or_empty(pos.substr(comma + 1));
                }
                row.text = l.substr(close + 2);
            } else {
                row.text = l;
            }
            e.lines.push_back(std::move(row));
        }
    }
    if (part != Part::Lines) {
        e.unread_reason = "winocr.ps1 printed no ---LINES--- block";
        e.ocr_engine.clear();
        return e;
    }
    e.text = text;
    e.read = true;
    return e;
}

EndScreen read_end_screen(const std::string& script, const std::string& image) {
    if (!hydra::file_exists_utf8(script)) throw std::runtime_error("winocr.ps1 not found: " + script);
    if (!hydra::file_exists_utf8(image)) throw std::runtime_error("end-screen frame not found: " + image);
    // The script prints through Write-Host; the output encoding is set to UTF-8
    // first so a line with a non-ASCII letter comes through whole.
    // PowerShell takes a path as the shell does, so a long one goes in its
    // short form (shell_path).
    const std::wstring script_arg = hydra::shell_path(hydra::win32_path(script));
    const std::wstring image_arg = hydra::shell_path(hydra::win32_path(image));
    if (script_arg.empty() || image_arg.empty())
        throw std::runtime_error("path too long for PowerShell: " + (script_arg.empty() ? script : image));
    std::wstring command = L"[Console]::OutputEncoding = [Text.Encoding]::UTF8; & " + ps_single_quoted(script_arg) +
                           L" -Path " + ps_single_quoted(image_arg) + L"; exit $LASTEXITCODE";
    Captured c = run_captured(windows_powershell(),
                              {L"-NoProfile", L"-NonInteractive", L"-ExecutionPolicy", L"Bypass", L"-Command", command});
    return parse_winocr_output(image, c.output, c.exit_code);
}

nlohmann::ordered_json end_screen_json(const EndScreen& e) {
    using nlohmann::ordered_json;
    const ordered_json unread = "unread";
    ordered_json j;
    j["image"] = e.image;
    if (!e.read) {
        j["status"] = "unread";
        j["unread_reason"] = e.unread_reason;
        j["ocr_engine"] = unread;
        j["text"] = unread;
        j["lines"] = unread;
        return j;
    }
    j["status"] = "read";
    j["ocr_engine"] = e.ocr_engine.empty() ? unread : ordered_json(e.ocr_engine);
    j["text"] = e.text;
    ordered_json rows = ordered_json::array();
    for (const EndScreenLine& l : e.lines) {
        ordered_json r;
        r["x"] = l.x ? ordered_json(*l.x) : unread;
        r["y"] = l.y ? ordered_json(*l.y) : unread;
        r["text"] = l.text;
        rows.push_back(std::move(r));
    }
    j["lines"] = std::move(rows);
    return j;
}

}  // namespace fcvideo
