// The Paths tab: the path list on the left, the chosen path's activations on
// the right, the multiplier squeeze and score breakdown folds, Copy path and
// the backend-row limit. Every string comes from app::PathsTabCache
// (app/path_view.h); this file only lays it out. What is unfolded lives in
// PathsTabCache::ui(), on AppState, never in a static here.
//
// Text is drawn with ImGui's Text calls, not the draw list, so hydra_uitest's
// visible_text sees it. Rows are a full-width Selectable with the text laid
// over it; only decoration (arrows, circles, the timeline) uses the draw list.
// The one exception is a text in more than one ink (draw_runs), which ImGui's
// Text calls cannot draw; it tells the text log each piece itself.
//
// The answers named below are the user's, in
// docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md (removed; git show d6666440:docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md).

#include "ui/details_parts.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>  // std::in_place
#include <vector>

#include "app/config.h"  // Settings::clamp, the Backend limit's range
#include "app/display_format.h"  // kFactSeparator
#include "app/path_view.h"
#include "core/model.h"
#include "imgui.h"
#include "imgui_internal.h"  // RenderArrow
#include "ui/activation_row_layout.h"
#include "ui/app_state.h"
#include "ui/badge_pill.h"
#include "ui/column_widths.h"
#include "ui/details_view.h"
#include "ui/fonts.h"  // px()
#include "ui/label_layout.h"
#include "ui/text_role.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace hydra::ui::detail {

namespace {

ImVec4 text_color() { return ImGui::GetStyleColorVec4(ImGuiCol_Text); }
ImVec4 dim_color() { return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled); }

// The colour of a timing mark: the warning colour when its timing is
// difficult, the dim grey otherwise. A path button's timing, an activation's
// badge and its outline on the timeline use it.
ImVec4 warn_or_dim(bool warn) { return warn ? kWarningColor : dim_color(); }

// The one place an ink the view named (app::Ink) becomes a colour.
ImVec4 ink_color(app::Ink ink) {
    switch (ink) {
        case app::Ink::Warning: return kWarningColor;
        case app::Ink::Effective: return dim_color();
        case app::Ink::Plain: break;
    }
    return text_color();
}

// The runs with each two neighbours of one ink joined, so a text the switch
// leaves in one colour is one text on screen and in the text log.
std::vector<app::InkRun> merged_runs(const std::vector<app::InkRun>& runs) {
    std::vector<app::InkRun> out;
    for (const app::InkRun& r : runs) {
        if (!out.empty() && out.back().ink == r.ink)
            out.back().text += r.text;
        else
            out.push_back(r);
    }
    return out;
}

// The text `runs` draw, all of them in order.
std::string joined_text(const std::vector<app::InkRun>& runs) {
    std::string out;
    for (const app::InkRun& r : runs) out += r.text;
    return out;
}

// Draws `runs` as one text in `role`'s font, wrapped at the line's right
// edge, each piece in its ink's colour (ink_color). A text in one ink is
// ImGui's own wrapped
// TextUnformatted. A text in several inks breaks its lines exactly where
// that call would break the joined text, because it asks the same ImGui
// functions TextEx and ImFont::RenderText use: the item is placed, sized and
// added as TextEx does it, each line ends where ImFontCalcWordWrapPositionEx
// says, the next starts where ImTextCalcWordWrapNextLineStart says, and each
// piece starts at the unrounded width of the line before it, so every glyph
// lands where the one-colour call would put it. Each run is then told to the
// text log whole, in order, at the place its first piece was drawn, so the
// GUI tests read the pieces in order with only an item gap between them.
void draw_runs(const std::vector<app::InkRun>& in, TextRole role) {
    ScopedFont scoped(role);
    const std::vector<app::InkRun> runs = merged_runs(in);
    if (runs.size() <= 1) {
        const app::InkRun one = runs.empty() ? app::InkRun{} : runs.front();
        ImGui::PushStyleColor(ImGuiCol_Text, ink_color(one.ink));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(one.text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        return;
    }
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const std::string text = joined_text(runs);
    std::vector<size_t> ends;  // where each run ends in `text`
    ends.reserve(runs.size());
    for (size_t r = 0, at = 0; r < runs.size(); ++r) ends.push_back(at += runs[r].text.size());
    const char* const begin = text.c_str();
    const char* const end = begin + text.size();

    // As TextEx places, measures and adds a text wrapped at PushTextWrapPos(0).
    const ImVec2 pos(window->DC.CursorPos.x,
                     window->DC.CursorPos.y + window->DC.CurrLineTextBaseOffset);
    const float wrap_w = ImGui::CalcWrapWidthForPos(window->DC.CursorPos, 0.0f);
    const ImVec2 size = ImGui::CalcTextSize(begin, end, false, wrap_w);
    ImGui::ItemSize(size, 0.0f);
    if (!ImGui::ItemAdd(ImRect(pos, ImVec2(pos.x + size.x, pos.y + size.y)), 0)) return;

    // ImFont::RenderText snaps the text's origin to a pixel once, then lays
    // glyphs at unrounded advances. The pieces are drawn unsnapped from that
    // same origin, so they do not each snap again.
    ImFont* const font = font_for(role).font;
    const float font_size = ImGui::GetFontSize();
    const WidthOf width_of = measure_in_role(role);  // unrounded, as RenderText lays glyphs
    ImDrawList* const dl = window->DrawList;
    const ImDrawListFlags flags = dl->Flags;
    const bool snap = (flags & ImDrawListFlags_TextNoPixelSnap) == 0;
    const float x0 = snap ? IM_TRUNC(pos.x) : pos.x;
    float y = snap ? IM_TRUNC(pos.y) : pos.y;  // each line's top, a line height apart
    float log_y = pos.y;                        // the same line's top as the log is told it
    dl->Flags |= ImDrawListFlags_TextNoPixelSnap;
    std::vector<std::optional<ImVec2>> log_at(runs.size());  // each run's first piece, for the log
    for (const char* s = begin; s < end; y += font_size, log_y += font_size) {
        const char* const eol = ImFontCalcWordWrapPositionEx(font, font_size, s, end, wrap_w);
        for (size_t r = 0; r < runs.size(); ++r) {
            const char* const piece = std::max(begin + (r == 0 ? 0 : ends[r - 1]), s);
            const char* const piece_end = std::min(begin + ends[r], eol);
            if (piece >= piece_end) continue;
            const float x = x0 + width_of(std::string_view(s, static_cast<size_t>(piece - s)));
            dl->AddText(font, font_size, ImVec2(x, y), ImGui::GetColorU32(ink_color(runs[r].ink)),
                        piece, piece_end);
            if (!log_at[r]) log_at[r] = ImVec2(x, log_y);
        }
        s = ImTextCalcWordWrapNextLineStart(eol, end);
    }
    dl->Flags = flags;

    if (!ImGui::GetCurrentContext()->LogEnabled) return;
    ImVec2 at = pos;  // a run wholly in skipped blanks is logged where the last one was
    for (size_t r = 0; r < runs.size(); ++r) {
        if (log_at[r]) at = *log_at[r];
        const char* const run_begin = begin + (r == 0 ? 0 : ends[r - 1]);
        ImGui::LogRenderedText(&at, run_begin, begin + ends[r]);
    }
}

// Draw `text` in `role`'s font (text_role.h) at `pos` over an item already
// submitted; `wrap_w` > 0 wraps the text at that width.
void text_at(const ImVec2& pos, const ImVec4& color, const char* text, TextRole role,
             float wrap_w = 0.0f) {
    ImGui::SetCursorScreenPos(pos);
    ScopedFont font(role);
    if (wrap_w > 0.0f) ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap_w);
    ImGui::TextColored(color, "%s", text);
    if (wrap_w > 0.0f) ImGui::PopTextWrapPos();
}

