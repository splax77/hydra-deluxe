// See launch.h.

#include "launch.h"

#include <windows.h>

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <thread>

#include "agent_stamp.h"
#include "core/winstr.h"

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

// The wait that releases a start's foreground lock (S6; see start_minimized
// in launch.h). Its thread waits, under `lock_cap`, for process `pid` to show
// a visible top-level window or to end, looking again every `poll`; then it
// releases the lock. Dropping it ends the wait at once and still releases.
class ForegroundLockHold {
public:
    ForegroundLockHold(unsigned long pid, HANDLE process, const Cap& lock_cap, const Cap& poll) {
        thread_ = std::thread([this, pid, process, lock_cap, poll] {
            const WaitResult waited = wait_capped(
                lock_cap,
                [this, pid, process] {
                    if (stopping()) return true;
                    return main_window(pid) != nullptr || WaitForSingleObject(process, 0) != WAIT_TIMEOUT;
                },
                &waker_, &poll);
            LockSetForegroundWindow(LSFW_UNLOCK);
            std::lock_guard lock(mutex_);
            result_ = waited;
        });
    }
    ~ForegroundLockHold() {
        {
            std::lock_guard lock(mutex_);
            stop_ = true;
        }
        waker_.wake();
        thread_.join();
    }
    ForegroundLockHold(const ForegroundLockHold&) = delete;
    ForegroundLockHold& operator=(const ForegroundLockHold&) = delete;

    std::optional<WaitResult> result() const {
        std::lock_guard lock(mutex_);
        return result_;
    }

private:
    bool stopping() {
        std::lock_guard lock(mutex_);
        return stop_;
    }

    mutable std::mutex mutex_;
    bool stop_ = false;
    std::optional<WaitResult> result_;
    Waker waker_;
    std::thread thread_;
};

namespace {

// Let go of what `s` owns: the lock's release wait first (it reads the
// process handle), the lock itself when it was taken and no wait ever ran,
// then the handles.
void drop_started(Started& s) {
    if (s.lock_hold) {
        s.lock_hold.reset();
    } else if (s.foreground_lock_taken) {
        LockSetForegroundWindow(LSFW_UNLOCK);
    }
    s.foreground_lock_taken = false;
    if (s.process != nullptr) CloseHandle(s.process);
    if (s.thread != nullptr) CloseHandle(s.thread);
    s.process = nullptr;
    s.thread = nullptr;
}

// Start the wait that releases `s`'s foreground lock, when it took one.
void start_lock_release(Started& s) {
    if (!s.foreground_lock_taken || s.lock_hold) return;
    s.lock_hold = std::make_unique<ForegroundLockHold>(s.pid, static_cast<HANDLE>(s.process),
                                                       cap("FOREGROUND_LOCK_CAP_S"), cap("LAUNCH_POLL_S"));
}

}  // namespace

Started::Started() = default;

Started::Started(Started&& other) noexcept
    : pid(other.pid),
      process(other.process),
      foreground_lock_taken(other.foreground_lock_taken),
      thread(other.thread),
      lock_hold(std::move(other.lock_hold)) {
    other.pid = 0;
    other.process = nullptr;
    other.thread = nullptr;
    other.foreground_lock_taken = false;
}

Started& Started::operator=(Started&& other) noexcept {
    if (this != &other) {
        drop_started(*this);
        pid = other.pid;
        process = other.process;
        thread = other.thread;
        foreground_lock_taken = other.foreground_lock_taken;
        lock_hold = std::move(other.lock_hold);
        other.pid = 0;
        other.process = nullptr;
        other.thread = nullptr;
        other.foreground_lock_taken = false;
    }
    return *this;
}

Started::~Started() { drop_started(*this); }

bool Started::foreground_lock_held() const {
    return foreground_lock_taken && (!lock_hold || !lock_hold->result());
}

std::optional<WaitResult> Started::foreground_lock_release() const {
    if (!lock_hold) return std::nullopt;
    return lock_hold->result();
}

bool Started::running() const {
    return process != nullptr && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
}

