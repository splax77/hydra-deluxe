// Unit tests for font_for (ui/text_role.h), the one rule for which font and
// size each kind of text draws in. The table below pins every role's font and
// size as literals; it never asks font_for to work out what it expects.

#include "doctest.h"

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <iterator>

#include "imgui.h"

#include "headless_imgui_fixture.h"
#include "ui/fonts.h"
#include "ui/text_role.h"

using hydra::ui::FontPick;
using hydra::ui::TextRole;
using hydra::ui::font_for;

namespace {

using hydra::test::HeadlessImGui;

enum class Face { Mono, Default, Countdown };

struct RoleRow {
    TextRole role;
    Face face;
    float size;  // 0 keeps the current size
};

// One row per role: the font it draws in and the size it pushes.
const RoleRow kRoleRows[] = {
    {TextRole::Notation, Face::Mono, 0.0f},
    {TextRole::Figure, Face::Mono, 0.0f},
    {TextRole::Label, Face::Default, 0.0f},
    {TextRole::Prose, Face::Default, 0.0f},
    {TextRole::Title, Face::Default, 0.0f},
    {TextRole::Control, Face::Default, 0.0f},
    {TextRole::Overlay, Face::Mono, 0.0f},
    {TextRole::Countdown, Face::Countdown, 0.0f},
    {TextRole::SongTitle, Face::Default, 26.0f},
    {TextRole::HeadlineScore, Face::Default, 40.0f},
    {TextRole::HeadlinePath, Face::Mono, 24.0f},
    {TextRole::AppVersion, Face::Default, 20.0f},
    {TextRole::DialogQuestion, Face::Default, 20.0f},
    {TextRole::TimelineCost, Face::Mono, 0.0f},
    {TextRole::TimelineSection, Face::Default, 0.0f},
    {TextRole::TimelineAxis, Face::Mono, 0.0f},
};

// The font a row's face names, with `mono` the one a mono role should draw in
// and `countdown` the break countdown's.
ImFont* face_font(Face face, ImFont* mono, ImFont* countdown) {
    switch (face) {
        case Face::Mono: return mono;
        case Face::Countdown: return countdown;
        case Face::Default: break;
    }
    return ImGui::GetIO().FontDefault;
}

}  // namespace

TEST_CASE("text_role: every role draws in its font at its size") {
    CHECK(hydra::ui::kTextRoleCount == 16);
    REQUIRE(std::size(kRoleRows) == hydra::ui::kTextRoleCount);
    for (std::size_t i = 0; i < std::size(kRoleRows); ++i) {
        CHECK(static_cast<std::size_t>(kRoleRows[i].role) == i);  // one row per role, in order
    }

    HeadlessImGui imgui;
    ImFont* const mono = hydra::ui::g_mono_font;
    ImFont* const deflt = ImGui::GetIO().FontDefault;
    REQUIRE(mono != nullptr);
    REQUIRE(deflt != nullptr);
    REQUIRE(mono != deflt);  // else the table could not tell the faces apart
    ImFont* const countdown = hydra::ui::g_countdown_font;
    REQUIRE(countdown != nullptr);
    REQUIRE(countdown != deflt);
    REQUIRE(countdown != mono);

    ImGui::NewFrame();
    // Inside a mono scope, so a default-font role must switch back.
    ImGui::PushFont(mono, 0.0f);
    for (const RoleRow& row : kRoleRows) {
        CAPTURE(static_cast<int>(row.role));
        ImFont* const want = face_font(row.face, mono, countdown);
        const FontPick pick = font_for(row.role);
        CHECK(pick.font == want);
        CHECK(pick.size == row.size);
        {
            hydra::ui::ScopedFont scope(row.role);
            CHECK(ImGui::GetFont() == want);
        }
        CHECK(ImGui::GetFont() == mono);  // the scope popped its font
    }
    ImGui::PopFont();
    ImGui::EndFrame();
}

TEST_CASE("text_role: text_size and measure_in_role measure in the role's font at its size") {
    HeadlessImGui imgui;
    ImFont* const mono = hydra::ui::g_mono_font;
    ImFont* const deflt = ImGui::GetIO().FontDefault;
    ImGui::NewFrame();
    ImGui::PushFont(deflt, 18.0f);

    // HeadlinePath is mono at 24 px; CalcTextSizeA on that font and size is the
    // independent measure.
    const char* const text = "3- 1 2 E3+";
    const float want = mono->CalcTextSizeA(24.0f, FLT_MAX, 0.0f, text).x;
    CHECK(hydra::ui::measure_in_role(TextRole::HeadlinePath)(text) == doctest::Approx(want));
    // ImGui::CalcTextSize rounds the width up to a whole pixel.
    CHECK(hydra::ui::text_size(TextRole::HeadlinePath, text).x == std::ceil(want));
    CHECK(hydra::ui::text_size(TextRole::HeadlinePath, text).y > 0.0f);
    CHECK(ImGui::GetFont() == deflt);  // both popped their scope
    CHECK(ImGui::GetFontSize() == 18.0f);

    // A size-0 role measures at the size in force.
    const float want_notation = mono->CalcTextSizeA(18.0f, FLT_MAX, 0.0f, text).x;
    CHECK(hydra::ui::measure_in_role(TextRole::Notation)(text) == doctest::Approx(want_notation));

    ImGui::PopFont();
    ImGui::EndFrame();
}

