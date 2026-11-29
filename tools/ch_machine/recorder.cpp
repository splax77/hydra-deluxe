#include "recorder.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <thread>
#include <unordered_map>

#include "core/unknown_option.h"
#include "core/winstr.h"
#include "csv_text.h"
#include "run_limits.h"

namespace ch_machine {

namespace {

// The process table: NtQuerySystemInformation, information class 5, on 64-bit
// Windows. The layout is Geoff Chappell's:
// geoffchappell.com/studies/windows/km/ntoskrnl/api/ex/sysinfo/process.htm
constexpr ULONG kSystemProcessInformationClass = 5;
constexpr size_t kProcessEntrySize = 0x100;
constexpr size_t kProcNextEntryOffset = 0x00;
constexpr size_t kProcNumberOfThreads = 0x04;
// The page gives this one for 32-bit only, and what the count means is
// unproven (row P44 of the run timing plan). No member before it is
// pointer-sized, so the same 0x10 is taken.
constexpr size_t kProcHardFaultCount = 0x10;
constexpr size_t kProcUserTime = 0x28;
constexpr size_t kProcKernelTime = 0x30;
constexpr size_t kProcImageNameLength = 0x38;  // ImageName, a UNICODE_STRING: its Length, in bytes
constexpr size_t kProcImageNameBuffer = 0x40;  // and its Buffer, past the structure's padding
constexpr size_t kProcUniqueProcessId = 0x50;
constexpr size_t kProcInheritedFromPid = 0x58;
constexpr size_t kProcReadTransferCount = 0xE8;
constexpr size_t kProcWriteTransferCount = 0xF0;
// geoffchappell.com/studies/windows/km/ntoskrnl/api/ex/sysinfo/thread.htm
constexpr size_t kThreadEntrySize = 0x50;
constexpr size_t kThreadKernelTime = 0x00;
constexpr size_t kThreadUserTime = 0x08;
constexpr size_t kThreadUniqueThread = 0x30;  // ClientId is at 0x28; the thread id is its second member
constexpr size_t kThreadContextSwitches = 0x40;
constexpr size_t kThreadState = 0x44;
constexpr size_t kThreadWaitReason = 0x48;

// The table's times count in units of 100 ns.
constexpr double kTicksPerMs = 10000.0;

// The nameless Idle process. Its threads are the processors' idle threads,
// which read as ready on every read while no work waits for a CPU, so the run
// queue leaves them out.
constexpr uint64_t kIdlePid = 0;

constexpr LONG kStatusInfoLengthMismatch = static_cast<LONG>(0xC0000004L);

// The song clock is one little-endian double.
constexpr size_t kClockBytes = 8;

template <typename T>
T field(const std::vector<unsigned char>& buf, size_t at) {
    if (at + sizeof(T) > buf.size()) throw std::runtime_error("the process table ends inside an entry");
    T v;
    std::memcpy(&v, buf.data() + at, sizeof(T));
    return v;
}

struct Thread {
    uint64_t tid = 0;
    uint32_t state = 0;
    uint32_t wait_reason = 0;
    uint32_t switches = 0;
    int64_t cpu_ticks = 0;
};

struct Process {
    uint64_t pid = 0;
    uint64_t parent_pid = 0;
    std::string name;
    int64_t cpu_ticks = 0;
    int64_t read_bytes = 0;
    int64_t write_bytes = 0;
    uint32_t hard_faults = 0;
    std::vector<Thread> threads;  // only for the pids whose threads are parsed
};

struct Table {
    std::vector<Process> processes;  // in the table's order
    uint64_t thread_count = 0;
    uint64_t ready_threads = 0;
};

bool is_ready_state(uint32_t state) { return std::strcmp(reads_as(state), kReady) == 0; }

// The processes and threads in one table. Only the pids in `thread_pids` get
// their threads parsed, because the whole table's threads at every sample
// cost more than the recorder's budget; the thread and ready counts always
// cover the table, but for what kIdlePid leaves out of the ready count.
Table parse_table(const std::vector<unsigned char>& buf, const std::set<uint64_t>& thread_pids) {
    Table table;
    const auto base = reinterpret_cast<uintptr_t>(buf.data());
    size_t at = 0;
    for (;;) {
        const auto next = field<uint32_t>(buf, at + kProcNextEntryOffset);
        const auto count = field<uint32_t>(buf, at + kProcNumberOfThreads);
        Process p;
        p.hard_faults = field<uint32_t>(buf, at + kProcHardFaultCount);
        p.cpu_ticks = field<int64_t>(buf, at + kProcUserTime) + field<int64_t>(buf, at + kProcKernelTime);
        const auto name_length = field<uint16_t>(buf, at + kProcImageNameLength);
        const auto name_pointer = field<uint64_t>(buf, at + kProcImageNameBuffer);
        p.pid = field<uint64_t>(buf, at + kProcUniqueProcessId);
        p.parent_pid = field<uint64_t>(buf, at + kProcInheritedFromPid);
        p.read_bytes = field<int64_t>(buf, at + kProcReadTransferCount);
        p.write_bytes = field<int64_t>(buf, at + kProcWriteTransferCount);
        if (name_pointer != 0 && name_length != 0) {
            const uint64_t name_at = name_pointer - base;
            if (name_at + name_length > buf.size())
                throw std::runtime_error("a process name lies outside the table");
            std::wstring wide(name_length / sizeof(wchar_t), L'\0');
            std::memcpy(wide.data(), buf.data() + name_at, wide.size() * sizeof(wchar_t));
            p.name = hydra::wide_to_utf8(wide);
        }
        const size_t first = at + kProcessEntrySize;
        const bool parse = thread_pids.count(p.pid) != 0;
        table.thread_count += count;
        for (uint32_t i = 0; i < count; ++i) {
            const size_t t = first + i * kThreadEntrySize;
            const auto state = field<uint32_t>(buf, t + kThreadState);
            if (p.pid != kIdlePid && is_ready_state(state)) ++table.ready_threads;
            if (!parse) continue;
            Thread th;
            th.cpu_ticks = field<int64_t>(buf, t + kThreadKernelTime) + field<int64_t>(buf, t + kThreadUserTime);
            th.tid = field<uint64_t>(buf, t + kThreadUniqueThread);
            th.switches = field<uint32_t>(buf, t + kThreadContextSwitches);
            th.state = state;
            th.wait_reason = field<uint32_t>(buf, t + kThreadWaitReason);
            p.threads.push_back(th);
        }
        table.processes.push_back(std::move(p));
        if (next == 0) return table;
        at += next;
    }
}

using NtQuerySystemInformationFn = LONG(WINAPI*)(ULONG, PVOID, ULONG, PULONG);

// One whole process table. A table that outgrew the buffer grows it and asks
// again; the size at least doubles, so the ULONG limit caps the tries.
void read_table(std::vector<unsigned char>& buf) {
    static const auto query = reinterpret_cast<NtQuerySystemInformationFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation")));
    if (!query) throw std::runtime_error("ntdll has no NtQuerySystemInformation");
    for (;;) {
        ULONG needed = 0;
        const LONG status = query(kSystemProcessInformationClass, buf.empty() ? nullptr : buf.data(),
                                  static_cast<ULONG>(buf.size()), &needed);
        if (status == 0) {
            buf.resize(needed);
            return;
        }
        if (status != kStatusInfoLengthMismatch) {
            char text[64];
            std::snprintf(text, sizeof text, "%#lx", static_cast<unsigned long>(status));
            throw std::runtime_error(std::string("NtQuerySystemInformation failed with status ") + text);
        }
        const uint64_t grown = std::max<uint64_t>({needed, buf.size() * 2, 1});
        if (grown > 0xFFFFFFFFull)
            throw std::runtime_error("the process table needs " + std::to_string(grown) +
                                     " bytes, more than one call can return");
        buf.assign(static_cast<size_t>(grown), 0);
    }
}

int64_t gain(int64_t before, int64_t after) {
    // A pid or tid Windows reused can read lower than its last owner did.
    return std::max<int64_t>(after - before, 0);
}

struct ThreadGain {
    uint64_t switches = 0;
    double cpu_ms = 0;
};

struct ProcessGain {
    double cpu_ms = 0;
    int64_t read_bytes = 0;
    int64_t write_bytes = 0;
    int64_t hard_faults = 0;
    std::vector<ThreadGain> threads;  // one per thread of the current process, same order
};

// What each process in `current` gained since `previous`. A process or thread
// first seen gains 0.
std::vector<ProcessGain> deltas(const std::unordered_map<uint64_t, Process>& previous, const Table& current) {
    std::vector<ProcessGain> gains;
    gains.reserve(current.processes.size());
    for (const Process& now : current.processes) {
        const auto found = previous.find(now.pid);
        const Process& then = (found == previous.end() || found->second.name != now.name) ? now : found->second;
        ProcessGain g;
        for (const Thread& t : now.threads) {
            const Thread* before = &t;
            for (const Thread& old : then.threads)
                if (old.tid == t.tid) before = &old;
            g.threads.push_back({static_cast<uint64_t>(gain(before->switches, t.switches)),
                                 static_cast<double>(gain(before->cpu_ticks, t.cpu_ticks)) / kTicksPerMs});
        }
        g.cpu_ms = static_cast<double>(gain(then.cpu_ticks, now.cpu_ticks)) / kTicksPerMs;
        g.read_bytes = gain(then.read_bytes, now.read_bytes);
        g.write_bytes = gain(then.write_bytes, now.write_bytes);
        g.hard_faults = gain(then.hard_faults, now.hard_faults);
        gains.push_back(std::move(g));
    }
    return gains;
}

// The words of a line, split on spaces, tabs and line ends.
std::vector<std::string> words(const std::string& line) {
    std::vector<std::string> out;
    std::string word;
    for (char c : line) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!word.empty()) out.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty()) out.push_back(word);
    return out;
}

