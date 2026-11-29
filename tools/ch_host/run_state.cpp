// The open run's state; run_state.h says who reads and who writes it.

#include "run_state.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <memory>

#include <mutex>
#include <stdexcept>
#include <utility>

#include "core/winstr.h"
#include "json.hpp"
#include "launch.h"
#include "report.h"
#include "run_limits.h"
#include "tools.h"
#include "waits.h"

namespace fs = std::filesystem;

namespace ch_host::run_state {

namespace {

struct State {
    std::mutex mutex;
    std::optional<Run> run;
    std::function<std::string()> make_backup;
    // A backup taken for a game the host did not start, kept until ch_stop.
    std::string adopted_backup;
};

State& state() {
    static State s;
    return s;
}

struct Hook {
    std::string name;
    StopHook hook;
};

// Hooks are added while main.cpp runs the ToolFiles, before any tool runs, so
// they need no lock of their own beyond this one.
std::mutex& hooks_mutex() {
    static std::mutex m;
    return m;
}

std::vector<Hook>& hooks() {
    static std::vector<Hook> h;
    return h;
}

}  // namespace

bool launched() {
    std::lock_guard lock(state().mutex);
    return state().run.has_value();
}

std::optional<Clock::time_point> launched_at() {
    std::lock_guard lock(state().mutex);
    return state().run ? state().run->launched_at : std::nullopt;
}

std::optional<unsigned long> pid() {
    std::lock_guard lock(state().mutex);
    if (!state().run) return std::nullopt;
    return state().run->pid;
}

std::optional<std::string> session_dir() {
    std::lock_guard lock(state().mutex);
    if (!state().run) return std::nullopt;
    return state().run->session_dir;
}

std::optional<long long> song_length_ms() {
    std::lock_guard lock(state().mutex);
    return state().run ? state().run->song_length_ms : std::nullopt;
}

std::optional<long long> song_speed() {
    std::lock_guard lock(state().mutex);
    return state().run ? state().run->song_speed : std::nullopt;
}

bool song_held() {
    std::lock_guard lock(state().mutex);
    return state().run && state().run->song_held;
}

double cap_for_end(std::optional<double> length_ms, const std::string& run_limits,
                   const std::vector<std::string>& margins) {
    if (!length_ms) return read_cap(run_limits, "RUN_CAP_S").seconds;
    double cap_s = *length_ms / 1000.0;
    for (const std::string& margin : margins) cap_s += read_cap(run_limits, margin).seconds;
    return cap_s;
}

double cap_for_end(std::optional<double> length_ms, const std::string& run_limits) {
    return cap_for_end(length_ms, run_limits, {"RUN_CAP_EXTRA_S"});
}

double cap_for_end(std::optional<double> length_ms) {
    return cap_for_end(length_ms, run_limits_path());
}

std::vector<std::string> ensure_backup() {
    std::lock_guard lock(state().mutex);
    State& s = state();
    if (s.run && !s.run->backup_dir.empty()) return {};
    if (!s.run && !s.adopted_backup.empty()) return {};
    if (!s.make_backup) throw std::runtime_error("no backup maker is set; nothing was changed");
    const std::string folder = s.make_backup();
    if (s.run)
        s.run->backup_dir = folder;
    else
        s.adopted_backup = folder;
    return {"rewired registry backed up to " + folder};
}

std::optional<std::string> backup_dir() {
    std::lock_guard lock(state().mutex);
    if (state().run && !state().run->backup_dir.empty()) return state().run->backup_dir;
    if (!state().adopted_backup.empty()) return state().adopted_backup;
    return std::nullopt;
}

void add_stop_hook(std::string name, StopHook hook) {
    std::lock_guard lock(hooks_mutex());
    hooks().push_back({std::move(name), std::move(hook)});
}

std::vector<std::string> run_stop_hooks() {
    std::vector<Hook> copy;
    {
        std::lock_guard lock(hooks_mutex());
        copy = hooks();
    }
    std::vector<std::string> lines;
    for (const Hook& h : copy) {
        try {
            for (std::string& line : h.hook()) lines.push_back(std::move(line));
        } catch (const std::exception& e) {
            lines.push_back(h.name + " stop failed: " + e.what());
        }
    }
    return lines;
}

void open_run(Run run) {
    std::lock_guard lock(state().mutex);
    if (state().run) throw std::logic_error("a run is already open");
    if (run.backup_dir.empty() && !state().adopted_backup.empty())
        run.backup_dir = std::exchange(state().adopted_backup, {});
    state().run = std::move(run);
}

void close_run() {
    std::lock_guard lock(state().mutex);
    state().run.reset();
    state().adopted_backup.clear();
}

std::optional<Run> current() {
    std::lock_guard lock(state().mutex);
    return state().run;
}

void set_backup_maker(std::function<std::string()> make) {
    std::lock_guard lock(state().mutex);
    state().make_backup = std::move(make);
}


void adopt_backup(std::string folder) {
    std::lock_guard lock(state().mutex);
    state().adopted_backup = std::move(folder);
}

// ---- ch_start's checks, which come before any backup or launch ----

std::optional<std::string> start_refusal(const StartRequest& request, const std::string& documents_dir,
                                         std::optional<game_files::SongLimits>* limits) {
    if (request.human && !request.song_folder)
        return std::string("refused: a human launch needs a song folder, because the game's command-line loader, "
                           "whose bot byte the launch patches, runs only with --song");
    if (request.song_folder) {
        try {
            *limits = game_files::song_limits(*request.song_folder);
        } catch (const std::exception& e) {
            return std::string("refused: the song's facts could not be read (") + e.what() +
                   "); nothing was started and no file was changed";
        }
    }
    const game_files::SongLimits* song = limits->has_value() ? &**limits : nullptr;
    if (auto refusal = game_files::song_speed_refusal(request.song_speed, request.human,
                                                      request.song_folder.has_value(), song))
        return refusal;
    if (song && song->pro_drums) {
        const std::string& player = request.player;
        const size_t comma = player.find(',');
        const std::string instrument = player.substr(0, comma);
        const std::string difficulty = comma == std::string::npos ? "" : player.substr(comma + 1);
        if (instrument != kProDrumsInstrument)
            return "refused: song.ini says pro_drums = True but the player is " + player + "; pass the player " +
                   kProDrumsInstrument + "," + (difficulty.empty() ? "<difficulty>" : difficulty) +
                   " to play pro drums; nothing was started and no file was changed";
    }
    if (request.frame_multiplier) {
        const std::string settings = hydra::join_folder(documents_dir, game_files::kSettings);
        if (auto refusal = game_files::frame_multiplier_refusal(settings, *request.frame_multiplier))
            return refusal;
    }
    return std::nullopt;
}

std::optional<std::string> quiet_refusal(std::vector<std::string>* quiet_lines) {
    const ch_machine::RunLimits run_limits = ch_machine::RunLimits::load(run_limits_path());
    const ch_machine::QuietReport report = ch_machine::quiet_report(run_limits, ch_machine::home_folder());
    if (!report.quiet) return ch_machine::refusal_text(report);
    if (quiet_lines) *quiet_lines = report.lines;
    return std::nullopt;
}

std::string launch_agent_path() { return (fs::u8path(CH_AGENT_DIR) / "launch.js").u8string(); }

std::string launch_patch_path() { return CH_LAUNCH_PATCH_JSON; }

std::vector<std::string> launch_command(const std::string& exe, const StartRequest& request) {
    if (!request.song_folder) return {exe};
    std::vector<std::string> command = {exe, "--song", *request.song_folder, "--player", request.player};
    if (request.profile) {
        command.push_back("--profile");
        command.push_back(*request.profile);
    }
    return command;
}

namespace {

// ---- what only the tools below hold ----

struct Tools {
    std::mutex mutex;  // one start, stop or status at a time
    std::optional<Started> game;
    // The human launch's agent and patch; its game is moved into `game`.
    std::unique_ptr<HumanLaunch> human;
    std::unique_ptr<ForegroundWatch> watch;
    std::unique_ptr<RecorderLink> recorder;
    std::optional<std::string> session;  // the newest session folder
    std::optional<std::string> marked;   // the backup the marker names
    std::optional<std::string> marker_line;
    bool from_marker = false;  // the adopted backup came from a marker
    int count = 0;
};

Tools& tools() {
    static Tools t;
    return t;
}

// Guards Tools::watch for foreground_line. Whoever sets or resets the watch
// holds both this and Tools::mutex, so a reader under Tools::mutex needs
// nothing more.
std::mutex& watch_mutex() {
    static std::mutex m;
    return m;
}

std::string temp_root() {
    wchar_t buf[MAX_PATH + 1] = {};
    const DWORD n = GetTempPathW(MAX_PATH + 1, buf);
    std::string root = hydra::wide_to_utf8(std::wstring(buf, n));
    while (!root.empty() && (root.back() == '\\' || root.back() == '/')) root.pop_back();
    return root;
}

std::string marker_path() { return hydra::join_folder(temp_root(), kOpenRunMarker); }

std::string restore_hint(const std::string& backup_dir) {
    return "reg import \"" + hydra::join_folder(backup_dir, game_files::kRegistryBackup) + "\"";
}

bool pid_running(unsigned long pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h == nullptr) return GetLastError() != ERROR_INVALID_PARAMETER;
    DWORD code = 0;
    const bool running = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
    CloseHandle(h);
    return running;
}

std::string new_session_folder() {
    Tools& t = tools();
    ++t.count;
    const std::string folder = hydra::join_folder(
        temp_root(), std::string(kSessionPrefix) + std::to_string(GetCurrentProcessId()) + "_" +
                         std::to_string(t.count));
    fs::create_directories(hydra::os_path(folder));
    t.session = folder;
    return folder;
}

// Name `folder` in the marker; a marker already there is never replaced.
void write_marker(const std::string& folder, std::vector<std::string>& lines) {
    const std::string path = marker_path();
    const std::string temp = path + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
    try {
        {
            std::ofstream f(hydra::os_path(temp), std::ios::binary | std::ios::trunc);
            f << nlohmann::json{{"pid", GetCurrentProcessId()}, {"folder", folder}}.dump();
            if (!f) throw std::runtime_error("could not write " + temp);
        }
        if (!MoveFileExW(hydra::win32_path(temp).c_str(), hydra::win32_path(path).c_str(), 0))
            throw std::runtime_error("could not rename it to " + path + ": Windows error " +
                                     std::to_string(GetLastError()));
    } catch (const std::exception& e) {
        std::error_code ec;
        fs::remove(hydra::os_path(temp), ec);
        lines.push_back(std::string("open-run marker not written (") + e.what() +
                        "); if this worker is killed, restore by hand with " + restore_hint(folder));
        return;
    }
    tools().marked = folder;
}

void delete_marker(std::vector<std::string>& lines) {
    Tools& t = tools();
    if (!t.marked) return;
    const std::string folder = *t.marked;
    t.marked.reset();
    std::error_code ec;
    fs::remove(hydra::os_path(marker_path()), ec);
    if (ec)
        lines.push_back("open-run marker " + marker_path() + " was not deleted (" + ec.message() +
                        "); delete it by hand, or the next worker adopts " + folder + ", which is already restored");
}

std::string age_of(const std::string& folder) {
    std::error_code ec;
    const auto written = fs::last_write_time(hydra::os_path(folder), ec);
    if (ec) return "age unknown";
    const auto age = std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - written);
    return std::to_string(age.count()) + " s old";
}

