#include "runner.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <exception>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "json.hpp"
#include "report.h"
#include "rewrite.h"
#include "score.h"
#include "shared.h"

namespace mutate {

namespace {

namespace fs = std::filesystem;
using ojson = nlohmann::ordered_json;
using Clock = std::chrono::steady_clock;

// The longest command line CreateProcessW takes, in characters, counting the
// closing null. The CreateProcessW documentation (lpCommandLine) gives the
// same count as winnt.h's UNICODE_STRING_MAX_CHARS.
constexpr size_t kMaxCommandLine = UNICODE_STRING_MAX_CHARS;

// How long the runner waits between two tries at a locked file.
constexpr DWORD kLockedFileRetryMs = 250;

// A path made absolute against the runner's own folder, so it still names the
// same file once the children's folder is set.
std::string absolute_utf8(const std::string& utf8) { return utf8_of(fs::absolute(hydra::os_path(utf8))); }

// One doctest argument as UTF-16 text. It is a command-line word, never handed
// to a file call, so it takes no path form.
std::wstring command_word(const std::string& utf8) { return hydra::utf8_to_wide(utf8); }

std::string windows_reason(DWORD code) { return std::system_category().message(static_cast<int>(code)); }

// A handle the runner owns, closed when it goes.
class Handle {
public:
    Handle() = default;
    explicit Handle(HANDLE h) : h_(h == INVALID_HANDLE_VALUE ? nullptr : h) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&& o) noexcept : h_(std::exchange(o.h_, nullptr)) {}
    Handle& operator=(Handle&& o) noexcept {
        if (this != &o) {
            if (h_) CloseHandle(h_);
            h_ = std::exchange(o.h_, nullptr);
        }
        return *this;
    }
    ~Handle() {
        if (h_) CloseHandle(h_);
    }
    HANDLE get() const { return h_; }
    explicit operator bool() const { return h_ != nullptr; }

private:
    HANDLE h_ = nullptr;
};

// A file opened for a child to write, made fresh, inheritable so the child can
// take it (start_child_process limits what it inherits to its three handles).
Handle child_file(const std::string& utf8_path) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE h = CreateFileW(hydra::win32_path(utf8_path).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        throw RunError("runner: cannot write " + utf8_path + ": " + windows_reason(GetLastError()));
    return Handle(h);
}

// The null device, as the child's standard input.
Handle null_input() {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE h = CreateFileW(hydra::win32_path(std::wstring(L"NUL")).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) throw RunError("runner: cannot open the null device: " + windows_reason(GetLastError()));
    return Handle(h);
}

void delete_if_there(const std::string& utf8_path) {
    if (DeleteFileW(hydra::win32_path(utf8_path).c_str())) return;
    const DWORD code = GetLastError();
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return;
    throw RunError("runner: cannot delete " + utf8_path + ": " + windows_reason(code));
}

fs::file_time_type modified(const std::string& utf8_path) {
    std::error_code ec;
    const fs::file_time_type t = fs::last_write_time(hydra::os_path(utf8_path), ec);
    if (ec) throw RunError("runner: cannot read the time of " + utf8_path + ": " + ec.message());
    return t;
}

ojson parse_json(const std::string& path, const std::string& text) {
    try {
        return ojson::parse(text);
    } catch (const nlohmann::json::exception& e) {
        throw RunError("runner: " + path + " is not JSON: " + e.what());
    }
}

const ojson& field_or_run_error(const ojson& j, const char* key, const std::string& path) {
    if (!j.is_object() || !j.contains(key)) throw RunError(std::string("runner: ") + path + " has no " + key);
    return j.at(key);
}

std::string required_file(const std::string& path, const std::string& missing) {
    std::optional<std::string> text = read_run_file(path);
    if (!text) throw RunError("runner: " + missing);
    return std::move(*text);
}

std::string files_list_text(const TestFiles& files) {
    if (!files) return "every test file";
    std::string out;
    for (const std::string& f : *files) out += (out.empty() ? "" : ", ") + f;
    return out;
}

int processes_or_cores(const std::optional<int>& processes) {
    if (!processes) return physical_cores();
    if (*processes < 1) throw RunError("runner: --processes must be 1 or more");
    return *processes;
}

std::string run_folder_name() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    if (localtime_s(&local, &now) != 0) throw RunError("runner: cannot read the local time");
    char text[32];
    std::strftime(text, sizeof text, "%Y%m%d-%H%M%S", &local);
    return text;
}

