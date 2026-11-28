// hydra_mutate: the mutation tool's command line, over the spot finder and
// copy writer (rewrite.h), the runner (runner.h), the report (report.h) and
// the gate (gate.h).
//
//   hydra_mutate rewrite [--out <folder>] [--root <folder>] <file>...
//   hydra_mutate run [--build <folder>] [--processes <n>] [--out <folder>]
//                    [--map-only] [--test-files <file>...]
//   hydra_mutate rescore <run folder> [--build <folder>]
//   hydra_mutate resume <run folder> [--build <folder>] [--processes <n>]
//   hydra_mutate report <run folder> [--mutants <mutants.json>] [--out <folder>]
//   hydra_mutate gate <run folder> --range <range> --files <file>...
//                     [--repo <checkout>] [--mutants <mutants.json>]
//                     [--out <folder>] [--precheck <hydra_precheck.exe>]
//   hydra_mutate first-use <first_use_lines.txt> <run folder> <out.md>
//                          [--mutants <mutants.json>]
//   hydra_mutate timeout-split <run folder> <repo root> --fast-below <seconds>
//
// first-use and timeout-split are the two studies of studies.h.
//
// Every relative folder is read from the current folder, which is meant to be
// the root of the checkout the mutation build was made from: --root and
// --repo default to it, and --build and rewrite's --out to its
// build-mutation folder. --mutants defaults to mutants.json two folders above
// the run folder, where run's default run folder puts it. The gate's
// --precheck defaults to hydra_precheck.exe beside this exe, and the gate's
// --out, like report's, to the run folder.
//
// Each command but gate exits 0 when it finished and 1 when it stopped. The
// gate exits 0 when no test is refused, 1 when any is, and 2 when it cannot
// read its inputs. A command line no command reads exits 2.
//
// It decides nothing about the game and reads no chart. Every step that runs
// hydra_tests is the main session's (agent rule 14).

#include <fcntl.h>
#include <io.h>

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/strutil.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "mutate/gate.h"
#include "mutate/report.h"
#include "mutate/rewrite.h"
#include "mutate/runner.h"
#include "mutate/score.h"
#include "mutate/studies.h"

