#include "quiet.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <pdh.h>
#include <powrprof.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <iterator>
#include <cstdio>
#include <regex>
#include <set>
#include <stdexcept>

#include "core/winstr.h"

namespace ch_machine {

namespace {

// The user's ruling of 2026-11-07 ("Yes, all three", session 7d216054): an
// MSBuild started with this flag is a helper a build left waiting for work,
// so it is reported and is no running compiler.
const char* const kMsbuildName = "msbuild";
const std::regex kMsbuildHelperFlag(R"(\s/nodemode:1(\s|$))", std::regex::icase);

// The main checkout under the home folder. Its own build folder and each of
// its worktrees' are the ones scanned. The home folder's .claude\worktrees
// stays out by the same ruling: hooks write there, and no worktree there has
// a build folder.
const char* const kCheckout[] = {"Downloads", "Hydra", "hydra-test"};
// The checkout's two worktree folders: the one Claude Code cuts worktrees in,
// and the one sessions cut them in by hand.
const std::vector<std::vector<const char*>> kWorktreeFolders = {{".claude", "worktrees"}, {"worktrees"}};
const char* const kBuildFolder = "build-cpp";

const wchar_t* const kCpuCounter = L"\\Processor(_Total)\\% Processor Time";

const std::regex kProgram(R"rx(^\s*("[^"]*"|\S+))rx");
const std::regex kWorktree(R"rx([A-Za-z]:[\\/][^"\s]*?[\\/]worktrees[\\/][^\\/"\s]+)rx");
const std::regex kAnyPath(R"rx([A-Za-z]:[\\/][^"\s]+)rx");

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A name without its last extension, as os.path.splitext leaves it.
std::string stem(const std::string& name) {
    const auto dot = name.rfind('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

std::string fmt(const char* format, double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, format, v);
    return buf;
}

// A run_limits number as the reply shows it: 5, 30, 3.
std::string shown(double v) { return fmt("%g", v); }

// The worktree a command line's arguments name, or else the first path in
// them. The program's own path is left out: it says where the compiler is
// installed, not whose build it is.
std::optional<std::string> folder_named(const std::optional<std::string>& command_line) {
    if (!command_line) return std::nullopt;
    const std::string arguments = std::regex_replace(*command_line, kProgram, "",
                                                     std::regex_constants::format_first_only);
    std::smatch m;
    if (std::regex_search(arguments, m, kWorktree) || std::regex_search(arguments, m, kAnyPath)) return m.str(0);
    return std::nullopt;
}

struct FolderAge {
    std::string path;
    std::optional<double> age_s;
};

struct FolderScan {
    std::vector<FolderAge> folders;
    uint64_t entries = 0;
    double took_s = 0;
    size_t unread = 0;
    std::vector<std::string> errors;
};

bool is_recent(const RunLimits& limits, const std::optional<double>& age_s) {
    return age_s && *age_s < limits.number("quiet_build_recent_s");
}

uint64_t filetime_ticks(const FILETIME& f) {
    return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}

double now_unix_s() {
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    return static_cast<double>(filetime_ticks(ft) - 116444736000000000ull) / 1e7;
}

double ticks_to_unix_s(uint64_t ticks) { return static_cast<double>(ticks - 116444736000000000ull) / 1e7; }

bool is_dir(const std::string& path) { return hydra::is_directory_utf8(path); }

// The build folders that exist: the main checkout's, then its worktrees',
// one worktree folder at a time in kWorktreeFolders order.
std::vector<std::string> build_folders(const std::string& home) {
    std::string checkout = home;
    for (const char* part : kCheckout) checkout = hydra::join_folder(checkout, part);
    std::vector<std::string> trees{checkout};
    for (const auto& parts : kWorktreeFolders) {
        std::string folder = checkout;
        for (const char* part : parts) folder = hydra::join_folder(folder, part);
        std::vector<std::string> found;
        for (const hydra::DirEntry& e : hydra::list_dir(folder))
            if (e.is_dir && e.name != "." && e.name != "..") found.push_back(hydra::join_folder(folder, e.name));
        std::sort(found.begin(), found.end());
        trees.insert(trees.end(), found.begin(), found.end());
    }
    std::vector<std::string> out;
    for (const std::string& tree : trees) {
        const std::string b = hydra::join_folder(tree, kBuildFolder);
        if (is_dir(b)) out.push_back(b);
    }
    return out;
}

// Finds each folder's newest file. One FindFirstFileEx walk gets a whole
// directory's file times, so no file is opened. A folder stops at its first
// recent file, and the whole scan stops at quiet_scan_cap_s. Directory times
// cannot stand in for the walk: a file rewritten in place leaves its
// directory's time alone.
FolderScan scan_folders(const RunLimits& limits, const std::string& home) {
    const double cap_s = limits.number("quiet_scan_cap_s");
    const auto began = std::chrono::steady_clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(); };
    const double now = now_unix_s();
    const std::vector<std::string> folders = build_folders(home);
    FolderScan scan;
    for (size_t index = 0; index < folders.size(); ++index) {
        std::optional<uint64_t> newest;
        std::vector<std::string> waiting{folders[index]};
        while (!waiting.empty()) {
            if (elapsed() >= cap_s) {
                scan.took_s = elapsed();
                scan.unread = folders.size() - index;
                return scan;
            }
            const std::string directory = waiting.back();
            waiting.pop_back();
            WIN32_FIND_DATAW data;
            const std::wstring pattern = hydra::win32_path(hydra::join_folder(directory, "*"));
            HANDLE h = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr,
                                        FIND_FIRST_EX_LARGE_FETCH);
            if (h == INVALID_HANDLE_VALUE) {
                const DWORD error = GetLastError();
                // A build removed it mid-scan, so there is nothing left to read.
                if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) continue;
                scan.errors.push_back(directory + ": Windows error " + std::to_string(error));
                continue;
            }
            do {
                const std::wstring name = data.cFileName;
                if (name == L"." || name == L"..") continue;
                ++scan.entries;
                const bool dir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                const bool link = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
                if (dir && !link) {
                    waiting.push_back(hydra::join_folder(directory, hydra::wide_to_utf8(name)));
                    continue;
                }
                const uint64_t written = filetime_ticks(data.ftLastWriteTime);
                newest = newest ? std::max(*newest, written) : written;
            } while (FindNextFileW(h, &data));
            FindClose(h);
            if (newest && is_recent(limits, now - ticks_to_unix_s(*newest))) break;
        }
        scan.folders.push_back(
            {folders[index], newest ? std::optional<double>(now - ticks_to_unix_s(*newest)) : std::nullopt});
    }
    scan.took_s = elapsed();
    return scan;
}