// HYDRA_MUTANT and HYDRA_MUTANT_OUT are set in the runner's own environment
// for the moment one child starts, since start_child_process gives the child
// the runner's environment as it is then. One child starts at a time.
std::mutex g_start_mutex;

// Sets the variable `name` to `value`, or removes it when none.
void set_env(const wchar_t* name, const std::optional<std::wstring>& value) {
    const BOOL ok = SetEnvironmentVariableW(name, value ? value->c_str() : nullptr);
    if (!ok && value) throw RunError("runner: cannot set " + hydra::wide_to_utf8(name) + ": " + windows_reason(GetLastError()));
}

// The children run in the folder above the build folder. start_child_process
// gives a child the runner's own folder, so that folder is set as each child
// starts, under g_start_mutex. Every path the runner holds is absolute.
void enter_folder(const std::string& cwd) {
    if (!SetCurrentDirectoryW(hydra::win32_path(cwd).c_str()))
        throw RunError("runner: cannot enter " + cwd + ": " + windows_reason(GetLastError()));
}

std::string states_text(const std::vector<BugResult>& results) {
    ojson states = ojson::object();
    for (const BugResult& r : results) {
        if (!states.contains(r.state)) states[r.state] = 0;
        states[r.state] = states[r.state].get<int>() + 1;
    }
    return states.dump();
}

// The two counts of a run: its map and each test's time, and how it ended.
struct MappedRun {
    TestMap m;
    TestFiles test_files;
    double map_seconds = 0;
    int64_t map_exit = 0;
};

double rounded_ms(double seconds) { return std::round(seconds * 1000.0) / 1000.0; }

// Part k of bug n's run, starting at place `first`, with its two files in the
// bugs folder (part_file_stem in score.h names them).
PartFiles part_paths(const fs::path& bugs_dir, int n, size_t k, size_t first) {
    const std::string stem = part_file_stem(n, k);
    PartFiles part;
    part.first = first;
    part.out_path = utf8_of(bugs_dir / (stem + ".out"));
    part.log_path = utf8_of(bugs_dir / (stem + ".log"));
    return part;
}

// Switch n's bug run, written to bugs/<n>.json. Each part runs from its
// starting place with the limit test_timeout_seconds gives for the clean time
// of the tests from there (clean_seconds); next_part_start in score.h says
// whether another part follows it and where it starts.
BugResult run_bug(int n, const MappedRun& mapped, const std::string& exe, const fs::path& bugs_dir,
                  const std::string& cwd) {
    const TestFiles files = files_for(n, mapped.m, mapped.test_files);
    const std::vector<std::string> expected = expected_tests(files, mapped.m);
    std::vector<PartRun> parts;
    for (std::optional<size_t> first = size_t{1}; first;) {
        const double clean = clean_seconds(files, mapped.m, mapped.map_seconds, *first);
        const double limit = test_timeout_seconds(clean);
        PartFiles part = part_paths(bugs_dir, n, parts.size() + 1, *first);
        const ProcessRun p = run_tests(exe, run_args(n, mapped.m, mapped.test_files, *first), part.out_path,
                                       part.log_path, cwd, n, limit);
        part.exit_code = p.exit_code;
        part.seconds = p.seconds;
        part.timed_out = p.timed_out;
        part.clean_seconds = rounded_ms(clean);
        part.time_limit_seconds = rounded_ms(limit);
        parts.push_back(part_from_files(part, read_run_file));
        first = next_part_start(parts.back(), expected);
        // Each part must start past the one before it, or the loop would
        // never end.
        if (first && *first <= part.first)
            throw RunError("runner: bug " + std::to_string(n) + "'s part " + std::to_string(parts.size()) +
                           " started at place " + std::to_string(part.first) + " and gives place " +
                           std::to_string(*first) + " for the next part, which is not past it");
    }
    BugResult r = bug_result(n, mapped.m, files, parts);
    write_run_file(utf8_of(bugs_dir / (std::to_string(n) + ".json")), json_file_text(to_json(r)));
    return r;
}

