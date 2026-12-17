// The draw-or-wait decision (ui/frame_pacing.h), over real ImGui frames with
// no window. The GUI tests of it are in tests/ui/uitest_pacing.cpp.

#include "doctest.h"

#include "imgui.h"
#include "ui/frame_pacing.h"

#include "headless_imgui_fixture.h"

#include <vector>

using namespace hydra::ui;

namespace {

// One frame with two windows, the second one's bar filled to `fill`.
void draw_two_windows(FramePacer& pacer, float fill = 0.5f) {
    ImGui::NewFrame();
    ImGui::SetNextWindowSize(ImVec2(240.0f, 90.0f));
    ImGui::Begin("first", nullptr, ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted("still");
    ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(300.0f, 300.0f));
    ImGui::SetNextWindowSize(ImVec2(240.0f, 90.0f));
    ImGui::Begin("second", nullptr, ImGuiWindowFlags_NoSavedSettings);
    ImGui::ProgressBar(fill, ImVec2(-1.0f, 0.0f), "");
    ImGui::End();
    ImGui::Render();
    pacer.frame_drawn();
}

// Draws the same picture until the pacer waits. False when it never does.
bool settle(FramePacer& pacer, const FrameSignals& signals = {}) {
    for (int frame = 0; frame < 10; ++frame) {
        draw_two_windows(pacer);
        if (!pacer.decide(signals, ImGui::GetTime()).draw) return true;
    }
    return false;
}

// Made-up times for the memory hand-back: when the last thing happened, and
// the quiet seconds asked for.
constexpr double kStart = 100.0;
constexpr double kDelay = 5.0;

// Draws the same picture at `at` until the pacer waits, and returns the
// decision to wait. No decision to draw may hand memory back.
FrameDecision draw_until_wait(FramePacer& pacer, const FrameSignals& s, double at) {
    FrameDecision d;
    for (int frame = 0; frame < 10 && d.draw; ++frame) {
        draw_two_windows(pacer);
        d = pacer.decide(s, at);
        CHECK_FALSE((d.draw && d.return_memory));
    }
    REQUIRE_FALSE(d.draw);
    return d;
}

// A message comes at `at`, and the loop draws for it until it waits again.
FrameDecision message_then_wait(FramePacer& pacer, FrameSignals s, double at) {
    s.message = true;
    const FrameDecision d = pacer.decide(s, at);
    CHECK(d.draw);
    CHECK_FALSE(d.return_memory);
    s.message = false;
    return draw_until_wait(pacer, s, at);
}

}  // namespace

TEST_CASE("frame pacing: a still picture waits for a message alone") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    CHECK(pacer.decide({}, 0.0).draw);  // nothing drawn yet
    REQUIRE(settle(pacer));
    const FrameDecision d = pacer.decide({}, ImGui::GetTime());
    CHECK_FALSE(d.draw);
    CHECK_FALSE(d.deadline.has_value());
    CHECK_FALSE(d.wait_ms.has_value());
}

TEST_CASE("frame pacing: the wait is the time left to the nearest deadline") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    const double now = 100.0;

    FrameDeadlines list;
    list.add(now + 2.0);
    FrameSignals s;
    s.deadline = list.nearest();
    FrameDecision d = pacer.decide(s, now);
    CHECK_FALSE(d.draw);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 2000);

    // A nearer one, then a farther one: the nearer holds.
    list.add(now + 0.25);
    list.add(now + 5.0);
    s.deadline = list.nearest();
    d = pacer.decide(s, now);
    CHECK_FALSE(d.draw);
    CHECK(d.deadline == now + 0.25);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 250);

    // Never short of the deadline: the wait rounds up.
    s.deadline = now + 0.0004;
    d = pacer.decide(s, now);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 1);

    s.deadline = now;
    CHECK(pacer.decide(s, now).draw);  // passed
}

