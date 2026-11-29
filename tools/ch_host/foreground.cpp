// See launch.h, ForegroundWatch. Port of tools/ch_mcp/foreground.py (removed; git show b205e16ed:tools/ch_mcp/foreground.py).

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

#include "core/count_words.h"
#include "launch.h"
#include "waits.h"

namespace ch_host {

struct ForegroundWatch::State {
    unsigned long pid = 0;
    Cap poll;
    mutable std::mutex mutex;
    Waker waker;
    std::atomic<bool> stopped{false};
    std::atomic<bool> ended{false};
    bool game_in_front = false;
    int count = 0;
    std::vector<double> game_times;  // seconds since the watch started, one per count
    std::chrono::steady_clock::time_point started_at;
    std::thread thread;

    double since_start() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - started_at).count();
    }

    // Read the front window once and record a change. The game counts when
    // it is in front now and was not at the last poll.
    void poll_once() {
        HWND front = GetForegroundWindow();
        HWND game = static_cast<HWND>(main_window(pid));
        const bool in_front = game != nullptr && front == game;
        std::lock_guard<std::mutex> lock(mutex);
        if (stopped) return;
        if (in_front && !game_in_front) {
            ++count;
            game_times.push_back(since_start());
        }
        game_in_front = in_front;
    }
};

ForegroundWatch::ForegroundWatch(unsigned long pid) : state_(std::make_unique<State>()) {
    State& s = *state_;
    s.pid = pid;
    s.poll = cap("FOREGROUND_POLL_S");
    s.started_at = std::chrono::steady_clock::now();
    s.thread = std::thread([&s] {
        while (!s.stopped) {
            s.poll_once();
            // The poll cap is the time between two reads; stop() wakes it.
            wait_capped(s.poll, [&s] { return s.stopped.load(); }, &s.waker);
        }
        s.ended = true;
    });
}

ForegroundWatch::~ForegroundWatch() {
    stop();
    if (state_->thread.joinable()) state_->thread.join();
}

void ForegroundWatch::stop() {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->stopped = true;
    }
    state_->waker.wake();
}

bool ForegroundWatch::running() const { return !state_->stopped && !state_->ended; }

int ForegroundWatch::count() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->count;
}

std::string ForegroundWatch::line() const {
    int n = 0;
    std::vector<double> times;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        n = state_->count;
        times = state_->game_times;
    }
    std::string text = "foreground went to the game " + hydra::counted(static_cast<int64_t>(n), "time", "times");
    if (running()) text += " so far";
    if (!times.empty()) {
        text += "\nforeground went to the game at (since the watch started): ";
        for (size_t i = 0; i < times.size(); ++i) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.1f s", times[i]);
            text += (i ? ", " : "") + std::string(buf);
        }
    }
    return text;
}

}  // namespace ch_host