// The parts a kept bug result says its run made, each with its files in the
// bugs folder and the facts its process gave, which the json kept.
std::vector<PartFiles> stored_parts(const BugResult& kept, const fs::path& bugs_dir) {
    std::vector<PartFiles> parts;
    PartFiles part = part_paths(bugs_dir, kept.number, 1, 1);
    part.exit_code = kept.exit_code;
    part.seconds = kept.seconds;
    part.timed_out = kept.timed_out;
    part.clean_seconds = kept.clean_seconds;
    part.time_limit_seconds = kept.time_limit_seconds;
    parts.push_back(part);
    for (const LaterPart& later : kept.later_parts) {
        PartFiles next = part_paths(bugs_dir, kept.number, parts.size() + 1, later.first);
        next.exit_code = later.exit_code;
        next.seconds = later.seconds;
        next.timed_out = later.timed_out;
        next.clean_seconds = later.clean_seconds;
        next.time_limit_seconds = later.time_limit_seconds;
        parts.push_back(next);
    }
    return parts;
}

// The bug runs of `numbers`, `processes` side by side, sorted by number. The
// first run that throws stops the others from starting, and its error is
// thrown once the running ones end.
std::vector<BugResult> run_bugs(const std::vector<int>& numbers, const MappedRun& mapped, const std::string& exe,
                                const fs::path& bugs_dir, const std::string& cwd, int processes) {
    std::vector<BugResult> results;
    std::mutex results_mutex;
    std::atomic<size_t> next{0};
    std::atomic<bool> stop{false};
    std::exception_ptr first_error;
    auto work = [&] {
        while (!stop) {
            const size_t i = next++;
            if (i >= numbers.size()) return;
            try {
                BugResult r = run_bug(numbers[i], mapped, exe, bugs_dir, cwd);
                std::lock_guard<std::mutex> lock(results_mutex);
                results.push_back(std::move(r));
            } catch (...) {
                std::lock_guard<std::mutex> lock(results_mutex);
                if (!first_error) first_error = std::current_exception();
                stop = true;
            }
        }
    };
    std::vector<std::thread> workers;
    const size_t width = std::min<size_t>(static_cast<size_t>(processes), numbers.size());
    for (size_t i = 0; i < width; ++i) workers.emplace_back(work);
    for (std::thread& t : workers) t.join();
    if (first_error) std::rethrow_exception(first_error);
    std::sort(results.begin(), results.end(), [](const BugResult& a, const BugResult& b) { return a.number < b.number; });
    return results;
}

std::map<int, double> clean_times(const MappedRun& mapped) {
    std::map<int, double> cleans;
    for (int n : reached_switches(mapped.m))
        cleans[n] = clean_seconds(files_for(n, mapped.m, mapped.test_files), mapped.m, mapped.map_seconds);
    return cleans;
}

std::vector<double> limits_of(const std::map<int, double>& cleans) {
    std::vector<double> limits;
    for (const auto& entry : cleans) limits.push_back(test_timeout_seconds(entry.second));
    return limits;
}

ojson test_json(const std::string& id, const TestRecord& t) {
    ojson j;
    j["name"] = t.name;
    j["file"] = t.file;
    j["line"] = t.line;
    j["verdict"] = t.passed ? "passed" : "failed";
    j["switches"] = t.switches;
    if (t.seconds) j["seconds"] = *t.seconds;
    j["id"] = id;
    return j;
}

}  // namespace