// The height of `text` wrapped at `wrap_w`, in `role`'s font.
float wrapped_height(const char* text, float wrap_w, TextRole role) {
    ScopedFont font(role);
    return ImGui::CalcTextSize(text, nullptr, false, wrap_w).y;
}

// After text laid over a block that starts at `top` and is `h` tall: put the
// cursor under the block and submit an empty item there, so the layout goes
// on from a real item (a bare SetCursorScreenPos asserts at the window's end).
void end_overlay(const ImVec2& top, float h) {
    ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + h));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

// ---- the path list ----------------------------------------------------------

// The space between a path's title and its timing.
constexpr float kTimingGap = 12.0f;

// The width of `text` on one line in `role`'s font.
float width_in(TextRole role, const std::string& text) {
    return text_size(role, text.c_str()).x;
}

// The text width every badge pill is sized for (D262; shared_pill_width in
// badge_pill.h): the longest badge an activation row can show.
float badge_pill_text_w() {
    return width_in(TextRole::Figure, app::longest_activation_badge());
}

// One path: a full-width Selectable with the id ##path<i>, the title over it
// (gold for an optimal path), the path's own hardest timing right after the
// title when `show_timing` says so, and the detail line under the title. A
// title longer than the list is wide wraps onto more lines beside the timing,
// and the button grows to hold them, so the whole path is always on screen.
bool path_button(size_t i, const app::PathButtonView& b, bool selected, bool show_timing) {
    const float pad = px(6.0f);
    const float gap = px(2.0f);
    const float wrap_w = std::max(1.0f, ImGui::GetContentRegionAvail().x - pad * 2.0f);
    const bool timing = show_timing && !b.timing.empty();
    const float timing_w =
        !timing ? 0.0f : px(kTimingGap) + width_in(TextRole::Figure, b.timing);
    const float title_wrap_w = std::max(1.0f, wrap_w - timing_w);
    const float title_h = wrapped_height(b.title.c_str(), title_wrap_w, TextRole::Notation);
    const float detail_h =
        b.detail.empty() ? 0.0f : wrapped_height(b.detail.c_str(), wrap_w, TextRole::Prose);
    const float h = pad * 2.0f + title_h + (b.detail.empty() ? 0.0f : gap + detail_h);
    char id[32];
    std::snprintf(id, sizeof(id), "##path%zu", i);
    const ImVec2 top = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::Selectable(id, selected, ImGuiSelectableFlags_None, ImVec2(0.0f, h));
    const bool optimal = b.group == app::PathButtonView::Group::Optimal;
    text_at(ImVec2(top.x + pad, top.y + pad), optimal ? kBestPathColor : text_color(),
            b.title.c_str(), TextRole::Notation, title_wrap_w);
    if (timing) {
        const float title_w = std::min(width_in(TextRole::Notation, b.title), title_wrap_w);
        text_at(ImVec2(top.x + pad + title_w + px(kTimingGap), top.y + pad),
                warn_or_dim(b.timing_warn), b.timing.c_str(), TextRole::Figure);
    }
    if (!b.detail.empty())
        text_at(ImVec2(top.x + pad, top.y + pad + title_h + gap),
                dim_color(), b.detail.c_str(), TextRole::Prose, wrap_w);
    end_overlay(top, h);
    return clicked;
}

// Whether Stage Tour's mockup draws `b` as one "score · path" line with no
// fold: every Within path, in the mode that is not Clone Hero.
bool is_one_line_path(const app::PathButtonView& b, bool clone_hero) {
    return !clone_hero && b.group == app::PathButtonView::Group::Within;
}