// A marker a previous worker left: adopt its backup, delete a marker whose
// backup is gone, or leave it with a line saying why.
void read_marker_at_start() {
    Tools& t = tools();
    const std::string path = marker_path();
    std::error_code ec;
    if (!fs::exists(hydra::os_path(path), ec)) return;
    try {
        std::ifstream f(hydra::os_path(path), std::ios::binary);
        const nlohmann::json marker = nlohmann::json::parse(f);
        const unsigned long pid = marker.at("pid").get<unsigned long>();
        const std::string folder = marker.at("folder").get<std::string>();
        if (!fs::is_directory(hydra::os_path(folder))) {
            fs::remove(hydra::os_path(path));
            t.marker_line = "a previous worker (pid " + std::to_string(pid) +
                            ") left a marker for a backup that is gone: " + folder + "; the marker was deleted";
        } else if (pid_running(pid)) {
            t.marker_line = "process " + std::to_string(pid) +
                            " was running when this worker started, and its marker holds a backup open: " + folder +
                            "; it was not adopted, because that may be a second session's worker with a live run; "
                            "if it is not, restore by hand with " + restore_hint(folder) + " and delete " + path;
        } else if (!fs::is_regular_file(hydra::os_path(hydra::join_folder(folder, game_files::kBackupManifest)))) {
            t.marker_line = "a previous worker (pid " + std::to_string(pid) + ") left a marker, but " + folder +
                            " holds no " + game_files::kBackupManifest + "; it was not adopted and " + path +
                            " was left in place";
        } else {
            t.marker_line = "a previous worker (pid " + std::to_string(pid) + ") left a backup open: " + folder +
                            ", " + age_of(folder) + "; ch_stop restores the Rewired key from it";
            adopt_backup(folder);
            t.marked = folder;
            t.from_marker = true;
        }
    } catch (const std::exception& e) {
        t.marker_line = "open-run marker " + path + " was left in place and nothing was adopted: " + e.what();
    }
}