// A whole number in `base`; a hex one may start with 0x, as the worker's
// `engine` line does.
bool parse_unsigned(const std::string& text, int base, uint64_t& out) {
    size_t from = 0;
    if (base == 16 && text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) from = 2;
    const char* first = text.data() + from;
    const char* last = text.data() + text.size();
    if (first == last) return false;
    const auto [end, ec] = std::from_chars(first, last, out, base);
    return ec == std::errc() && end == last;
}

// Why the recorder is stopping. The first end to arrive is the one named.
class Stop {
public:
    void set(const char* reason) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!reason_) reason_ = reason;
    }
    const char* reason() {
        std::lock_guard<std::mutex> lock(mutex_);
        return reason_;
    }

private:
    std::mutex mutex_;
    const char* reason_ = nullptr;
};

// What the stdin lines have said so far. Until the target is known no thread
// rows are written; until the engine is known no clock is read.
class Inputs {
public:
    explicit Inputs(int64_t target) : target_(target) {}

    // Takes in one stdin line. A line that is neither form is reported, not
    // fatal: a bad line must never cost a run its recording.
    void apply(const std::string& raw) {
        const std::vector<std::string> parts = words(raw);
        if (parts.size() == 2) {
            uint64_t parsed = 0;
            if (parts[0] == "pid" && parse_unsigned(parts[1], 10, parsed)) {
                std::lock_guard<std::mutex> lock(mutex_);
                target_ = static_cast<int64_t>(parsed);
                return;
            }
            if (parts[0] == "engine" && parse_unsigned(parts[1], 16, parsed)) {
                std::lock_guard<std::mutex> lock(mutex_);
                engine_ = parsed;
                return;
            }
        }
        std::string line = raw;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        std::cerr << "machine recorder: ignored stdin line \"" << line << "\"" << std::endl;
    }

