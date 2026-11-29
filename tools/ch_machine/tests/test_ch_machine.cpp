// ch_machine's tests: the real recorder on real child processes, the link on
// a recorder path that does not exist, the report on the kept recording of
// the CH1 plan's row R1, and the quiet check on a real build program.
//
// Run with no arguments it runs doctest. `--hold` makes it a child that
// waits for its stdin to close, the parent a recorder watches.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "csv_text.h"
#include "quiet.h"
#include "recorder.h"
#include "recorder_link.h"
#include "report.h"
#include "run_limits.h"

using namespace ch_machine;

namespace {

// Every wait in these tests ends by this cap, and the check after it says so.
constexpr DWORD kWaitCapMs = 15000;

std::string scratch_folder(const std::string& name) {
    wchar_t temp[MAX_PATH + 1];
    GetTempPathW(MAX_PATH + 1, temp);
    const std::string folder = hydra::join_folder(
        hydra::join_folder(hydra::wide_to_utf8(temp), "ch_machine_tests_" + std::to_string(GetCurrentProcessId())),
        name);
    std::filesystem::create_directories(hydra::os_path(folder));
    return folder;
}

struct Pipe {
    HANDLE read = nullptr, write = nullptr;
    Pipe() {
        SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
        REQUIRE(CreatePipe(&read, &write, &inherit, 0));
        SetHandleInformation(write, HANDLE_FLAG_INHERIT, 0);
    }
    void close_write() {
        if (write) CloseHandle(write);
        write = nullptr;
    }
    ~Pipe() {
        close_write();
        if (read) CloseHandle(read);
    }
};

// Starts the real recorder with `args` after `record`, its stdin on `in`.
HANDLE start_recorder(const std::vector<std::wstring>& args, Pipe& in, const std::string& folder) {
    std::vector<std::wstring> all{L"record"};
    all.insert(all.end(), args.begin(), args.end());
    const std::string log_path = folder + ".log";
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE log = CreateFileW(hydra::win32_path(log_path).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(log != INVALID_HANDLE_VALUE);
    hydra::app::ChildStdio stdio{in.read, log, log};
    HANDLE proc = static_cast<HANDLE>(hydra::app::start_child_process(hydra::win32_path(CH_MACHINE_EXE), all, &stdio));
    CloseHandle(log);
    return proc;
}

// The last whole row of samples.csv, by column name.
std::map<std::string, std::string> last_sample(const std::string& folder) {
    const std::string text = hydra::read_file_text(hydra::join_folder(folder, kSamplesFile));
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos) nl = text.size();
        lines.push_back(text.substr(at, nl - at));
        at = nl + 1;
    }
    REQUIRE(lines.size() >= 2);
    bool whole = true;
    const auto header = split_csv_line(lines.front(), whole);
    const auto cells = split_csv_line(lines.back(), whole);
    std::map<std::string, std::string> row;
    for (size_t i = 0; i < header.size() && i < cells.size(); ++i) row[header[i]] = cells[i];
    return row;
}

// Waits, up to the cap, until samples.csv holds at least two samples.
void wait_for_samples(const std::string& folder) {
    const std::string path = hydra::join_folder(folder, kSamplesFile);
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(kWaitCapMs);
    while (std::chrono::steady_clock::now() < until) {
        if (samples_text(path).find("samples so far") != std::string::npos &&
            samples_text(path).rfind("1 samples so far", 0) != 0)
            return;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    FAIL("samples.csv in " << folder << " held under two samples after " << kWaitCapMs << " ms");
}

std::wstring self_pid() { return std::to_wstring(GetCurrentProcessId()); }

std::vector<std::string> read_lines(const std::string& path) {
    const std::string text = hydra::read_file_text(path);
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(at, nl - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
        at = nl + 1;
    }
    return lines;
}

bool has_line(const std::vector<std::string>& lines, const std::string& want) {
    for (const std::string& l : lines)
        if (l == want) return true;
    return false;
}

std::string fixed(const char* format, double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, format, v);
    return buf;
}

}  // namespace

TEST_CASE("the recorder ends when its stdin closes") {
    const std::string folder = scratch_folder("stdin");
    Pipe in;
    HANDLE proc = start_recorder({L"--out", hydra::wide_argument(folder), L"--parent", self_pid(), L"--cap-s", L"600"},
                                 in, folder);
    wait_for_samples(folder);
    in.close_write();
    const DWORD waited = WaitForSingleObject(proc, kWaitCapMs);
    if (waited != WAIT_OBJECT_0) TerminateProcess(proc, 1);
    CloseHandle(proc);
    REQUIRE_MESSAGE(waited == WAIT_OBJECT_0, "the recorder still ran " << kWaitCapMs << " ms after its stdin closed");
    CHECK(last_sample(folder)["stop_reason"] == kStopStdin);
}