// Put the key back from `backup_dir`; false when it failed, with the lines saying so.
bool restore(const std::string& backup_dir, std::vector<std::string>& lines) {
    lines.push_back("restoring the backup from " + backup_dir);
    try {
        for (std::string& line : game_files::restore_registry(backup_dir)) lines.push_back(std::move(line));
        return true;
    } catch (const game_files::RestoreError& e) {
        lines.push_back("restore failed on " + e.name + ": " + e.what() + "; the backup is still in " + backup_dir +
                        "; restore by hand with " + restore_hint(backup_dir));
        return false;
    }
}

// ch_stop's steps: the recorder, every stop hook, the game, the key.
bool stop_all(std::vector<std::string>& lines) {
    Tools& t = tools();
    if (t.recorder) {
        if (auto line = t.recorder->stop()) lines.push_back(*line);
    }
    for (std::string& line : run_stop_hooks()) lines.push_back(std::move(line));
    const std::optional<Run> run = current();
    if (run) {
        if (t.watch) {
            t.watch->stop();
            lines.push_back(t.watch->line());
        }
        if (t.human) {
            lines.push_back("launch agent: " + t.human->agent->detach());
            t.human.reset();
        }
        if (t.game && t.game->running()) {
            TerminateProcess(static_cast<HANDLE>(t.game->process), 1);
            const Cap exit_check = cap("EXIT_CHECK_S");
            std::optional<std::string> unwatched;
            bool exited = false;
            try {
                exited = !game_files::wait_for_exit(t.game->process, exit_check).capped();
            } catch (const std::runtime_error& e) {
                unwatched = e.what();
            }
            if (exited)
                lines.push_back("stopped the game");
            else if (unwatched)
                lines.push_back(std::string(kProcessName) + " (pid " + std::to_string(run->pid) +
                                ") was told to stop, but its exit was not waited for: " + *unwatched);
            else
                lines.push_back(std::string(kProcessName) + " (pid " + std::to_string(run->pid) +
                                ") was told to stop but was still running after EXIT_CHECK_S (" +
                                std::to_string(static_cast<long long>(cap("EXIT_CHECK_S").seconds)) + " s)");
        }
        if (!run->backup_dir.empty() && !restore(run->backup_dir, lines)) return false;
        if (t.game && t.game->running())
            lines.push_back("the game is still running and may write the registry key again when it closes; after "
                            "closing it, run " + restore_hint(run->backup_dir));
        close_run();
        t.game.reset();
        {
            std::lock_guard watch_lock(watch_mutex());
            t.watch.reset();
        }
        delete_marker(lines);
        return true;
    }
    if (const std::optional<std::string> adopted = backup_dir()) {
        lines.push_back("the server did not start the game, so it does not close it");
        if (!restore(*adopted, lines)) return false;
        lines.push_back("if the game is still running it may write the registry key again when it closes; after "
                        "closing it, run " + restore_hint(*adopted));
        close_run();
        t.from_marker = false;
        t.marker_line.reset();
        delete_marker(lines);
        return true;
    }
    lines.push_back("no run is open and no backup was taken; nothing to restore");
    return true;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) {
        if (!text.empty()) text += "\n";
        text += line;
    }
    return text;
}