    void read(int64_t& target, std::optional<uint64_t>& engine) {
        std::lock_guard<std::mutex> lock(mutex_);
        target = target_;
        engine = engine_;
    }

private:
    std::mutex mutex_;
    int64_t target_;
    std::optional<uint64_t> engine_;
};

// Applies each stdin line until the input ends, which means stop. A broken
// pipe says the same as a closed one.
void read_stdin(Inputs* inputs, Stop* stop) {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    std::string pending;
    char chunk[512];
    for (;;) {
        DWORD got = 0;
        if (in == nullptr || in == INVALID_HANDLE_VALUE || !ReadFile(in, chunk, sizeof chunk, &got, nullptr) ||
            got == 0)
            break;
        pending.append(chunk, got);
        for (auto nl = pending.find('\n'); nl != std::string::npos; nl = pending.find('\n')) {
            inputs->apply(pending.substr(0, nl));
            pending.erase(0, nl + 1);
        }
    }
    if (!pending.empty()) inputs->apply(pending);
    stop->set(kStopStdin);
}

// Reads the game's song clock. A failed read is empty and the next one tries
// again. A read no song clock could hold is empty too, because it means the
// engine address is stale or wrong, and a wrong clock must not pass for one.
class ClockReader {
public:
    ~ClockReader() {
        if (handle_) CloseHandle(handle_);
    }
    std::optional<double> read(uint64_t pid, uint64_t address) {
        if (!handle_ || pid_ != pid) {
            if (handle_) CloseHandle(handle_);
            handle_ = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, static_cast<DWORD>(pid));
            pid_ = pid;
            if (!handle_) return std::nullopt;
        }
        unsigned char raw[kClockBytes];
        SIZE_T got = 0;
        if (!ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(address)), raw,
                               kClockBytes, &got) ||
            got != kClockBytes)
            return std::nullopt;
        double value;
        std::memcpy(&value, raw, kClockBytes);
        if (!std::isfinite(value)) return std::nullopt;
        return value;
    }