TEST_CASE("text_role: measure_in_role with a size measures in the role's font at that size") {
    HeadlessImGui imgui;
    ImFont* const mono = hydra::ui::g_mono_font;
    ImFont* const deflt = ImGui::GetIO().FontDefault;
    ImGui::NewFrame();
    ImGui::PushFont(deflt, 18.0f);

    // Figure is mono; 9 px is neither the size in force nor the role's own.
    const char* const text = "12 Wiii";
    const float want = mono->CalcTextSizeA(9.0f, FLT_MAX, 0.0f, text).x;
    CHECK(hydra::ui::measure_in_role(TextRole::Figure, 9.0f)(text) == doctest::Approx(want));
    CHECK(want != doctest::Approx(deflt->CalcTextSizeA(9.0f, FLT_MAX, 0.0f, text).x));
    CHECK(ImGui::GetFont() == deflt);
    CHECK(ImGui::GetFontSize() == 18.0f);

    ImGui::PopFont();
    ImGui::EndFrame();
}

TEST_CASE("text_role: baseline_shift sits a role's baseline on the default font's") {
    HeadlessImGui imgui;
    ImFont* const mono = hydra::ui::g_mono_font;
    ImFont* const deflt = ImGui::GetIO().FontDefault;
    ImGui::NewFrame();
    ImGui::PushFont(deflt, 18.0f);

    // The baked fonts' own ascents are the independent measure: a line's
    // baseline is its top plus the ascent of the font drawn on it.
    const float mono_ascent = mono->GetFontBaked(18.0f)->Ascent;
    const float deflt_ascent = deflt->GetFontBaked(18.0f)->Ascent;
    MESSAGE("ascent at 18 px: default " << deflt_ascent << ", mono " << mono_ascent);
    const float shift = hydra::ui::baseline_shift(TextRole::Figure);
    MESSAGE("Figure's shift at 18 px: " << shift);
    // The two baselines must match exactly, with no tolerance. When neither
    // ascent is more than twice the other, the float difference of the two is
    // exact, so a correct shift added back to the mono ascent gives the
    // default ascent to the last bit. The two REQUIREs hold that premise.
    REQUIRE(mono_ascent <= 2.0f * deflt_ascent);
    REQUIRE(deflt_ascent <= 2.0f * mono_ascent);
    CHECK(mono_ascent + shift == deflt_ascent);

    // A default-font role is the line's anchor and stays put.
    CHECK(hydra::ui::baseline_shift(TextRole::Label) == 0.0f);
    CHECK(hydra::ui::baseline_shift(TextRole::Title) == 0.0f);
    CHECK(ImGui::GetFont() == deflt);  // measuring popped its scopes
    CHECK(ImGui::GetFontSize() == 18.0f);

    ImGui::PopFont();
    ImGui::EndFrame();
}

namespace {

// The height of a 2-column table's first row, a Label cell beside a Figure
// cell drawn under ScopedBaselineFont or plain ScopedFont.
float first_row_height(const char* id, bool on_baseline) {
    if (!ImGui::BeginTable(id, 2)) return -1.0f;
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    const float top = ImGui::GetCursorScreenPos().y;
    ImGui::TextUnformatted("Kick");
    ImGui::TableNextColumn();
    if (on_baseline) {
        hydra::ui::ScopedBaselineFont font(TextRole::Figure);
        ImGui::TextUnformatted("1,234");
    } else {
        hydra::ui::ScopedFont font(TextRole::Figure);
        ImGui::TextUnformatted("1,234");
    }
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    const float height = ImGui::GetCursorScreenPos().y - top;
    ImGui::EndTable();
    return height;
}

}  // namespace

TEST_CASE("text_role: ScopedBaselineFont moves the text, not the row") {
    HeadlessImGui imgui;
    ImGui::NewFrame();
    ImGui::Begin("baseline");
    ImGui::PushFont(ImGui::GetIO().FontDefault, 18.0f);

    const float shift = hydra::ui::baseline_shift(TextRole::Figure);
    REQUIRE(shift != 0.0f);  // else this test proves nothing
    const float y0 = ImGui::GetCursorPosY();
    {
        hydra::ui::ScopedBaselineFont font(TextRole::Figure);
        CHECK(font.shift() == shift);
        CHECK(ImGui::GetCursorPosY() == y0 + shift);
        ImGui::TextUnformatted("1,234");
        CHECK(ImGui::GetItemRectMin().y == ImGui::GetWindowPos().y + y0 + shift);
    }
    // The next line starts where an unshifted line would have sent it.
    const float y1 = ImGui::GetCursorPosY();
    {
        hydra::ui::ScopedFont font(TextRole::Figure);
        ImGui::TextUnformatted("1,234");
    }
    CHECK(y1 - y0 == ImGui::GetCursorPosY() - y1);

    // A table row keeps its height.
    CHECK(first_row_height("##shifted", true) == first_row_height("##plain", false));
    ImGui::PopFont();
    ImGui::End();
    ImGui::EndFrame();
}

TEST_CASE("text_role: with no mono font, mono roles take the current font") {
    HeadlessImGui imgui;
    ImFont* const loaded_mono = hydra::ui::g_mono_font;
    ImFont* const deflt = ImGui::GetIO().FontDefault;
    REQUIRE(loaded_mono != nullptr);
    REQUIRE(loaded_mono != deflt);
    hydra::ui::g_mono_font = nullptr;

    ImGui::NewFrame();
    // The current font is one the default-font roles never pick, so a mono
    // role that returned the default font would fail here.
    ImGui::PushFont(loaded_mono, 0.0f);
    ImFont* const current = ImGui::GetFont();
    for (const RoleRow& row : kRoleRows) {
        CAPTURE(static_cast<int>(row.role));
        const FontPick pick = font_for(row.role);
        CHECK(pick.font != nullptr);
        CHECK(pick.font == face_font(row.face, current, hydra::ui::g_countdown_font));
    }
    // With no countdown font its number takes the default font.
    hydra::ui::g_countdown_font = nullptr;
    CHECK(font_for(TextRole::Countdown).font == deflt);
    ImGui::PopFont();
    ImGui::EndFrame();
}
