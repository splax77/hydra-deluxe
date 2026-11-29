// See game_files.h.

#include "game_files.h"

#include <windows.h>

#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <thread>

#include <mutex>

#include "json.hpp"
#include "tools.h"
#include "waits.h"

namespace fs = std::filesystem;

namespace ch_host::game_files {

RestoreError::RestoreError(std::string entry, const std::string& error)
    : std::runtime_error("restore failed for " + entry + ": " + error), name(std::move(entry)) {}

namespace {

std::string read_bytes(const std::string& path) {
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) throw std::runtime_error("could not read " + path);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

void write_bytes(const std::string& path, const std::string& bytes) {
    std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc);
    if (!f) throw std::runtime_error("could not write " + path);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!f) throw std::runtime_error("could not write " + path);
}

// The file split into lines, each keeping its own ending (\r\n, \n or \r),
// so joining them gives the file back byte for byte.
std::vector<std::string> split_lines(const std::string& bytes) {
    std::vector<std::string> lines;
    size_t start = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] == '\n' || bytes[i] == '\r') {
            if (bytes[i] == '\r' && i + 1 < bytes.size() && bytes[i + 1] == '\n') ++i;
            lines.push_back(bytes.substr(start, i + 1 - start));
            start = i + 1;
        }
    }
    if (start < bytes.size()) lines.push_back(bytes.substr(start));
    return lines;
}

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }

std::string strip(std::string s) {
    while (!s.empty() && is_space(s.back())) s.pop_back();
    size_t i = 0;
    while (i < s.size() && is_space(s[i])) ++i;
    return s.substr(i);
}

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// The indexes of every `key = value` line in [section]. The one rule for
// which lines a settings reader or writer sees.
std::vector<size_t> setting_lines(const std::vector<std::string>& lines, const std::string& section_name,
                                  const std::string& key) {
    std::vector<size_t> found;
    std::optional<std::string> section;
    const std::string want = lower(strip(key));
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = lines[i];
        while (line.rfind("\xef\xbb\xbf", 0) == 0) line.erase(0, 3);
        line = strip(line);
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']') {
            section = lower(strip(line.substr(1, line.size() - 2)));
            continue;
        }
        if (section != section_name || line.find('=') == std::string::npos) continue;
        if (lower(strip(line.substr(0, line.find('=')))) == want) found.push_back(i);
    }
    return found;
}

size_t one_setting_line(const std::vector<std::string>& lines, const std::string& section_name,
                        const std::string& key) {
    const std::vector<size_t> found = setting_lines(lines, section_name, key);
    if (found.size() != 1) {
        const std::string where = found.empty() ? "no" : std::to_string(found.size());
        throw SettingNotFound(where + " `" + key + "` line in the [" + section_name + "] section");
    }
    return found[0];
}

// A settings line split into what comes before the value (the key, the "="
// and its spacing), the value, and the trailing spacing and line ending.
struct LineParts {
    std::string head, value, tail;
};

LineParts split_setting(const std::string& line) {
    size_t eq = line.find('=');
    size_t v = eq + 1;
    while (v < line.size() && (line[v] == ' ' || line[v] == '\t')) ++v;
    size_t end = line.size();
    if (end > v && line[end - 1] == '\n') --end;
    if (end > v && line[end - 1] == '\r') --end;
    while (end > v && (line[end - 1] == ' ' || line[end - 1] == '\t')) --end;
    return {line.substr(0, v), line.substr(v, end - v), line.substr(end)};
}

std::string stamp() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char text[32];
    std::strftime(text, sizeof text, "%Y%m%d-%H%M%S", &local);
    return text;
}

void export_registry(const std::string& key, const std::string& path, const RegRunner& reg) {
    reg({"export", key, path, "/y"});
    if (!fs::is_regular_file(fs::u8path(path)))
        throw std::runtime_error("reg.exe export of " + key + " wrote no file at " + path);
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// One argument quoted the way CommandLineToArgvW reads it back.
std::string quote_arg(const std::string& arg) {
    if (!arg.empty() && arg.find_first_of(" \t\"") == std::string::npos) return arg;
    std::string out = "\"";
    size_t slashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            ++slashes;
            continue;
        }
        out.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
        slashes = 0;
        out += c;
    }
    out.append(slashes * 2, '\\');
    return out + "\"";
}

}  // namespace

std::string get_game_setting(const std::string& path, const std::string& key) {
    const std::vector<std::string> lines = split_lines(read_bytes(path));
    return split_setting(lines[one_setting_line(lines, kGameSection, key)]).value;
}

std::optional<std::string> get_video_setting(const std::string& path, const std::string& key) {
    const std::vector<std::string> lines = split_lines(read_bytes(path));
    if (setting_lines(lines, kVideoSection, key).empty()) return std::nullopt;
    return split_setting(lines[one_setting_line(lines, kVideoSection, key)]).value;
}

void set_game_setting(const std::string& path, const std::string& key, const std::string& value) {
    std::vector<std::string> lines = split_lines(read_bytes(path));
    const size_t i = one_setting_line(lines, kGameSection, key);
    const LineParts parts = split_setting(lines[i]);
    lines[i] = parts.head + value + parts.tail;
    std::string joined;
    for (const std::string& line : lines) joined += line;
    write_bytes(path, joined);
}

