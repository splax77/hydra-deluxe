// Tests of the note trace's core (trace_tools.h). The notes are the kept
// Window Map probe song's manifest and the calls are the kept args-mode trace
// of live step L3, both under testdata/ch_runs/2026-10-28-l3. TraceRun runs
// through the real frida-core on the child copy of this test exe that
// test_session.cpp's child case starts, with an agent that replays those kept
// messages.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ch_test_child.h"
#include "trace_tools.h"

using namespace ch_host;
using namespace ch_host::trace;
using namespace ch_test;

namespace {

const char* const kRun = "2026-10-28-l3";

std::vector<json> kept_calls() { return with_key(payloads_of(recorded(kRun, "trace-wm-args.jsonl")), "call"); }

std::vector<Note> kept_notes() { return manifest_notes(kept_file(kRun, "Window Map")); }

}  // namespace

TEST_CASE("manifest_notes reads every note of the kept manifest in order") {
    const json manifest = json::parse(hydra::read_file_text(join_folder(kept_file(kRun, "Window Map"), "manifest.json")));
    const std::vector<Note> notes = kept_notes();
    REQUIRE(notes.size() == manifest["notes"].size());
    for (std::size_t i = 0; i != notes.size(); ++i) {
        CHECK(notes[i].index == manifest["notes"][i]["index"].get<long long>());
        CHECK(notes[i].time_ms == manifest["notes"][i]["time_ms"].get<double>());
    }
}

TEST_CASE("manifest_notes names the path when the folder has no manifest") {
    const std::string dir = case_folder("no_manifest");
    try {
        manifest_notes(dir);
        FAIL("a folder with no manifest.json was read");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("manifest.json") != std::string::npos);
    }
}

TEST_CASE("line_up pairs each kept call with a note no other note is nearer to") {
    const std::vector<json> calls = kept_calls();
    const std::vector<Note> notes = kept_notes();
    REQUIRE_FALSE(calls.empty());
    const std::vector<LinedUp> lined = line_up(calls, notes);
    REQUIRE(lined.size() == calls.size());
    for (std::size_t i = 0; i != lined.size(); ++i) {
        const LinedUp& x = lined[i];
        CHECK(x.call == calls[i]);
        CHECK(x.diff_ms == x.call_ms - x.note_ms);
        bool seen_chosen = false;
        for (const Note& n : notes) {
            const double d = std::fabs(x.call_ms - n.time_ms);
            // No note is nearer, and an equally near note is never earlier.
            CHECK(d >= std::fabs(x.diff_ms));
            if (!seen_chosen && n.index != x.note_index) CHECK(d > std::fabs(x.diff_ms));
            if (n.index == x.note_index) {
                seen_chosen = true;
                CHECK(n.time_ms == x.note_ms);
            }
        }
        CHECK(seen_chosen);
    }
    CHECK(line_up(calls, {}).empty());
}

TEST_CASE("count_within counts the limit itself and nothing beyond it") {
    const std::vector<LinedUp> lined = line_up(kept_calls(), kept_notes());
    REQUIRE_FALSE(lined.empty());
    double widest = 0;
    for (const LinedUp& x : lined) widest = std::max(widest, std::fabs(x.diff_ms));
    CHECK(count_within(lined, widest) == static_cast<int>(lined.size()));
    CHECK(count_within(lined, -1) == 0);
    // A call exactly at the limit is counted.
    CHECK(count_within(lined, std::fabs(lined.front().diff_ms)) >= 1);
}

TEST_CASE("notes_without_call counts notes, not calls") {
    const std::vector<json> calls = kept_calls();
    const std::vector<Note> notes = kept_notes();
    const std::vector<LinedUp> lined = line_up(calls, notes);
    double widest = 0;
    for (const LinedUp& x : lined) widest = std::max(widest, std::fabs(x.diff_ms));
    // At a limit below zero no note has a call; with no calls, none does.
    CHECK(notes_without_call(calls, notes, -1) == static_cast<int>(notes.size()));
    CHECK(notes_without_call({}, notes, widest) == static_cast<int>(notes.size()));
    // Each note some call was paired with at `widest` has a call within it.
    int paired = 0;
    for (const Note& n : notes) {
        for (const LinedUp& x : lined) {
            if (x.note_index == n.index) {
                ++paired;
                break;
            }
        }
    }
    CHECK(notes_without_call(calls, notes, widest) <= static_cast<int>(notes.size()) - paired);
}

TEST_CASE("TraceRun runs the kept trace to the agent's end") {
    const std::vector<json> msgs = recorded(kRun, "trace-wm-args.jsonl");
    REQUIRE(ends_run(msgs.back()["payload"]) == EndReason::done);
    Child child;
    const std::string dir = case_folder("trace_run_end");
    TraceRun run(TraceRun::Options{built_agent(dir, "trace", replay_module(msgs)), AttachTarget{"", child.pid()},
                                   kRunCap, join_folder(dir, "trace.jsonl"), json::object()});
    run.start();
    const WaitResult waited = wait_capped(kRunCap, [&run] { return run.ended(); }, nullptr, &kShortCap);
    REQUIRE_FALSE(waited.capped());
    REQUIRE(run.result().has_value());
    CHECK(run.result()->reason == EndReason::done);
    CHECK_FALSE(run.failure().has_value());
    CHECK(run.payloads() == payloads_of(msgs));
    CHECK(run.calls() == with_key(payloads_of(msgs), "call"));
    CHECK(run.ended_text() ==
          "ended: done (agent: " + msgs.back()["payload"]["done"].get<std::string>() + ")");
    CHECK(run.lines().empty());
}

TEST_CASE("TraceRun's stop ends a trace before its cap") {
    // The kept trace's first message only: no end comes, so only the stop
    // ends the run before kRunCap.
    const std::vector<json> first = {recorded(kRun, "trace-wm-args.jsonl").at(0)};
    REQUIRE_FALSE(ends_run(first[0]["payload"]).has_value());
    Child child;
    const std::string dir = case_folder("trace_run_stop");
    TraceRun run(TraceRun::Options{built_agent(dir, "trace", replay_module(first)), AttachTarget{"", child.pid()},
                                   kRunCap, join_folder(dir, "trace.jsonl"), json::object()});
    CHECK(run.ended_text() == "ended: not yet; the trace is still running");
    run.start();
    REQUIRE(run.stop(kRunCap));
    REQUIRE(run.result().has_value());
    CHECK(run.result()->reason == EndReason::stopped);
    CHECK(run.ended_text() == "ended: stopped");
    // A stop is not the cap, so the runner said nothing.
    CHECK(run.lines().empty());
    CHECK(WaitForSingleObject(child.process(), 0) == WAIT_TIMEOUT);
}
