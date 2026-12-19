// hydra_uitest: run Hydra's GUI tests headlessly. See docs/agents/ui-testing.md.
//
//   hydra_uitest --all                 run every checked-in test
//   hydra_uitest --test <name>         run one (e.g. scan, analyze); repeatable
//   hydra_uitest --script <file>       run a command file
//   hydra_uitest --live --pipe <name>  take commands from the named pipe
//                                      <name> (uitest_live.cpp) until the
//                                      client leaves
//   hydra_uitest --list                list the tests
//   options: --keep-temp  --shots <dir>  --jobs <n>  and the seeds:
//            --db <file>  --ini <file>  --stagetour-db <file>  --stagetour-ini <file>
//
// A seed starts each test from a copy of that database or settings file
// (reset_app makes the copy; the app never opens the original). The seed
// flags are uitest::kSeedFlags.
//
// --all, or more than one --test, runs each chosen test in its own
// hydra_uitest process (run_in_processes in uitest_engine.h, which
// hydra_pathbuilder_uitest shares). Each process has its own scratch folder
// and a fresh ImGui context, so no test sees another's leftovers. A single
// --test, or a --script, runs in this process: a script needs the engine
// here, and one test is the debugging case. --live runs in this process too,
// on its own.
//
// Prints [PASS]/[FAIL] per test and exits 0 only if everything passed.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// dbghelp.h needs windows.h first; only its types are used (the function is
// looked up at crash time, so nothing links against dbghelp).
#include <dbghelp.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "uitest_harness.h"

namespace {

// A crash (an access violation, say) ends the process with no result line of
// its own. This filter prints one for the test that was running, naming the
// exception, and writes a minidump into the scratch folder (which a crash
// never deletes) so the stack can be read later with cdb or WinDbg.
uitest::Harness* g_crash_harness = nullptr;

LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
    const uitest::Harness* h = g_crash_harness;
    const ImGuiTest* t = h ? h->running_test() : nullptr;
    const unsigned long code = info->ExceptionRecord->ExceptionCode;
    std::string dump;
    if (h && !h->crash_dump.empty()) {
        dump = h->crash_dump;
        using WriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                          PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION,
                                          PMINIDUMP_CALLBACK_INFORMATION);
        HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
        auto write_dump =
            dbghelp ? reinterpret_cast<WriteDumpFn>(GetProcAddress(dbghelp, "MiniDumpWriteDump"))
                    : nullptr;
        HANDLE f = CreateFileW(hydra::utf8_to_wide(dump).c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), info, FALSE};
        const auto type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory |
                                                     MiniDumpWithDataSegs | MiniDumpWithThreadInfo);
        const bool written = f != INVALID_HANDLE_VALUE && write_dump &&
                             write_dump(GetCurrentProcess(), GetCurrentProcessId(), f, type, &mei,
                                        nullptr, nullptr);
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!written) dump.clear();
    }
    std::fflush(stderr);
    std::printf("[FAIL] hydra/%s\n---- log ----\nthe test process crashed: exception 0x%08lX at "
                "%p%s%s\n---- end ----\n",
                t ? t->Name : "(between tests)", code, info->ExceptionRecord->ExceptionAddress,
                dump.empty() ? "" : "; minidump ", dump.c_str());
    std::fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;  // end the process with the exception's code
}

int usage() {
    std::fprintf(stderr,
                 "usage: hydra_uitest (--all | --test <name> | --script <file> | --live --pipe <name>"
                 " | --list)"
                 " [--keep-temp] [--shots <dir>] [--jobs <n>] [--db <file>] [--ini <file>]"
                 " [--stagetour-db <file>] [--stagetour-ini <file>]\n");
    return 2;
}

}  // namespace