TEST_CASE("the recorder ends when its parent dies") {
    const std::string folder = scratch_folder("parent");
    Pipe holder_in;
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE nul = CreateFileW(hydra::win32_path(std::wstring(L"NUL")).c_str(), GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(nul != INVALID_HANDLE_VALUE);
    hydra::app::ChildStdio holder_stdio{holder_in.read, nul, nul};
    HANDLE holder = static_cast<HANDLE>(hydra::app::start_child_process(
        hydra::win32_path(hydra::exe_path_utf8()), {L"--hold"}, &holder_stdio));
    CloseHandle(nul);
    Pipe in;
    HANDLE proc = start_recorder(
        {L"--out", hydra::wide_argument(folder), L"--parent", std::to_wstring(GetProcessId(holder)), L"--cap-s", L"600"},
        in, folder);
    wait_for_samples(folder);
    TerminateProcess(holder, 1);
    CloseHandle(holder);
    const DWORD waited = WaitForSingleObject(proc, kWaitCapMs);
    if (waited != WAIT_OBJECT_0) TerminateProcess(proc, 1);
    CloseHandle(proc);
    REQUIRE_MESSAGE(waited == WAIT_OBJECT_0, "the recorder still ran " << kWaitCapMs << " ms after its parent died");
    CHECK(last_sample(folder)["stop_reason"] == kStopParent);
}

TEST_CASE("the recorder ends when its cap passes") {
    const std::string folder = scratch_folder("cap");
    Pipe in;
    HANDLE proc = start_recorder({L"--out", hydra::wide_argument(folder), L"--parent", self_pid(), L"--cap-s", L"1"},
                                 in, folder);
    const DWORD waited = WaitForSingleObject(proc, kWaitCapMs);
    if (waited != WAIT_OBJECT_0) TerminateProcess(proc, 1);
    CloseHandle(proc);
    REQUIRE_MESSAGE(waited == WAIT_OBJECT_0, "the recorder with a 1 s cap still ran after " << kWaitCapMs << " ms");
    CHECK(last_sample(folder)["stop_reason"] == kStopCap);
}

TEST_CASE("a recorder path that does not exist is one line, and the run goes on") {
    const RunLimits limits = RunLimits::beside_exe();
    RecorderLink link(limits.number("recorder_exit_cap_s"));
    const std::string missing = hydra::join_folder(scratch_folder("missing"), "no_such_ch_machine.exe");
    const std::vector<std::string> lines =
        link.start(missing, scratch_folder("missing_session"), GetCurrentProcessId(), 60, 0);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].rfind("machine recorder: not started (", 0) == 0);
    CHECK(lines[0].find("; the run goes on with no recording") != std::string::npos);
    CHECK_FALSE(link.running());
    CHECK(link.samples_line() == lines[0]);
    CHECK_FALSE(link.send("pid 1").has_value());
    CHECK_FALSE(link.stop().has_value());
}

TEST_CASE("the link starts the real recorder and stops it by closing its stdin") {
    const RunLimits limits = RunLimits::beside_exe();
    RecorderLink link(limits.number("recorder_exit_cap_s"));
    const std::vector<std::string> lines =
        link.start(CH_MACHINE_EXE, scratch_folder("link_session"), GetCurrentProcessId(), 60, 0);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].rfind("machine recorder: started, pid ", 0) == 0);
    CHECK(link.running());
    CHECK_FALSE(link.send("pid " + std::to_string(GetCurrentProcessId())).has_value());
    wait_for_samples(link.folder());
    const auto stopped = link.stop();
    REQUIRE(stopped.has_value());
    CHECK(stopped->rfind("machine recorder: stopped, pid ", 0) == 0);
    CHECK(last_sample(link.folder())["stop_reason"] == kStopStdin);
}

