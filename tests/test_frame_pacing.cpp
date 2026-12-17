// The draw-or-wait decision (ui/frame_pacing.h), over real ImGui frames with
// no window. The GUI tests of it are in tests/ui/uitest_pacing.cpp.

#include "doctest.h"

#include "imgui.h"
#include "ui/frame_pacing.h"

#include "headless_imgui_fixture.h"

using namespace hydra::ui;

namespace {

// One frame with two windows, the second one's bar filled to `fill`.
void draw_two_windows(FramePacer& pacer, float fill = 0.5f) {
    ImGui::NewFrame();
    ImGui::SetNextWindowSize(ImVec2(200.0f, 100.0f));
    ImGui::Begin("first", nullptr, ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted("still");
    ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(300.0f, 300.0f));
    ImGui::SetNextWindowSize(ImVec2(200.0f, 100.0f));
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