void Started::resume() {
    if (thread == nullptr)
        throw std::runtime_error("process " + std::to_string(pid) + " holds no suspended main thread to resume");
    const DWORD was = ResumeThread(thread);
    const DWORD error = was == static_cast<DWORD>(-1) ? GetLastError() : 0;
    CloseHandle(thread);
    thread = nullptr;
    if (was == static_cast<DWORD>(-1))
        throw std::runtime_error("resuming process " + std::to_string(pid) + "'s main thread failed: Windows error " +
                                 std::to_string(error));
    start_lock_release(*this);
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
    // The release wait's caps are read before the lock, so a limits file
    // that lacks them refuses the start with no lock taken.
    cap("FOREGROUND_LOCK_CAP_S");
    cap("LAUNCH_POLL_S");
    // S6: see start_minimized in launch.h for why the foreground is locked,
    // when it is released, and why a failed lock is not an error.
    const bool locked = LockSetForegroundWindow(LSFW_LOCK) != 0;
    const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                                   suspended ? CREATE_SUSPENDED : 0, nullptr,
                                   folder.empty() ? nullptr : folder.c_str(), &si, &pi);
    const DWORD error = ok ? 0 : GetLastError();
    if (null_in != INVALID_HANDLE_VALUE) CloseHandle(null_in);
    if (null_out != INVALID_HANDLE_VALUE) CloseHandle(null_out);
    if (!ok) {
        if (locked) LockSetForegroundWindow(LSFW_UNLOCK);
        throw std::runtime_error("could not start " + command[0] + ": Windows error " + std::to_string(error));
    }
    Started started;
    started.pid = pi.dwProcessId;
    started.process = pi.hProcess;
    started.foreground_lock_taken = locked;
    if (suspended) {
        started.thread = pi.hThread;
    } else {
        CloseHandle(pi.hThread);
        start_lock_release(started);
    }
    return started;
}

// ---- the human launch ----------------------------------------------------------

namespace {

using nlohmann::json;

// A byte string as the agent or the data file writes it (hex text such as
// "BA 00 00 00 00", or a list of numbers); nullopt when it is neither, so it
// never equals anything.
std::optional<std::vector<int>> byte_values(const json& value) {
    std::vector<int> out;
    if (value.is_string()) {
        std::string hex;
        for (char c : value.get<std::string>())
            if (!std::isspace(static_cast<unsigned char>(c))) hex += c;
        if (hex.size() % 2 != 0) return std::nullopt;
        for (size_t i = 0; i < hex.size(); i += 2) {
            if (!std::isxdigit(static_cast<unsigned char>(hex[i])) ||
                !std::isxdigit(static_cast<unsigned char>(hex[i + 1])))
                return std::nullopt;
            out.push_back(std::stoi(hex.substr(i, 2), nullptr, 16));
        }
        return out;
    }
    if (value.is_array()) {
        for (const json& v : value) {
            if (!v.is_number_integer()) return std::nullopt;
            out.push_back(v.get<int>());
        }
        return out;
    }
    return std::nullopt;
}

// A JSON value as a reply shows it: a string bare, anything else as JSON,
// a missing value as "None" (the Python's words).
std::string shown(const json& j, const char* key) {
    if (!j.contains(key) || j[key].is_null()) return "None";
    if (j[key].is_string()) return j[key].get<std::string>();
    return j[key].dump();
}

// A byte string for a reply line: its hex text, or what came if it is not one.
std::string bytes_text(const json& j, const char* key) {
    if (!j.contains(key) || j[key].is_null()) return "none";
    const auto values = byte_values(j[key]);
    if (!values) return j[key].dump();
    std::string text;
    char buf[4];
    for (int v : *values) {
        std::snprintf(buf, sizeof buf, "%02X", v & 0xFF);
        if (!text.empty()) text += ' ';
        text += buf;
    }
    return text;
}

std::string state_of(const json& j) { return j.is_object() && j.contains("state") && j["state"].is_string() ? j["state"].get<std::string>() : ""; }

std::string reason_or(const json& status, const char* fallback) {
    if (status.contains("reason") && status["reason"].is_string() && !status["reason"].get<std::string>().empty())
        return status["reason"].get<std::string>();
    return fallback;
}

std::string speed_line(const json& speed) {
    if (state_of(speed) == "set")
        return "song speed: set to " + shown(speed, "after") + "% in the game's memory by its own setter (" +
               shown(speed, "before") + " before, " + shown(speed, "after") + " after); no file was changed";
    return "song speed: " + shown(speed, "value") + "% " + shown(speed, "state") + "; before " + shown(speed, "before") +
           ", after " + shown(speed, "after");
}

std::string refused_text(const json& status, const json& patch) {
    return "launch.ts refused the patch: at the loader's entry it found " + bytes_text(status, "entry_before") +
           " (launch_patch.json expects " + bytes_text(patch, "entry_expect") + "), and at the patch it found " +
           bytes_text(status, "before") + " (expects " + bytes_text(patch, "expect") + ") and " +
           bytes_text(status, "after") + " after; the agent says: " + reason_or(status, "no reason given");
}

constexpr const char* kIdleAfterArm =
    "the launch agent answered idle after its arm reply, so it holds no arm and will never patch";
constexpr const char* kLoaderNoWarning =
    "warning: the game's command-line loader ran after the patch but read other bytes than the patch writes "
    "(launch_patch.json), so this launch may not have taken the patch";

std::string seconds_text(double s) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", s);
    return buf;
}

}  // namespace

