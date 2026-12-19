// The runner of the mutation tool: one mapping run, then one fresh process
// per planted bug.
//
// The copy writer (rewrite.h) writes the switched copies and mutants.json into
// the mutation build folder, and the main session builds hydra_tests from them
// with the mutation preset. The runner drives that one build. It never builds
// and never reads compiler output; a missing build, or one older than its
// mutants.json, stops it.
//
// 1. The mapping run. hydra_tests.exe runs once with HYDRA_MUTANT unset, so
//    every switch is off, with HYDRA_MUTANT_OUT naming its listener file and
//    with duration_arg() (map.h), so its console output gives each test's own
//    time. With --test-files it takes only those files (run_args in map.h),
//    named in the form given_test_files (map.h) gives, and check_test_files
//    stops a run whose named file recorded no test. From then on the files are
//    carried as the listener recorded them (recorded_test_files). A test that
//    fails here is red with no bug (build_map).
// 2. The bug runs. Each reached switch (reached_switches) gets its own fresh
//    hydra_tests.exe with HYDRA_MUTANT set to its number, on the files
//    files_for names. `processes` of them run side by side; the default is the
//    machine's physical core count. Each process is stopped at the limit
//    test_timeout_seconds gives for its clean time (clean_seconds, score.h),
//    with every process it started. When a process crashes or is stopped,
//    next_part_start (score.h) says whether a fresh one runs the rest of the
//    bug's tests as the run's next part, and from which test. bug_result
//    (score.h) gives the verdict from every part.
//
// What a run writes, in its run folder (default <build>/runs/<date-time>):
//
//     map.out, map.log, map.err  the mapping run's listener file, stdout, stderr
//     map.json                   the map: each test with its verdict, own
//                                seconds and switches, the switches noted
//                                outside any test, the run's seconds and exit
//                                code, and "test_files" with --test-files
//                                (stored_test_files in score.h reads it back)
//     red_with_no_bug.txt        the tests that failed in the mapping run
//     bugs/<n>.out, .log         each bug run's first part's listener file and
//                                console output; a later part's files are
//                                named by part_file_stem in score.h
//     bugs/<n>.json              each bug's result (to_json in score.h)
//     summary.json               the counts (summarize in score.h)
//
// Each process starts with hydra::app::start_child_process (app/launch_program.h,
// in hydra_platform), in the folder above the build folder. It decides nothing
// about the game and reads no chart.
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "map.h"
#include "score.h"

namespace mutate {

// A run the runner refuses or cannot finish.
class RunError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// mutants.json read for a run: each switch it lists and how many spots it
// skipped. Throws RunError when the file is missing, is not the format the
// copy writer writes (kMutantsFormat in rewrite.h), is not complete, or lists
// a switch number twice.
ListingCounts read_listing(const std::string& mutants_json_utf8);

// How long a file a test process wrote may stay locked, after the process
// ends, before the runner gives up on it.
constexpr double kLockedFileWaitSeconds = 10.0;

// A file a test process wrote, read once Windows lets it be opened: its bytes,
// or none when it does not exist. Another program, such as a virus scanner,
// can hold a file open for a moment after it is written, and Windows then
// refuses to open it; the open is tried again until kLockedFileWaitSeconds
// have passed. A file still locked then, or one Windows refuses for any other
// reason, throws RunError. This is the ReadRunFile score.h's readers take.
std::optional<std::string> read_run_file(const std::string& utf8_path);

// The machine's physical core count, as Windows reports it
// (GetLogicalProcessorInformationEx, one record per core). Throws RunError
// when Windows does not say.
int physical_cores();

// The build's hydra_tests.exe (<build>/Release/hydra_tests.exe). Throws
// RunError when it is missing or older than mutants.json, because then it was
// not built from these copies.
std::string check_build(const std::string& build_utf8);

// One hydra_tests.exe run as it ended.
struct ProcessRun {
    std::optional<int64_t> exit_code;  // none when the time limit stopped it
    double seconds = 0;
    bool timed_out = false;
};

// Starts hydra_tests.exe `exe` with `args`, in the folder `cwd`, with
// HYDRA_MUTANT set to `mutant` (unset when none) and HYDRA_MUTANT_OUT set to
// `out_file`, which is deleted first. Stdout goes to `log_file`; stderr goes
// to `err_file` when one is given and into the log when not. When `limit`
// passes first, the process and every process it started are stopped.
// Throws RunError when the command line is longer than Windows takes or the
// process cannot be started or watched.
ProcessRun run_tests(const std::string& exe, const std::vector<std::string>& args, const std::string& out_file,
                     const std::string& log_file, const std::string& cwd, std::optional<int> mutant,
                     std::optional<double> limit, const std::optional<std::string>& err_file = std::nullopt);

// A new run.
struct RunOptions {
    std::string build;                 // the mutation build folder
    std::optional<int> processes;      // none: physical_cores()
    std::optional<std::string> out;    // the run folder, which must not exist yet
    bool map_only = false;             // stop after the mapping run
    TestFiles test_files;              // --test-files, or none for every file
};

// The mapping run, then (unless map_only) every reached switch's bug run, with
// every file above written. Returns the run folder. Throws RunError on a
// mapping run whose file is missing or cut short, or whose exit code does not
// match its failed tests, and MapError or ScoreError from the readers it calls.
std::string run(const RunOptions& options);

// Finishing a stopped run.
struct ResumeOptions {
    std::string run_dir;
    std::string build;
    std::optional<int> processes;  // none: physical_cores()
};

// Runs only the reached switches that have no bugs/<n>.json yet, with the run
// folder's own mapping run: the map comes from its map.out and each test's
// time from its map.json, so each bug gets the files and the limit the stopped
// run would have given it. A bug json is written only when its run ends, so a
// bug the stop cut short is run again from the start.
//
// It stops (RunError) when hydra_tests.exe was built after the run's map.out,
// when a kept bug was run on other files than files_for names now, and when a
// kept bug json is not what bug_result gives today for the files every part
// of that run left, so summary.json never counts a verdict its bug json does
// not hold. That refusal tells the user to score the folder again with
// rescore first, as a folder written before a rule change needs. A kept bug
// json is read with stored_result (report.h), which throws ReportError on one
// it cannot read. summary.json is written from
// every result, kept and new; its processes and bug_phase_wall_seconds are the
// resumed part's, and resumed_bug_runs counts the bugs it ran. Returns every
// result by number.
std::vector<BugResult> resume(const ResumeOptions& options);

}  // namespace mutate