// One score's fold: the score (gold on the optimal one) and, beside it, how
// many paths share it. Open by default. The id is the score, so a closed fold
// stays closed when its song is opened again, and another song's folds start
// open unless they share a closed score (D101).
bool score_fold(const app::PathButtonView& b) {
    const bool optimal = b.group == app::PathButtonView::Group::Optimal;
    const std::string label = b.fold + "##fold";
    bool open = false;
    {
        ScopedFont font(TextRole::Notation);
        if (optimal) ImGui::PushStyleColor(ImGuiCol_Text, kBestPathColor);
        // NoAutoOpenOnLog: ImGui opens every tree node while it logs text (the
        // GUI tests read the screen that way), which would show a closed fold's paths.
        open = ImGui::TreeNodeEx(
            label.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_NoAutoOpenOnLog);
        if (optimal) ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", b.fold_count.c_str());
    return open;
}

// The buttons under their headings: Optimal, the "Within N" group, and the
// all-0 group (app::kBestAllZeroLabel). A heading is drawn where the group changes, and inside
// Optimal and Within each score gets its own fold, so tied paths sit together
// and a lower score always starts a new fold. `clone_hero` false draws Stage
// Tour's approved mockup: no timing beside a path, each Within path on one
// "score · path" line with no fold, and no all-0 group. `show_timing` is
// path_button's.
void render_path_list(const app::PathButtonsView& list, const Path*& selected_path,
                      bool clone_hero) {
    using Group = app::PathButtonView::Group;
    const bool show_timing = clone_hero;
    bool fold_open = false;  // a TreeNode is pushed and needs its TreePop
    bool hidden = false;     // inside a closed fold
    for (size_t i = 0; i < list.buttons.size(); ++i) {
        const app::PathButtonView& b = list.buttons[i];
        if (!clone_hero && b.group == Group::AllZero) continue;
        const bool one_line = is_one_line_path(b, clone_hero);
        const bool new_group = i == 0 || b.group != list.buttons[i - 1].group;
        const bool new_fold = new_group || b.fold != list.buttons[i - 1].fold;
        if (new_fold && fold_open) {
            ImGui::TreePop();
            fold_open = false;
        }
        if (new_group) {
            if (i > 0) ImGui::Spacing();
            const char* heading = b.group == Group::Optimal  ? "Optimal"
                                  : b.group == Group::Within ? list.within_label.c_str()
                                                             : app::kBestAllZeroLabel;
            ImGui::TextDisabled("%s", heading);
            if (b.group == Group::AllZero)
                hint("The best path that activates at the first chance every time "
                     "(no skips). An early fill it lets pass (written E1 in the path) still "
                     "counts as no skip. Every squeeze and early fill on it is 0 ms or easier.");
        }
        if (new_fold) {
            hidden = false;
            if (!b.fold.empty() && !one_line) {
                fold_open = score_fold(b);
                hidden = !fold_open;
            }
        }
        if (hidden) continue;
        if (one_line) {
            app::PathButtonView line = b;
            line.title = b.score_line;
            if (path_button(i, line, b.path == selected_path, show_timing)) selected_path = b.path;
        } else if (path_button(i, b, b.path == selected_path, show_timing)) {
            selected_path = b.path;
        }
    }
    if (fold_open) ImGui::TreePop();
}

// ---- the activations --------------------------------------------------------

// One timeline tooltip line: the activation's number and measure, then every
// badge text in badge order.
std::string mark_tooltip_line(const app::ActivationRowView& a) {
    std::string out = "Activation " + std::to_string(a.number) + "  " + a.measure;
    for (const app::ActivationBadge& b : a.badges) out += "  " + b.text;
    return out;
}

// The strip above the rows: a thin bar the column's width, a gold mark per
// activation at its song_fraction with its number above, starting at the
// mark's x (text at the left, as apply_theme in ui/theme.cpp has it; the
// user's answer 9), and the first and last measure side by side under its
// left end (answer 8). Not drawn unless every row has a fraction.
// Every mark is drawn; a number is drawn only where it has room beside the
// last one (label_layout.h), and hovering the strip names the activations
// under the mouse, so a crowded chart's hidden numbers can still be read.
void render_timeline(const app::ActivationsView& view) {
    for (const app::ActivationRowView& a : view.acts)
        if (!a.song_fraction) return;
    const float w = ImGui::GetContentRegionAvail().x;
    const float h = px(40.0f);
    const ImVec2 top = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float bar_y = top.y + px(26.0f);
    dl->AddRectFilled(ImVec2(top.x, bar_y), ImVec2(top.x + w, bar_y + px(4.0f)),
                      IM_COL32(58, 58, 62, 255), px(2.0f));
    // The numbers are Figures drawn small, measured and drawn in one font at one size.
    ImFont* const num_font = font_for(TextRole::Figure).font;
    const float num_size = ImGui::GetFontSize() * 0.7f;
    const WidthOf num_width = measure_in_role(TextRole::Figure, num_size);
    std::vector<float> marks, widths;  // each mark's x, and its number's width
    for (const app::ActivationRowView& a : view.acts) {
        const float x = top.x + static_cast<float>(*a.song_fraction) * w;
        const ImVec2 m_min(x - px(2.0f), top.y + px(20.0f));
        const ImVec2 m_max(x + px(2.0f), top.y + px(36.0f));
        dl->AddRectFilled(m_min, m_max, ImGui::GetColorU32(kBestPathColor), px(1.0f));
        // A mark whose activation has a badge (a squeeze or an early fill)
        // gets an outline: orange when the row is difficult (any of its
        // badges is warn-coloured), grey otherwise.
        if (!a.badges.empty())
            dl->AddRect(ImVec2(m_min.x - px(2.0f), m_min.y - px(2.0f)),
                        ImVec2(m_max.x + px(2.0f), m_max.y + px(2.0f)),
                        ImGui::GetColorU32(warn_or_dim(a.difficult)), px(1.0f),
                        0, px(1.5f));
        const std::string num = std::to_string(a.number);
        marks.push_back(x);
        widths.push_back(num_width(num));
    }
    const std::vector<std::optional<float>> lefts =
        spaced_labels(marks, widths, top.x, top.x + w, px(3.0f));
    for (size_t i = 0; i < view.acts.size(); ++i) {
        if (!lefts[i]) continue;
        const app::ActivationRowView& a = view.acts[i];
        dl->AddText(num_font, num_size, ImVec2(*lefts[i], top.y + px(2.0f)),
                    ImGui::GetColorU32(a.badges.empty() ? ImGuiCol_TextDisabled : ImGuiCol_Text),
                    std::to_string(a.number).c_str());
    }
    if (hovered) {
        // Every activation whose mark is within a few pixels of the mouse,
        // else the nearest one.
        const float mx = ImGui::GetIO().MousePos.x;
        std::string tip;
        size_t nearest = 0;
        for (size_t i = 0; i < marks.size(); ++i) {
            if (std::fabs(marks[i] - mx) < std::fabs(marks[nearest] - mx)) nearest = i;
            if (std::fabs(marks[i] - mx) <= px(6.0f)) {
                if (!tip.empty()) tip += "\n";
                tip += mark_tooltip_line(view.acts[i]);
            }
        }
        if (tip.empty() && !marks.empty()) tip = mark_tooltip_line(view.acts[nearest]);
        if (!tip.empty()) ImGui::SetTooltip("%s", tip.c_str());
    }
    // The end label starts right after the start label, text at the left as
    // apply_theme (ui/theme.cpp) has it (the user's answer 8).
    ScopedFont font(TextRole::Figure);
    ImGui::TextDisabled("%s", view.timeline_start.c_str());
    flow_next(ImGui::CalcTextSize(view.timeline_end.c_str()).x, ImGui::GetStyle().ItemSpacing.x);
    ImGui::TextDisabled("%s", view.timeline_end.c_str());
}

// One activation's line: a full-width Selectable (##act<number>) with the fold
// arrow, the number in a circle, the notation, the measure, the bars and the
// badges laid over it. While the row is open (PathsTabUi::act_open), a badge
// with a Dynamic Hit Window tag has it drawn under it; a closed row is laid
// out and drawn with no tags. A click opens it alone, or
// closes it. The bars start
// after `widest_measure_w`, the widest measure in the path's list, so a long
// measure never runs into them and every row's bars line up
// (activation_row_layout.h). Every badge pill is sized for text
// `pill_text_w` wide. When the layout puts the badges under the
// measure, or a tag under a badge, the row grows to hold them and the first
// line stays where it was. The whole row is one Figure scope, and the notation inside it is
// Notation; both roles draw in one font (text_role.h, D257), so the pieces
// share one baseline and the layout measures what is drawn.
void render_activation_row(size_t i, const app::ActivationRowView& a, app::PathsTabUi& ui,
                           float widest_measure_w, float pill_text_w) {
    const bool open = i < ui.act_open.size() && ui.act_open[i];
    const float width = ImGui::GetContentRegionAvail().x;
    std::optional<ScopedFont> font(std::in_place, TextRole::Figure);
    const float line = ImGui::GetTextLineHeight();
    // The layout comes first: it says how tall the row is. A closed row gives
    // it no tag widths, so it is as tall as a row with no tags.
    std::vector<float> badge_ws;
    std::vector<std::optional<float>> tag_ws;
    badge_ws.reserve(a.badges.size());
    tag_ws.reserve(a.badges.size());
    for (const app::ActivationBadge& b : a.badges) {
        badge_ws.push_back(ImGui::CalcTextSize(b.text.c_str()).x);
        tag_ws.push_back(open && b.tag
                             ? std::optional<float>(ImGui::CalcTextSize(b.tag->text.c_str()).x)
                             : std::nullopt);
    }
    const ActivationRowLayout l =
        activation_row_layout(widest_measure_w, ImGui::CalcTextSize(a.bars.c_str()).x, badge_ws,
                              pill_text_w, width, line, px(1.0f), tag_ws);
    char id[32];
    std::snprintf(id, sizeof(id), "##act%d", a.number);
    const ImVec2 top = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable(id, open, ImGuiSelectableFlags_None, ImVec2(0.0f, l.row_h)))
        ui.click_row(i);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float text_y = top.y + l.text_y;
    ImGui::RenderArrow(dl, ImVec2(top.x + px(4.0f), text_y + line * 0.15f),
                       ImGui::GetColorU32(ImGuiCol_TextDisabled),
                       open ? ImGuiDir_Down : ImGuiDir_Right, 0.7f);
    const ImVec2 dot(top.x + px(32.0f), top.y + px(kRowLineH) * 0.5f);
    dl->AddCircleFilled(dot, px(10.0f), IM_COL32(58, 58, 62, 255));
    const std::string num = std::to_string(a.number);
    // Centred in its circle by hand: a kept exception to apply_theme's
    // left-aligned text (ui/theme.cpp), the user's answer 9.
    text_at(ImVec2(dot.x - ImGui::CalcTextSize(num.c_str()).x * 0.5f, text_y), text_color(),
            num.c_str(), TextRole::Figure);
    text_at(ImVec2(top.x + px(52.0f), text_y), kBestPathColor, a.notation.c_str(),
            TextRole::Notation);
    text_at(ImVec2(top.x + l.measure_x, text_y), text_color(), a.measure.c_str(), TextRole::Figure);
    text_at(ImVec2(top.x + l.bars_x, text_y), dim_color(), a.bars.c_str(), TextRole::Figure);
    // Each badge drawn by its owner (badge_pill.h), in its own colour, and its
    // Dynamic Hit Window tag under it where the layout put one (only on an
    // open row, above), in the tag's
    // own colours (window_tag_pill).
    for (size_t k = 0; k < a.badges.size(); ++k) {
        const app::ActivationBadge& b = a.badges[k];
        draw_badge(dl, top.x + l.pill_x[k], top.y + l.badge_y[k], l.pill_w, b.text.c_str(),
                   warn_or_dim(b.warn), px(1.0f));
        if (b.tag && l.tag_y[k])
            draw_badge(dl, top.x + l.pill_x[k], top.y + *l.tag_y[k], l.pill_w,
                       b.tag->text.c_str(), window_tag_ink(b.tag->is_short), px(1.0f),
                       window_tag_pill(b.tag->is_short));
    }
    font.reset();
    end_overlay(top, l.row_h);
}