std::string hold_line(const json& hold) {
    std::string line = "hold: " + shown(hold, "state");
    if (hold.contains("held_at_update") && !hold["held_at_update"].is_null())
        line += ", held at GameManager.Update call " + shown(hold, "held_at_update") + " with songTime " +
                shown(hold, "song_time_s") + " s";
    if (hold.contains("released_at_update") && !hold["released_at_update"].is_null())
        line += ", released at Update call " + shown(hold, "released_at_update");
    if (hold.contains("reason") && hold["reason"].is_string() && !hold["reason"].get<std::string>().empty())
        line += "; the agent says: " + hold["reason"].get<std::string>();
    return line;
}

std::optional<json> hold_state(HumanLaunch& launch, const Cap& cap) {
    if (!launch.hold) return std::nullopt;
    const json status = launch.agent->request({{"type", "status"}}, cap);
    if (!status.contains("hold") || !status["hold"].is_object())
        throw LaunchFailed("the launch armed a hold, but the launch agent's status has no hold part");
    return status["hold"];
}

json request_release(HumanLaunch& launch, const Cap& cap) { return launch.agent->request({{"type", "release"}}, cap); }

json read_launch_patch(const std::string& path) {
    json patch;
    try {
        patch = json::parse(hydra::read_file_text(path));
    } catch (const std::exception& e) {
        throw LaunchFailed("could not read " + path + ": " + e.what() + "; nothing was started");
    }
    if (!patch.is_object()) throw LaunchFailed(path + " holds no JSON object; nothing was started");
    if (!patch.contains("launch") || !patch["launch"].is_string() ||
        patch["launch"].get<std::string>() != kLaunchSuspended)
        throw LaunchFailed(path + ": `launch` is " + (patch.contains("launch") ? patch["launch"].dump() : "missing") +
                           ", and this host builds only the " + kLaunchSuspended +
                           " form; nothing was started");
    return patch;
}

std::string loader_ran(const json& status, const json& patch) {
    if (!status.contains("loader_runs") || !status["loader_runs"].is_number_integer() ||
        status["loader_runs"].get<long long>() <= 0)
        return kLoaderNotYet;
    const auto seen = status.contains("bytes_at_first_run") ? byte_values(status["bytes_at_first_run"]) : std::nullopt;
    const auto written = patch.contains("write") ? byte_values(patch["write"]) : std::nullopt;
    return seen && written && *seen == *written ? kLoaderYes : kLoaderNo;
}

std::vector<std::string> launch_status_lines(const json& status, const json& patch) {
    std::vector<std::string> lines;
    lines.push_back("launch patch: " + shown(status, "state") + "; at the patch " + bytes_text(status, "before") +
                    " before and " + bytes_text(status, "after") + " after; at the loader's entry " +
                    bytes_text(status, "entry_before"));
    if (status.contains("module") && status["module"].is_object())
        lines.push_back("module: base " + shown(status["module"], "base") + ", size " + shown(status["module"], "size"));
    if (state_of(status) == kLaunchIdle) lines.push_back("the launch agent holds no arm, so it will never patch");
    if (status.contains("patched_at_ms") && !status["patched_at_ms"].is_null())
        lines.push_back("patched at: " + shown(status, "patched_at_ms") + " ms on the agent's own clock (Date.now)");
    lines.push_back("loader runs since the patch: " + shown(status, "loader_runs") + "; bytes at its first run: " +
                    bytes_text(status, "bytes_at_first_run"));
    if (status.contains("speed") && status["speed"].is_object()) lines.push_back(speed_line(status["speed"]));
    if (status.contains("hold") && status["hold"].is_object()) lines.push_back(hold_line(status["hold"]));
    if (status.contains("reason") && status["reason"].is_string() && !status["reason"].get<std::string>().empty())
        lines.push_back("launch agent reason: " + status["reason"].get<std::string>());
    lines.push_back(kLoaderLine + loader_ran(status, patch));
    return lines;
}

