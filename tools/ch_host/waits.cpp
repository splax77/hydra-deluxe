#include "waits.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <thread>

#include "core/winstr.h"
#include "json.hpp"

namespace ch_host {

namespace {

// A seconds value as a reply shows it: "10 s", "0.5 s".
std::string seconds_text(double s) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g s", s);
    return buf;
}

}  // namespace

std::chrono::milliseconds Cap::duration() const {
    return std::chrono::milliseconds(static_cast<long long>(std::llround(seconds * 1000.0)));
}

std::string run_limits_path() {
    return hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), "run_limits.json");
}

Cap read_cap(const std::string& path, std::string_view name) {
    const std::string key(name);
    nlohmann::json doc;
    try {
        doc = nlohmann::json::parse(hydra::read_file_text(path));
    } catch (const std::exception& e) {
        throw std::runtime_error(path + " could not be read for " + key + ": " + e.what());
    }
    const nlohmann::json* limits = doc.contains("limits") ? &doc["limits"] : nullptr;
    if (!limits || !limits->is_object() || !limits->contains(key))
        throw std::runtime_error(path + " holds no limit named " + key);
    const nlohmann::json& row = (*limits)[key];
    if (!row.is_object() || !row.contains("value") || !row["value"].is_number() ||
        row.value("unit", std::string()) != "s")
        throw std::runtime_error(path + ": " + key + " is not a number in seconds");
    return Cap{key, row["value"].get<double>()};
}

Cap cap(std::string_view name) { return read_cap(run_limits_path(), name); }

void Waker::wake() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++wakes_;
    }
    changed_.notify_all();
}

std::string WaitResult::cap_line() const {
    if (!capped()) return {};
    return cap.name + " (" + seconds_text(cap.seconds) + ") ended the wait";
}

WaitResult wait_capped(const Cap& cap, const std::function<bool()>& ready, Waker* waker,
                       const Cap* poll) {
    using clock = std::chrono::steady_clock;
    const clock::time_point began = clock::now();
    const clock::time_point deadline = began + cap.duration();
    WaitResult out;
    out.cap = cap;
    auto finish = [&](WaitEnd end) {
        out.end = end;
        out.waited_s = std::chrono::duration<double>(clock::now() - began).count();
        return out;
    };
    if (ready()) return finish(WaitEnd::ready);
    unsigned long long seen = 0;
    if (waker) {
        std::lock_guard<std::mutex> lock(waker->mutex_);
        seen = waker->wakes_;
    }
    for (;;) {
        const clock::time_point now = clock::now();
        if (now >= deadline) return finish(WaitEnd::capped);
        clock::time_point until = deadline;
        if (poll) until = std::min(until, now + poll->duration());
        if (waker) {
            std::unique_lock<std::mutex> lock(waker->mutex_);
            waker->changed_.wait_until(lock, until, [&] { return waker->wakes_ != seen; });
            if (waker->wakes_ != seen) {
                seen = waker->wakes_;
                out.woken = true;
            }
        } else {
            std::this_thread::sleep_until(until);
        }
        if (ready()) return finish(WaitEnd::ready);
    }
}

}  // namespace ch_host