// The processor counter's share across all processors, averaged between two
// reads `seconds` apart.
double sample_cpu(double seconds) {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
    auto checked = [](const char* name, PDH_STATUS status) {
        if (status != ERROR_SUCCESS) {
            char text[96];
            std::snprintf(text, sizeof text, "%s failed: %#lx", name, static_cast<unsigned long>(status));
            throw std::runtime_error(text);
        }
    };
    checked("PdhOpenQueryW", PdhOpenQueryW(nullptr, 0, &query));
    try {
        checked("PdhAddEnglishCounterW", PdhAddEnglishCounterW(query, kCpuCounter, 0, &counter));
        checked("PdhCollectQueryData", PdhCollectQueryData(query));
        Sleep(static_cast<DWORD>(seconds * 1000));
        checked("PdhCollectQueryData", PdhCollectQueryData(query));
        PDH_FMT_COUNTERVALUE value;
        checked("PdhGetFormattedCounterValue", PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, nullptr, &value));
        PdhCloseQuery(query);
        return value.doubleValue;
    } catch (...) {
        PdhCloseQuery(query);
        throw;
    }
}

uint64_t free_memory_bytes() {
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof status;
    if (!GlobalMemoryStatusEx(&status))
        throw std::runtime_error("GlobalMemoryStatusEx failed (error " + std::to_string(GetLastError()) + ")");
    return status.ullAvailPhys;
}

