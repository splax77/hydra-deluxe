// The test of report_processes (uitest_engine.h): what a GUI runner prints
// after it ran several tests, each in its own process. The logs are files
// this test writes where each finished process would have left its own.

#include <string>
#include <vector>

#include "uitest_harness.h"

#include "../temp_util.h"  // tests/ is not on the runner's include path

namespace uitest {

namespace {

// One finished test process: its name, what it printed and how it ended.
struct Finished {
    const char* name;
    const char* printed;
    DWORD exit_code;
    bool timed_out;
};

// True when `part` is in `text` and nowhere after its first place.
bool appears_once(const std::string& text, const std::string& part) {
    const size_t first = text.find(part);
    return first != std::string::npos && text.find(part, first + 1) == std::string::npos;
}

void test_process_report(ImGuiTestContext* ctx) {
    Engine& e = engine_of(ctx);
    // A pass, a failure that printed its own [FAIL] block, a pass, a crash
    // that printed no result line (an access violation's code), and a process
    // stopped at its cap, which ends with the code the runner gives it.
    const Finished finished[] = {
        {"first-passes", "[PASS] hydra/first-passes\n", 0, false},
        {"second-fails",
         "[FAIL] hydra/second-fails\n---- log ----\nthe check that failed\nthe action before "
         "it\n---- end ----\n",
         1, false},
        {"third-passes", "[PASS] hydra/third-passes\n", 0, false},
        {"fourth-crashes", "what it printed before the crash\n", 0xC0000005, false},
        {"fifth-stopped", "what it printed before it was stopped\n", 1, true},
    };
    std::vector<TestProcess> done;
    int nonzero = 0;
    for (const Finished& f : finished) {
        TestProcess p;
        p.name = f.name;
        p.log = e.temp_dir + "\\process-report-" + p.name + ".log";
        p.exit_code = f.exit_code;
        p.timed_out = f.timed_out;
        testtemp::write_bytes(p.log, testtemp::bytes_of(f.printed));
        if (f.exit_code != 0) ++nonzero;
        done.push_back(p);
    }

    std::string report;
    const int failed = report_processes(done, report);

    // A test failed exactly when its process's exit code was not 0.
    // No check below returns early (the plain _NO_RET form holds no return),
    // so one failed check does not hide the ones after it.
    IM_CHECK_NO_RET(failed == nonzero);
    // Each process's whole log is in the report, in the order given.
    size_t after = 0;
    for (const Finished& f : finished) {
        const size_t at = report.find(f.printed, after);
        IM_CHECK_NO_RET(at != std::string::npos);
        if (at != std::string::npos) after = at + std::string(f.printed).size();
    }
    // A failed process that printed its own [FAIL] block gets no second one;
    // one that printed none (the crash, the stopped one) gets one; a passed
    // one gets none.
    IM_CHECK_NO_RET(appears_once(report, "[FAIL] hydra/second-fails\n"));
    IM_CHECK_NO_RET(appears_once(report, "[FAIL] hydra/fourth-crashes\n"));
    IM_CHECK_NO_RET(appears_once(report, "[FAIL] hydra/fifth-stopped\n"));
    IM_CHECK_NO_RET(report.find("[FAIL] hydra/first-passes") == std::string::npos);
    IM_CHECK_NO_RET(report.find("[FAIL] hydra/third-passes") == std::string::npos);
    // The last line counts the processes that exited 0 out of all of them.
    const std::string totals = std::to_string(done.size() - static_cast<size_t>(nonzero)) +
                               " of " + std::to_string(done.size()) + " passed\n";
    const size_t totals_at = report.rfind(totals);
    IM_CHECK_NO_RET(totals_at != std::string::npos && totals_at + totals.size() == report.size());
}

}  // namespace

void register_process_report_test(Engine& e) {
    uitest::register_test(e, "process-report", test_process_report);
}

}  // namespace uitest