TEST_CASE("frame pacing: a message draws, and one more frame follows it") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    FrameSignals s;
    s.message = true;
    s.deadline = 1000.0;
    const FrameDecision d = pacer.decide(s, 0.0);
    CHECK(d.draw);
    CHECK_FALSE(d.wait_ms.has_value());
    s.message = false;
    draw_two_windows(pacer);
    CHECK(pacer.decide(s, 0.0).draw);
    draw_two_windows(pacer);
    CHECK_FALSE(pacer.decide(s, 0.0).draw);
}

TEST_CASE("frame pacing: each thing the program reports keeps the frames coming") {
    hydra::test::HeadlessImGui imgui;
    for (bool FrameSignals::* const signal :
         {&FrameSignals::working, &FrameSignals::playing, &FrameSignals::switching,
          &FrameSignals::installing}) {
        FramePacer pacer;
        REQUIRE(settle(pacer));
        FrameSignals s;
        s.*signal = true;
        for (int frame = 0; frame < 5; ++frame) {
            CHECK(pacer.decide(s, 0.0).draw);
            draw_two_windows(pacer);
        }
        // The frame after it ends is drawn too: that one collects a job.
        CHECK(pacer.decide({}, 0.0).draw);
        CHECK(settle(pacer));
    }
}

TEST_CASE("frame pacing: a job that came and went between two decisions draws") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    FrameSignals s;
    s.jobs_started = 4;
    REQUIRE(settle(pacer, s));
    CHECK_FALSE(pacer.decide(s, 0.0).draw);
    s.jobs_started = 5;
    CHECK(pacer.decide(s, 0.0).draw);
}

TEST_CASE("frame pacing: a window seen again after it was hidden draws") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    pacer.frame_skipped_hidden();
    CHECK(pacer.decide({}, 0.0).draw);

    // Hidden while a report window shows, the loop still asks; the frame it
    // is uncovered on is drawn.
    FrameSignals hidden;
    hidden.main_hidden = true;
    REQUIRE(settle(pacer, hidden));
    CHECK_FALSE(pacer.decide(hidden, 0.0).draw);
    CHECK(pacer.decide({}, 0.0).draw);
}

TEST_CASE("frame pacing: a change in any window's picture draws") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    for (const float fill : {0.6f, 0.7f, 0.8f}) {
        draw_two_windows(pacer, fill);
        CHECK(pacer.decide({}, 0.0).draw);
    }
    draw_two_windows(pacer, 0.8f);
    CHECK_FALSE(pacer.decide({}, 0.0).draw);
}

TEST_CASE("frame pacing: a mouse button held still draws") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    ImGui::GetIO().AddMouseButtonEvent(0, true);
    for (int frame = 0; frame < 5; ++frame) {
        draw_two_windows(pacer);
        CHECK(pacer.decide({}, 0.0).draw);
    }
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    CHECK(settle(pacer));
}

TEST_CASE("frame pacing: a quiet loop hands memory back once, then waits for a message alone") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    FrameSignals s;
    s.return_memory_after = kDelay;
    FrameDecision d = message_then_wait(pacer, s, kStart);
    CHECK_FALSE(d.return_memory);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 5000);
    CHECK_FALSE(d.deadline.has_value());  // nothing on screen changes then

    d = pacer.decide(s, kStart + kDelay);
    CHECK(d.return_memory);
    CHECK_FALSE(d.draw);
    CHECK_FALSE(d.wait_ms.has_value());

    d = pacer.decide(s, kStart + 10.0 * kDelay);
    CHECK_FALSE(d.return_memory);
    CHECK_FALSE(d.draw);
    CHECK_FALSE(d.wait_ms.has_value());
}