// The active power scheme's name.
std::string power_scheme() {
    GUID* scheme = nullptr;
    if (PowerGetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS || !scheme)
        throw std::runtime_error("PowerGetActiveScheme failed");
    DWORD size = 0;
    PowerReadFriendlyName(nullptr, scheme, nullptr, nullptr, nullptr, &size);
    std::vector<unsigned char> buf(size + sizeof(wchar_t));
    const DWORD status = PowerReadFriendlyName(nullptr, scheme, nullptr, nullptr, buf.data(), &size);
    LocalFree(scheme);
    if (status != ERROR_SUCCESS) throw std::runtime_error("PowerReadFriendlyName failed: " + std::to_string(status));
    return hydra::wide_to_utf8(reinterpret_cast<const wchar_t*>(buf.data()));
}

struct UnicodeText {
    USHORT length;
    USHORT maximum_length;
    PWSTR buffer;
};
using NtQueryInformationProcessFn = LONG(WINAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
// ProcessCommandLineInformation, which answers for a process opened with
// PROCESS_QUERY_LIMITED_INFORMATION.
constexpr ULONG kProcessCommandLineInformation = 60;

std::optional<std::string> command_line_of(uint32_t pid) {
    static const auto query = reinterpret_cast<NtQueryInformationProcessFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess")));
    if (!query) return std::nullopt;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return std::nullopt;
    ULONG needed = 0;
    query(h, kProcessCommandLineInformation, nullptr, 0, &needed);
    std::optional<std::string> out;
    if (needed >= sizeof(UnicodeText)) {
        std::vector<unsigned char> buf(needed);
        if (query(h, kProcessCommandLineInformation, buf.data(), needed, &needed) == 0) {
            const auto* text = reinterpret_cast<const UnicodeText*>(buf.data());
            if (text->buffer) out = hydra::wide_to_utf8(std::wstring(text->buffer, text->length / sizeof(wchar_t)));
        }
    }
    CloseHandle(h);
    return out;
}

std::vector<std::string> compiler_lines(const RunLimits& limits, const std::vector<Proc>& processes) {
    std::vector<std::string> lines;
    for (const Proc& p : processes) {
        if (!is_compiler(limits, p.name) || is_msbuild_helper(p)) continue;
        const auto folder = folder_named(p.command_line);
        const std::string where = folder ? "folder " + *folder : "no folder in its command line";
        lines.push_back("compiler running: " + p.name + ", pid " + std::to_string(p.pid) + ", " + where);
    }
    return lines;
}

// The scan's lines, and whether the scan lets the machine be quiet.
std::vector<std::string> folder_lines(const RunLimits& limits, const FolderScan& scan, bool& clear) {
    const std::string recent_s = shown(limits.number("quiet_build_recent_s"));
    std::vector<std::string> lines;
    for (const FolderAge& f : scan.folders)
        if (is_recent(limits, f.age_s))
            lines.push_back("build folder written to in the last " + recent_s + " s: " + f.path + " (a file " +
                            fmt("%.0f", *f.age_s) + " s old)");
    for (const std::string& e : scan.errors) lines.push_back("build folders: could not read " + e);
    if (scan.unread) {
        const size_t total = scan.folders.size() + scan.unread;
        lines.push_back("build folders: the scan hit its cap of " + shown(limits.number("quiet_scan_cap_s")) +
                        " s and left " + std::to_string(scan.unread) + " of " + std::to_string(total) +
                        " folders unread, so a build may be writing there");
    }
    clear = lines.empty();
    if (clear) lines.push_back("no build folder written to in the last " + recent_s + " s");
    lines.push_back("build folders: " + std::to_string(scan.folders.size()) + " read, " +
                    std::to_string(scan.entries) + " entries, " + fmt("%.2f", scan.took_s) + " s");
    return lines;
}

}  // namespace

bool is_compiler(const RunLimits& limits, const std::string& process_name) {
    const std::string s = lower(stem(process_name));
    for (const std::string& name : limits.names("quiet_compiler_names"))
        if (lower(name) == s) return true;
    return false;
}