// The thin line over a Dynamic Hit Window row, and the gap between the row's
// pieces: the mockup's (.dhw in
// docs/superpowers/specs/2026-11-12-dynamic-hit-window-mockup/index.html (removed; git show 45dd7799:docs/superpowers/specs/2026-11-12-dynamic-hit-window-mockup/index.html)).
constexpr PillRgb kWindowRowDivider{74, 54, 34};
constexpr float kWindowRowGap = 14.0f;  // unscaled
constexpr PillRgb kWindowWordInk{201, 179, 155};        // a word, the mockup's #c9b39b
const ImVec4 kWindowFigureInk(1.0f, 1.0f, 1.0f, 1.0f);  // a figure, the mockup's #fff

// The Effective line under a Dynamic Hit Window row: its own divider, then
// the label, the view's word and its figure, all in Effective ink (an
// effective figure). The word and the figure are the view's
// (WindowRowView::effective), which also decides whether the line exists;
// the Effective figures switch decides whether it is drawn (window_row).
// They start the next line whole when they do not fit beside the label.
void effective_row(const app::WindowFigure& e) {
    ImGui::PushStyleColor(ImGuiCol_Separator, pill_vec4(kWindowRowDivider));
    ImGui::Separator();
    ImGui::PopStyleColor();
    const ImVec4 ink = ink_color(app::Ink::Effective);
    ImGui::TextColored(ink, "%s", app::kEffectiveLabel);
    const float space = ImGui::CalcTextSize(" ").x;
    flow_next(ImGui::CalcTextSize(e.word.c_str()).x + space + ImGui::CalcTextSize(e.figure.c_str()).x,
              space);
    ImGui::TextColored(ink, "%s", e.word.c_str());
    ImGui::SameLine(0.0f, space);
    ImGui::TextColored(ink, "%s", e.figure.c_str());
}