namespace {

const char* const kUsage =
    "usage: hydra_mutate rewrite [--out <folder>] [--root <folder>] <file>...\n"
    "       hydra_mutate run [--build <folder>] [--processes <n>] [--out <folder>]\n"
    "                        [--map-only] [--test-files <file>...]\n"
    "       hydra_mutate rescore <run folder> [--build <folder>]\n"
    "       hydra_mutate resume <run folder> [--build <folder>] [--processes <n>]\n"
    "       hydra_mutate report <run folder> [--mutants <mutants.json>] [--out <folder>]\n"
    "       hydra_mutate gate <run folder> --range <range> --files <file>...\n"
    "                         [--repo <checkout>] [--mutants <mutants.json>]\n"
    "                         [--out <folder>] [--precheck <hydra_precheck.exe>]\n"
    "       hydra_mutate first-use <first_use_lines.txt> <run folder> <out.md>\n"
    "                              [--mutants <mutants.json>]\n"
    "       hydra_mutate timeout-split <run folder> <repo root> --fast-below <seconds>\n"
    "Defaults: --root and --repo the current folder; --build and rewrite's --out\n"
    "build-mutation in it; --mutants two folders above the run folder; --out of\n"
    "report and gate the run folder; --precheck hydra_precheck.exe beside this exe.\n";

constexpr const char* kDefaultBuild = "build-mutation";

// A command line no command reads.
class UsageError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

// One command's arguments, read.
struct Options {
    std::string command;
    std::vector<std::string> positional;
    std::optional<std::string> out, root, build, mutants, repo, range, precheck;
    std::optional<int> processes;
    std::optional<double> fast_below;
    bool map_only = false;
    std::optional<std::vector<std::string>> test_files;
    std::optional<std::vector<std::string>> files;
};

bool is_option(const std::string& a) { return hydra::starts_with(a, "--"); }

int parse_processes(const std::string& text) {
    const bool digits = !text.empty() && text.size() <= 9 && text.find_first_not_of("0123456789") == std::string::npos;
    const std::optional<double> v = digits ? hydra::parse_finite_number(text) : std::nullopt;
    if (!v || *v < 1) throw UsageError("--processes takes a whole number, 1 or more, not '" + text + "'");
    return static_cast<int>(*v);
}

// A number of seconds an option names. Any finite number is taken: the
// option's figure is the caller's, with no line built in.
double parse_seconds(const std::string& option, const std::string& text) {
    const std::optional<double> v = hydra::parse_finite_number(text);
    if (!v) throw UsageError(option + " takes a number of seconds, not '" + text + "'");
    return *v;
}

// The options each command takes, by name.
bool takes(const std::string& command, const std::string& option) {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> table = {
        {"rewrite", {"--out", "--root"}},
        {"run", {"--build", "--processes", "--out", "--map-only", "--test-files"}},
        {"rescore", {"--build"}},
        {"resume", {"--build", "--processes"}},
        {"report", {"--mutants", "--out"}},
        {"gate", {"--range", "--files", "--repo", "--mutants", "--out", "--precheck"}},
        {"first-use", {"--mutants"}},
        {"timeout-split", {"--fast-below"}},
    };
    for (const auto& [name, options] : table)
        if (name == command) {
            for (const std::string& o : options)
                if (o == option) return true;
            return false;
        }
    throw UsageError("no command '" + command +
                     "'; give rewrite, run, rescore, resume, report, gate, first-use or timeout-split");
}

Options parse_options(const std::vector<std::string>& args) {
    Options o;
    if (args.empty()) throw UsageError("give a command");
    o.command = args[0];
    takes(o.command, "");  // refuses a command that is not one
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (!is_option(a)) {
            o.positional.push_back(a);
            continue;
        }
        if (!takes(o.command, a)) throw UsageError(hydra::unknown_option_line(a));
        auto value = [&]() -> std::string {
            if (i + 1 >= args.size() || is_option(args[i + 1])) throw UsageError(a + " needs a value");
            return args[++i];
        };
        // The names up to the next option.
        auto names = [&]() -> std::vector<std::string> {
            std::vector<std::string> out;
            while (i + 1 < args.size() && !is_option(args[i + 1])) out.push_back(args[++i]);
            if (out.empty()) throw UsageError(a + " needs at least one file");
            return out;
        };
        // Each option is given at most once.
        auto set = [&](auto& field, auto v) {
            if (field) throw UsageError(a + " is given twice");
            field = std::move(v);
        };
        if (a == "--out") set(o.out, value());
        else if (a == "--root") set(o.root, value());
        else if (a == "--build") set(o.build, value());
        else if (a == "--mutants") set(o.mutants, value());
        else if (a == "--repo") set(o.repo, value());
        else if (a == "--range") set(o.range, value());
        else if (a == "--precheck") set(o.precheck, value());
        else if (a == "--processes") set(o.processes, parse_processes(value()));
        else if (a == "--fast-below") set(o.fast_below, parse_seconds(a, value()));
        else if (a == "--map-only") o.map_only = true;
        else if (a == "--test-files") set(o.test_files, names());
        else if (a == "--files") set(o.files, names());
    }
    return o;
}

// The one run folder a command names.
std::string run_folder(const Options& o) {
    if (o.positional.size() != 1)
        throw UsageError(o.command + " takes one run folder, not " + std::to_string(o.positional.size()));
    return o.positional[0];
}

void no_positional(const Options& o) {
    if (!o.positional.empty()) throw UsageError(o.command + " takes no '" + o.positional[0] + "'");
}

std::string build_of(const Options& o) { return o.build.value_or(kDefaultBuild); }

