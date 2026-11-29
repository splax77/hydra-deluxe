// See game_files.h.

#include "game_files.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <thread>

#include <mutex>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "json.hpp"
#include "report.h"
#include "run_limits.h"
#include "text.h"
#include "tools.h"
#include "run_state.h"
#include "waits.h"

namespace fs = std::filesystem;

namespace ch_host::game_files {

RestoreError::RestoreError(std::string entry, const std::string& error)
    : std::runtime_error("restore failed for " + entry + ": " + error), name(std::move(entry)) {}

namespace {

std::string read_bytes(const std::string& path) {
    std::ifstream f(hydra::os_path(path), std::ios::binary);
    if (!f) throw std::runtime_error("could not read " + path);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

void write_bytes(const std::string& path, const std::string& bytes) {
    std::ofstream f(hydra::os_path(path), std::ios::binary | std::ios::trunc);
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
    if (!fs::is_regular_file(hydra::os_path(path)))
        throw std::runtime_error("reg.exe export of " + key + " wrote no file at " + path);
}

// reg.exe in the Windows system folder: start_child_process takes the
// program's full path.
std::wstring reg_exe() {
    wchar_t folder[MAX_PATH];
    const UINT n = GetSystemDirectoryW(folder, MAX_PATH);
    return std::wstring(folder, n) + L"\\reg.exe";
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

void set_song_title(const std::string& folder, const std::function<std::string(const std::string&)>& title_for) {
    const std::string path = (fs::u8path(folder) / kSongIni).u8string();
    std::vector<std::string> lines = split_lines(read_bytes(path));
    // The song section's lines: keys before any header count too, as the
    // Python's _song_section_lines reads them.
    std::vector<size_t> entries, titles, headers;
    std::string section;
    bool in_any_section = false;
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = lines[i];
        if (i == 0 && line.rfind("\xef\xbb\xbf", 0) == 0) line.erase(0, 3);
        line = strip(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = lower(strip(line.substr(1, line.size() - 2)));
            in_any_section = true;
            if (section == kSongSection) {
                entries.push_back(i);
                headers.push_back(i);
            }
            continue;
        }
        if ((in_any_section && section != kSongSection) || line.find('=') == std::string::npos) continue;
        entries.push_back(i);
        if (lower(strip(line.substr(0, line.find('=')))) == kSongTitleKey) titles.push_back(i);
    }
    if (entries.empty()) throw SettingNotFound(std::string("no [") + kSongSection + "] section in " + path);
    for (size_t i : titles) {
        const LineParts parts = split_setting(lines[i]);
        lines[i] = parts.head + title_for(parts.value) + parts.tail;
    }
    if (titles.empty()) {
        // A title line after the [song] header (or the first song line),
        // ended the way the file's first line ends.
        std::string all;
        for (const std::string& line : lines) all += line;
        const size_t brk = all.find_first_of("\r\n");
        std::string ending = "\n";
        if (brk != std::string::npos)
            ending = all.compare(brk, 2, "\r\n") == 0 ? "\r\n" : all.substr(brk, 1);
        const size_t after = headers.empty() ? entries.front() : headers.front();
        const std::string line = std::string(kSongTitleKey) + " = " + title_for("");
        const bool ends_a_line = !lines[after].empty() && (lines[after].back() == '\r' || lines[after].back() == '\n');
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(after) + 1, ends_a_line ? line + ending : ending + line);
    }
    std::string joined;
    for (const std::string& line : lines) joined += line;
    write_bytes(path, joined);
}

namespace {

// A whole-number limit from run_limits.json, such as the game's range for a
// setting.
long long count_limit(const std::string& name) {
    return ch_machine::RunLimits::load(run_limits_path()).whole(name);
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
    run_program(hydra::wide_to_utf8(reg_exe()), args, "REG_CAP_S");
}

namespace {

std::vector<std::wstring> wide_list(const std::vector<std::string>& args) {
    std::vector<std::wstring> wide_args;
    for (const std::string& a : args) wide_args.push_back(hydra::utf8_to_wide(a));
    return wide_args;
}

// The command line as the errors name it.
std::string command_text(const std::wstring& exe, const std::vector<std::wstring>& wide_args) {
    return hydra::wide_to_utf8(hydra::app::command_line(exe, wide_args));
}

}  // namespace

std::string run_program(const std::string& program, const std::vector<std::string>& args,
                        const std::string& cap_name) {
    const ProgramRun run = run_program_exit(program, args, cap_name);
    if (run.exit_code != 0)
        throw std::runtime_error(command_text(hydra::win32_path(program), wide_list(args)) + " exited " +
                                 std::to_string(run.exit_code) + ": " + strip(run.said));
    return run.said;
}

ProgramRun run_program_exit(const std::string& program, const std::vector<std::string>& args,
                            const std::string& cap_name) {
    const std::vector<std::wstring> wide_args = wide_list(args);
    const std::wstring exe = hydra::win32_path(program);
    const std::string command = command_text(exe, wide_args);

    // Its output and error share one pipe; its input is a pipe already
    // closed, so a prompt reads nothing.
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE read_end = nullptr, write_end = nullptr, in_read = nullptr, in_write = nullptr;
    if (!CreatePipe(&read_end, &write_end, &inherit, 0) || !CreatePipe(&in_read, &in_write, &inherit, 0))
        throw std::runtime_error(command + " could not start: no pipe");
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
    CloseHandle(in_write);
    const hydra::app::ChildStdio stdio{in_read, write_end, write_end};
    PROCESS_INFORMATION pi{};
    try {
        pi.hProcess = static_cast<HANDLE>(hydra::app::start_child_process(exe, wide_args, &stdio));
    } catch (...) {
        CloseHandle(write_end);
        CloseHandle(in_read);
        CloseHandle(read_end);
        throw;
    }
    CloseHandle(write_end);
    CloseHandle(in_read);

    // The reader ends when the program's end of the pipe closes, which is when
    // it exits or is terminated below; it then wakes the wait. The program's
    // exit is waited for after that, in what is left of the same cap.
    Waker waker;
    std::string said;
    bool done = false;
    std::mutex done_mutex;
    std::thread reader([&] {
        char buf[512];
        DWORD n = 0;
        while (ReadFile(read_end, buf, sizeof buf, &n, nullptr) && n > 0) said.append(buf, n);
        {
            std::lock_guard<std::mutex> lock(done_mutex);
            done = true;
        }
        waker.wake();
    });
    const Cap whole = cap(cap_name);
    WaitResult result = wait_capped(whole, [&] {
        std::lock_guard<std::mutex> lock(done_mutex);
        return done;
    }, &waker);
    if (!result.capped()) {
        const Cap rest{whole.name, (std::max)(0.0, whole.seconds - result.waited_s)};
        try {
            result = wait_for_exit(pi.hProcess, rest);
        } catch (...) {
            TerminateProcess(pi.hProcess, 1);
            reader.join();
            CloseHandle(read_end);
            CloseHandle(pi.hProcess);
            throw;
        }
        result.cap = whole;
    }
    if (result.capped()) TerminateProcess(pi.hProcess, 1);
    reader.join();
    CloseHandle(read_end);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (result.capped()) throw std::runtime_error(command + " did not finish: " + result.cap_line());
    return ProgramRun{said, code};
}

namespace {

// Wakes the Waker at `context` when the process wait registered with it fires.
VOID CALLBACK wake_on_exit(PVOID context, BOOLEAN) { static_cast<Waker*>(context)->wake(); }

}  // namespace

WaitResult wait_for_exit(void* process, const Cap& cap) {
    const HANDLE handle = static_cast<HANDLE>(process);
    Waker waker;
    HANDLE registered = nullptr;
    if (!RegisterWaitForSingleObject(&registered, handle, wake_on_exit, &waker,
                                     static_cast<ULONG>(cap.duration().count()), WT_EXECUTEONLYONCE))
        throw std::runtime_error("could not watch a process for its exit (RegisterWaitForSingleObject error " +
                                 std::to_string(GetLastError()) + ")");
    const WaitResult result =
        wait_capped(cap, [handle] { return WaitForSingleObject(handle, 0) == WAIT_OBJECT_0; }, &waker);
    // INVALID_HANDLE_VALUE: return only once no wake_on_exit still runs, so
    // `waker` outlives every call of it.
    UnregisterWaitEx(registered, INVALID_HANDLE_VALUE);
    return result;
}

SongLimits song_limits(const std::string& song_folder) {
    const std::string replay = hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), kReplayExe);
    const std::string said = run_program(replay, {"limits", "--song", song_folder}, "REPLAY_CAP_S");
    nlohmann::json reply;
    try {
        reply = nlohmann::json::parse(said);
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string(kReplayExe) + " limits did not print JSON: " + e.what());
    }
    auto need = [&](const char* name) -> const nlohmann::json& {
        if (!reply.contains(name)) throw std::runtime_error(std::string(kReplayExe) + " limits has no " + name);
        return reply[name];
    };
    SongLimits limits;
    limits.min_speed_percent = need("min_speed_percent").get<long long>();
    limits.max_speed_percent = need("max_speed_percent").get<long long>();
    limits.normal_speed_percent = need("normal_speed_percent").get<long long>();
    limits.notes_file = need("notes_file").get<std::string>();
    limits.pro_drums = need("pro_drums").get<bool>();
    limits.hyhash = need("hyhash").get<std::string>();
    const nlohmann::json& length = need("song_length_ms");
    if (!length.is_null()) limits.song_length_ms = length.get<long long>();
    return limits;
}