int main() {
    bool list = false;
    bool live = false;
    int jobs = uitest::kDefaultJobs;
    std::vector<std::string> wanted;       // test names, "all", or a script path
    std::vector<std::string> passthrough;  // options each --jobs child gets too
    uitest::Harness h;

    uitest::ArgReader args(hydra::utf8_argv());
    while (args.next()) {
        const std::string& a = args.flag();
        std::string v;
        if (a == "--all") wanted.push_back("all");
        else if (a == "--list") list = true;
        else if (a == "--live") live = true;
        else if (a == "--pipe") { if (!args.value(h.pipe_name)) return usage(); }
        else if (a == "--keep-temp") { h.keep_temp = true; passthrough.push_back(a); }
        else if (a == "--test" || a == "--script") { if (!args.value(v)) return usage(); wanted.push_back(v); }
        else if (a == "--shots") {
            if (!args.value(h.shots_dir)) return usage();
            passthrough.push_back(a);
            passthrough.push_back(h.shots_dir);
        } else if (const uitest::SeedFlag* seed_flag = uitest::find_seed_flag(a)) {
            std::string& seed = h.*seed_flag->field;
            if (!args.value(seed)) return usage();
            // A mistyped path must not quietly run every test on an empty
            // database, where a "reads Stale" check could still pass, or on
            // the default settings.
            const std::string problem = uitest::seed_problem(a, seed);
            if (!problem.empty()) {
                std::fprintf(stderr, "hydra_uitest: %s\n", problem.c_str());
                return 1;
            }
            passthrough.push_back(a);
            passthrough.push_back(seed);
        } else if (a == "--jobs") {
            if (!args.value(v)) return usage();
            jobs = std::atoi(v.c_str());
            if (jobs < 1) return usage();
        } else return usage();
    }
    if (!list && !live && wanted.empty()) return usage();
    if (live && (list || !wanted.empty())) return usage();  // --live runs alone
    const std::string pipe_issue = uitest::pipe_problem(live, h.pipe_name);
    if (!pipe_issue.empty()) {
        std::fprintf(stderr, "hydra_uitest: %s\n", pipe_issue.c_str());
        return 2;
    }

    if (!h.init()) return 1;
    uitest::register_tests(h);
    uitest::register_process_report_test(h);
    if (live) uitest::register_live_test(h);

    if (list) {
        ImVector<ImGuiTest*> tests;
        ImGuiTestEngine_GetTestList(h.engine, &tests);
        for (ImGuiTest* t : tests) std::printf("%s\n", t->Name);
        h.shutdown();
        return 0;
    }

    // One entry that is not "all" is a single test or a script: it runs here.
    // Anything more goes to fresh processes, so --all means the same in
    // ctest, CI and by hand.
    const bool in_process = live || (wanted.size() == 1 && wanted[0] != "all");
    if (!in_process) {
        const int rc = uitest::run_in_processes(h, wanted, jobs, passthrough, "hydra_uitest");
        h.shutdown();
        return rc;
    }

    ImGuiTestEngine_Start(h.engine, ImGui::GetCurrentContext());
    if (live)
        ImGuiTestEngine_QueueTest(h.engine, ImGuiTestEngine_FindTestByName(h.engine, "hydra", "live"),
                                  ImGuiTestRunFlags_RunFromCommandLine);
    for (const std::string& w : wanted) {
        if (!h.queue(w)) {
            std::fprintf(stderr, "hydra_uitest: no test or script file \"%s\" (try --list)\n",
                         w.c_str());
            h.shutdown();
            return 2;
        }
    }

    // Drive frames until the queue drains; the engine runs the tests between
    // frames on its coroutine thread. Each result prints as its test ends.
    g_crash_harness = &h;
    h.crash_dump = h.temp_dir + "\\crash.dmp";  // where on_crash writes; a crash never deletes it
    SetUnhandledExceptionFilter(on_crash);
    while (!ImGuiTestEngine_IsTestQueueEmpty(h.engine)) {
        h.frame();
        h.print_results(stdout);
    }
    h.frame();

    int failed = h.print_results(stdout);
    if (h.keep_temp) std::printf("scratch files kept in %s\n", h.temp_dir.c_str());
    std::fflush(stdout);

    h.shutdown();
    return failed == 0 ? 0 : 1;
}