private:
    HANDLE handle_ = nullptr;
    uint64_t pid_ = 0;
};

double wall_now() {
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    const uint64_t ticks = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    // FILETIME counts 100 ns ticks from 1601; the files hold seconds from 1970.
    constexpr uint64_t kUnixEpochTicks = 116444736000000000ull;
    return static_cast<double>(ticks - kUnixEpochTicks) / 1e7;
}

double monotonic_now() {
    static const double frequency = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) / frequency;
}

double own_process_time_s() {
    FILETIME created, exited, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
    auto ticks = [](const FILETIME& f) {
        return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
    };
    return static_cast<double>(ticks(kernel) + ticks(user)) / 1e7;
}

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

// Sleeps on a high-resolution timer, the one that wakes on time at the
// recorder's rate.
class Sleeper {
public:
    Sleeper() : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                              TIMER_ALL_ACCESS)) {}
    ~Sleeper() {
        if (timer_) CloseHandle(timer_);
    }
    void sleep(double seconds) {
        if (seconds <= 0) return;
        if (!timer_) {
            Sleep(static_cast<DWORD>(seconds * 1000));
            return;
        }
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(seconds * 1e7);
        SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(timer_, INFINITE);
    }

private:
    HANDLE timer_;
};

// The three CSV files, each with its header on disk from the start. Opening
// refuses a folder that already holds a recording, so none is overwritten.
class RecorderFiles {
public:
    explicit RecorderFiles(const std::string& folder) {
        processes_ = open(folder, kProcessesFile, kProcessesColumns.data(), kProcessesColumns.size());
        threads_ = open(folder, kThreadsFile, kThreadsColumns.data(), kThreadsColumns.size());
        samples_ = open(folder, kSamplesFile, kSamplesColumns.data(), kSamplesColumns.size());
        flush();
    }
    ~RecorderFiles() {
        for (std::FILE* f : {processes_, threads_, samples_})
            if (f) std::fclose(f);
    }
    RecorderFiles(const RecorderFiles&) = delete;
    RecorderFiles& operator=(const RecorderFiles&) = delete;

    // samples.csv goes last, so a sample it shows has its rows on disk.
    void flush() {
        std::fflush(processes_);
        std::fflush(threads_);
        std::fflush(samples_);
    }
    std::FILE* processes() { return processes_; }
    std::FILE* threads() { return threads_; }
    std::FILE* samples() { return samples_; }

private:
    static std::FILE* open(const std::string& folder, const char* name, const char* const* columns, size_t n) {
        const std::string path = hydra::join_folder(folder, name);
        std::FILE* f = hydra::fopen_utf8(path, L"wbx");
        if (!f) throw std::runtime_error("could not create " + path + " (it may hold a recording already)");
        std::vector<std::string> header(columns, columns + n);
        write_csv_row(f, header);
        return f;
    }
    std::FILE* processes_ = nullptr;
    std::FILE* threads_ = nullptr;
    std::FILE* samples_ = nullptr;
};

struct SampleRow {
    uint64_t sample = 0;
    double wall_s = 0;
    double sample_ms = 0;
    uint64_t processes = 0;
    uint64_t threads = 0;
    uint64_t ready_threads = 0;
    std::optional<double> clock_s, clock_wall_before_s, clock_wall_after_s;
    uint64_t recorder_pid = 0;
    double period_ms = 0;
    const char* stop_reason = nullptr;
    std::optional<double> process_time_s;
};

std::string opt(const std::optional<double>& v) { return v ? number_text(*v) : std::string(); }