// mutants.json two folders above the run folder, where run's default run
// folder <build>/runs/<name> puts it.
std::string mutants_of(const Options& o, const std::string& run_dir) {
    if (o.mutants) return *o.mutants;
    return hydra::join_folder(hydra::parent_folder(hydra::parent_folder(run_dir)), "mutants.json");
}

int do_rewrite(const Options& o) {
    if (o.positional.empty()) throw UsageError("rewrite needs at least one source file");
    const std::string out = o.out.value_or(kDefaultBuild);
    const mutate::Listing l = mutate::rewrite(o.positional, out, o.root.value_or("."));
    std::cout << "rewrite: " << l.mutants.size() << " switches in " << l.copies.size() << " copies, "
              << l.skipped.size() << " spots skipped; mutants.json and skipped.txt in " << out << "\n";
    return 0;
}

int do_run(const Options& o) {
    no_positional(o);
    mutate::RunOptions r;
    r.build = build_of(o);
    r.processes = o.processes;
    r.out = o.out;
    r.map_only = o.map_only;
    r.test_files = o.test_files;
    const std::string dir = mutate::run(r);
    std::cout << "run: the run folder is " << dir << "\n";
    return 0;
}

int do_rescore(const Options& o) {
    const std::string dir = run_folder(o);
    const mutate::ListingCounts listing =
        mutate::read_listing(hydra::join_folder(build_of(o), "mutants.json"));
    const std::vector<mutate::BugResult> results = mutate::rescore(dir, listing, mutate::read_run_file);
    std::cout << "rescore: " << results.size() << " bug runs scored again in " << dir << "\n";
    return 0;
}

int do_resume(const Options& o) {
    mutate::ResumeOptions r;
    r.run_dir = run_folder(o);
    r.build = build_of(o);
    r.processes = o.processes;
    const std::vector<mutate::BugResult> results = mutate::resume(r);
    std::cout << "resume: " << results.size() << " bug results in " << r.run_dir << "\n";
    return 0;
}

int do_report(const Options& o) {
    const std::string dir = run_folder(o);
    mutate::write_report(dir, mutants_of(o, dir), mutate::read_run_file, o.out);
    std::cout << "report: report.txt, bugs.txt and tests.txt in " << o.out.value_or(dir) << "\n";
    return 0;
}

// The precheck's --added-lines output for the range, written to
// <out>/added_lines.txt (its errors to added_lines.err) and read back, so the
// gate's folder keeps the lines it judged by. runner.h's run_tests is the one
// place this tool starts and waits on a program.
std::string added_lines_text(const std::string& precheck, const std::string& repo, const std::string& range,
                             const std::string& out_dir) {
    const std::string lines = hydra::join_folder(out_dir, "added_lines.txt");
    const std::string err = hydra::join_folder(out_dir, "added_lines.err");
    const mutate::ProcessRun p = mutate::run_tests(precheck, {"--repo", repo, "--added-lines", range}, lines, lines,
                                                   repo, std::nullopt, std::nullopt, err);
    if (!p.exit_code || *p.exit_code != 0) {
        const std::optional<std::string> why = mutate::read_run_file(err);
        throw mutate::GateError("gate: " + precheck + " --added-lines " + range + " stopped" +
                                (why && !why->empty() ? ": " + hydra::trim(*why) : std::string()));
    }
    const std::optional<std::string> text = mutate::read_run_file(lines);
    if (!text) throw mutate::GateError("gate: the precheck wrote no " + lines);
    return *text;
}

