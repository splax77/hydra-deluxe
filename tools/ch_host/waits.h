// The one wait of the Clone Hero host, and the caps it reads.
//
// Every wait in ch_mcp and ch_host goes through wait_capped (Safety rule S13
// on docs/agents/clone-hero-mcp.md: every wait has a cap and says so in its
// reply when the cap ends it). A cap is never a typed number: it is read by
// name from tools/ch_host/run_limits.json, which holds each number beside the
// decision it comes from. No wait here retries anything; it only waits.

#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace ch_host {

// One number from run_limits.json: its name there, and its value in seconds.
struct Cap {
    std::string name;
    double seconds = 0;
    std::chrono::milliseconds duration() const;
};

// The path of run_limits.json the programs read: the copy CMakeLists.txt puts
// beside the running exe.
std::string run_limits_path();

// The number `name` in the run_limits.json at `path`. Throws
// std::runtime_error naming the file and the name when the file cannot be
// read, the name is not in it, or its value is not a number in seconds.
Cap read_cap(const std::string& path, std::string_view name);
// read_cap on run_limits_path().
Cap cap(std::string_view name);

struct WaitResult;
class Waker;
WaitResult wait_capped(const Cap& cap, const std::function<bool()>& ready, Waker* waker,
                       const Cap* poll);

// What a waiter is woken by. Whatever changes the state a wait looks at calls
// wake() after the change, so the wait looks again at once instead of at its
// next poll.
class Waker {
public:
    void wake();

private:
    friend WaitResult wait_capped(const Cap&, const std::function<bool()>&, Waker*, const Cap*);
    std::mutex mutex_;
    std::condition_variable changed_;
    unsigned long long wakes_ = 0;
};

// How a wait ended.
enum class WaitEnd {
    ready,  // the condition held when the wait began, or became true
    capped  // the cap ended it with the condition still false
};

struct WaitResult {
    WaitEnd end = WaitEnd::ready;
    Cap cap;             // the cap this wait ran under
    double waited_s = 0; // how long it waited
    bool woken = false;  // a wake() came during the wait

    bool capped() const { return end == WaitEnd::capped; }
    // The words for a reply when the cap ended the wait, naming the cap and
    // its value, such as "WORKER_EXIT_CAP_S (10 s) ended the wait"; empty when
    // the wait ended ready.
    std::string cap_line() const;
};

// Wait until `ready()` is true or `cap` has passed, whichever comes first.
// `ready` is asked at once, so a condition already true returns with no wait.
// After that it is asked again on each wake() of `waker`, and every `poll`
// when one is given (for a state nothing wakes, such as a process exit).
// `ready` runs on the waiting thread and is never asked under the waker's
// lock, so it may take its own locks.
WaitResult wait_capped(const Cap& cap, const std::function<bool()>& ready, Waker* waker = nullptr,
                       const Cap* poll = nullptr);

}  // namespace ch_host