// Writes one sample's rows and flushes them together. A process gets a row
// when it gained something, is in `listed`, or `everyone` is set (the first
// sample, so an idle process still has its name and parent pid on file); a
// thread gets one when it is not waiting or its context switches moved.
void write_sample(RecorderFiles& files, const SampleRow& row, const Table& table,
                  const std::vector<ProcessGain>& gains, const std::set<uint64_t>& listed, bool everyone) {
    const std::string sample = std::to_string(row.sample);
    for (size_t i = 0; i < table.processes.size(); ++i) {
        const Process& p = table.processes[i];
        const ProcessGain& g = gains[i];
        if (everyone || listed.count(p.pid) || g.cpu_ms != 0 || g.read_bytes || g.write_bytes || g.hard_faults)
            write_csv_row(files.processes(),
                          {sample, std::to_string(p.pid), std::to_string(p.parent_pid), p.name, number_text(g.cpu_ms),
                           std::to_string(g.read_bytes), std::to_string(g.write_bytes),
                           std::to_string(g.hard_faults)});
        for (size_t t = 0; t < p.threads.size(); ++t) {
            const Thread& th = p.threads[t];
            const char* word = reads_as(th.state);
            if (std::strcmp(word, kWaiting) != 0 || g.threads[t].switches)
                write_csv_row(files.threads(),
                              {sample, std::to_string(p.pid), std::to_string(th.tid), std::to_string(th.state),
                               std::to_string(th.wait_reason), word, std::to_string(g.threads[t].switches),
                               number_text(g.threads[t].cpu_ms)});
        }
    }
    write_csv_row(files.samples(),
                  {sample, number_text(row.wall_s), number_text(row.sample_ms), std::to_string(row.processes),
                   std::to_string(row.threads), std::to_string(row.ready_threads), opt(row.clock_s),
                   opt(row.clock_wall_before_s), opt(row.clock_wall_after_s), std::to_string(row.recorder_pid),
                   number_text(row.period_ms), row.stop_reason ? row.stop_reason : "", opt(row.process_time_s)});
    files.flush();
}

// Takes samples until an end arrives, and returns its name. The sample that
// sees the end is the last row, and it carries the end's name.
const char* record(RecorderFiles& files, Inputs& inputs, Stop& stop, const RecorderOptions& o, uint64_t recorder_pid) {
    ClockReader clock;
    Sleeper sleeper;
    std::vector<std::pair<double, const char*>> limits;
    if (o.cap_s > 0) limits.push_back({o.cap_s, kStopCap});
    if (o.seconds > 0) limits.push_back({o.seconds, kStopSeconds});
    std::sort(limits.begin(), limits.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    const double period_s = 1.0 / o.rate_per_s;
    const double start = monotonic_now();
    double next_tick = start;
    std::unordered_map<uint64_t, Process> previous;
    std::vector<unsigned char> buf;
    uint64_t number = 0;
    for (;;) {
        const double began = monotonic_now();
        const char* reason = stop.reason();
        if (!reason)
            for (const auto& [limit, name] : limits)
                if (began - start >= limit) {
                    reason = name;
                    break;
                }
        ++number;
        SampleRow row;
        row.sample = number;
        row.wall_s = wall_now();
        int64_t target = -1;
        std::optional<uint64_t> engine;
        inputs.read(target, engine);
        if (target >= 0 && engine && o.has_clock_offset) {
            // First in the sample, so the reading sits next to its wall stamps.
            // wall_s is the before stamp: the guard then covers the stamp the
            // clock's excess is worked from.
            row.clock_s = clock.read(static_cast<uint64_t>(target), *engine + o.clock_offset);
            if (row.clock_s) {
                row.clock_wall_before_s = row.wall_s;
                row.clock_wall_after_s = wall_now();
            }
        }
        read_table(buf);
        std::set<uint64_t> listed{o.parent, recorder_pid};
        if (target >= 0) listed.insert(static_cast<uint64_t>(target));
        const Table table = parse_table(buf, target >= 0 ? listed : std::set<uint64_t>{});
        const std::vector<ProcessGain> gains = deltas(previous, table);
        previous.clear();
        for (const Process& p : table.processes) previous[p.pid] = p;
        // The row holds its own duration, so the file write itself is not in it.
        row.sample_ms = (monotonic_now() - began) * 1000.0;
        row.processes = table.processes.size();
        row.threads = table.thread_count;
        row.ready_threads = table.ready_threads;
        row.recorder_pid = recorder_pid;
        row.period_ms = period_s * 1000.0;
        if (reason) {
            row.stop_reason = reason;
            row.process_time_s = own_process_time_s();
        }
        write_sample(files, row, table, gains, listed, number == 1);
        if (reason) return reason;
        // The ticks hold their own pace, and a late sample skips ticks, not bursts.
        next_tick = std::max(next_tick + period_s, monotonic_now());
        sleeper.sleep(next_tick - monotonic_now());
    }
}

double positive(const std::string& flag, const std::string& text) {
    double v = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (ec != std::errc() || end != text.data() + text.size() || !(v > 0))
        throw std::invalid_argument(flag + ": " + text + " is not a number above 0");
    return v;
}

}  // namespace