// The song's file check with a song open: a deadline more often than the
// delay, each one drawn. Fails if a timed wake starts the count again. A delay
// that ends on a deadline is tried too, because that decision draws.
TEST_CASE("frame pacing: timed wakes do not put the memory hand-back off") {
    hydra::test::HeadlessImGui imgui;
    constexpr double every = 2.0;
    for (const double delay : {2.0 * every, 2.5 * every}) {
        CAPTURE(delay);
        FramePacer pacer;
        REQUIRE(settle(pacer));
        FrameSignals s;
        s.return_memory_after = delay;
        s.deadline = kStart + every;
        double at = kStart;
        FrameDecision d = message_then_wait(pacer, s, at);
        CHECK_FALSE(d.return_memory);

        int deadlines_drawn = 0;
        std::vector<double> returned_at;
        while (deadlines_drawn < 6) {
            // No message comes, so each wait runs its full length.
            REQUIRE(d.wait_ms.has_value());
            REQUIRE(*d.wait_ms > 0);
            at += *d.wait_ms / 1000.0;
            const bool due = at >= *s.deadline;
            d = pacer.decide(s, at);
            CHECK(d.draw == due);  // the hand-back's own wake draws nothing
            if (d.draw) {
                CHECK_FALSE(d.return_memory);
                ++deadlines_drawn;
                s.deadline = at + every;
                d = draw_until_wait(pacer, s, at);
            }
            if (d.return_memory) returned_at.push_back(at);
        }
        REQUIRE(returned_at.size() == 1);
        CHECK(returned_at[0] == kStart + delay);
    }
}

TEST_CASE("frame pacing: a message starts the memory hand-back's count again") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    FrameSignals s;
    s.return_memory_after = kDelay;
    message_then_wait(pacer, s, kStart);

    // Before the delay is up.
    const double second = kStart + 3.0;
    FrameDecision d = message_then_wait(pacer, s, second);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 5000);
    d = pacer.decide(s, kStart + kDelay);
    CHECK_FALSE(d.return_memory);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 3000);
    CHECK(pacer.decide(s, second + kDelay).return_memory);

    // After a hand-back: one more, and only one.
    const double third = kStart + 60.0;
    d = message_then_wait(pacer, s, third);
    CHECK_FALSE(d.return_memory);
    CHECK(pacer.decide(s, third + kDelay).return_memory);
    CHECK_FALSE(pacer.decide(s, third + 2.0 * kDelay).return_memory);
}

TEST_CASE("frame pacing: no memory is handed back while anything runs") {
    hydra::test::HeadlessImGui imgui;
    for (bool FrameSignals::* const signal :
         {&FrameSignals::working, &FrameSignals::playing, &FrameSignals::switching,
          &FrameSignals::installing}) {
        FramePacer pacer;
        REQUIRE(settle(pacer));
        FrameSignals s;
        s.return_memory_after = kDelay;
        message_then_wait(pacer, s, kStart);
        s.*signal = true;
        double at = kStart;
        for (int frame = 0; frame < 10; ++frame) {
            at += kDelay;
            const FrameDecision d = pacer.decide(s, at);
            CHECK(d.draw);
            CHECK_FALSE(d.return_memory);
            draw_two_windows(pacer);
        }
        // The count starts where it ended.
        s.*signal = false;
        at += kDelay;
        FrameDecision d = draw_until_wait(pacer, s, at);
        CHECK_FALSE(d.return_memory);
        REQUIRE(d.wait_ms.has_value());
        CHECK(*d.wait_ms == 5000);
        CHECK(pacer.decide(s, at + kDelay).return_memory);
    }
}

TEST_CASE("frame pacing: with no delay given, no memory is handed back") {
    hydra::test::HeadlessImGui imgui;
    FramePacer pacer;
    REQUIRE(settle(pacer));
    FrameSignals s;
    FrameDecision d = message_then_wait(pacer, s, kStart);
    CHECK_FALSE(d.return_memory);
    CHECK_FALSE(d.wait_ms.has_value());

    const double later = kStart + 3600.0;
    d = pacer.decide(s, later);
    CHECK_FALSE(d.draw);
    CHECK_FALSE(d.return_memory);
    CHECK_FALSE(d.wait_ms.has_value());

    s.deadline = later + 60.0;
    d = pacer.decide(s, later);
    CHECK_FALSE(d.return_memory);
    REQUIRE(d.wait_ms.has_value());
    CHECK(*d.wait_ms == 60000);
}