// One Dynamic Hit Window row, at the bottom of its timing's box: a divider,
// the label, then each end in the Figure role (its word when it has one, its
// window, its chord), then the view's overlap note on its own line when it
// holds one, then the Effective line when the view holds one and
// the Effective figures switch is on (effective_row). The row's tag is not
// here: it is drawn under the timing's badge on the activation row
// (render_activation_row).
// An end that does not fit beside the last piece starts the next line whole,
// so nothing is cut off at the narrowest panel. The chord draws in the box's
// text colour (timing_box), which is the mockup's colour for a chord.
void window_row(const app::WindowRowView& w, bool effective_figures) {
    ImGui::PushStyleColor(ImGuiCol_Separator, pill_vec4(kWindowRowDivider));
    ImGui::Separator();
    ImGui::PopStyleColor();
    ScopedFont font(TextRole::Figure);
    ImGui::TextUnformatted(app::kDynamicHitWindowLabel);
    const float gap = px(kWindowRowGap);
    const float space = ImGui::CalcTextSize(" ").x;
    for (const app::WindowFigure& f : w.figures) {
        const float word_w = f.word.empty() ? 0.0f : ImGui::CalcTextSize(f.word.c_str()).x + space;
        flow_next(word_w + ImGui::CalcTextSize(f.figure.c_str()).x + space +
                      ImGui::CalcTextSize(f.chord.c_str()).x,
                  gap);
        if (!f.word.empty()) {
            ImGui::TextColored(pill_vec4(kWindowWordInk), "%s", f.word.c_str());
            ImGui::SameLine(0.0f, space);
        }
        ImGui::TextColored(kWindowFigureInk, "%s", f.figure.c_str());
        ImGui::SameLine(0.0f, space);
        ImGui::TextUnformatted(f.chord.c_str());
    }
    if (w.overlap_note) draw_runs({*w.overlap_note}, TextRole::Prose);
    if (w.effective && effective_figures) effective_row(*w.effective);
}

// One timing in its warm box, in the badge pill's colours (badge_pill.h): a
// squeeze sentence's runs or the "Early fill" line, then its Dynamic Hit
// Window row when the view holds one. The border turns warning-coloured when
// the timing's badge is.
void timing_box(const char* id, const std::vector<app::InkRun>& text, bool warn,
                const std::optional<app::WindowRowView>& window, bool effective_figures) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, pill_vec4(kPillFill));
    ImGui::PushStyleColor(ImGuiCol_Border, warn ? kWarningColor : pill_vec4(kPillBorder));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(232 / 255.0f, 214 / 255.0f, 196 / 255.0f, 1.0f));
    ImGui::BeginChild(id, ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY |
                          ImGuiChildFlags_AlwaysUseWindowPadding);
    draw_runs(text, TextRole::Prose);
    if (window) window_row(*window, effective_figures);
    ImGui::EndChild();
    ImGui::PopStyleColor(3);
}

// One squeeze sentence's box, with the row build_activations gave it. The
// sentence is drawn as the view's runs for the switch (sentence_runs).
void squeeze_box(const app::ActivationRowView& a, size_t k, bool effective_figures) {
    char id[32];
    std::snprintf(id, sizeof(id), "##sq%d_%zu", a.number, k);
    const app::TextLine& s = a.squeeze_sentences[k];
    timing_box(id, app::sentence_runs(s, effective_figures), s.warn,
               k < a.squeeze_windows.size() ? a.squeeze_windows[k] : std::nullopt,
               effective_figures);
}