std::optional<std::string> song_speed_refusal(std::optional<long long> song_speed, bool human,
                                              bool has_song, const SongLimits* limits) {
    if (!song_speed) return std::nullopt;
    const std::string kept = "nothing was started and no file was changed";
    if (!human || !has_song || limits == nullptr)
        return "refused: song_speed is set in the game's memory by the launch agent, which only a human "
               "launch with a song folder loads; " + kept;
    if (*song_speed < limits->min_speed_percent || *song_speed > limits->max_speed_percent)
        return "refused: song_speed " + std::to_string(*song_speed) + " is outside the game's range of " +
               std::to_string(limits->min_speed_percent) + " to " + std::to_string(limits->max_speed_percent) +
               " (TM-59); " + kept;
    return std::nullopt;
}

FrameSettings frame_settings(const std::string& settings_path) {
    FrameSettings read;
    auto video = [&](const char* key) -> std::optional<std::string> {
        try {
            return get_video_setting(settings_path, key);
        } catch (const std::exception&) {
            return std::nullopt;
        }
    };
    read.framerate = video(kFramerate);
    read.vsync = video(kVsync);
    try {
        read.frame_multiplier = get_game_setting(settings_path, kFrameMultiplier);
    } catch (const std::exception&) {
        read.frame_multiplier = std::nullopt;
    }
    return read;
}