std::vector<std::string> request_launch_status(HumanLaunch& launch, const Cap& cap) {
    json status;
    try {
        status = launch.agent->request({{"type", "status"}}, cap);
    } catch (const ReadFailed& e) {
        return {std::string("launch agent: status failed: ") + e.what()};
    }
    std::vector<std::string> lines = launch_status_lines(status, launch.patch);
    if (loader_ran(status, launch.patch) == kLoaderNo) lines.push_back(kLoaderNoWarning);
    return lines;
}

HumanLaunch launch_human(const std::vector<std::string>& command, const std::string& agent_path, const json& patch,
                         const std::string& log_path, std::optional<long long> song_speed, bool hold,
                         const std::function<void(const std::string&)>& out) {
    if (auto refusal = check_agent(agent_path))
        throw LaunchFailed("the launch agent may not load: " + *refusal + "; nothing was started");
    const Cap attach_cap = cap("LAUNCH_ATTACH_CAP_S");
    const Cap arm_cap = cap("LAUNCH_ARM_CAP_S");
    const Cap patch_cap = cap("LAUNCH_PATCH_CAP_S");
    const Cap poll = cap("LAUNCH_POLL_S");
    const std::string form = patch["launch"].get<std::string>();

    HumanLaunch launch;
    launch.patch = patch;
    launch.form = form;
    launch.hold = hold;
    launch.game = start_minimized(command, /*suspended=*/true);
    const unsigned long pid = launch.game.pid;
    out("started paused (" + form + "): process id " + std::to_string(pid));

    LiveSessionOptions options;
    options.agent_path = agent_path;
    options.log_path = log_path;
    options.target.pid = pid;
    options.log_writer_cap = cap("LOG_WRITER_CAP_S");
    options.out = out;
    launch.agent = std::make_unique<LiveSession>(std::move(options));

    auto fail = [&](const std::string& why) {
        std::vector<std::string> notes;
        if (!launch.game.running())
            notes.push_back("the game was killed");
        else if (TerminateProcess(static_cast<HANDLE>(launch.game.process), 1))
            notes.push_back("the game was killed");
        else
            notes.push_back("killing the game failed: Windows error " + std::to_string(GetLastError()));
        if (launch.agent) notes.push_back("launch agent: " + launch.agent->detach());
        std::string text = why;
        for (const std::string& n : notes) text += "; " + n;
        return LaunchFailed(text);
    };

    // The attach runs on its own thread, because Frida's attach to a process
    // that has not started yet has no cap of its own. On the cap the game is
    // killed, which ends the attach, and the thread is joined after.
    struct AttachBox {
        std::mutex mutex;
        bool finished = false;
        std::optional<std::string> error;
    };
    auto box = std::make_shared<AttachBox>();
    Waker waker;
    LiveSession* session = launch.agent.get();
    std::thread attacher([box, session, attach_cap, &waker] {
        std::optional<std::string> error;
        try {
            session->start(attach_cap);
        } catch (const std::exception& e) {
            error = e.what();
        }
        {
            std::lock_guard lock(box->mutex);
            box->finished = true;
            box->error = std::move(error);
        }
        waker.wake();
    });
    const WaitResult attached = wait_capped(
        attach_cap,
        [&] {
            std::lock_guard lock(box->mutex);
            return box->finished;
        },
        &waker, &poll);
    if (attached.capped()) {
        TerminateProcess(static_cast<HANDLE>(launch.game.process), 1);
        attacher.join();
        throw fail("the attach to process " + std::to_string(pid) + " had not finished after " +
                   seconds_text(attach_cap.seconds) + " s (LAUNCH_ATTACH_CAP_S)");
    }
    attacher.join();
    if (box->error) throw fail("the attach to process " + std::to_string(pid) + " failed: " + *box->error);
    out("launch agent attached; log: " + log_path);

    json arm = {{"type", "arm"}, {"patch", patch}};
    if (song_speed) arm["song_speed"] = *song_speed;
    if (hold) arm["hold"] = true;
    json armed;
    try {
        armed = launch.agent->request(arm, arm_cap);
    } catch (const ReadFailed& e) {
        const std::string capped = e.reason() == EndReason::cap ? " (LAUNCH_ARM_CAP_S)" : "";
        throw fail(std::string("the arm request failed: ") + e.what() + capped);
    }
    const std::string armed_state = state_of(armed);
    if (armed_state == kLaunchRefused) throw fail(refused_text(armed, patch));
    if (armed_state == kLaunchIdle) throw fail(kIdleAfterArm);
    if (armed_state != kLaunchWaiting && armed_state != kLaunchPatched)
        throw fail("the arm reply's state is " + shown(armed, "state") + ", not " + kLaunchWaiting);
    std::string modules;
    size_t module_count = 0;
    if (armed.contains("modules") && armed["modules"].is_array()) {
        for (const json& m : armed["modules"]) {
            modules += (modules.empty() ? "" : ", ") + (m.is_string() ? m.get<std::string>() : m.dump());
            ++module_count;
        }
    }
    out("armed; modules loaded now (" + std::to_string(module_count) + "): " + modules);

    try {
        launch.game.resume();
    } catch (const std::exception& e) {
        throw fail(e.what());
    }
    const auto resumed_at = std::chrono::steady_clock::now();
    out("resumed the game");

    auto since_resume = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - resumed_at).count();
    };
    // The last status that said patched while the speed was not yet set, so
    // the cap's failure can say the speed was what it waited for.
    std::optional<json> speed_wait;
    for (;;) {
        const double remaining = patch_cap.seconds - since_resume();
        if (remaining <= 0) {
            if (speed_wait) {
                const json& speed = (*speed_wait)["speed"];
                const std::string said = speed.is_object() ? speed_line(speed) : "no speed part";
                throw fail(std::string("the status said ") + kLaunchPatched +
                           " but the song speed was still not set " + seconds_text(patch_cap.seconds) +
                           " s after the resume (LAUNCH_PATCH_CAP_S); loader runs: " +
                           shown(*speed_wait, "loader_runs") + "; " + said);
            }
            throw fail(std::string("the status still said ") + kLaunchWaiting + " " +
                       seconds_text(patch_cap.seconds) + " s after the resume (LAUNCH_PATCH_CAP_S)");
        }
        json status;
        try {
            status = launch.agent->request({{"type", "status"}}, Cap{patch_cap.name, remaining});
        } catch (const ReadFailed& e) {
            const std::string capped = e.reason() == EndReason::cap ? " (LAUNCH_PATCH_CAP_S)" : "";
            throw fail(std::string("the status request failed: ") + e.what() + capped);
        }
        const std::string st = state_of(status);
        const json speed = status.contains("speed") ? status["speed"] : json();
        if (st == kLaunchPatched && song_speed && state_of(speed) != "set") {
            // Patched, but the loader has not run yet, so the speed waits.
            speed_wait = status;
            wait_capped(poll, [] { return false; });
            continue;
        }
        if (st == kLaunchPatched) {
            out("patched " + seconds_text(std::round(since_resume() * 10) / 10) + " s after the resume");
            for (const std::string& line : launch_status_lines(status, patch)) out(line);
            if (speed.is_object() && speed.contains("after") && speed["after"].is_number_integer())
                launch.song_speed = speed["after"].get<long long>();
            return launch;
        }
        if (st == kLaunchRefused && state_of(speed) == "refused")
            throw fail("launch.ts refused the song speed: " + speed_line(speed) + "; the agent says: " +
                       reason_or(status, "no reason given"));
        if (st == kLaunchRefused) throw fail(refused_text(status, patch));
        if (st == kLaunchIdle) throw fail(kIdleAfterArm);
        if (st != kLaunchWaiting) {
            std::string why = "the status reply's state is " + shown(status, "state");
            if (status.contains("reason") && status["reason"].is_string()) why += ": " + status["reason"].get<std::string>();
            throw fail(why);
        }
        wait_capped(poll, [] { return false; });
    }
}

void* main_window(unsigned long pid) {
    WindowSearch search{pid, nullptr};
    EnumWindows(find_window, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

}  // namespace ch_host