// The "Early fill" line's box, its line in one plain run. Its border follows
// the fill's badge, through early_fill_warn.
void early_fill_box(const app::ActivationRowView& a, bool effective_figures) {
    char id[32];
    std::snprintf(id, sizeof(id), "##ef%d", a.number);
    timing_box(id, {app::InkRun{a.early_fill, app::Ink::Plain}}, a.early_fill_warn,
               a.early_fill_window, effective_figures);
}

// The role each backend column's cells draw in; the header row is Label.
constexpr TextRole kBackendCellRole[] = {TextRole::Figure, TextRole::Notation, TextRole::Figure,
                                         TextRole::Figure};

// The backend table's columns. Timing, Chord and Points never cut; Rating,
// the one text column, takes all the room they leave (a share of 100) and
// wraps inside it.
constexpr size_t kRatingColumn = 3;
std::vector<ColumnSpec> backend_column_specs() {
    std::vector<ColumnSpec> specs = {
        {"Timing", false, 0.0f, measure_in_role(kBackendCellRole[0])},
        {"Chord", false, 0.0f, measure_in_role(kBackendCellRole[1])},
        {"Points", false, 0.0f, measure_in_role(kBackendCellRole[2])},
        {"Rating", true, 0.0f, measure_in_role(kBackendCellRole[kRatingColumn]), 100}};
    const WidthOf label = measure_in_role(TextRole::Label);
    for (ColumnSpec& spec : specs) spec.header_width_of = label;
    return specs;
}

// Column `c`'s text in a backend row, the text its cell draws. The Rating is
// the text its runs draw in the switch's state (rating_runs), so the column
// is measured from what is on screen.
std::string backend_cell(const app::BackendRowView& row, size_t c, bool effective_figures) {
    switch (c) {
        case 0: return row.timing;
        case 1: return row.chord;
        case 2: return row.points;
        default: return joined_text(app::rating_runs(row, effective_figures));
    }
}

// How tall each backend row's Rating is once it wraps at the width the rule
// gave that column, in the column's cell role, for table_outer_height.
std::vector<float> backend_rating_heights(const app::ActivationRowView& a,
                                          const ColumnLayout& layout, bool effective_figures) {
    ScopedFont font(kBackendCellRole[kRatingColumn]);
    std::vector<float> heights;
    heights.reserve(a.backends.size());
    for (const app::BackendRowView& row : a.backends)
        heights.push_back(ImGui::CalcTextSize(
                              backend_cell(row, kRatingColumn, effective_figures).c_str(),
                              nullptr, false, layout.widths[kRatingColumn])
                              .y);
    return heights;
}