std::string record_frame_settings(const std::string& session_dir, const std::string& settings_path,
                                  const FrameSettings& before) {
    const FrameSettings after = frame_settings(settings_path);
    auto value = [](const std::optional<std::string>& v) { return v ? nlohmann::ordered_json(*v) : nlohmann::ordered_json(); };
    auto text = [](const std::optional<std::string>& v) { return v ? *v : std::string("None"); };
    const std::string multiplier = kFrameMultiplier;
    nlohmann::ordered_json record;
    record[kFramerate] = value(after.framerate);
    record[kVsync] = value(after.vsync);
    record[multiplier + "_before"] = value(before.frame_multiplier);
    record[multiplier + "_after"] = value(after.frame_multiplier);
    const std::string path = (fs::u8path(session_dir) / kFrameSettingsFile).u8string();
    try {
        write_bytes(path, record.dump(1));
    } catch (const std::exception& e) {
        return std::string("frame settings not recorded (") + e.what() + ")";
    }
    return std::string("frame settings: ") + kFramerate + " " + text(after.framerate) + ", " + kVsync + " " +
           text(after.vsync) + ", " + multiplier + " " + text(before.frame_multiplier) + " before and " +
           text(after.frame_multiplier) + " after; recorded in " + path;
}

std::string backup(const std::string& backup_root, const std::string& key, const RegRunner& reg) {
    const fs::path folder = fs::u8path(backup_root) / (std::string(kBackupPrefix) + stamp());
    if (!fs::create_directories(hydra::os_path(folder)))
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

namespace {

// json.dumps(value, ensure_ascii=False) as the Python ch_stats printed a value
// that is not a string: each comma and colon is followed by one space.
std::string python_json_text(const nlohmann::ordered_json& v) {
    if (v.is_array()) {
        std::string out = "[";
        for (const auto& item : v) out += (out.size() > 1 ? ", " : "") + python_json_text(item);
        return out + "]";
    }
    if (v.is_object()) {
        std::string out = "{";
        for (const auto& [key, item] : v.items())
            out += (out.size() > 1 ? ", " : "") + nlohmann::ordered_json(key).dump(-1, ' ', false) + ": " +
                   python_json_text(item);
        return out + "}";
    }
    // json.dumps writes a float as its repr; nlohmann's dump can write more
    // digits than that.
    if (v.is_number_float()) return ch_facts::py_float_repr(v.get<double>());
    return v.dump(-1, ' ', false);
}

}  // namespace

std::string stats_text(const std::string& path) {
    std::string bytes = read_bytes(path);
    if (bytes.rfind("\xef\xbb\xbf", 0) == 0) bytes.erase(0, 3);
    const nlohmann::ordered_json stats = nlohmann::ordered_json::parse(bytes);
    auto value_text = [](const nlohmann::ordered_json& v) {
        return v.is_string() ? v.get<std::string>() : python_json_text(v);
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

std::optional<std::pair<long long, long long>> file_state(const std::string& path) {
    std::error_code ec;
    const fs::path p = hydra::os_path(path);
    const auto written = fs::last_write_time(p, ec);
    if (ec) return std::nullopt;
    const auto size = fs::file_size(p, ec);
    if (ec) return std::nullopt;
    return std::make_pair(static_cast<long long>(size),
                          static_cast<long long>(written.time_since_epoch().count()));
}

namespace {

bool parses(const std::string& path) {
    try {
        std::string bytes = read_bytes(path);
        if (bytes.rfind("\xef\xbb\xbf", 0) == 0) bytes.erase(0, 3);
        (void)nlohmann::json::parse(bytes);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// The song folder's name with every run of other characters made one "_".
std::string slug(const std::string& text) {
    std::string out;
    for (char c : text) {
        const bool plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
                           c == '-';
        if (plain)
            out += c;
        else if (out.empty() || out.back() != '_')
            out += '_';
    }
    while (!out.empty() && out.front() == '_') out.erase(0, 1);
    while (!out.empty() && out.back() == '_') out.pop_back();
    return out.empty() ? "song" : out;
}

}  // namespace

std::optional<std::string> wait_stats(const std::string& scorestats_path, const std::string& song_folder,
                                      const std::string& out_dir, double cap_s,
                                      const std::optional<std::pair<long long, long long>>& before,
                                      std::vector<std::string>& lines) {
    fs::create_directories(hydra::os_path(out_dir));
    bool changed = false;
    std::optional<std::string> copy;
    const Cap run_cap{"the run's cap", cap_s};
    const Cap poll = cap("STATS_POLL_S");
    const WaitResult waited = wait_capped(run_cap, [&] {
        const auto now = file_state(scorestats_path);
        if (!now || now == before) return false;
        changed = true;
        if (!parses(scorestats_path)) return false;
        const std::string name = "scorestats-" + slug(fs::u8path(song_folder).filename().u8string()) + "-" + stamp() +
                                 ".json";
        const std::string dest = hydra::join_folder(out_dir, name);
        fs::copy_file(hydra::os_path(scorestats_path), hydra::os_path(dest), fs::copy_options::overwrite_existing);
        copy = dest;
        return true;
    }, nullptr, &poll);
    const std::string after = std::to_string(static_cast<long long>(waited.waited_s)) + " s";
    if (copy)
        lines.push_back(std::string(kScorestats) + " changed after " + after + "; copied to " + *copy);
    else if (changed)
        lines.push_back(std::string(kScorestats) + " changed but was not valid JSON after " + after + "; nothing copied");
    else
        lines.push_back(std::string(kScorestats) + " unchanged after " + after + "; bot launch wrote no stats");
    return copy;
}

// The tool registration (tools.h).
namespace {

// The last stats copy ch_wait_stats made.
std::mutex last_stats_mutex;
std::optional<std::string> last_stats;

}  // namespace

std::optional<std::string> last_stats_copy() {
    std::lock_guard<std::mutex> lock(last_stats_mutex);
    return last_stats;
}

namespace {

std::string wait_stats_reply() {
    const std::optional<run_state::Run> run = run_state::current();
    if (!run) return "no run is open; start one with ch_start(song_folder)";
    if (!run->song_folder) return "no song was launched from the command line; nothing to wait for";
    const double cap_s = run_state::cap_for_end(
        run->song_length_ms ? std::optional<double>(static_cast<double>(*run->song_length_ms)) : std::nullopt);
    std::vector<std::string> lines;
    char cap_text[32];
    std::snprintf(cap_text, sizeof cap_text, "%.1f", cap_s);
    lines.push_back(std::string("waiting up to ") + cap_text + " s for " + kScorestats +
                    " to change (the song's " + std::to_string(run->song_length_ms.value_or(0)) +
                    " ms from hydra_replay limits, plus RUN_CAP_EXTRA_S)");
    const std::string path = hydra::join_folder(ch_machine::game_documents_dir(), kScorestats);
    const std::optional<std::string> copy =
        wait_stats(path, *run->song_folder, run->session_dir, cap_s, run->stats_before, lines);
    if (copy) {
        std::lock_guard<std::mutex> lock(last_stats_mutex);
        last_stats = copy;
    }
    std::string text;
    for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;
    return text;
}

const ch_host::ToolFile kFile("game_files", [](ch_host::Registry& r) {
    r.add_tool({"ch_wait_stats",
                "Wait, up to the run's cap (the song's length plus RUN_CAP_EXTRA_S), for the game to write new stats, "
                "and copy scorestats.json into the session folder.",
                {{"type", "object"}, {"properties", nlohmann::json::object()}},
                nullptr,
                [](const nlohmann::json&) { return mcp::ToolResult::ok(wait_stats_reply()); }});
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

}  // namespace ch_host::game_files