std::optional<std::string> string_arg(const nlohmann::json& args, const char* name) {
    if (args.contains(name) && args[name].is_string()) return args[name].get<std::string>();
    return std::nullopt;
}

std::optional<long long> whole_arg(const nlohmann::json& args, const char* name) {
    if (!args.contains(name) || args[name].is_null()) return std::nullopt;
    if (!args[name].is_number_integer()) throw std::invalid_argument(std::string(name) + " must be a whole number");
    return args[name].get<long long>();
}

std::string ch_start(const StartRequest& request) {
    std::lock_guard lock(tools().mutex);
    Tools& t = tools();
    const std::string documents = ch_machine::game_documents_dir();
    std::optional<game_files::SongLimits> limits;
    if (auto refusal = start_refusal(request, documents, &limits)) return *refusal;
    std::vector<std::string> lines;
    if (t.from_marker)
        return "refused: a previous worker left a backup open: " + backup_dir().value_or("") + ", " +
               age_of(backup_dir().value_or("")) + "; call ch_stop to restore it, then ch_start";
    if (launched() || backup_dir()) {
        lines.push_back("a run was open; stopping it first:");
        if (!stop_all(lines)) {
            lines.push_back("the new run was not started");
            return joined(lines);
        }
    }
    const ch_machine::RunLimits run_limits = ch_machine::RunLimits::load(run_limits_path());
    std::vector<std::string> quiet_lines;
    if (auto refusal = quiet_refusal(&quiet_lines)) {
        lines.push_back(*refusal);
        return joined(lines);
    }
    lines.insert(lines.end(), quiet_lines.begin(), quiet_lines.end());
    const std::string session = new_session_folder();
    const std::optional<long long> length = limits ? limits->song_length_ms : std::nullopt;
    if (request.song_folder && !length) {
        lines.push_back("refused: Hydra finds no song end for " + *request.song_folder +
                        ", so the run would have no cap; nothing was started");
        return joined(lines);
    }
    const double run_cap_s =
        cap_for_end(length ? std::optional<double>(static_cast<double>(*length)) : std::nullopt);
    if (!t.recorder) t.recorder = std::make_unique<RecorderLink>(run_limits.seconds("recorder_exit_cap_s"));
    const std::string recorder_exe = hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), kRecorderExe);
    for (std::string& line : t.recorder->start(recorder_exe, session, GetCurrentProcessId(), run_cap_s, 0))
        lines.push_back(std::move(line));

    std::string backup;
    try {
        backup = game_files::backup(session);
    } catch (const std::exception& e) {
        if (auto line = t.recorder->stop()) lines.push_back(*line);
        lines.push_back(std::string("the backup failed (") + e.what() + "); nothing was started and no file was changed");
        return joined(lines);
    }
    lines.push_back("backup folder: " + backup);
    write_marker(backup, lines);
    const std::vector<std::string> command = launch_command(kGameExe, request);
    const auto stats_before = game_files::file_state(hydra::join_folder(documents, game_files::kScorestats));
    const std::string settings = hydra::join_folder(documents, game_files::kSettings);
    auto failed_start = [&](const std::string& line) {
        if (auto stopped = t.recorder->stop()) lines.push_back(*stopped);
        lines.push_back(line);
        if (restore(backup, lines)) delete_marker(lines);
        else adopt_backup(backup);
        t.game.reset();
        t.human.reset();
        return joined(lines);
    };
    try {
        // The patch file is read first, so a bad one stops the launch before
        // any setting is changed.
        const nlohmann::json patch = request.human ? read_launch_patch(launch_patch_path()) : nlohmann::json();
        const game_files::FrameSettings before = game_files::frame_settings(settings);
        for (std::string& line : game_files::set_run_settings(documents, request.frame_multiplier))
            lines.push_back(std::move(line));
        lines.push_back(game_files::record_frame_settings(session, settings, before));
        lines.push_back("starting: " + joined(command));
        if (request.human) {
            t.human = std::make_unique<HumanLaunch>(launch_human(
                command, launch_agent_path(), patch, hydra::join_folder(session, "launch.jsonl"), request.song_speed,
                request.hold, [&lines](const std::string& line) { lines.push_back(line); }));
            t.game = std::move(t.human->game);
        } else {
            t.game = start_minimized(command);
        }
    } catch (const LaunchFailed& e) {
        return failed_start(std::string("the human launch failed: ") + e.what());
    } catch (const std::exception& e) {
        return failed_start(std::string("could not start the game: ") + e.what());
    }
    lines.push_back("game process id: " + std::to_string(t.game->pid));
    Run run{t.game->pid, Clock::now(), session, backup, length, stats_before, request.song_folder};
    if (t.human) {
        run.song_speed = t.human->song_speed;
        run.song_held = t.human->hold;
    }
    open_run(std::move(run));
    if (auto line = t.recorder->send("pid " + std::to_string(t.game->pid))) lines.push_back(*line);
    {
        auto watch = std::make_unique<ForegroundWatch>(t.game->pid);
        std::lock_guard watch_lock(watch_mutex());
        t.watch = std::move(watch);
    }
    if (!length)
        lines.push_back("song length: none (no song on the command line; pick one in the game's menu)");
    else
        lines.push_back("song length: " + std::to_string(*length) + " ms, from hydra_replay limits");
    return joined(lines);
}

}  // namespace