namespace {

// A whole-number limit from run_limits.json, such as the game's range for a
// setting. waits.h's read_cap reads only seconds, so this reads its own.
long long count_limit(const std::string& name) {
    const std::string path = run_limits_path();
    const nlohmann::json limits = nlohmann::json::parse(read_bytes(path));
    const nlohmann::json* entry = limits.contains("limits") && limits["limits"].contains(name)
                                      ? &limits["limits"][name]
                                      : nullptr;
    if (entry == nullptr || !entry->contains("value") || !(*entry)["value"].is_number_integer())
        throw std::runtime_error(path + " has no whole-number " + name);
    return (*entry)["value"].get<long long>();
}

}  // namespace

std::optional<std::string> frame_multiplier_refusal(const std::string& settings_path, long long value) {
    const long long low = count_limit("FRAME_MULTIPLIER_MIN");
    const long long high = count_limit("FRAME_MULTIPLIER_MAX");
    const std::string kept = std::string("nothing was started and ") + kSettings + " was not changed";
    if (value < low || value > high)
        return "refused: frame_multiplier " + std::to_string(value) + " is outside the game's range of " +
               std::to_string(low) + " to " + std::to_string(high) + " (TM-61); " + kept;
    std::optional<std::string> vsync;
    try {
        get_game_setting(settings_path, kFrameMultiplier);
        vsync = get_video_setting(settings_path, kVsync);
    } catch (const std::runtime_error& e) {
        return std::string("refused: ") + kSettings + " at " + settings_path + ": " + e.what() + "; " + kept;
    }
    if (!vsync)
        return std::string("refused: ") + kSettings + " at " + settings_path + " has no " + kVsync +
               " line in the [" + kVideoSection + "] section, so " + kFrameMultiplier + " may do nothing (TM-54); " +
               kept;
    if (strip(*vsync) != kVsyncOff)
        return std::string("refused: ") + kSettings + " reads " + kVsync + " = " + *vsync + ", and " +
               kFrameMultiplier + " does nothing unless it reads " + kVsyncOff + " (TM-54); " + kept;
    return std::nullopt;
}

std::vector<std::string> set_run_settings(const std::string& documents_dir,
                                          std::optional<long long> frame_multiplier) {
    const std::string path = (fs::u8path(documents_dir) / kSettings).u8string();
    std::vector<std::string> lines;
    try {
        set_game_setting(path, kPauseOnFocusLost, kPauseOnFocusLostRunValue);
        lines.push_back(std::string(kSettings) + ": " + kPauseOnFocusLost + " set to " + kPauseOnFocusLostRunValue +
                        " for this run (not put back after the run)");
    } catch (const std::runtime_error& e) {
        lines.push_back(std::string(kSettings) + ": " + kPauseOnFocusLost + " not set to " +
                        kPauseOnFocusLostRunValue + " (" + e.what() + "); the game may pause while it is not in front");
    }
    if (frame_multiplier) {
        const std::string value = std::to_string(*frame_multiplier);
        std::string old;
        try {
            old = get_game_setting(path, kFrameMultiplier);
            set_game_setting(path, kFrameMultiplier, value);
        } catch (const std::runtime_error& e) {
            throw std::runtime_error(std::string(kSettings) + ": " + kFrameMultiplier + " not set to " + value +
                                     " (" + e.what() + ")");
        }
        lines.push_back(std::string(kSettings) + ": " + kFrameMultiplier + " set from " + old + " to " + value +
                        " for this run (not put back after the run)");
    }
    return lines;
}

void run_reg(const std::vector<std::string>& args) {
    std::string command = "reg.exe";
    for (const std::string& a : args) command += " " + quote_arg(a);

    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE read_end = nullptr, write_end = nullptr;
    if (!CreatePipe(&read_end, &write_end, &inherit, 0))
        throw std::runtime_error(command + " could not start: no pipe");
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
    HANDLE null_in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                 OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = null_in;
    si.hStdOutput = write_end;
    si.hStdError = write_end;
    PROCESS_INFORMATION pi{};
    std::wstring line = widen(command);
    const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                        nullptr, nullptr, &si, &pi);
    CloseHandle(write_end);
    if (null_in != INVALID_HANDLE_VALUE) CloseHandle(null_in);
    if (!started) {
        CloseHandle(read_end);
        throw std::runtime_error(command + " could not start: error " + std::to_string(GetLastError()));
    }
    CloseHandle(pi.hThread);

    // The reader ends when reg.exe's end of the pipe closes, which is when
    // reg.exe exits or is terminated below; it then wakes the wait.
    Waker waker;
    std::string said;
    bool done = false;
    std::mutex done_mutex;
    std::thread reader([&] {
        char buf[512];
        DWORD n = 0;
        while (ReadFile(read_end, buf, sizeof buf, &n, nullptr) && n > 0) said.append(buf, n);
        WaitForSingleObject(pi.hProcess, INFINITE);
        {
            std::lock_guard<std::mutex> lock(done_mutex);
            done = true;
        }
        waker.wake();
    });
    const WaitResult result = wait_capped(cap("REG_CAP_S"), [&] {
        std::lock_guard<std::mutex> lock(done_mutex);
        return done;
    }, &waker);
    if (result.capped()) TerminateProcess(pi.hProcess, 1);
    reader.join();
    CloseHandle(read_end);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (result.capped()) throw std::runtime_error(command + " did not finish: " + result.cap_line());
    if (code != 0) throw std::runtime_error(command + " exited " + std::to_string(code) + ": " + strip(said));
}