TEST_CASE("the report on the kept recording equals the same columns summed from its files") {
    const RunLimits limits = RunLimits::beside_exe();
    const std::string folder = hydra::join_folder(CH_MACHINE_KEPT_RUN, "machine-1");
    REQUIRE_MESSAGE(hydra::is_directory_utf8(folder), "the kept recording is missing: " << folder);

    // The game is the process the files name Clone Hero.exe.
    const std::vector<std::string> process_lines = read_lines(hydra::join_folder(folder, kProcessesFile));
    const std::vector<std::string> sample_lines = read_lines(hydra::join_folder(folder, kSamplesFile));
    REQUIRE(process_lines.size() > 1);
    REQUIRE(sample_lines.size() > 2);
    bool whole = true;
    const auto sample_header = split_csv_line(sample_lines.front(), whole);
    const auto process_header = split_csv_line(process_lines.front(), whole);
    auto column = [](const std::vector<std::string>& header, const char* name) {
        const auto found = std::find(header.begin(), header.end(), name);
        REQUIRE(found != header.end());
        return static_cast<size_t>(found - header.begin());
    };
    const size_t s_sample = column(sample_header, "sample"), s_wall = column(sample_header, "wall_s"),
                 s_recorder = column(sample_header, "recorder_pid");
    const size_t p_sample = column(process_header, "sample"), p_pid = column(process_header, "pid"),
                 p_name = column(process_header, "name"), p_cpu = column(process_header, "cpu_ms"),
                 p_read = column(process_header, "read_bytes"), p_write = column(process_header, "write_bytes");

    const auto first_sample = split_csv_line(sample_lines[1], whole);
    const auto last = split_csv_line(sample_lines.back(), whole);
    const long long first_number = std::stoll(first_sample[s_sample]);
    const double span_ms = (std::stod(last[s_wall]) - std::stod(first_sample[s_wall])) * 1000.0;
    const long long recorder = std::stoll(first_sample[s_recorder]);

    long long game = -1;
    std::map<long long, double> cpu_ms;
    std::map<long long, long long> read_bytes, write_bytes;
    for (size_t i = 1; i < process_lines.size(); ++i) {
        const auto cells = split_csv_line(process_lines[i], whole);
        if (cells.size() < process_header.size()) continue;
        const long long pid = std::stoll(cells[p_pid]);
        if (cells[p_name] == "Clone Hero.exe") game = pid;
        // The whole recording's slices are every sample after the first.
        if (std::stoll(cells[p_sample]) == first_number) continue;
        cpu_ms[pid] += std::stod(cells[p_cpu]);
        read_bytes[pid] += std::stoll(cells[p_read]);
        write_bytes[pid] += std::stoll(cells[p_write]);
    }
    REQUIRE(game > 0);

    // The gaps over the gap line's threshold, between consecutive samples.
    const double gap_ms = limits.number("report_gap_ms");
    long long over = 0;
    for (size_t i = 2; i < sample_lines.size(); ++i) {
        const auto a = split_csv_line(sample_lines[i - 1], whole);
        const auto b = split_csv_line(sample_lines[i], whole);
        if ((std::stod(b[s_wall]) - std::stod(a[s_wall])) * 1000.0 > gap_ms) ++over;
    }

    ReportOptions o;
    o.folder = folder;
    o.pid = static_cast<uint32_t>(game);
    o.documents_dir = scratch_folder("no_documents");
    const std::vector<std::string> lines = report_lines(limits, o);

    CHECK(has_line(lines, "  " + fixed("%6.1f%%", cpu_ms[game] / span_ms * 100.0) + "  pid " + std::to_string(game) +
                              " Clone Hero.exe (game)"));
    CHECK(has_line(lines, "recorder cost: pid " + std::to_string(recorder) + ", " +
                              fixed("%.1f", cpu_ms[recorder] / span_ms * 100.0) + "% of one core over the recording"));
    bool gap_line = false;
    for (const std::string& l : lines)
        gap_line = gap_line || (l.rfind("gaps between samples:", 0) == 0 &&
                                l.find(", " + std::to_string(over) + " over ") != std::string::npos);
    CHECK(gap_line);
    if (read_bytes[game] + write_bytes[game] > 0)
        CHECK(has_line(lines, "  pid " + std::to_string(game) + " Clone Hero.exe: read " +
                                  std::to_string(read_bytes[game]) + ", wrote " + std::to_string(write_bytes[game])));
    bool wrote_line = false;
    for (const std::string& l : lines)
        wrote_line = wrote_line || l.rfind("recorder cost: wrote " + std::to_string(write_bytes[recorder]) + " bytes", 0) == 0;
    CHECK(wrote_line);
}

TEST_CASE("the quiet check's refusal names the real build program it found") {
    const RunLimits limits = RunLimits::beside_exe();
    // cmake is on the compiler list (run_limits.json, quiet_compiler_names);
    // `-E sleep` keeps the real program running while the check looks.
    HANDLE build = static_cast<HANDLE>(
        hydra::app::start_child_process(hydra::win32_path(CH_MACHINE_CMAKE), {L"-E", L"sleep", L"60"}));
    const DWORD pid = GetProcessId(build);
    const QuietReport report = quiet_report(limits, home_folder());
    TerminateProcess(build, 1);
    CloseHandle(build);
    CHECK_FALSE(report.quiet);
    const std::string refusal = refusal_text(report);
    CHECK(refusal.rfind("refused: the machine is not quiet: ", 0) == 0);
    CHECK(refusal.find("compiler running: cmake.exe, pid " + std::to_string(pid) + ", ") != std::string::npos);
}

TEST_CASE("every run_limits entry names its source") {
    // RunLimits refuses an entry with no source, so reading each one checks it.
    const RunLimits limits = RunLimits::beside_exe();
    const nlohmann::json file = nlohmann::json::parse(hydra::read_file_text(limits.path()));
    REQUIRE(file["limits"].is_object());
    for (const auto& item : file["limits"].items()) {
        const std::string name = item.key();
        INFO(name);
        if (item.value()["value"].is_array())
            CHECK_NOTHROW(limits.names(name));
        else
            CHECK_NOTHROW(limits.number(name));
    }
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--hold") {
        // A parent for a recorder to watch: it waits for its stdin to close.
        char byte;
        DWORD got = 0;
        while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), &byte, 1, &got, nullptr) && got) {
        }
        return 0;
    }
    doctest::Context context(argc, argv);
    return context.run();
}