ListingCounts read_listing(const std::string& mutants_json_utf8) {
    const std::optional<std::string> text = read_run_file(mutants_json_utf8);
    if (!text) throw RunError("runner: no " + mutants_json_utf8 + "; write the copies and build first");
    const ojson j = parse_json(mutants_json_utf8, *text);
    const ojson& format = field_or_run_error(j, "format", mutants_json_utf8);
    if (!format.is_number_integer() || format.get<int>() != kMutantsFormat)
        throw RunError("runner: " + mutants_json_utf8 + " is format " + format.dump() + ", not " +
                       std::to_string(kMutantsFormat));
    const ojson& complete = field_or_run_error(j, "complete", mutants_json_utf8);
    if (!complete.is_boolean() || !complete.get<bool>())
        throw RunError("runner: " + mutants_json_utf8 + " is not complete; the rewrite that wrote it stopped part way");
    ListingCounts listing;
    std::set<int> seen;
    const ojson& mutants = field_or_run_error(j, "mutants", mutants_json_utf8);
    if (!mutants.is_array()) throw RunError("runner: " + mutants_json_utf8 + " mutants is not a list");
    for (const ojson& m : mutants) {
        const ojson& number = field_or_run_error(m, "number", mutants_json_utf8 + " mutants");
        if (!number.is_number_integer())
            throw RunError("runner: " + mutants_json_utf8 + " lists a switch number that is not whole");
        const int n = number.get<int>();
        if (!seen.insert(n).second) throw RunError("runner: " + mutants_json_utf8 + " lists a switch number twice");
        listing.numbers.push_back(n);
    }
    const ojson& skipped = field_or_run_error(j, "skipped", mutants_json_utf8);
    if (!skipped.is_array()) throw RunError("runner: " + mutants_json_utf8 + " skipped is not a list");
    listing.skipped = skipped.size();
    return listing;
}

std::optional<std::string> read_run_file(const std::string& utf8_path) {
    const Clock::time_point deadline =
        Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(kLockedFileWaitSeconds));
    for (;;) {
        Handle f(CreateFileW(hydra::win32_path(utf8_path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (f) {
            std::string bytes;
            char buf[65536];
            for (;;) {
                DWORD got = 0;
                if (!ReadFile(f.get(), buf, sizeof buf, &got, nullptr))
                    throw RunError("runner: cannot read " + utf8_path + ": " + windows_reason(GetLastError()));
                if (got == 0) break;
                bytes.append(buf, got);
            }
            return bytes;
        }
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return std::nullopt;
        const bool locked = code == ERROR_SHARING_VIOLATION || code == ERROR_LOCK_VIOLATION || code == ERROR_ACCESS_DENIED;
        if (!locked) throw RunError("runner: cannot open " + utf8_path + ": " + windows_reason(code));
        if (Clock::now() >= deadline)
            throw RunError("runner: " + utf8_path + " stayed locked for " +
                           std::to_string(static_cast<int>(kLockedFileWaitSeconds)) + " s: " + windows_reason(code));
        Sleep(kLockedFileRetryMs);
    }
}

int physical_cores() {
    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || length == 0)
        throw RunError("runner: could not read the physical core count (" + windows_reason(GetLastError()) +
                       "); give --processes");
    std::vector<unsigned char> buf(length);
    auto* info = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, info, &length))
        throw RunError("runner: could not read the physical core count (" + windows_reason(GetLastError()) +
                       "); give --processes");
    int cores = 0;
    for (DWORD at = 0; at < length;) {
        const auto* rec = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + at);
        if (rec->Size == 0) break;
        if (rec->Relationship == RelationProcessorCore) ++cores;
        at += rec->Size;
    }
    if (cores < 1) throw RunError("runner: Windows reported " + std::to_string(cores) + " physical cores; give --processes");
    return cores;
}