int do_gate(const Options& o) {
    const std::string dir = run_folder(o);
    if (!o.range) throw UsageError("gate needs --range");
    if (!o.files) throw UsageError("gate needs --files");
    const std::string out = o.out.value_or(dir);
    std::error_code ec;
    std::filesystem::create_directories(hydra::os_path(out), ec);
    if (ec) throw mutate::GateError("gate: cannot make the folder " + out + ": " + ec.message());
    const std::string precheck =
        o.precheck.value_or(hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), "hydra_precheck.exe"));
    const mutate::Report r = mutate::build_report(dir, mutants_of(o, dir), mutate::read_run_file);
    const mutate::AddedByFile added =
        mutate::parse_added_lines(added_lines_text(precheck, o.repo.value_or("."), *o.range, out));
    const mutate::GateResult g = mutate::judge(r, added, *o.files);
    mutate::write_run_file(hydra::join_folder(out, "gate.txt"), mutate::gate_file_text(g, r));
    std::cout << mutate::gate_text(g);
    return g.refused.empty() ? 0 : 1;
}

int do_first_use(const Options& o) {
    if (o.positional.size() != 3)
        throw UsageError("first-use takes the lines file, the run folder and the table to write, not " +
                         std::to_string(o.positional.size()) + " names");
    const std::string& lines_path = o.positional[0];
    const std::string& dir = o.positional[1];
    const std::optional<std::string> lines_text = mutate::read_run_file(lines_path);
    if (!lines_text) throw mutate::StudyError("first-use: no " + lines_path);
    const mutate::FirstUseLines lines = mutate::read_first_use_lines(*lines_text);
    const mutate::Report r = mutate::build_report(dir, mutants_of(o, dir), mutate::read_run_file);
    // The test files the table names are read from the current folder, the
    // checkout root, as --repo's default is.
    const std::vector<mutate::FirstUseRow> rows = mutate::first_use_rows(lines.entries, r, ".", mutate::read_run_file);
    mutate::write_run_file(o.positional[2], mutate::first_use_table(rows, lines.not_placed, r.run));
    std::cout << mutate::first_use_summary(rows, lines.not_placed.size());
    return 0;
}

int do_timeout_split(const Options& o) {
    if (o.positional.size() != 2)
        throw UsageError("timeout-split takes the run folder and the repo root, not " +
                         std::to_string(o.positional.size()) + " names");
    if (!o.fast_below) throw UsageError("timeout-split needs --fast-below");
    const std::string& dir = o.positional[0];
    const std::map<std::string, mutate::StoredMapTest> tests = mutate::stored_map_tests(dir, mutate::read_run_file);
    const std::map<int, mutate::BugResult> bugs = mutate::load_bugs(dir, mutate::read_run_file);
    const std::vector<const mutate::BugResult*> timed_out = mutate::timed_out_bugs(bugs);
    mutate::WaitSources src(o.positional[1], mutate::read_run_file);
    std::cout << mutate::split_text(mutate::split_groups(timed_out, tests, *o.fast_below),
                                    mutate::wait_split(timed_out, tests, src), *o.fast_below);
    return 0;
}

int run_command(const Options& o) {
    if (o.command == "first-use") return do_first_use(o);
    if (o.command == "timeout-split") return do_timeout_split(o);
    if (o.command == "rewrite") return do_rewrite(o);
    if (o.command == "run") return do_run(o);
    if (o.command == "rescore") return do_rescore(o);
    if (o.command == "resume") return do_resume(o);
    if (o.command == "report") return do_report(o);
    return do_gate(o);
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    // Bytes out as they are: UTF-8 text and "\n" line breaks.
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.push_back(hydra::wide_to_utf8(argv[i]));
    if (args.size() == 1 && (args[0] == "--help" || args[0] == "-h")) {
        std::cout << kUsage;
        return 0;
    }
    Options o;
    try {
        o = parse_options(args);
    } catch (const UsageError& e) {
        std::cerr << e.what() << "\n" << kUsage;
        return 2;
    }
    try {
        const int code = run_command(o);
        std::cout.flush();
        std::fflush(stdout);
        return code;
    } catch (const UsageError& e) {
        std::cout.flush();
        std::cerr << e.what() << "\n" << kUsage;
        return 2;
    } catch (const std::exception& e) {
        std::cout.flush();
        std::fflush(stdout);
        std::cerr << e.what() << "\n";
        return o.command == "gate" ? 2 : 1;
    }
}