std::string backup(const std::string& backup_root, const std::string& key, const RegRunner& reg) {
    const fs::path folder = fs::u8path(backup_root) / (std::string(kBackupPrefix) + stamp());
    if (!fs::create_directories(folder))
        throw std::runtime_error("backup folder already exists: " + folder.u8string());
    export_registry(key, (folder / kRegistryBackup).u8string(), reg);
    nlohmann::ordered_json manifest = {{"files", {{{"name", kRegistryBackup}, {"key", key}}}}};
    write_bytes((folder / kBackupManifest).u8string(), manifest.dump(1));
    return folder.u8string();
}

std::vector<std::string> restore_registry(const std::string& backup_dir, const RegRunner& reg) {
    const nlohmann::json manifest =
        nlohmann::json::parse(read_bytes((fs::u8path(backup_dir) / kBackupManifest).u8string()));
    std::vector<std::string> lines;
    for (const nlohmann::json& entry : manifest.at("files")) {
        if (!entry.contains("key")) continue;
        const std::string name = entry.at("name").get<std::string>();
        const std::string key = entry.at("key").get<std::string>();
        try {
            const std::string saved = (fs::u8path(backup_dir) / kRegistryBackup).u8string();
            const std::string after_run = saved + kAfterRunSuffix;
            export_registry(key, after_run, reg);
            if (read_bytes(saved) == read_bytes(after_run)) {
                lines.push_back(std::string(kRegistryLineName) + ": unchanged");
                continue;
            }
            reg({"delete", key, "/f"});
            reg({"import", saved});
            const std::string check = saved + kRegistryCheckSuffix;
            export_registry(key, check, reg);
            if (read_bytes(saved) != read_bytes(check))
                throw std::runtime_error(key + " still differs from " + saved +
                                         " after the import; the game's version is in " + after_run);
            lines.push_back(std::string(kRegistryLineName) + ": restored");
        } catch (const std::runtime_error& e) {
            throw RestoreError(name, e.what());
        }
    }
    return lines;
}

std::string stats_text(const std::string& path) {
    std::string bytes = read_bytes(path);
    if (bytes.rfind("\xef\xbb\xbf", 0) == 0) bytes.erase(0, 3);
    const nlohmann::ordered_json stats = nlohmann::ordered_json::parse(bytes);
    auto value_text = [](const nlohmann::ordered_json& v) {
        return v.is_string() ? v.get<std::string>() : v.dump(-1, ' ', false);
    };
    std::ostringstream out;
    out << "stats: " << path;
    for (const auto& [key, value] : stats.items())
        if (key != "players") out << "\n" << key << ": " << value_text(value);
    if (stats.contains("players") && stats["players"].is_array()) {
        size_t i = 0;
        for (const auto& player : stats["players"]) {
            out << "\nplayers[" << i++ << "]:";
            for (const auto& [key, value] : player.items()) out << "\n  " << key << ": " << value_text(value);
        }
    }
    return out.str();
}

// The tool registration. tools.h's ToolFile is defined in main.cpp, which
// ch_host_tests does not link, so the test build leaves this part out.
#ifndef CH_HOST_TESTS
namespace {

// The last stats copy ch_wait_stats made. ch_wait_stats is not built yet
// (NP-CH1-H1's report says why), so nothing sets it.
std::mutex last_stats_mutex;
std::optional<std::string> last_stats;

const ch_host::ToolFile kFile("game_files", [](ch_host::Registry& r) {
    r.add_tool({"ch_stats",
                "Every field of a stats copy as `name: value` lines, in the file's order, each player's record "
                "under its own heading. No path means the last copy ch_wait_stats made.",
                {{"type", "object"}, {"properties", {{"path", {{"type", "string"}}}}}},
                nullptr,
                [](const nlohmann::json& args) {
                    std::optional<std::string> path;
                    if (args.contains("path") && args["path"].is_string()) path = args["path"].get<std::string>();
                    if (!path) {
                        std::lock_guard<std::mutex> lock(last_stats_mutex);
                        path = last_stats;
                    }
                    if (!path) return mcp::ToolResult::ok("no stats copy yet; call ch_wait_stats, or pass a path");
                    try {
                        return mcp::ToolResult::ok(stats_text(*path));
                    } catch (const std::exception& e) {
                        return mcp::ToolResult::ok("could not read " + *path + ": " + e.what());
                    }
                }});
});

}  // namespace
#endif  // CH_HOST_TESTS

}  // namespace ch_host::game_files
