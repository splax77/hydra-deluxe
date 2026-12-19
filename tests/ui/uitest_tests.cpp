// The checked-in GUI tests. Each one starts from a fresh scratch app
// (reset_app), drives the real UI by widget label, and checks both the app's
// state and what is on screen. See docs/agents/ui-testing.md for the label
// cheat-sheet and how to add one.

#include <vector>

#include "uitest_harness.h"

namespace uitest {

void register_paths_tests(Harness& h);  // uitest_paths.cpp
void register_report_window_tests(Harness& h);  // uitest_report_windows.cpp
const std::vector<TestEntry>& report_window_flow_tests();  // uitest_report_windows.cpp
const std::vector<TestEntry>& command_tests();  // uitest_live.cpp
const std::vector<TestEntry>& pacing_tests();  // uitest_pacing.cpp
const std::vector<TestEntry>& wait_tests();  // uitest_waits.cpp
const std::vector<TestEntry>& settings_wait_tests();  // uitest_waits_settings.cpp

void register_tests(Harness& h) {
    // Order does not matter: every run of more than one test gives each test
    // its own process (run_in_processes in uitest_engine.h), so no test sees another's state.
    auto register_entries = [&h](const std::vector<TestEntry>& entries) {
        for (const TestEntry& e : entries) {
            ImGuiTest* t = IM_REGISTER_TEST(h.engine, "hydra", e.name);
            t->UserData = &h;
            t->TestFunc = e.fn;
        }
    };
    for (const std::vector<TestEntry>* area :
         {&library_tests(), &details_tests(), &preview_tests(), &batch_report_tests(), &stagetour_tests()})
        register_entries(*area);
    register_paths_tests(h);
    register_report_window_tests(h);
    // The report windows end to end: the app draws them from run_frame, so
    // these have no GUI function of their own.
    register_entries(report_window_flow_tests());
    register_entries(command_tests());
    // The frame loop's draw-or-wait decision: no GUI function of its own.
    register_entries(pacing_tests());
    // The wait limits under frames made slow on purpose: no GUI function of
    // their own.
    register_entries(wait_tests());
    register_entries(settings_wait_tests());
}

}  // namespace uitest