std::string check_build(const std::string& build_utf8) {
    const fs::path build = as_path(build_utf8);
    const std::string exe = utf8_of(build / "Release" / "hydra_tests.exe");
    const std::string mutants = utf8_of(build / "mutants.json");
    if (!hydra::file_exists_utf8(exe))
        throw RunError("runner: no " + exe + "; the main session builds it with the mutation preset and target hydra_tests");
    if (modified(exe) < modified(mutants))
        throw RunError("runner: " + exe + " is older than " + mutants + ", so it was not built from these copies; build again");
    return exe;
}

ProcessRun run_tests(const std::string& exe, const std::vector<std::string>& args, const std::string& out_file,
                     const std::string& log_file, const std::string& cwd, std::optional<int> mutant,
                     std::optional<double> limit, const std::optional<std::string>& err_file) {
    const std::wstring wexe = hydra::win32_path(exe);
    std::vector<std::wstring> wargs;
    for (const std::string& a : args) wargs.push_back(command_word(a));
    if (hydra::app::command_line(wexe, wargs).size() + 1 > kMaxCommandLine)
        throw RunError("runner: the command line for " + out_file + " is longer than Windows takes");
    delete_if_there(out_file);

    const Handle in = null_input();
    const Handle log = child_file(log_file);
    const Handle err = err_file ? child_file(*err_file) : Handle();
    hydra::app::ChildStdio stdio;
    stdio.in = in.get();
    stdio.out = log.get();
    stdio.err = err_file ? err.get() : log.get();

    // Every process the test process starts joins its job, so a stop at the
    // limit stops them all.
    const Handle job(CreateJobObjectW(nullptr, nullptr));
    if (!job) throw RunError("runner: cannot make a job for " + out_file + ": " + windows_reason(GetLastError()));

    Clock::time_point t0;
    Handle process;
    {
        std::lock_guard<std::mutex> lock(g_start_mutex);
        enter_folder(cwd);
        set_env(L"HYDRA_MUTANT", mutant ? std::optional<std::wstring>(std::to_wstring(*mutant)) : std::nullopt);
        // The listener opens this path itself (fopen_s in listener.cpp), so it
        // gets the form a Windows file call takes at any length.
        set_env(L"HYDRA_MUTANT_OUT", hydra::win32_path(out_file));
        t0 = Clock::now();
        try {
            process = Handle(static_cast<HANDLE>(hydra::app::start_child_process(wexe, wargs, &stdio)));
        } catch (const std::exception& e) {
            set_env(L"HYDRA_MUTANT", std::nullopt);
            set_env(L"HYDRA_MUTANT_OUT", std::nullopt);
            throw RunError("runner: cannot start " + exe + ": " + e.what());
        }
        set_env(L"HYDRA_MUTANT", std::nullopt);
        set_env(L"HYDRA_MUTANT_OUT", std::nullopt);
    }
    if (!AssignProcessToJobObject(job.get(), process.get())) {
        const DWORD code = GetLastError();
        TerminateProcess(process.get(), 1);
        WaitForSingleObject(process.get(), INFINITE);
        throw RunError("runner: cannot put " + exe + " in its job: " + windows_reason(code));
    }

    DWORD wait_ms = INFINITE;
    if (limit) {
        const double ms = std::max(0.0, *limit * 1000.0 - std::chrono::duration<double, std::milli>(Clock::now() - t0).count());
        wait_ms = static_cast<DWORD>(std::min(ms, static_cast<double>(INFINITE - 1)));
    }
    ProcessRun ended;
    const DWORD waited = WaitForSingleObject(process.get(), wait_ms);
    if (waited == WAIT_TIMEOUT) {
        TerminateJobObject(job.get(), 1);
        WaitForSingleObject(process.get(), INFINITE);
        ended.timed_out = true;
    } else if (waited != WAIT_OBJECT_0) {
        const DWORD code = GetLastError();
        TerminateJobObject(job.get(), 1);
        throw RunError("runner: cannot wait for " + exe + ": " + windows_reason(code));
    }
    ended.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
    if (!ended.timed_out) {
        DWORD code = 0;
        if (!GetExitCodeProcess(process.get(), &code))
            throw RunError("runner: cannot read the exit code of " + exe + ": " + windows_reason(GetLastError()));
        ended.exit_code = static_cast<int64_t>(code);
    }
    return ended;
}