// The backend rows of one activation, in backend_column_specs' columns.
void render_backend_table(const app::ActivationRowView& a, bool effective_figures) {
    // What the backend limit hid, as build_activations words it.
    const auto hidden_line = [&a] {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", a.backends_hidden_line.c_str());
        ImGui::PopTextWrapPos();
    };
    if (a.backends.empty()) {
        if (a.backends_hidden_line.empty())
            ImGui::TextDisabled("None.");
        else
            hidden_line();
        return;
    }
    // Every column is as wide as the width rule (ui/column_widths.h) says.
    // The rows are a handful, so they are measured each frame.
    const std::vector<ColumnSpec> specs = backend_column_specs();
    char id[32];
    std::snprintf(id, sizeof(id), "##backends%d", a.number);
    if (begin_small_table(
            id, ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable, specs, a.backends.size(),
            [&](size_t r, size_t c) { return backend_cell(a.backends[r], c, effective_figures); },
            [&](const ColumnLayout& layout) {
                return backend_rating_heights(a, layout, effective_figures);
            })) {
        {
            ScopedFont font(TextRole::Label);
            ImGui::TableHeadersRow();
        }
        for (const app::BackendRowView& row : a.backends) {
            ImGui::TableNextRow();
            // Every cell draws backend_cell, the text its column is measured
            // from, in its column's role.
            for (size_t c = 0; c < kRatingColumn; ++c) {
                ImGui::TableSetColumnIndex(static_cast<int>(c));
                ScopedFont font(kBackendCellRole[c]);
                ImGui::TextUnformatted(backend_cell(row, c, effective_figures).c_str());
                if (c == 0) {
                    const std::string note = app::timing_hover_note(row, effective_figures);
                    if (!note.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                        ImGui::SetTooltip("%s", note.c_str());
                }
            }
            ImGui::TableSetColumnIndex(kRatingColumn);
            // Rating wraps inside its cell: at the narrowest panel the
            // squeezed-out note is longer than the column is wide. Its runs
            // carry the warning ink of a row that costs points.
            draw_runs(app::rating_runs(row, effective_figures), kBackendCellRole[kRatingColumn]);
        }
        ImGui::EndTable();
    }
    if (!a.backends_hidden_line.empty()) hidden_line();
}

// What an opened row shows: the chord and "Show in Preview", the early fill
// line and the squeeze sentences, each in its box with its Dynamic Hit Window
// row when it has one, the scale and overfill notes with their hover
// hints, and the backend table under its fold (open or closed as
// PathsTabUi::backends_open says). Effective figures are drawn only when the
// tab shows their switch (`switch_shown`) and it is on.
void render_activation_body(size_t i, const app::ActivationRowView& a, app::PathsTabUi& ui,
                            bool switch_shown) {
    ImGui::Indent(px(48.0f));
    ImGui::TextDisabled("Chord");
    ImGui::SameLine();
    {
        ScopedFont font(TextRole::Notation);
        ImGui::TextUnformatted(a.chord.c_str());
    }
    char show[48];
    std::snprintf(show, sizeof(show), "Show in Preview >##showact%d", a.number);
    place_control_at_line_end(button_slot_width("Show in Preview >"));
    if (ImGui::SmallButton(show)) ui.preview_jump = i;

    const bool eff = switch_shown && ui.effective_figures;
    if (!a.early_fill.empty()) early_fill_box(a, eff);
    for (size_t k = 0; k < a.squeeze_sentences.size(); ++k) squeeze_box(a, k, eff);
    // The lines under the boxes, each with its hover hint: the view says
    // which lines the switch leaves and in which ink (scale_lines).
    for (const app::InkRun& line : app::scale_lines(a, eff)) {
        draw_runs({line}, TextRole::Prose);
        overflow_tooltip(a.scale_hint.c_str());
    }
    if (!a.overfill_warning.empty()) {
        {
            WarnColor warn;
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(a.overfill_warning.c_str());
            ImGui::PopTextWrapPos();
        }
        overflow_tooltip(a.overfill_hint.c_str());
    }

    char label[48];
    std::snprintf(label, sizeof(label), "Backend timings##act%d", a.number);
    const bool tracked = i < ui.backends_open.size();
    if (tracked) ImGui::SetNextItemOpen(ui.backends_open[i] != 0, ImGuiCond_Always);
    // NoAutoOpenOnLog: ImGui opens every tree node while it logs text (the
    // GUI tests read the screen that way), and the result is written back to
    // backends_open below, so without it a text capture would unfold the table.
    const bool backends = ImGui::TreeNodeEx(
        label, ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_NoAutoOpenOnLog);
    if (tracked) ui.backends_open[i] = backends ? 1 : 0;
    ImGui::SameLine();
    // Not kFactSeparator: a leading dot after the tree node, whose gap
    // SameLine already gives.
    ImGui::TextDisabled("\xC2\xB7 %s", a.backends_label.c_str());
    if (backends) render_backend_table(a, eff);
    ImGui::Unindent(px(48.0f));
    ImGui::Spacing();
}

// The label of the switch that shows or hides every effective figure in the
// list (PathsTabUi::effective_figures).
constexpr const char* kEffectiveFiguresLabel = "Effective figures";

// The Effective figures switch and Expand all at the end of the heading's
// line, then the timeline.
void render_activation_controls(const app::ActivationsView& view, app::PathsTabUi& ui) {
    // The switch and the toggle sit at the line's right end together, or
    // together on a line of their own when they do not fit beside the summary.
    // The switch has no vertical frame padding, as SmallButton has none, so
    // the two sit on the heading's text line without making it taller.
    const bool all = ui.all_open();
    const char* toggle = all ? "Collapse all" : "Expand all";
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
    place_control_at_line_end(checkbox_slot_width(kEffectiveFiguresLabel) + spacing +
                              button_slot_width(toggle));
    ImGui::Checkbox(kEffectiveFiguresLabel, &ui.effective_figures);
    ImGui::PopStyleVar();
    ImGui::SameLine(0.0f, spacing);
    if (ImGui::SmallButton(toggle)) ui.set_all(!all);

    render_timeline(view);
}

// The right-hand column's top half: the heading and its summary, the
// Effective figures switch and Expand all, the timeline, and every row with
// its body when open. `controls` draws the switch, Expand all and the
// timeline; Stage Tour's approved mockup has none of them.
void render_activations(const app::ActivationsView& view, app::PathsTabUi& ui, bool controls) {
    ImGui::TextUnformatted("Activations");
    if (!view.summary.empty()) {
        flow_next(ImGui::CalcTextSize(view.summary.c_str()).x, ImGui::GetStyle().ItemSpacing.x);
        ImGui::TextDisabled("%s", view.summary.c_str());
    }
    if (view.acts.empty()) {
        ImGui::TextDisabled("None.");
        return;
    }
    if (controls) render_activation_controls(view, ui);
    ImGui::Spacing();
    float widest_measure = 0.0f;
    for (const app::ActivationRowView& a : view.acts)
        widest_measure = std::max(widest_measure, width_in(TextRole::Figure, a.measure));
    const float pill_text_w = badge_pill_text_w();
    for (size_t i = 0; i < view.acts.size(); ++i) {
        const app::ActivationRowView& a = view.acts[i];
        render_activation_row(i, a, ui, widest_measure, pill_text_w);
        if (i < ui.act_open.size() && ui.act_open[i]) render_activation_body(i, a, ui, controls);
    }
}

// ---- the folds, Copy path and the backend limit -----------------------------

// A fold heading drawn as a tree node, like each activation's Backend timings
// fold, so its arrow shows whether it is open. NoAutoOpenOnLog for the same
// reason as there: a text capture must not unfold it.
void fold_header(const char* label, bool& open) {
    ImGui::SetNextItemOpen(open, ImGuiCond_Always);
    open = ImGui::TreeNodeEx(
        label, ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_NoAutoOpenOnLog);
}

// The Multiplier squeeze fold.
void render_multsqueeze_fold(const app::PathsTabCache::Details& d, app::PathsTabUi& ui,
                             float body_indent) {
    // With no squeezes there is nothing to unfold: the heading is plain grey
    // text with no arrow, and its summary says "none" once.
    const std::string summary = app::multsqueeze_summary(d.squeezes);
    if (d.squeezes.empty()) {
        ImGui::Indent(body_indent);
        ImGui::TextDisabled("Multiplier squeeze");
        ImGui::Unindent(body_indent);
    } else {
        fold_header("Multiplier squeeze##mult", ui.mult_open);
    }
    // No gap from SameLine: kFactSeparator brings its own spaces.
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::TextDisabled("%s%s", app::kFactSeparator, summary.c_str());
    if (ui.mult_open && !d.squeezes.empty()) {
        ImGui::Indent(body_indent);
        for (const app::MultSqueezeView& msq : d.squeezes) {
            {
                ScopedFont font(TextRole::Notation);
                ImGui::TextUnformatted(msq.label.c_str());
            }
            ImGui::Indent(px(24.0f));
            {
                ScopedFont font(TextRole::Prose);
                ImGui::TextUnformatted(msq.howto.c_str());
            }
            ImGui::Unindent(px(24.0f));
        }
        ImGui::Unindent(body_indent);
    }
}

// The folds under the activations, then Copy path and the backend limit.
// `full` draws the Multiplier squeeze fold, Copy path and the backend limit;
// Stage Tour's approved mockup has only the Score breakdown fold.
void render_path_footer(AppState& app, const app::PathsTabCache::Details& d,
                        app::PathsTabUi& ui, bool full) {
    ImGui::Spacing();
    // A fold's body lines up with its heading's label, past the arrow.
    const float body_indent = ImGui::GetTreeNodeToLabelSpacing();

    if (full) render_multsqueeze_fold(d, ui, body_indent);

    fold_header("Score breakdown##breakdown", ui.breakdown_open);
    if (ui.breakdown_open) {
        ImGui::Indent(body_indent);
        ScopedFont font(TextRole::Figure);
        for (const std::string& line : d.breakdown) ImGui::TextUnformatted(line.c_str());
        ImGui::Unindent(body_indent);
    }
    if (!full) return;

    ImGui::Spacing();
    if (ImGui::Button("Copy path")) copy_selected_path(app);
    hint("Ctrl+C also copies the selected path.");
    const double copied_at = app.details_ui.copied_at;
    if (copied_at >= 0.0 && ImGui::GetTime() - copied_at < AppState::kCopiedSeconds) {
        ImGui::SameLine();
        ImGui::TextDisabled("Copied!");
    }

    // The backend tables' display window. Purely a filter on what the tables
    // draw: it never reaches the search, so it never re-keys a stored record.
    ImGui::Spacing();
    if (ImGui::Checkbox("Hide backend rows beyond##backendlimit", &app.settings.backendlimit_enabled))
        app.commit_settings();
    // On the checkbox, and shown even while the row is greyed out.
    overflow_tooltip("Hides backend rows beyond +/- this many ms; squeezed-out notes always "
                     "show. Display only: changing it never re-analyzes.");
    ImGui::SameLine();
    const bool limit_off = !app.settings.backendlimit_enabled;
    begin_disabled_input(limit_off);
    ImGui::SetNextItemWidth(px(100.0f));
    if (ImGui::InputInt("##backendlimitvalue", &app.settings.backendlimit_value)) {
        app.settings.backendlimit_value = app::Settings::clamp(&app::Settings::backendlimit_value,
                                                               app.settings.backendlimit_value);
        app.commit_settings();
    }
    ImGui::SameLine();
    ImGui::TextUnformatted("ms");
    end_disabled_input(limit_off);
}

}  // namespace

