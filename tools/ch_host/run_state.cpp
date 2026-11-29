// The open run's state; run_state.h says who reads and who writes it.

#include "run_state.h"

#include <mutex>
#include <stdexcept>
#include <utility>

#include "waits.h"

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

double cap_for_end(std::optional<long long> length_ms) {
    if (!length_ms) return cap("RUN_CAP_S").seconds;
    return static_cast<double>(*length_ms) / 1000.0 + cap("RUN_CAP_EXTRA_S").seconds;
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

}  // namespace ch_host::run_state