std::string run(const RunOptions& options) {
    const std::string build = absolute_utf8(options.build);
    const std::string mutants_path = utf8_of(as_path(build) / "mutants.json");
    const ListingCounts listing = read_listing(mutants_path);
    const std::string exe = check_build(build);
    const int processes = processes_or_cores(options.processes);
    const fs::path run_dir = as_path(options.out ? absolute_utf8(*options.out)
                                                 : utf8_of(as_path(build) / "runs" / run_folder_name()));
    std::error_code ec;
    if (fs::exists(hydra::os_path(run_dir), ec)) throw RunError("runner: the run folder exists already: " + utf8_of(run_dir));
    fs::create_directories(hydra::os_path(run_dir), ec);
    if (ec) throw RunError("runner: cannot make " + utf8_of(run_dir) + ": " + ec.message());
    const std::string cwd = utf8_of(as_path(build).parent_path());
    // Every use below compares the names with the paths the listener recorded.
    const TestFiles test_files = given_test_files(options.test_files);

    std::printf("runner: mapping run of %s, every switch off\n", exe.c_str());
    std::fflush(stdout);
    const std::string map_out = utf8_of(run_dir / "map.out");
    const std::string map_log = utf8_of(run_dir / "map.log");
    // The tests' stderr goes to its own file, so it never breaks into the
    // lines parse_durations reads.
    const ProcessRun mapping = run_tests(exe, run_args(std::nullopt, TestMap{}, test_files), map_out, map_log,
                                         cwd, std::nullopt, std::nullopt, utf8_of(run_dir / "map.err"));
    const std::optional<std::string> out_text = read_run_file(map_out);
    if (!out_text) throw RunError("runner: the mapping run wrote no result file; see " + map_log);
    const ListenerFile parsed = parse_listener(*out_text);
    if (parsed.partial_line || !parsed.unended.empty())
        throw RunError("runner: the mapping run was cut short; see " + map_log);

    MappedRun mapped;
    mapped.test_files = test_files;
    mapped.map_seconds = mapping.seconds;
    mapped.map_exit = mapping.exit_code.value_or(-1);
    const std::set<int> listed(listing.numbers.begin(), listing.numbers.end());
    mapped.m = build_map(parsed, listed);
    check_test_files(test_files, mapped.m);
    const bool any_red = !mapped.m.red_with_no_bug.empty();
    if (!mapping.exit_code || (*mapping.exit_code != kExitPassed && *mapping.exit_code != kExitFailed) ||
        (*mapping.exit_code == kExitFailed) != any_red)
        throw RunError("runner: the mapping run ended with exit code " + std::to_string(mapped.map_exit) +
                       ", which does not match its " + std::to_string(mapped.m.red_with_no_bug.size()) +
                       " failed tests; see " + map_log);
    add_test_seconds(mapped.m, parse_durations(read_run_file(map_log).value_or(""), mapped.m));

    ojson stored;
    stored["seconds"] = std::round(mapping.seconds * 1000.0) / 1000.0;
    stored["exit_code"] = mapped.map_exit;
    ojson tests = ojson::array();
    for (const std::string& id : mapped.m.order) tests.push_back(test_json(id, mapped.m.tests.at(id)));
    stored["tests"] = tests;
    ojson outside = ojson::object();
    for (const auto& [when, switches] : parsed.outside) outside[when] = switches;
    stored["outside"] = outside;
    ojson reach = ojson::object();
    for (const auto& [n, ids] : mapped.m.reach) reach[std::to_string(n)] = ids;
    stored["reach"] = reach;
    if (test_files) {
        const std::set<std::string> unique(test_files->begin(), test_files->end());
        stored["test_files"] = std::vector<std::string>(unique.begin(), unique.end());
    }
    write_run_file(utf8_of(run_dir / "map.json"), json_file_text(stored));
    std::string red_text;
    for (const std::string& t : mapped.m.red_with_no_bug) red_text += t + "\n";
    write_run_file(utf8_of(run_dir / "red_with_no_bug.txt"), red_text);

    const std::vector<int> reached = reached_switches(mapped.m);
    std::printf("runner: mapping run %zu tests in %.1f s; %zu red with no bug; %zu of %zu switches reached\n",
                mapped.m.order.size(), mapping.seconds, mapped.m.red_with_no_bug.size(), reached.size(),
                listing.numbers.size());
    for (const std::string& t : mapped.m.red_with_no_bug) std::printf("  red with no bug: %s\n", t.c_str());
    std::fflush(stdout);

    std::vector<BugResult> results;
    double wall = 0;
    std::vector<double> limits;
    if (!options.map_only) {
        const std::map<int, double> cleans = clean_times(mapped);
        limits = limits_of(cleans);
        const fs::path bugs_dir = run_dir / "bugs";
        fs::create_directory(hydra::os_path(bugs_dir), ec);
        if (ec) throw RunError("runner: cannot make " + utf8_of(bugs_dir) + ": " + ec.message());
        if (limits.empty()) {
            std::printf("runner: %zu bug runs, %d side by side, time limits none\n", reached.size(), processes);
        } else {
            std::printf("runner: %zu bug runs, %d side by side, time limits %.1f to %.1f s (%s)\n", reached.size(),
                        processes, *std::min_element(limits.begin(), limits.end()),
                        *std::max_element(limits.begin(), limits.end()), time_limit_rule().c_str());
        }
        std::fflush(stdout);
        const Clock::time_point t0 = Clock::now();
        results = run_bugs(reached, mapped, exe, bugs_dir, cwd, processes);
        wall = std::chrono::duration<double>(Clock::now() - t0).count();
    }
    const ojson summary = summarize(listing, mapped.m, mapped.map_seconds, mapped.map_exit, processes, results, wall,
                                    time_limit_record(limits));
    write_run_file(utf8_of(run_dir / "summary.json"), json_file_text(summary));
    std::printf("runner: %s; %zu red through shared state; %zu red with no cause the run shows; results in %s\n",
                summary.at("bug_runs_by_state").dump().c_str(), summary.at("caught_through_shared_state").size(),
                summary.at("errors_red_unexplained").size(), utf8_of(run_dir).c_str());
    std::fflush(stdout);
    return utf8_of(run_dir);
}