const char* reads_as(uint32_t state) {
    // 3 (standby) and 7 (deferred ready) also wait for a CPU, by the answer to
    // questions 12 to 19 of the run timing plan.
    switch (state) {
    case 2: return kRunning;
    case 1:
    case 3:
    case 7: return kReady;
    case 5: return kWaiting;
    default: return kOther;
    }
}

int run_recorder(const RecorderOptions& o) {
    Stop stop;
    Inputs inputs(o.target);
    HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, o.parent);
    if (!parent)
        throw std::runtime_error("OpenProcess failed for parent pid " + std::to_string(o.parent) + " (error " +
                                 std::to_string(GetLastError()) + ")");
    std::error_code ec;
    std::filesystem::create_directories(hydra::os_path(o.out), ec);
    RecorderFiles files(o.out);
    const uint64_t recorder_pid = GetCurrentProcessId();
    // The sampling thread is named so a check can find its rows in threads.csv.
    std::cout << "machine recorder: pid " << recorder_pid << ", sampling thread " << GetCurrentThreadId()
              << ", folder " << o.out << std::endl;
    // Each watcher blocks until its end arrives; it is detached, and the
    // process's exit ends it.
    std::thread([parent, &stop] {
        WaitForSingleObject(parent, INFINITE);
        stop.set(kStopParent);
    }).detach();
    if (o.target < 0 && o.seconds <= 0) std::thread(read_stdin, &inputs, &stop).detach();
    const char* reason = record(files, inputs, stop, o, recorder_pid);
    std::cout << "machine recorder: stopped, " << reason << std::endl;
    // The watchers hold references to `stop` and `inputs`: leave at once, so
    // neither outlives what it points at.
    std::fflush(nullptr);
    ExitProcess(0);
}

int record_command(const std::vector<std::string>& args) {
    RecorderOptions o;
    const RunLimits limits = RunLimits::beside_exe();
    o.rate_per_s = limits.number("recorder_rate_per_s");
    bool has_out = false, has_parent = false, has_cap = false, has_run_cap = false;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (i + 1 >= args.size()) throw std::invalid_argument(a + " needs a value");
        const std::string& v = args[++i];
        if (a == "--out") {
            o.out = v;
            has_out = true;
        } else if (a == "--parent") {
            o.parent = static_cast<uint32_t>(positive(a, v));
            has_parent = true;
        } else if (a == "--rate") {
            o.rate_per_s = positive(a, v);
        } else if (a == "--cap-s") {
            o.cap_s = positive(a, v);
            has_cap = true;
        } else if (a == "--run-cap-s") {
            o.cap_s = positive(a, v) + limits.number("recorder_cap_extra_s");
            has_run_cap = true;
        } else if (a == "--target") {
            o.target = static_cast<int64_t>(positive(a, v));
        } else if (a == "--seconds") {
            o.seconds = positive(a, v);
        } else if (a == "--clock-offset") {
            if (!parse_unsigned(v, 16, o.clock_offset)) throw std::invalid_argument(a + ": " + v + " is not hex");
            o.has_clock_offset = true;
        } else {
            throw std::invalid_argument(hydra::unknown_option_line(a));
        }
    }
    if (!has_out || !has_parent) throw std::invalid_argument("give --out and --parent");
    if (has_cap && has_run_cap) throw std::invalid_argument("give --cap-s or --run-cap-s, not both");
    if (o.cap_s <= 0 && o.seconds <= 0)
        throw std::invalid_argument("give --cap-s, --run-cap-s or --seconds: a recorder never runs without an end");
    return run_recorder(o);
}

}  // namespace ch_machine