bool is_msbuild_helper(const Proc& process) {
    return lower(stem(process.name)) == kMsbuildName && process.command_line &&
           std::regex_search(*process.command_line, kMsbuildHelperFlag);
}

std::vector<Proc> list_processes() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        throw std::runtime_error("CreateToolhelp32Snapshot failed (error " + std::to_string(GetLastError()) + ")");
    std::vector<Proc> out;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry))
        out.push_back({hydra::wide_to_utf8(entry.szExeFile), entry.th32ProcessID, command_line_of(entry.th32ProcessID)});
    CloseHandle(snap);
    return out;
}

std::string home_folder() {
    wchar_t buf[MAX_PATH * 4];
    const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", buf, static_cast<DWORD>(std::size(buf)));
    if (n == 0 || n >= std::size(buf)) throw std::runtime_error("USERPROFILE is not set");
    return hydra::wide_to_utf8(std::wstring(buf, n));
}

QuietReport quiet_report(const RunLimits& limits, const std::string& home) {
    QuietReport r;
    r.quiet = true;
    std::optional<std::set<std::string>> names;
    try {
        const std::vector<Proc> processes = list_processes();
        names.emplace();
        for (const Proc& p : processes) names->insert(lower(p.name));
        const std::vector<std::string> compilers = compiler_lines(limits, processes);
        r.quiet = r.quiet && compilers.empty();
        if (compilers.empty())
            r.lines.push_back("no compiler running");
        else
            r.lines.insert(r.lines.end(), compilers.begin(), compilers.end());
        const auto helpers = std::count_if(processes.begin(), processes.end(), is_msbuild_helper);
        if (helpers) r.lines.push_back("MSBuild helpers left from a build: " + std::to_string(helpers));
    } catch (const std::exception& e) {
        r.quiet = false;
        r.lines.push_back(std::string("process list: could not read it (") + e.what() +
                          "), so a compiler may be running");
    }

    try {
        const double sample_s = limits.number("quiet_sample_s");
        const double limit = limits.number("quiet_cpu_pct");
        const double cpu = sample_cpu(sample_s);
        r.quiet = r.quiet && cpu <= limit;
        r.lines.push_back("CPU: " + fmt("%.2f", cpu) + " percent averaged over " + shown(sample_s) + " s (limit " +
                          shown(limit) + " percent)");
    } catch (const std::exception& e) {
        r.quiet = false;
        r.lines.push_back(std::string("CPU: could not read it (") + e.what() + ")");
    }

    try {
        bool clear = false;
        const std::vector<std::string> lines = folder_lines(limits, scan_folders(limits, home), clear);
        r.quiet = r.quiet && clear;
        r.lines.insert(r.lines.end(), lines.begin(), lines.end());
    } catch (const std::exception& e) {
        r.quiet = false;
        r.lines.push_back(std::string("build folders: could not read them (") + e.what() + ")");
    }

    try {
        r.lines.push_back("free memory: " +
                          fmt("%.1f", static_cast<double>(free_memory_bytes()) / (1024.0 * 1024.0 * 1024.0)) + " GB");
    } catch (const std::exception& e) {
        r.lines.push_back(std::string("free memory: could not read it (") + e.what() + ")");
    }
    try {
        r.lines.push_back("power scheme: " + power_scheme());
    } catch (const std::exception& e) {
        r.lines.push_back(std::string("power scheme: could not read it (") + e.what() + ")");
    }

    try {
        for (const std::string& name : limits.names("quiet_reported_names")) {
            const char* state = !names ? "unknown" : (names->count(lower(name)) ? "running" : "not running");
            r.lines.push_back(name + ": " + state);
        }
    } catch (const std::exception& e) {
        r.quiet = false;
        r.lines.push_back(std::string("reported names: could not read them (") + e.what() + ")");
    }
    return r;
}

std::string refusal_text(const QuietReport& report) {
    std::string joined;
    for (size_t i = 0; i < report.lines.size(); ++i) joined += (i ? "; " : "") + report.lines[i];
    return "refused: the machine is not quiet: " + joined +
           "; hold the other sessions' builds and call ch_start again";
}

}  // namespace ch_machine