std::optional<std::string> foreground_line() {
    std::lock_guard watch_lock(watch_mutex());
    const Tools& t = tools();
    if (!t.watch) return std::nullopt;
    return t.watch->line();
}

bool human_launch() {
    std::lock_guard lock(tools().mutex);
    return tools().human != nullptr;
}

bool with_human_launch(const std::function<void(HumanLaunch&)>& use) {
    std::lock_guard lock(tools().mutex);
    Tools& t = tools();
    if (!t.human) return false;
    use(*t.human);
    return true;
}

std::optional<std::string> tell_recorder(const std::string& line) {
    std::lock_guard lock(tools().mutex);
    Tools& t = tools();
    if (!t.recorder) return std::string("machine recorder: none started, so it was not told \"") + line + "\"";
    return t.recorder->send(line);
}

std::string recorder_samples_line() {
    std::lock_guard lock(tools().mutex);
    Tools& t = tools();
    return t.recorder ? t.recorder->samples_line() : "machine recorder: none started";
}

namespace {

std::string ch_status() {
    std::lock_guard lock(tools().mutex);
    Tools& t = tools();
    std::vector<std::string> lines;
    const std::optional<Run> run = current();
    if (run) {
        const bool running = t.game && t.game->running();
        lines.push_back("game: started by the server, pid " + std::to_string(run->pid) + ", " +
                        (running ? "running" : "not running"));
        lines.push_back("song: " + (run->song_folder ? *run->song_folder : std::string("none (started at the menu)")));
        lines.push_back("backup folder: " + run->backup_dir);
        if (t.human) {
            lines.push_back("player: human (" + t.human->form + " launch)");
            for (std::string& line : request_launch_status(*t.human, cap("READ_CAP_S"))) lines.push_back(std::move(line));
        }
    } else if (const std::optional<std::string> adopted = backup_dir()) {
        lines.push_back("game: not started by the server");
        lines.push_back("backup folder: " + *adopted);
    } else {
        lines.push_back("game: no run open, and no backup taken");
    }
    if (t.marker_line) lines.push_back(*t.marker_line);
    if (t.watch) lines.push_back(t.watch->line());
    if (t.session) lines.push_back("scratch folder: " + *t.session);
    lines.push_back(t.recorder ? t.recorder->line() : "machine recorder: none started");
    lines.push_back("last stats copy: " + game_files::last_stats_copy().value_or("none"));
    return joined(lines);
}

const ch_host::ToolFile kRunFile("run_state", [](ch_host::Registry& r) {
    read_marker_at_start();
    set_backup_maker([] {
        Tools& t = tools();
        const std::string root = t.session ? *t.session : new_session_folder();
        std::vector<std::string> lines;
        const std::string folder = game_files::backup(root);
        write_marker(folder, lines);
        return folder;
    });
    r.add_tool({"ch_start",
                "Check the machine is quiet, start a machine recorder, back up the Rewired registry key, set "
                "settings.ini's pause_on_focus_lost line (and simulated_frame_multiplier with frame_multiplier), then "
                "launch the game minimized. With song_folder the bot plays it; with none the game opens at its menu. "
                "With human=True and a song folder a human player on the virtual kit plays it instead, through the "
                "launch agent's patch (song_speed sets the game's speed then, and hold, on by default, holds the song "
                "at its first frame until a release).",
                {{"type", "object"},
                 {"properties",
                  {{"song_folder", {{"type", "string"}}},
                   {"player", {{"type", "string"}}},
                   {"profile", {{"type", "string"}}},
                   {"human", {{"type", "boolean"}}},
                   {"frame_multiplier", {{"type", "integer"}}},
                   {"song_speed", {{"type", "integer"}}},
                   {"hold", {{"type", "boolean"}}}}}},
                nullptr,
                [](const nlohmann::json& args) {
                    StartRequest request;
                    request.song_folder = string_arg(args, "song_folder");
                    if (request.song_folder)
                        request.song_folder = fs::absolute(hydra::os_path(*request.song_folder)).u8string();
                    request.player = string_arg(args, "player").value_or(kDefaultPlayer);
                    request.profile = string_arg(args, "profile");
                    request.human = args.contains("human") && args["human"].is_boolean() && args["human"].get<bool>();
                    request.frame_multiplier = whole_arg(args, "frame_multiplier");
                    request.song_speed = whole_arg(args, "song_speed");
                    if (args.contains("hold") && args["hold"].is_boolean()) request.hold = args["hold"].get<bool>();
                    return mcp::ToolResult::ok(ch_start(request));
                }});
    r.add_tool({"ch_stop",
                "Stop the machine recorder, run every tool file's stop hook, stop the game the server started and put "
                "the Rewired registry key back. A game the server did not start is left running; only the key is "
                "restored.",
                {{"type", "object"}, {"properties", nlohmann::json::object()}},
                nullptr,
                [](const nlohmann::json&) {
                    std::lock_guard lock(tools().mutex);
                    std::vector<std::string> lines;
                    stop_all(lines);
                    return mcp::ToolResult::ok(joined(lines));
                }});
    r.add_tool({"ch_status",
                "The game side of the session: the run, the backup folder, the marker, the foreground count, the "
                "scratch folder and the machine recorder.",
                {{"type", "object"}, {"properties", nlohmann::json::object()}},
                nullptr,
                [](const nlohmann::json&) { return mcp::ToolResult::ok(ch_status()); }});
    r.add_open_items([] {
        std::vector<std::string> open;
        if (const std::optional<Run> run = current())
            open.push_back("a run is open: game pid " + std::to_string(run->pid) + ", backup " + run->backup_dir);
        else if (const std::optional<std::string> adopted = backup_dir())
            open.push_back("a backup is held for a game the server did not start: " + *adopted);
        {
            std::lock_guard lock(tools().mutex);
            if (tools().recorder && tools().recorder->running()) open.push_back(tools().recorder->line());
        }
        return open;
    });
});

}  // namespace

}  // namespace ch_host::run_state