void copy_selected_path(AppState& app) {
    const Path* path = app.details_ui.selected_path;
    if (path == nullptr || !app.viewed.record) return;
    ImGui::SetClipboardText(path->pathstring_verbose(app.viewed.record->multsqueezes).c_str());
    app.details_ui.copied_at = ImGui::GetTime();
}

void render_path_panel(AppState& app, const Path*& selected_path) {
    app::PathsTabCache& cache = app.details_ui.paths_tab;
    const HydraRecord& record = *app.viewed.record;
    const int generation = app.record_generation.n;
    const app::PathButtonsView& list =
        cache.buttons(record, generation, app.settings.depth_mode, app.settings.depth_value);
    // Clone Hero's tab draws everything below. Stage Tour's draws what its
    // approved mockup shows: no timing beside a path, no Effective figures,
    // Expand all or timeline, and no folds or controls but the Score
    // breakdown.
    const bool clone_hero = app.game_mode() == app::GameMode::CloneHero;

    // The list is as wide as its longest line, up to kMaxPathListShare of the
    // tab and never taking the details below their minimum; a longer path
    // wraps (path_button). Never under 240 px.
    // A button inside a fold sits one indent in.
    float widest = 0.0f;
    const float indent = ImGui::GetStyle().IndentSpacing;
    for (const app::PathButtonView& b : list.buttons) {
        using Group = app::PathButtonView::Group;
        if (!clone_hero && b.group == Group::AllZero) continue;  // not drawn
        const bool one_line = is_one_line_path(b, clone_hero);
        const float in = b.fold.empty() || one_line ? 0.0f : indent;
        widest = std::max(widest, in + width_in(TextRole::Notation,
                                                one_line ? b.score_line : b.title) +
                                      (!clone_hero || b.timing.empty()
                                           ? 0.0f
                                           : px(kTimingGap) + width_in(TextRole::Figure, b.timing)));
    }
    for (const app::PathButtonView& b : list.buttons)
        widest = std::max(widest, width_in(TextRole::Prose, b.detail));
    const float list_fit = widest + px(6.0f) * 2.0f + ImGui::GetStyle().ScrollbarSize;
    const float tab_w = ImGui::GetContentRegionAvail().x;
    const float list_max =
        std::min(tab_w * kMaxPathListShare, tab_w - px(24.0f) - px(kMinPathDetailsW));
    const float list_w = std::max(px(kMinPathListW), std::min(list_fit, list_max));
    ImGui::BeginChild("##pathlist", ImVec2(list_w, 0.0f));
    render_path_list(list, selected_path, clone_hero);
    ImGui::EndChild();

    ImGui::SameLine(0.0f, px(24.0f));
    ImGui::BeginChild("##pathdetails", ImVec2(0.0f, 0.0f));
    if (selected_path) {
        // details() first: a new path resets ui() before anything reads it.
        // The chords are set with the record (AppState's view job), so a
        // shown record always has them.
        const app::PathsTabCache::Details& d = cache.details(
            *selected_path, record, generation,
            app.viewed.timing ? &*app.viewed.timing : nullptr, *app.viewed.chords,
            app.settings.backend_limit(), app.settings.rules, app.viewed.song_length_ms,
            app.settings.view_prodrums, app.game_mode(), app.viewed.chart_counts);
        app::PathsTabUi& ui = cache.ui();
        render_activations(d.activations, ui, clone_hero);
        render_path_footer(app, d, ui, clone_hero);
    }
    ImGui::EndChild();
}

}  // namespace hydra::ui::detail