std::vector<BugResult> resume(const ResumeOptions& options) {
    const std::string build = absolute_utf8(options.build);
    const fs::path run_dir = as_path(absolute_utf8(options.run_dir));
    const std::string run_text = utf8_of(run_dir);
    const ListingCounts listing = read_listing(utf8_of(as_path(build) / "mutants.json"));
    const std::string exe = check_build(build);
    const int processes = processes_or_cores(options.processes);

    const std::string map_out = utf8_of(run_dir / "map.out");
    const std::string map_json = utf8_of(run_dir / "map.json");
    if (!hydra::file_exists_utf8(map_out) || !hydra::file_exists_utf8(map_json))
        throw RunError("runner: " + run_text + " has no map.out and map.json; it is not a run folder");
    if (modified(exe) > modified(map_out))
        throw RunError("runner: " + exe + " was built after " + run_text + "'s mapping run; its results would not match");

    MappedRun mapped;
    const std::set<int> listed(listing.numbers.begin(), listing.numbers.end());
    mapped.m = build_map(parse_listener(required_file(map_out, map_out + " holds no result; " + run_text +
                                                                   " is not a run folder")),
                         listed);
    mapped.test_files = stored_test_files(run_text, read_run_file);
    const ojson stored = parse_json(map_json, required_file(map_json, "no " + map_json));
    std::map<std::string, double> durations;
    for (const auto& [id, t] : stored_map_tests(run_text, read_run_file))
        if (t.seconds) durations[id] = *t.seconds;
    add_test_seconds(mapped.m, durations);
    mapped.map_seconds = field_or_run_error(stored, "seconds", map_json).get<double>();
    mapped.map_exit = field_or_run_error(stored, "exit_code", map_json).get<int64_t>();

    const fs::path bugs_dir = run_dir / "bugs";
    std::error_code ec;
    fs::create_directory(hydra::os_path(bugs_dir), ec);
    if (ec) throw RunError("runner: cannot make " + utf8_of(bugs_dir) + ": " + ec.message());
    std::map<int, BugResult> kept;
    for (const hydra::DirEntry& e : hydra::list_dir(utf8_of(bugs_dir))) {
        if (e.is_dir || as_path(e.name).extension() != ".json") continue;
        const std::string path = utf8_of(bugs_dir / as_path(e.name));
        const std::string text = required_file(path, path + " was listed and cannot be found");
        ojson old;
        try {
            old = ojson::parse(text);
        } catch (const nlohmann::json::exception& ex) {
            throw RunError("runner: " + path + " is not readable JSON (" + ex.what() + "); delete it to run that bug again");
        }
        const ojson& number = field_or_run_error(old, "number", path);
        if (!number.is_number_integer()) throw RunError("runner: " + path + " has a number that is not whole");
        const int n = number.get<int>();
        if (utf8_of(as_path(e.name).stem()) != std::to_string(n))
            throw RunError("runner: " + path + " holds bug " + std::to_string(n));
        const BugResult old_result = stored_result(old, path);
        const TestFiles now = files_for(n, mapped.m, mapped.test_files);
        if (old_result.files != now)
            throw RunError("runner: bug " + std::to_string(n) + " was run on " + files_list_text(old_result.files) +
                           ", but the map now gives " + files_list_text(now) + "; the run cannot be finished");
        // The kept verdict counts only when bug_result gives it again from the
        // files every part of that run left, so the summary and the bug json
        // agree.
        BugResult r =
            result_from_files(n, mapped.m, old_result.files, stored_parts(old_result, bugs_dir), read_run_file);
        if (nlohmann::json::parse(to_json(r).dump()) != nlohmann::json::parse(old.dump()))
            throw RunError("runner: " + path + " is not the result the current rules give for its run; run "
                           "hydra_mutate rescore " + run_text + " first, which scores every bug of it again with "
                           "the current rules, then resume it");
        kept.emplace(n, std::move(r));
    }

    const std::vector<int> reached = reached_switches(mapped.m);
    std::vector<int> left;
    for (int n : reached) {
        if (kept.count(n) == 0) left.push_back(n);
    }
    const std::map<int, double> cleans = clean_times(mapped);
    const std::vector<double> limits = limits_of(cleans);
    std::printf("runner: resuming %s: %zu bug runs kept, %zu to run, %d side by side\n", run_text.c_str(), kept.size(),
                left.size(), processes);
    std::fflush(stdout);
    const std::string cwd = utf8_of(as_path(build).parent_path());
    const Clock::time_point t0 = Clock::now();
    std::vector<BugResult> results = run_bugs(left, mapped, exe, bugs_dir, cwd, processes);
    const double wall = std::chrono::duration<double>(Clock::now() - t0).count();
    for (auto& [n, r] : kept) results.push_back(std::move(r));
    std::sort(results.begin(), results.end(), [](const BugResult& a, const BugResult& b) { return a.number < b.number; });

    ojson summary = summarize(listing, mapped.m, mapped.map_seconds, mapped.map_exit, processes, results, wall,
                              time_limit_record(limits));
    summary["resumed_bug_runs"] = left.size();
    write_run_file(utf8_of(run_dir / "summary.json"), json_file_text(summary));
    std::printf("runner: %zu bug runs in %s: %s\n", results.size(), run_text.c_str(), states_text(results).c_str());
    std::fflush(stdout);
    return results;
}

}  // namespace mutate
