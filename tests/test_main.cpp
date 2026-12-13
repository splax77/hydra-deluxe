// doctest entry point for the Hydra C++ parity/unit harness. It runs doctest
// between the two checks of tests/run_guard.h, which refuse a command line
// that would test less than it names. A run that names no reporter uses the
// failures-only reporter below; "-r=console" gives doctest's full output.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <algorithm>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "run_guard.h"

namespace {

// How many test cases passed the filters, from doctest's own run stats; empty
// until a run ends.
std::optional<unsigned> g_passing_filters;

// Records the run's count of test cases that passed the filters. It prints
// nothing, so every reporter's output stays as doctest writes it.
struct PassingFiltersListener : doctest::IReporter {
    explicit PassingFiltersListener(const doctest::ContextOptions&) {}
    void report_query(const doctest::QueryData&) override {}
    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats& stats) override {
        g_passing_filters = stats.numTestCasesPassingFilters;
    }
    void test_case_start(const doctest::TestCaseData&) override {}
    void test_case_reenter(const doctest::TestCaseData&) override {}
    void test_case_end(const doctest::CurrentTestCaseStats&) override {}
    void test_case_exception(const doctest::TestCaseException&) override {}
    void subcase_start(const doctest::SubcaseSignature&) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData&) override {}
    void log_message(const doctest::MessageData&) override {}
    void test_case_skipped(const doctest::TestCaseData&) override {}
};

REGISTER_LISTENER("passing_filters", 0, PassingFiltersListener);

// The name that picks the failures-only reporter on a command line
// ("-r=failures"), and the one main() sets when the command line names none.
constexpr const char* kFailuresOnlyReporter = "failures";

// A run's default reporter. A passing test case prints nothing. A failing one
// prints what doctest's console reporter prints for it: its notes (MESSAGE),
// its failed checks with their logged context, and an exception or crash, in
// the order they happened. The run ends with one line naming each failed test
// case, then the console reporter's totals, so the last lines of a run name
// every failure.
//
// The text is the console reporter's own. Each test case's output goes to a
// console reporter that writes into a buffer, and the buffer is printed when
// the test case failed. --duration asks for every test case's time, which the
// mutation tool reads (tools/mutate/map.cpp, parse_durations), so with it every
// test case's buffer is printed. --success asks for passing checks to be
// printed, so it prints every buffer too. The console reporter can be used here
// because this file defines DOCTEST_CONFIG_IMPLEMENT, which compiles doctest's
// implementation, reporters included, into it.
struct FailuresOnlyReporter : doctest::IReporter {
    explicit FailuresOnlyReporter(const doctest::ContextOptions& co) : opt_(co), out_(co), held_(co, held_text_) {}

    void report_query(const doctest::QueryData& in) override { out_.report_query(in); }

    void test_run_start() override {}

    void test_run_end(const doctest::TestRunStats& stats) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        if (!failed_.empty()) {
            out_.separator_to_stream();
            out_.s << doctest::Color::Cyan << "[doctest] " << doctest::Color::None
                   << "failed test cases: " << failed_.size() << "\n";
            for (const FailedCase& f : failed_) {
                out_.file_line_to_stream(f.file.c_str(), f.line, " ");
                out_.s << doctest::Color::None << f.name << "\n";
            }
        }
        out_.test_run_end(stats);
    }

    void test_case_start(const doctest::TestCaseData& in) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_text_.str(std::string());
        held_text_.clear();
        current_ = &in;
        held_.test_case_start(in);
    }

    void test_case_reenter(const doctest::TestCaseData& in) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.test_case_reenter(in);
    }

    void test_case_end(const doctest::CurrentTestCaseStats& st) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.test_case_end(st);
        // testCaseSuccess is doctest's own verdict, the one its "failed" total
        // counts, so the list and the totals always agree.
        if (!st.testCaseSuccess && current_ != nullptr)
            failed_.push_back({current_->m_file.c_str(), static_cast<int>(current_->m_line), current_->m_name});
        if (!st.testCaseSuccess || opt_.duration || opt_.success) out_.s << held_text_.str() << std::flush;
        held_text_.str(std::string());
        held_text_.clear();
    }

    void test_case_exception(const doctest::TestCaseException& e) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.test_case_exception(e);
    }

    void subcase_start(const doctest::SubcaseSignature& subc) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.subcase_start(subc);
    }

    void subcase_end() override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.subcase_end();
    }

    void log_assert(const doctest::AssertData& rb) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.log_assert(rb);
    }

    void log_message(const doctest::MessageData& mb) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.log_message(mb);
    }

    void test_case_skipped(const doctest::TestCaseData& in) override {
        DOCTEST_LOCK_MUTEX(mutex_)
        held_.test_case_skipped(in);
    }

private:
    // A failed test case as the end-of-run list names it.
    struct FailedCase {
        std::string file;
        int line;
        std::string name;
    };

    const doctest::ContextOptions& opt_;
    // Writes to the run's own stream: queries, the failure list and totals.
    doctest::ConsoleReporter out_;
    // The current test case's output, printed only if it fails. Declared
    // before held_, which keeps a reference to it.
    std::ostringstream held_text_;
    doctest::ConsoleReporter held_;
    const doctest::TestCaseData* current_ = nullptr;
    std::vector<FailedCase> failed_;
    // Asserts and messages can come from a test's own threads, as for the
    // console reporter, which takes a mutex the same way.
    DOCTEST_DECLARE_MUTEX(mutex_)
};

REGISTER_REPORTER(kFailuresOnlyReporter, 0, FailuresOnlyReporter);

}  // namespace

#ifdef HYDRA_MUTATION
// The mutation build's listener; see the file for what it writes.
#include "../tools/mutate/listener.cpp"
#endif

int main(int argc, char** argv) {
    const std::vector<std::string> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    if (const std::optional<std::string> why = run_guard::refuse_arguments(args)) {
        std::cerr << *why << "\n";
        return run_guard::kRefusedExit;
    }

    doctest::Context context;
    context.applyCommandLine(argc, argv);
    // doctest adds a command line's reporters to any set before it
    // (Context::parseArgs), so the default goes in after, and only when the
    // command line names no reporter; "-r=console" then runs the console
    // reporter alone.
    const bool reporter_named = std::any_of(args.begin(), args.end(), [](const std::string& a) {
        const std::optional<run_guard::FilterSpelling> f = run_guard::filter_of(a);
        return f && f->kind == run_guard::FilterKind::Reporters;
    });
    if (!reporter_named) context.setOption("reporters", kFailuresOnlyReporter);
    const int code = context.run();
    if (code != 0 || !g_passing_filters) return code;

    if (const std::optional<std::string> why = run_guard::refuse_zero_match(args, *g_passing_filters)) {
        std::cerr << *why << "\n";
        return run_guard::kRefusedExit;
    }
    return code;
}
