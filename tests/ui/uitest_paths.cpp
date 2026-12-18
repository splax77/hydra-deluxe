// The Paths tab's GUI tests, driven on Burnout (Green Day) from the scratch
// library: the path buttons, the activation rows and their folds, the backend
// table and its limit, the two folds under the list, and Copy path. Labels are
// the label contract of the UI redesign (D288; docs/superpowers/plans/2026-09-27-ui-redesign.md (removed; git show 444631e6:docs/superpowers/plans/2026-09-27-ui-redesign.md)).

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "uitest_harness.h"

#include "../doors/background_jobs_door.h"
#include "../doors/backend_row_view_door.h"  // BackendRowViewTestDoor: a row's built texts

#include "app/analysis.h"  // analysis_song_length
#include "app/config.h"
#include "app/display_format.h"  // kAverageMultiplierLabel
#include "app/path_view.h"
#include "core/backend_value.h"  // counted_without_squeeze
#include "core/model.h"
#include "core/note_window.h"     // role_word
#include "core/squeeze_rating.h"  // rate_activation
#include "imgui_internal.h"
#include "parse/song.h"    // load_songpath
#include "ui/activation_row_layout.h"
#include "ui/app_state.h"
#include "ui/badge_pill.h"
#include "ui/column_widths.h"
#include "ui/details_view.h"
#include "ui/fonts.h"  // px()
#include "ui/preview_controller.h"
#include "ui/text_role.h"
#include "ui/theme.h"  // kBestPathColor, kWarningColor

namespace uitest {

using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

// Opens every fold of the Paths tab that is closed: the Backend timings fold
// of each open activation row (the user may have closed it), and the
// Multiplier squeeze and Score breakdown folds. It clicks only the closed
// ones, so a second call changes nothing.
// The layout checks call it after Expand all, so the whole tab is on screen.
// Declared in uitest_harness.h for the layout sweep in uitest_details.cpp.
void open_paths_folds(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    hydra::app::PathsTabUi& ui = h.app->details_ui.paths_tab.ui();
    if (const hydra::app::PathsTabCache::Details* d = h.app->details_ui.paths_tab.built_details()) {
        const std::vector<hydra::app::ActivationRowView>& acts = d->activations.acts;
        for (size_t i = 0; i < acts.size(); ++i) {
            if (i >= ui.act_open.size() || !ui.act_open[i]) continue;
            if (i >= ui.backends_open.size() || ui.backends_open[i]) continue;
            char label[48];
            std::snprintf(label, sizeof(label), "**/Backend timings##act%d", acts[i].number);
            ctx->ItemClick(label);
            ctx->Yield(1);
        }
    }
    if (!ui.mult_open && ctx->ItemExists("**/Multiplier squeeze##mult")) {
        ctx->ItemClick("**/Multiplier squeeze##mult");
        ctx->Yield(1);
    }
    if (!ui.breakdown_open && ctx->ItemExists("**/Score breakdown##breakdown")) {
        ctx->ItemClick("**/Score breakdown##breakdown");
        ctx->Yield(1);
    }
    ctx->Yield(1);
}

namespace {

// Keeps a test off the real Windows clipboard: while alive, ImGui reads and
// writes text() instead, and the previous handlers come back afterwards.
struct FakeClipboard {
    static std::string& text() {
        static std::string t;
        return t;
    }
    ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    const char* (*old_get)(ImGuiContext*) = pio.Platform_GetClipboardTextFn;
    void (*old_set)(ImGuiContext*, const char*) = pio.Platform_SetClipboardTextFn;
    FakeClipboard() {
        text().clear();
        pio.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char* {
            return text().c_str();
        };
        pio.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* s) {
            text() = s ? s : "";
        };
    }
    ~FakeClipboard() {
        pio.Platform_GetClipboardTextFn = old_get;
        pio.Platform_SetClipboardTextFn = old_set;
    }
};

// Puts the system clipboard's text back when the test ends, however it ends,
// for a test that lets Copy path write the real clipboard.
struct KeptClipboardText {
    std::string text;
    bool had_text = false;
    KeptClipboardText() {
        const char* t = ImGui::GetClipboardText();
        had_text = t != nullptr && *t != '\0';
        if (had_text) text = t;
    }
    ~KeptClipboardText() {
        if (had_text) ImGui::SetClipboardText(text.c_str());
    }
    KeptClipboardText(const KeptClipboardText&) = delete;
    KeptClipboardText& operator=(const KeptClipboardText&) = delete;
};

// A fresh app with Burnout analyzed and its Paths tab showing. With
// `safe_paths_off`, Safe paths is switched off before the scan, for a test of
// a path Safe paths drops.
bool open_burnout(ImGuiTestContext* ctx, bool safe_paths_off = false) {
    Harness& h = harness(ctx);
    reset_app(h);
    if (safe_paths_off) {
        h.app->settings.safe_paths = false;
        h.app->commit_settings();
    }
    scan_library(ctx);
    if (ctx->IsError()) return false;
    open_titled(ctx, "burnout", "Burnout");
    if (ctx->IsError()) return false;
    wait_song_analyzed(ctx);  // waits, then lands on the Paths tab
    if (ctx->IsError()) return false;
    IM_CHECK_RETV(h.app->viewed.ready(), false);
    ctx->Yield(2);
    return true;
}

// The path list as the Paths tab drew it: the cache's buttons, asked with the
// tab's own key (render_path_panel in paths_tab.cpp), so nothing is rebuilt.
const hydra::app::PathButtonsView& shown_buttons(hydra::ui::AppState& app) {
    return app.details_ui.paths_tab.buttons(*app.viewed.record, app.record_generation.n,
                                            app.settings.depth_mode, app.settings.depth_value);
}

// Whether activation row `i` (0-based) is open and every other row is closed.
bool only_row_open(const hydra::app::PathsTabUi& ui, size_t i) {
    for (size_t r = 0; r < ui.act_open.size(); ++r)
        if ((ui.act_open[r] != 0) != (r == i)) return false;
    return i < ui.act_open.size();
}

// The ImGui id of path button `i` (path_button in paths_tab.cpp).
std::string path_button_ref(size_t i) {
    return "**/##path" + std::to_string(i);
}

// Whether text[from, to) holds only what ImGui's text log puts between two
// items it drew: spaces, line breaks and a Separator's dashes. So no other
// drawn text sits there.
bool only_item_gap(const std::string& text, size_t from, size_t to) {
    for (size_t i = from; i < to; ++i) {
        const char c = text[i];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '-') return false;
    }
    return true;
}

// Where `pieces`, in order, end in `text` when the first starts at `at` or
// later with only an item gap (only_item_gap) before it and between each two.
// npos when they are not drawn that way.
size_t run_at(const std::string& text, const std::vector<std::string>& pieces, size_t at) {
    size_t cur = at;
    for (const std::string& p : pieces) {
        const size_t next = text.find(p, cur);
        if (next == std::string::npos || !only_item_gap(text, cur, next)) return std::string::npos;
        cur = next + p.size();
    }
    return cur;
}

// ---- the Effective figures switch ---------------------------------------------

// The Effective figures switch beside Expand all / Collapse all, by its label.
constexpr const char* kEffectiveSwitchRef = "**/Effective figures";

// Whether the Paths tab draws its effective figures now
// (PathsTabUi::effective_figures).
bool effective_figures_on(Harness& h) {
    return h.app->details_ui.paths_tab.ui().effective_figures;
}

// Clicks the Effective figures switch once. Fails if the checkbox is not
// drawn, or if the click leaves PathsTabUi::effective_figures as it was.
bool click_effective_switch(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const bool before = effective_figures_on(h);
    ctx->ItemClick(kEffectiveSwitchRef);
    ctx->Yield(2);
    IM_CHECK_RETV(!ctx->IsError(), false);
    IM_CHECK_RETV(effective_figures_on(h) == !before, false);
    return true;
}

// Puts the switch in state `on`, clicking it only when it is not there.
bool set_effective_switch(ImGuiTestContext* ctx, bool on) {
    if (effective_figures_on(harness(ctx)) == on) return true;
    return click_effective_switch(ctx);
}

// A view text's runs (sentence_runs, rating_runs) for a test's log: each run
// quoted, in order.
std::string describe_runs(const std::vector<hydra::app::InkRun>& runs) {
    std::string out;
    for (const hydra::app::InkRun& r : runs) out += (out.empty() ? "\"" : " + \"") + r.text + "\"";
    return out;
}

// Whether a view text, given as the runs the view hands the tab for switch
// state `on`, is drawn in `text` (visible_text). With the switch off the tab
// draws the text whole, its figure left out, so the runs are found back to
// back with nothing between them. With it on a text holding a figure is drawn
// run by run, and a run that wraps is drawn a line at a time, so each run's
// words are found in order with only an item gap between them (run_at). A
// word is a piece of a run between its spaces, and a wrap breaks a line only
// at a space.
bool runs_drawn(const std::string& text, const std::vector<hydra::app::InkRun>& runs, bool on) {
    if (runs.empty()) return false;
    if (!on) {
        for (size_t p = text.find(runs[0].text); p != std::string::npos;
             p = text.find(runs[0].text, p + 1)) {
            size_t cur = p;
            bool whole = true;
            for (const hydra::app::InkRun& r : runs) {
                whole = whole && text.compare(cur, r.text.size(), r.text) == 0;
                cur += r.text.size();
            }
            if (whole) return true;
        }
        return false;
    }
    std::vector<std::string> pieces;
    for (const hydra::app::InkRun& r : runs) {
        size_t from = 0;
        while (from <= r.text.size()) {
            const size_t space = (std::min)(r.text.find(' ', from), r.text.size());
            if (space > from) pieces.push_back(r.text.substr(from, space - from));
            from = space + 1;
        }
    }
    if (pieces.empty()) return false;
    for (size_t p = text.find(pieces[0]); p != std::string::npos; p = text.find(pieces[0], p + 1))
        if (run_at(text, pieces, p) != std::string::npos) return true;
    return false;
}

// The effective figures opened activation row `a` holds inside its texts:
// each squeeze sentence's and each backend row's "(eff. ...)", cut from the
// view's own string at the view's own span (TextLine::eff,
// BackendRowView::rating_eff).
std::vector<std::string> span_texts(const hydra::app::ActivationRowView& a) {
    using hydra::app::BackendRowViewTestDoor;
    std::vector<std::string> out;
    for (const hydra::app::TextLine& s : a.squeeze_sentences)
        if (!s.eff.empty()) out.push_back(s.text.substr(s.eff.start, s.eff.length));
    for (const hydra::app::BackendRowView& r : a.backends)
        if (!r.rating_eff.empty())
            out.push_back(BackendRowViewTestDoor::rating(r).substr(r.rating_eff.start, r.rating_eff.length));
    return out;
}

// Whether activation row `a` holds an Effective line under any squeeze's
// Dynamic Hit Window row (WindowRowView::effective).
bool holds_effective_line(const hydra::app::ActivationRowView& a) {
    for (const std::optional<hydra::app::WindowRowView>& w : a.squeeze_windows)
        if (w && w->effective) return true;
    return false;
}

// The scale lines activation row `a` holds: the lines the view gives for the
// switch on (scale_lines), unless they are the unknown-scale guard, which is
// no effective figure.
std::vector<hydra::app::InkRun> held_scale_lines(const hydra::app::ActivationRowView& a) {
    if (a.scale_unknown) return {};
    return hydra::app::scale_lines(a, /*effective_figures=*/true);
}

// Whether activation row `a` holds any effective figure the switch hides.
bool holds_effective_figure(const hydra::app::ActivationRowView& a) {
    return holds_effective_line(a) || !held_scale_lines(a).empty() || !span_texts(a).empty();
}

// The path list: its headings, every button the list view holds with its own
// title, timing and detail line, and clicks that change the shared selection.
// Every expected text is the list view's (app::build_path_buttons) and every
// expected path is the record's.
void test_paths_list(ImGuiTestContext* ctx) {
    using Group = hydra::app::PathButtonView::Group;
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    const hydra::HydraRecord& rec = *h.app->viewed.record;
    const hydra::app::PathButtonsView& list = shown_buttons(*h.app);
    IM_CHECK_NO_RET(!list.buttons.empty());
    if (list.buttons.empty()) return;
    // The record's best path is the first button, under Optimal.
    IM_CHECK_NO_RET(list.buttons[0].path == &rec.best_path());
    IM_CHECK_NO_RET(list.buttons[0].group == Group::Optimal);
    size_t within = list.buttons.size();
    size_t allzero = list.buttons.size();
    for (size_t i = 0; i < list.buttons.size(); ++i) {
        const hydra::app::PathButtonView& b = list.buttons[i];
        IM_CHECK_NO_RET(b.path != nullptr);
        if (b.path == nullptr) return;
        // Each button names its own path, and shows what the view gives it.
        IM_CHECK_STR_EQ_NO_RET(b.notation.c_str(), b.path->pathstring().c_str());
        IM_CHECK_NO_RET(on_screen(h, b.title));
        if (!b.timing.empty()) IM_CHECK_NO_RET(on_screen(h, b.timing));
        if (!b.detail.empty()) IM_CHECK_NO_RET(on_screen(h, b.detail));
        // A path in a fold has its score on the fold, not on its button.
        if (!b.fold.empty()) {
            IM_CHECK_NO_RET(on_screen(h, b.fold));
            IM_CHECK_NO_RET(on_screen(h, b.fold_count));
            IM_CHECK_NO_RET(!on_screen(h, b.fold + hydra::app::kFactSeparator + b.notation));
        }
        if (b.group == Group::Within && within == list.buttons.size()) within = i;
        if (b.group == Group::AllZero && allzero == list.buttons.size()) allzero = i;
    }
    // Burnout's list has all three groups, so all three headings show.
    IM_CHECK_NO_RET(within < list.buttons.size());
    IM_CHECK_NO_RET(allzero < list.buttons.size());
    if (within >= list.buttons.size() || allzero >= list.buttons.size()) return;
    IM_CHECK_NO_RET(on_screen(h, "Optimal"));
    IM_CHECK_NO_RET(on_screen(h, list.within_label));
    IM_CHECK_NO_RET(on_screen(h, hydra::app::kBestAllZeroLabel));
    IM_CHECK_NO_RET(!on_screen(h, "0 ms limit"));
    IM_CHECK_NO_RET(!on_screen(h, "hardest squeeze"));
    // Those three are the only headings: these two never show.
    IM_CHECK_NO_RET(!on_screen(h, "Optimal Path"));
    IM_CHECK_NO_RET(!on_screen(h, "More Paths"));

    IM_CHECK_NO_RET(h.app->details_ui.selected_path == &rec.best_path());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act2");  // a row open on this path
    ctx->Yield(2);
    IM_CHECK_NO_RET(only_row_open(h.app->details_ui.paths_tab.ui(), 1));
    if (ctx->IsError()) return;
    ctx->ItemClick(path_button_ref(within).c_str());
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->details_ui.selected_path == list.buttons[within].path);
    // A new path opens with every row closed, whatever the last one had open.
    {
        const std::vector<char>& open = h.app->details_ui.paths_tab.ui().act_open;
        IM_CHECK_NO_RET(std::all_of(open.begin(), open.end(), [](char c) { return c == 0; }));
    }
    if (ctx->IsError()) return;
    ctx->ItemClick(path_button_ref(allzero).c_str());
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->details_ui.selected_path == list.buttons[allzero].path);

    // A closed fold hides its paths and nothing else; opening it brings them
    // back. The fold is the first Within score's.
    const std::string fold = list.buttons[within].fold;
    IM_CHECK_NO_RET(!fold.empty());
    if (fold.empty()) return;
    auto in_fold = [&](size_t i) {
        return list.buttons[i].group == Group::Within && list.buttons[i].fold == fold;
    };
    // A title another shown button's title contains stays on screen with the
    // fold closed, so only the others are looked for.
    auto title_elsewhere = [&](size_t i) {
        for (size_t j = 0; j < list.buttons.size(); ++j)
            if (!in_fold(j) && list.buttons[j].title.find(list.buttons[i].title) != std::string::npos)
                return true;
        return false;
    };
    const std::string fold_ref = "**/" + fold + "##fold";
    if (ctx->IsError()) return;
    ctx->ItemClick(fold_ref.c_str());
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, fold));
    for (size_t i = 0; i < list.buttons.size(); ++i) {
        if (!in_fold(i))
            IM_CHECK_NO_RET(on_screen(h, list.buttons[i].title));
        else if (!title_elsewhere(i))
            IM_CHECK_NO_RET(!on_screen(h, list.buttons[i].title));
    }
    if (ctx->IsError()) return;
    ctx->ItemClick(fold_ref.c_str());
    ctx->Yield(2);
    for (size_t i = 0; i < list.buttons.size(); ++i)
        if (in_fold(i)) IM_CHECK_NO_RET(on_screen(h, list.buttons[i].title));
}

// One timeline mark as the Paths tab last drew it: where its gold bar sits,
// and whether an orange or a grey stroke is drawn around it.
struct DrawnMark {
    float x = 0.0f;
    float y = 0.0f;  // the middle of the gold bar, for hovering it
    bool orange = false;
    bool grey = false;
};

// The timeline's marks, read from the vertices the Paths tab drew last frame,
// left to right. The strip is the only gold above the first activation row in
// the details column, so its gold vertices give each mark's place; a stroke
// counts as the mark's when it sits within `reach` of it.
std::vector<DrawnMark> drawn_marks(ImGuiTestContext* ctx) {
    std::vector<DrawnMark> marks;
    ImGuiWindow* details = window_named("##pathdetails");
    if (!details) return marks;
    const float row_top = ctx->ItemInfo("**/##act1").RectFull.Min.y;
    const ImU32 gold = ImGui::GetColorU32(hydra::ui::kBestPathColor);
    const ImU32 orange = ImGui::GetColorU32(hydra::ui::kWarningColor);
    const ImU32 grey = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const ImVector<ImDrawVert>& vtx = details->DrawList->VtxBuffer;
    const float reach = hydra::ui::px(6.0f);
    float top = FLT_MAX, bottom = -FLT_MAX;
    std::vector<float> xs;
    for (const ImDrawVert& v : vtx) {
        if (v.col != gold || v.pos.y >= row_top) continue;
        top = (std::min)(top, v.pos.y);
        bottom = (std::max)(bottom, v.pos.y);
        xs.push_back(v.pos.x);
    }
    std::sort(xs.begin(), xs.end());
    // One mark per cluster of gold, at the middle of its left and right edge.
    float left = 0.0f, right = 0.0f;
    for (size_t i = 0; i < xs.size(); ++i) {
        if (i == 0 || xs[i] - right > reach) {
            if (i > 0) marks.push_back({(left + right) * 0.5f});
            left = xs[i];
        }
        right = xs[i];
    }
    if (!xs.empty()) marks.push_back({(left + right) * 0.5f});
    for (DrawnMark& m : marks) {
        m.y = (top + bottom) * 0.5f;
        for (const ImDrawVert& v : vtx) {
            if (v.pos.y < top - reach || v.pos.y > bottom + reach) continue;
            if (std::fabs(v.pos.x - m.x) > reach) continue;
            if (v.col == orange) m.orange = true;
            if (v.col == grey) m.grey = true;
        }
    }
    return marks;
}

// The open record's activation rows, as the Paths tab last built and drew
// them (PathsTabCache::built_details). The test never calls details() itself:
// a call with any input the tab's differs from rebuilds the view, and the
// tab's next frame rebuilds it back, so a reference held across a frame
// would point at freed rows. Read it after a frame has drawn what the caller
// set up; before the tab has drawn any, it fails the check and is empty.
const hydra::app::ActivationsView& shown_activations(hydra::ui::AppState& app) {
    static const hydra::app::ActivationsView kNoneDrawn;
    const hydra::app::PathsTabCache::Details* d = app.details_ui.paths_tab.built_details();
    IM_CHECK_NO_RET(d != nullptr);
    return d ? d->activations : kNoneDrawn;
}

// The outline a timeline mark is drawn with.
enum class Outline { None, Orange, Grey };

// The outline each activation's mark should have, from the engine's badges on
// its row (app::activation_badges): none without a badge, orange when any
// badge is a warning, grey otherwise.
std::vector<Outline> badge_outlines(const hydra::app::ActivationsView& view) {
    std::vector<Outline> out;
    for (const hydra::app::ActivationRowView& a : view.acts) {
        bool warn = false;
        for (const hydra::app::ActivationBadge& b : a.badges) warn = warn || b.warn;
        out.push_back(a.badges.empty() ? Outline::None : warn ? Outline::Orange : Outline::Grey);
    }
    return out;
}

// Each mark's drawn outline, against the outline its activation's badges
// call for (badge_outlines), one per activation in order.
void check_marks(ImGuiTestContext* ctx, hydra::ui::AppState& app) {
    const hydra::app::ActivationsView& view = shown_activations(app);
    const std::vector<Outline> expected = badge_outlines(view);
    const std::vector<DrawnMark> marks = drawn_marks(ctx);
    IM_CHECK_EQ_NO_RET(marks.size(), expected.size());
    if (marks.size() != expected.size() || view.acts.size() != expected.size()) return;
    // Every mark is logged before any check, so a failure shows them all.
    for (size_t i = 0; i < marks.size(); ++i) {
        std::string badges;
        for (const hydra::app::ActivationBadge& b : view.acts[i].badges)
            badges += "[" + b.text + (b.warn ? ", orange] " : "] ");
        ctx->LogInfo("mark %d at %.1f: badges %s, orange %d, grey %d", view.acts[i].number,
                     marks[i].x, badges.c_str(), marks[i].orange, marks[i].grey);
    }
    for (size_t i = 0; i < marks.size(); ++i) {
        IM_CHECK_EQ_NO_RET(marks[i].orange, expected[i] == Outline::Orange);
        IM_CHECK_EQ_NO_RET(marks[i].grey, expected[i] == Outline::Grey);
    }
}

// The song length paths-rows hands the open record before checking its
// timeline marks, in ms: an input, since the GUI test library has no audio.
constexpr double kMarksSongLengthMs = 600000.0;

// Whether `view`'s rows hold an outline of kind `o`: a chart's test of the
// marks covers that colour only when one of its rows calls for it.
bool has_outline(const hydra::app::ActivationsView& view, Outline o) {
    const std::vector<Outline> all = badge_outlines(view);
    return std::find(all.begin(), all.end(), o) != all.end();
}

// The activation rows: one line each, all closed at first, one open at a
// time, Expand all and Collapse all, and the summary beside the "Activations"
// heading. Every expected text is the activations view's
// (app::build_activations), which the engine's record fills.
void test_paths_rows(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    // Copies: a longer song length below rebuilds the view.
    const std::vector<hydra::app::ActivationRowView> acts = shown_activations(*h.app).acts;
    IM_CHECK_GE_NO_RET(acts.size(), static_cast<size_t>(2));
    if (acts.size() < 2) return;
    const hydra::app::ActivationRowView& row1 = acts[0];
    IM_CHECK_NO_RET(on_screen(h, "Activations"));
    IM_CHECK_NO_RET(on_screen(h, shown_activations(*h.app).summary));
    IM_CHECK_NO_RET(!on_screen(h, "bars each"));
    for (const hydra::app::ActivationRowView& a : acts) {
        IM_CHECK_NO_RET(on_screen(h, a.measure));
        for (const hydra::app::ActivationBadge& b : a.badges) IM_CHECK_NO_RET(on_screen(h, b.text));
    }
    // Row 1 is Burnout's squeeze out: it has a sentence to show when opened.
    IM_CHECK_NO_RET(!row1.squeeze_sentences.empty());
    if (row1.squeeze_sentences.empty()) return;
    // Every row starts closed: no chord, sentence or backend heading shows.
    // The switch is off, as a fresh app has it, so a sentence is drawn as
    // the view's text with its "(eff. ...)" left out (sentence_runs).
    IM_CHECK_NO_RET(!effective_figures_on(h));
    IM_CHECK_NO_RET(!on_screen(h, row1.chord));
    {
        const std::string text = visible_text(h);
        for (const hydra::app::TextLine& s : row1.squeeze_sentences)
            IM_CHECK_NO_RET(!runs_drawn(text, hydra::app::sentence_runs(s, false), false));
    }
    for (const hydra::app::ActivationRowView& a : acts) IM_CHECK_NO_RET(!on_screen(h, a.backends_label));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Show in Preview >##showact1"));
    // A click opens row 1: its chord, sentences and backend heading show; the
    // other rows stay shut.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act1");
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, row1.chord));
    {
        const std::string text = visible_text(h);
        for (const hydra::app::TextLine& s : row1.squeeze_sentences)
            IM_CHECK_NO_RET(runs_drawn(text, hydra::app::sentence_runs(s, false), false));
    }
    IM_CHECK_NO_RET(on_screen(h, row1.backends_label));
    for (size_t i = 1; i < acts.size(); ++i)
        if (acts[i].backends_label != row1.backends_label)
            IM_CHECK_NO_RET(!on_screen(h, acts[i].backends_label));
    IM_CHECK_NO_RET(!on_screen(h, "SqOut: Note timing"));
    IM_CHECK_NO_RET(!on_screen(h, "Frontend:"));
    // The timeline outlines follow each row's badges; Burnout's squeeze out
    // is a warning, so an orange outline is among them. The open record gets
    // a length as an input: ten minutes, past either chart's last activation.
    h.app->viewed.song_length_ms = kMarksSongLengthMs;
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(has_outline(shown_activations(*h.app), Outline::Orange));
    if (ctx->IsError()) return;
    check_marks(ctx, *h.app);
    // Hovering row 1's mark names the activation and every one of its badges:
    // each of them shows once more than before the hover.
    if (ctx->IsError()) return;
    {
        const std::vector<DrawnMark> marks = drawn_marks(ctx);
        IM_CHECK_NO_RET(!marks.empty());
        if (marks.empty()) return;
        std::vector<std::string> named = {row1.measure};
        for (const hydra::app::ActivationBadge& b : row1.badges) named.push_back(b.text);
        std::vector<size_t> before;
        for (const std::string& s : named) before.push_back(count_on_screen(h, s));
        if (ctx->IsError()) return;
        ctx->MouseMoveToPos(ImVec2(marks[0].x, marks[0].y));
        ctx->Yield(2);
        for (size_t k = 0; k < named.size(); ++k)
            IM_CHECK_GT_NO_RET(count_on_screen(h, named[k]), before[k]);
    }

    // "Show in Preview" asks the Preview for activation 1 (the Preview tab
    // reads preview_jump) and switches to the Preview tab, which starts the
    // Preview.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Show in Preview >##showact1");
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().preview_jump == std::optional<size_t>(0));
    if (ctx->IsError()) return;
    IM_CHECK(wait_until(ctx, [&] { return h.app->preview && h.app->preview->active(); }, 10));
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->preview->loading(); }, 120));
    h.app->details_ui.paths_tab.ui().preview_jump.reset();
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Paths");
    ctx->Yield(2);

    // Row 2 opens and row 1 closes. The two headings are told apart only
    // where their texts differ.
    const hydra::app::ActivationRowView& row2 = acts[1];
    const bool labels_differ = row2.backends_label != row1.backends_label;
    ctx->ItemClick("**/##act2");  // opens row 2, closes row 1
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, row2.backends_label));
    if (labels_differ) IM_CHECK_NO_RET(!on_screen(h, row1.backends_label));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act2");  // closes it again
    ctx->Yield(2);
    IM_CHECK_NO_RET(!on_screen(h, row2.backends_label));

    if (ctx->IsError()) return;
    ctx->ItemClick("**/Expand all");
    ctx->Yield(2);
    for (const hydra::app::ActivationRowView& a : acts) IM_CHECK_NO_RET(on_screen(h, a.backends_label));
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().all_open());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Collapse all");
    ctx->Yield(2);
    for (const hydra::app::ActivationRowView& a : acts) IM_CHECK_NO_RET(!on_screen(h, a.backends_label));

    // Beg (Evans Blue): its optimal path has timing badges that are no
    // warning, so a grey outline is among its marks.
    if (ctx->IsError()) return;
    open_titled(ctx, "evans blue", "Beg");
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    h.app->viewed.song_length_ms = kMarksSongLengthMs;
    ctx->Yield(2);
    const hydra::app::ActivationsView& beg = shown_activations(*h.app);
    IM_CHECK_NO_RET(has_outline(beg, Outline::Grey));
    if (ctx->IsError()) return;
    check_marks(ctx, *h.app);
    for (const hydra::app::ActivationRowView& a : beg.acts)
        for (const hydra::app::ActivationBadge& b : a.badges) IM_CHECK_NO_RET(on_screen(h, b.text));
}

// The Rating cell of activation 1's squeezed-out row that costs points, the
// one row build_activations warn-colours, as the tab draws it with the
// Effective figures switch off: the view's Rating with its "(eff. ...)" left
// out (rating_runs). Empty when the row has no such row.
std::vector<hydra::app::InkRun> costly_sqout_rating(hydra::ui::AppState& app) {
    const hydra::app::ActivationsView& view = shown_activations(app);
    if (view.acts.empty()) return {};
    for (const hydra::app::BackendRowView& row : view.acts[0].backends)
        if (row.warn) return hydra::app::rating_runs(row, false);
    return {};
}

// Checks activation 1's backend table is shut with the squeezed-out Rating
// gone (`sqout_drawn` says whether it is drawn), clicks the table's fold and
// checks it is open with the Rating back. False when the test must stop
// there; a failed check that lets the test go on still returns true.
bool backends_shut_then_reopened(ImGuiTestContext* ctx, const std::function<bool()>& sqout_drawn) {
    Harness& h = harness(ctx);
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().backends_open[0] == 0);
    IM_CHECK_NO_RET(!sqout_drawn());
    if (ctx->IsError()) return false;
    ctx->ItemClick("**/Backend timings##act1");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().backends_open[0] == 1);
    IM_CHECK_NO_RET(sqout_drawn());
    return true;
}

// The backend table folds per activation, and the Backend limit on the Paths
// tab hides rows from it. Every expected text is the activations view's. The
// test leaves the Effective figures switch off, as a fresh app has it.
void test_paths_backend_timings(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    IM_CHECK_NO_RET(!effective_figures_on(h));
    // Burnout's activation 1 squeezes out a row that costs points.
    const std::vector<hydra::app::InkRun> sqout = costly_sqout_rating(*h.app);
    IM_CHECK_NO_RET(!sqout.empty());
    if (sqout.empty()) return;
    // Whether that Rating is drawn, as the switch off draws it.
    auto sqout_drawn = [&] { return runs_drawn(visible_text(h), sqout, false); };
    const std::string label_all = shown_activations(*h.app).acts[0].backends_label;
    const size_t rows_all = shown_activations(*h.app).acts[0].backends.size();
    // Row 1 opens with its backend table open; its fold closes, reopens and
    // closes it, and the table stays closed when the row is shut and reopened.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act1");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().backends_open[0] == 1);
    IM_CHECK_NO_RET(on_screen(h, label_all));  // the fold's heading
    IM_CHECK_NO_RET(sqout_drawn());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Backend timings##act1");
    ctx->Yield(2);
    if (!backends_shut_then_reopened(ctx, sqout_drawn)) return;
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Backend timings##act1");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().backends_open[0] == 0);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act1");  // shut the row, then open it again
    ctx->Yield(2);
    ctx->ItemClick("**/##act1");
    ctx->Yield(2);
    // Still shut after the row reopens. The rest of this test reads the
    // table, so it opens again.
    if (!backends_shut_then_reopened(ctx, sqout_drawn)) return;
    // The table has no explanation paragraph above it.
    IM_CHECK_NO_RET(!on_screen(h, "Timing is how far each note sits"));

    // Off by default, at the default limit Settings holds, and the number box
    // is inert until it is ticked.
    IM_CHECK_NO_RET(!h.app->settings.backendlimit_enabled);
    IM_CHECK_EQ_NO_RET(h.app->settings.backendlimit_value, hydra::app::Settings{}.backendlimit_value);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##backendlimitvalue").ItemFlags & ImGuiItemFlags_Disabled) != 0);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Hide backend rows beyond##backendlimit");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.backendlimit_enabled; }, 5));
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).backendlimit_enabled);

    // At 30 ms Burnout's rows far from the SP end go and the squeezed-out row
    // stays. The heading and the line under the table say what was hidden,
    // as build_activations words it from the rows it hid.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##backendlimitvalue", 30);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.backendlimit_value == 30; }, 5));
    IM_CHECK_EQ_NO_RET(hydra::app::Settings::load_file(h.ini_path).backendlimit_value, 30);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    std::string hidden_line;
    {
        const hydra::app::ActivationRowView& limited = shown_activations(*h.app).acts[0];
        hidden_line = limited.backends_hidden_line;
        IM_CHECK_NO_RET(!hidden_line.empty());
        IM_CHECK_LT_NO_RET(limited.backends.size(), rows_all);
        IM_CHECK_NO_RET(on_screen(h, limited.backends_label));
        IM_CHECK_NO_RET(on_screen(h, hidden_line));
    }
    IM_CHECK_STR_EQ_NO_RET(describe_runs(costly_sqout_rating(*h.app)).c_str(), describe_runs(sqout).c_str());
    IM_CHECK_NO_RET(sqout_drawn());

    // The limit reaches the engine's whole squeeze window (kSqueezeWindowMs)
    // and no further: the box clamps a larger value as Settings::clamp does,
    // back to the window.
    const int window = static_cast<int>(hydra::kSqueezeWindowMs);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##backendlimitvalue", window);
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(h.app->settings.backendlimit_value, window);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##backendlimitvalue", window + 100);
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(hydra::app::Settings::clamp(&hydra::app::Settings::backendlimit_value, window + 100),
                window);
    IM_CHECK_EQ_NO_RET(h.app->settings.backendlimit_value, window);

    // Display only: the record is still the analyzed one. Unticking restores
    // every row and persists too.
    IM_CHECK_NO_RET(h.app->viewed.ready());
    // the backend limit never re-analyzes
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::View));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Hide backend rows beyond##backendlimit");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.backendlimit_enabled; }, 5));
    IM_CHECK_NO_RET(!hydra::app::Settings::load_file(h.ini_path).backendlimit_enabled);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(shown_activations(*h.app).acts[0].backends.size(), rows_all);
    IM_CHECK_NO_RET(on_screen(h, label_all));
    IM_CHECK_NO_RET(!on_screen(h, hidden_line));
}

// The two folds under the list, and Copy path with its "Copied!" flash.
void test_paths_folds_copy(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    FakeClipboard clipboard;

    // Both folds start open; a click closes each and another reopens it.
    // Burnout's record has a multiplier squeeze, so its fold has rows; the
    // texts are the squeeze views the tab drew (app::build_multsqueezes' form).
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().mult_open);
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().breakdown_open);
    const hydra::app::PathsTabCache::Details* built = h.app->details_ui.paths_tab.built_details();
    IM_CHECK_NO_RET(built != nullptr && !built->squeezes.empty());
    if (built == nullptr || built->squeezes.empty()) return;
    const std::vector<hydra::app::MultSqueezeView> squeezes = built->squeezes;
    // beside the Multiplier squeeze fold, which has squeezes to unfold, so it
    // is a fold and not plain text
    IM_CHECK_NO_RET(on_screen(h, "\xC2\xB7 " + hydra::app::multsqueeze_summary(squeezes)));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Multiplier squeeze##mult"));
    for (const hydra::app::MultSqueezeView& sq : squeezes) {
        IM_CHECK_NO_RET(on_screen(h, sq.label));
        IM_CHECK_NO_RET(on_screen(h, sq.howto));
    }
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Multiplier squeeze##mult");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!on_screen(h, squeezes[0].howto));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Multiplier squeeze##mult");
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, squeezes[0].howto));

    IM_CHECK_NO_RET(on_screen(h, "Total Score:"));
    IM_CHECK_NO_RET(on_screen(h, std::string(hydra::app::kAverageMultiplierLabel) + ":"));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Score breakdown##breakdown");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!on_screen(h, "Total Score:"));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Score breakdown##breakdown");
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, "Total Score:"));

    IM_CHECK_NO_RET(!on_screen(h, "Copied!"));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Copy path");
    ctx->Yield(2);
    const hydra::HydraRecord& rec = *h.app->viewed.record;
    IM_CHECK_STR_EQ_NO_RET(FakeClipboard::text().c_str(),
                    rec.best_path().pathstring_verbose(rec.multsqueezes).c_str());
    IM_CHECK_NO_RET(on_screen(h, "Copied!"));

    // Ctrl+C goes through the same call: it copies again and still flashes.
    FakeClipboard::text().clear();
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_C);
    ctx->Yield(2);
    IM_CHECK_STR_EQ_NO_RET(FakeClipboard::text().c_str(),
                    rec.best_path().pathstring_verbose(rec.multsqueezes).c_str());
    IM_CHECK_NO_RET(on_screen(h, "Copied!"));

    // The folds keep the user's last choice on the next song: closed here,
    // still closed there.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Multiplier squeeze##mult");
    ctx->ItemClick("**/Score breakdown##breakdown");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!h.app->details_ui.paths_tab.ui().mult_open);
    IM_CHECK_NO_RET(!h.app->details_ui.paths_tab.ui().breakdown_open);
    const int burnout_generation = h.app->record_generation.n;
    if (ctx->IsError()) return;
    open_titled(ctx, "tapestry", "Tapestry of the Starless Abstract (Shortened)");
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    // Another song's analysis has landed: the open record is a new one.
    IM_CHECK_NO_RET(h.app->record_generation.n != burnout_generation);
    IM_CHECK_NO_RET(h.app->viewed.ready());
    IM_CHECK_NO_RET(!h.app->details_ui.paths_tab.ui().mult_open);
    IM_CHECK_NO_RET(!h.app->details_ui.paths_tab.ui().breakdown_open);
    IM_CHECK_NO_RET(!on_screen(h, "Total Score:"));
    // The Multiplier squeeze heading is a fold only when the song has
    // squeezes; with none it is plain text that says "none" once.
    const hydra::app::PathsTabCache::Details* tap = h.app->details_ui.paths_tab.built_details();
    IM_CHECK_NO_RET(tap != nullptr);
    if (tap == nullptr) return;
    if (ctx->IsError()) return;
    IM_CHECK_EQ_NO_RET(ctx->ItemExists("**/Multiplier squeeze##mult"), !tap->squeezes.empty());
    IM_CHECK_NO_RET(on_screen(h, "\xC2\xB7 " + hydra::app::multsqueeze_summary(tap->squeezes)));
}

// Every squeezed-out backend row on Tapestry's optimal path, against the
// engine's own answer for it: a row the engine does not count
// (core::counted_without_squeeze) costs nothing, so it is not warn-coloured,
// and its Rating starts with the engine's word for it (summarystr, which adds
// the "(uncounted)" tag); a counted one is warn-coloured. Each row's Rating and
// each squeeze sentence is on screen. The path has at least one uncounted
// squeezed-out row, the case this test is for.
void test_paths_uncounted(ImGuiTestContext* ctx) {
    static const char* kTitle = "Tapestry of the Starless Abstract (Shortened)";
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_titled(ctx, "tapestry", kTitle);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    // The switch is off, as a fresh app has it.
    IM_CHECK_NO_RET(!effective_figures_on(h));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Expand all");
    ctx->Yield(2);
    // With no backend limit every rated row is shown, in the engine's order.
    IM_CHECK_NO_RET(!h.app->settings.backend_limit().has_value());
    const hydra::Path* path = h.app->details_ui.selected_path;
    IM_CHECK_NO_RET(path != nullptr);
    if (path == nullptr) return;
    const double leeway = h.app->settings.rules.backend_leeway_ms;
    const hydra::app::ActivationsView& view = shown_activations(*h.app);
    const hydra::ActivationWalk acts = path->walk_activations();
    IM_CHECK_EQ_NO_RET(acts.size(), view.acts.size());
    if (acts.size() != view.acts.size()) return;
    // Every opened row shows its backend table with no further click.
    size_t uncounted = 0;
    for (size_t i = 0; i < acts.size(); ++i) {
        const hydra::ActivationRating rate = hydra::rate_activation(acts[i], leeway);
        const hydra::app::ActivationRowView& av = view.acts[i];
        IM_CHECK_EQ_NO_RET(av.backends.size(), rate.backends.size());
        if (av.backends.size() != rate.backends.size()) return;
        for (size_t r = 0; r < rate.backends.size(); ++r) {
            const hydra::BackendRating& br = rate.backends[r];
            if (!br.squeezed_out) continue;
            const bool counted = hydra::core::counted_without_squeeze(br.row.offset(), leeway);
            const hydra::app::BackendRowView& row = av.backends[r];
            const std::string& rating = hydra::app::BackendRowViewTestDoor::rating(row);
            const std::string word = br.row.summarystr(true, br.note.effective_ms, leeway);
            ctx->LogInfo("activation %d squeezed-out row: counted %d, rating \"%s\"", av.number,
                         counted, rating.c_str());
            IM_CHECK_EQ_NO_RET(rating.rfind(word, 0), static_cast<size_t>(0));
            IM_CHECK_EQ_NO_RET(row.warn, counted);
            // With the switch off the Rating is drawn with its "(eff. ...)"
            // left out (rating_runs); the engine's word still starts it.
            const std::vector<hydra::app::InkRun> drawn = hydra::app::rating_runs(row, false);
            IM_CHECK_NO_RET(!drawn.empty() && drawn[0].text.rfind(word, 0) == 0);
            IM_CHECK_NO_RET(runs_drawn(visible_text(h), drawn, false));
            if (!counted) ++uncounted;
        }
        const std::string text = visible_text(h);
        for (const hydra::app::TextLine& s : av.squeeze_sentences)
            IM_CHECK_NO_RET(runs_drawn(text, hydra::app::sentence_runs(s, false), false));
    }
    IM_CHECK_GT_NO_RET(uncounted, static_cast<size_t>(0));
    IM_CHECK_NO_RET(!on_screen(h, "costs no points"));
    IM_CHECK_NO_RET(!on_screen(h, "banks for later"));
}

// At the panel's narrowest the Paths tab still fits: with every row, every
// backend table, both folds under the rows and "Copied!" showing, nothing in
// the right column runs past its edge, and the path list keeps at least
// kMinPathListW (Burnout's optimal row, with its timing beside it, is a little
// wider than that).
void test_paths_fit_narrow(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    // Copy path writes the system clipboard, as it does for the player.
    KeptClipboardText kept_clipboard;
    hydra::ui::remember_library_share(0.99f);  // the library as wide as it goes
    h.app->library_ui.panel_was_open = false;   // the split sets its width next frame
    ctx->Yield(3);
    ImGuiWindow* panel = ctx->WindowInfo("//Hydra/##songpanel").Window;
    IM_CHECK_FLOAT_NEAR_EQ(panel->Size.x, hydra::ui::px(hydra::ui::kMinSongPanelW), 1.0f);

    ctx->ItemClick("**/Expand all");  // every row
    ctx->Yield(1);
    open_paths_folds(ctx);  // every backend table and both folds
    {
        // How much the switch adds to the tab here; logged, so a run shows
        // whether the switch-on half below drew any effective figure.
        const hydra::app::PathsTabCache::Details* d = h.app->details_ui.paths_tab.built_details();
        int holding = 0;
        if (d)
            for (const hydra::app::ActivationRowView& a : d->activations.acts)
                holding += holds_effective_figure(a) ? 1 : 0;
        ctx->LogInfo("%d activations hold an effective figure", holding);
    }
    // The rule holds with the Effective figures switch off, as a fresh app has
    // it, and again with it on, when the Effective lines, the scale lines and
    // every "(eff. ...)" are drawn too. Fails if either state runs past the
    // column's edge, the switch and Expand all on the heading's line among it.
    IM_CHECK_NO_RET(!effective_figures_on(h));
    for (const bool on : {false, true}) {
        if (ctx->IsError()) return;
        if (!set_effective_switch(ctx, on)) return;
        ctx->ItemClick("**/Copy path");
        ctx->Yield(2);
        // The flash is up: Copy path started it, and it lasts kCopiedSeconds.
        const double copied_at = h.app->details_ui.copied_at;
        IM_CHECK_GE_NO_RET(copied_at, 0.0);
        IM_CHECK_LT_NO_RET(ImGui::GetTime() - copied_at, hydra::ui::AppState::kCopiedSeconds);
        ImGuiWindow* details = window_named("##pathdetails");
        ImGuiWindow* list = window_named("##pathlist");
        IM_CHECK_NO_RET(details != nullptr && list != nullptr);
        if (ctx->IsError()) return;
        ctx->LogInfo("switch %s: details content %.1f in %.1f", on ? "on" : "off",
                     details->ContentSize.x, details->ContentRegionRect.GetWidth());
        IM_CHECK_LE_NO_RET(details->ContentSize.x, details->ContentRegionRect.GetWidth() + 0.5f);
        IM_CHECK_GE_NO_RET(list->Size.x, hydra::ui::px(hydra::ui::kMinPathListW) - 0.5f);
    }
}

// The scratch library's longest path (9 activations): the path list takes at
// most its share of the tab, the activations get the rest, and nothing in
// either column runs past its edge (a long title wraps instead).
void test_paths_long_path(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_titled(ctx, "spiraling void", "The Spiraling Void");
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    ctx->ItemClick("**/##act1");  // row 1 with its backend table, and both folds
    ctx->Yield(2);
    open_paths_folds(ctx);
    for (float share : {0.01f, 0.99f}) {  // the widest panel, then the narrowest
        if (ctx->IsError()) return;
        hydra::ui::remember_library_share(share);
        h.app->library_ui.panel_was_open = false;
        ctx->Yield(3);
        ImGuiWindow* list = window_named("##pathlist");
        ImGuiWindow* details = window_named("##pathdetails");
        IM_CHECK_NO_RET(list != nullptr && details != nullptr);
        if (ctx->IsError()) return;
        const float tab = details->Pos.x + details->Size.x - list->Pos.x;
        IM_CHECK_LE_NO_RET(list->Size.x, (std::max)(hydra::ui::px(hydra::ui::kMinPathListW),
                                             tab * hydra::ui::kMaxPathListShare) + 1.0f);
        IM_CHECK_GE_NO_RET(details->Size.x, hydra::ui::px(hydra::ui::kMinPathDetailsW) - 1.0f);
        IM_CHECK_LE_NO_RET(list->ContentSize.x, list->ContentRegionRect.GetWidth() + 0.5f);
        IM_CHECK_LE_NO_RET(details->ContentSize.x, details->ContentRegionRect.GetWidth() + 0.5f);
    }
}

// How wide `s` is drawn in the Figure role (text_role.h).
float figure_w(const std::string& s) {
    return hydra::ui::text_size(hydra::ui::TextRole::Figure, s.c_str()).x;
}

// The narrowest song panel: the library as wide as it goes.
bool narrowest_panel(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    hydra::ui::remember_library_share(0.99f);
    h.app->library_ui.panel_was_open = false;  // the split sets its width next frame
    ctx->Yield(3);
    ImGuiWindow* panel = ctx->WindowInfo("//Hydra/##songpanel").Window;
    IM_CHECK_RETV(panel != nullptr, false);
    IM_CHECK_RETV(std::fabs(panel->Size.x - hydra::ui::px(hydra::ui::kMinSongPanelW)) <= 1.0f,
                  false);
    return true;
}

// The one backend table drawn this frame: the only four-column table in the
// details column. Null when there is none, or more than one (more than one
// activation row is open).
ImGuiTable* backend_table() {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* details = window_named("##pathdetails");
    if (!details) return nullptr;
    ImGuiTable* found = nullptr;
    for (int n = 0; n < g.Tables.GetMapSize(); ++n) {
        ImGuiTable* t = g.Tables.TryGetMapData(n);
        if (!t || t->ColumnsCount != 4 || t->LastFrameActive < g.FrameCount - 2) continue;
        if (t->OuterWindow != details) continue;
        if (found) return nullptr;
        found = t;
    }
    return found;
}

// The body of test_paths_backend_fit, in switch state `on`, with Burnout's row
// 1 open at the narrowest panel.
void check_backend_fit(ImGuiTestContext* ctx, bool on) {
    Harness& h = harness(ctx);
    const hydra::app::PathsTabCache::Details* d = h.app->details_ui.paths_tab.built_details();
    IM_CHECK_NO_RET(d != nullptr && !d->activations.acts.empty());
    if (ctx->IsError()) return;
    const std::vector<hydra::app::BackendRowView>& rows = d->activations.acts[0].backends;
    // The table's longest Rating line, from the rows the tab drew as the tab
    // draws them in this switch state (rating_runs), each run measured in the
    // Figure role the cells are drawn in.
    auto runs_w = [](const std::vector<hydra::app::InkRun>& runs) {
        float w = 0.0f;
        for (const hydra::app::InkRun& r : runs) w += figure_w(r.text);
        return w;
    };
    std::vector<hydra::app::InkRun> longest;
    int with_figure = 0;
    for (const hydra::app::BackendRowView& r : rows) {
        with_figure += r.rating_eff.empty() ? 0 : 1;
        std::vector<hydra::app::InkRun> runs = hydra::app::rating_runs(r, on);
        if (runs_w(runs) > runs_w(longest)) longest = std::move(runs);
    }
    // Logged, so a run shows whether the switch changes this table at all.
    ctx->LogInfo("%d of %zu Ratings hold an effective figure; longest %s", with_figure,
                 rows.size(), describe_runs(longest).c_str());
    IM_CHECK_NO_RET(!longest.empty());
    IM_CHECK_NO_RET(runs_drawn(visible_text(h), longest, on));
    ImGuiTable* t = backend_table();
    IM_CHECK_NO_RET(t != nullptr);
    if (ctx->IsError()) return;
    // Rating's content never reaches past its cell's right edge.
    const ImGuiTableColumn& rating = t->Columns[3];
    const float content_max = (std::max)(rating.ContentMaxXUnfrozen, rating.ContentMaxXFrozen);
    ctx->LogInfo("rating column %.1f..%.1f, content to %.1f", rating.WorkMinX, rating.WorkMaxX,
                 content_max);
    IM_CHECK_LE_NO_RET(content_max, rating.WorkMaxX + 0.5f);
    // With the switch on the longest line is the view's whole Rating, longer
    // than the cell, the case this test is for, so it did wrap: the cell is
    // narrower than the line. With it off the line is shorter by its figure
    // and may fit, so only the edge check above applies.
    if (on) IM_CHECK_LT_NO_RET(rating.WorkMaxX - rating.WorkMinX, runs_w(longest));
    // The three fixed columns fit their text: no cell runs past its column,
    // and each is as wide as the width rule gives it for the rows the tab
    // drew, its header measured as a Label and its cells in the role the tab
    // draws them in (text_role.h).
    using CellOf = const std::string& (*)(const hydra::app::BackendRowView&);
    struct FixedColumn {
        const char* header;
        hydra::ui::TextRole role;
        CellOf cell;
    };
    using hydra::app::BackendRowViewTestDoor;
    const FixedColumn fixed[] = {
        {"Timing", hydra::ui::TextRole::Figure, &BackendRowViewTestDoor::timing},
        {"Chord", hydra::ui::TextRole::Notation, &BackendRowViewTestDoor::chord},
        {"Points", hydra::ui::TextRole::Figure, &BackendRowViewTestDoor::points}};
    for (int c = 0; c < 3; ++c) {
        const ImGuiTableColumn& col = t->Columns[c];
        IM_CHECK_LE_NO_RET((std::max)(col.ContentMaxXUnfrozen, col.ContentMaxXFrozen), col.WorkMaxX + 0.5f);
        std::vector<hydra::ui::ColumnSpec> spec = {
            {fixed[c].header, false, 0.0f, hydra::ui::measure_in_role(fixed[c].role)}};
        spec[0].header_width_of = hydra::ui::measure_in_role(hydra::ui::TextRole::Label);
        const CellOf cell = fixed[c].cell;
        const float rule_w =
            hydra::ui::place_columns(
                hydra::ui::measure_widths(spec, rows.size(),
                                          [&](size_t r, size_t) { return cell(rows[r]); }),
                spec, hydra::ui::TableRoom{})
                .widths[0];
        ctx->LogInfo("column %s drawn %.1f, rule %.1f", fixed[c].header, col.WidthGiven, rule_w);
        IM_CHECK_EQ_NO_RET(col.WidthGiven, rule_w);
    }
    // And the table stays inside the details column.
    ImGuiWindow* details = window_named("##pathdetails");
    IM_CHECK_LE_NO_RET(details->ContentSize.x, details->ContentRegionRect.GetWidth() + 0.5f);
    ctx->LogInfo("fixed widths %.1f %.1f %.1f", t->Columns[0].WidthGiven, t->Columns[1].WidthGiven,
                 t->Columns[2].WidthGiven);
}

// At the narrowest panel, Burnout's first backend table: Timing, Chord and
// Points are as wide as their text, and the table's longest Rating line wraps
// inside its Rating cell instead of running past it (check_backend_fit). It
// holds with the Effective figures switch off, as a fresh app has it, and
// again with it on.
void test_paths_backend_fit(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    if (!narrowest_panel(ctx)) return;
    ctx->ItemClick("**/##act1");  // row 1 alone, so its table is the only one
    ctx->Yield(3);
    IM_CHECK_NO_RET(!effective_figures_on(h));
    for (const bool on : {false, true}) {
        if (ctx->IsError()) return;
        if (!set_effective_switch(ctx, on)) return;
        ctx->Yield(3);
        ctx->LogInfo("switch %s", on ? "on" : "off");
        check_backend_fit(ctx, on);
        if (ctx->IsError()) return;
    }
}

// The pills the Paths tab drew last frame inside `band` (one row's rect), in
// the window whose name holds `window`, read from the vertices of their fill
// colour `fill` (the shared pill's unless the caller looks for a Dynamic Hit
// Window tag's): each pill's rect, left to right and top to bottom. Pills are
// the only shapes in the shared fill on a row. A timing box's own background
// is that colour too, so in a box the caller tells it from a pill.
std::vector<ImRect> drawn_pills(const ImRect& band, const char* window = "##pathdetails",
                                ImU32 fill = hydra::ui::pill_u32(hydra::ui::kPillFill)) {
    std::vector<ImRect> pills;
    ImGuiWindow* details = window_named(window);
    if (!details) return pills;
    // A filled rounded rect is one run of vertices, its anti-aliased fringe
    // interleaved in the same colour at zero alpha; a vertex of any other
    // colour ends the run.
    const ImU32 fringe = fill & ~IM_COL32_A_MASK;
    ImRect cur;
    bool open = false;
    for (const ImDrawVert& v : details->DrawList->VtxBuffer) {
        if (open && v.col == fringe) continue;
        const bool in = v.col == fill && band.Contains(v.pos);
        if (in) {
            if (!open) cur = ImRect(v.pos, v.pos);
            cur.Add(v.pos);
            open = true;
        } else if (open) {
            pills.push_back(cur);
            open = false;
        }
    }
    if (open) pills.push_back(cur);
    return pills;
}

// How much narrower a drawn_pills rect is than the pill it fills: the solid
// vertices of an anti-aliased fill sit half a fringe inside each edge
// (ImDrawList::AddConvexPolyFilled), so one fringe across the width.
float drawn_pill_inset() {
    ImGuiWindow* details = window_named("##pathdetails");
    if (!details) return 0.0f;
    const ImDrawList* dl = details->DrawList;
    if (!(dl->Flags & ImDrawListFlags_AntiAliasedFill)) return 0.0f;
    return dl->_FringeScale;
}

// Every glyph drawn inside `band` comes from the Figure role's font (the mono
// font, D257): each character of `texts` was drawn with that font's glyph and
// none with the Prose font's. A glyph is told by its place in the font atlas,
// the uv of its top-left vertex.
bool row_text_all_mono(ImGuiTestContext* ctx, const ImRect& band,
                       const std::vector<std::string>& texts) {
    ImGuiWindow* details = window_named("##pathdetails");
    if (!details) return false;
    const float size = drawn_font_size();
    ImFontBaked* mono = hydra::ui::font_for(hydra::ui::TextRole::Figure).font->GetFontBaked(size);
    ImFontBaked* main_baked =
        hydra::ui::font_for(hydra::ui::TextRole::Prose).font->GetFontBaked(size);
    auto drawn = [&](const ImFontGlyph* g) {
        for (const ImDrawVert& v : details->DrawList->VtxBuffer)
            if (band.Contains(v.pos) && v.uv.x == g->U0 && v.uv.y == g->V0) return true;
        return false;
    };
    bool ok = true;
    for (const std::string& t : texts) {
        for (const char c : t) {
            if (c == ' ') continue;
            const ImWchar code = static_cast<unsigned char>(c);
            const ImFontGlyph* m = mono->FindGlyph(code);
            const ImFontGlyph* d = main_baked->FindGlyph(code);
            if (!m || !drawn(m) || (d && drawn(d))) {
                ctx->LogInfo("'%c' of \"%s\" is not drawn in the mono font alone", c, t.c_str());
                ok = false;
            }
        }
    }
    return ok;
}

// The activation rows at the narrowest panel: the measure, the bars and the
// badges never overlap, on Burnout's own rows and on the longest pieces real
// charts have (an 11-character measure, a two-digit bar count) and the
// longest badge a row can show (longest_activation_badge). Every piece of a
// row is drawn and measured in the mono font (D257).
void test_paths_row_layout(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    if (!narrowest_panel(ctx)) return;
    const float row_w = ctx->ItemInfo("**/##act1").RectFull.GetWidth();
    IM_CHECK_GT_NO_RET(row_w, 0.0f);
    const float scale = hydra::ui::px(1.0f);
    const float gap = hydra::ui::px(hydra::ui::kRowBarsGap);
    // The row is one Figure scope: its layout measures (figure_w) and gets its
    // line height in that role.
    float line = 0.0f;
    {
        hydra::ui::ScopedFont font(hydra::ui::TextRole::Figure);
        line = ImGui::GetTextLineHeight();
    }

    // Every pill is sized for the longest badge, as the Paths tab sizes it.
    const std::string longest = hydra::app::longest_activation_badge();
    const float pill_text_w = figure_w(longest);

    // Leaves the layout in `l`, so a caller can see where the badges went
    // (the lambda returns nothing: its _NO_RET comparison checks hold a plain
    // `return;`, so a value cannot come back through it).
    hydra::ui::ActivationRowLayout l;
    // `tags` runs entry for entry with `badges`: each badge's tag text, unset
    // when it has none.
    auto check = [&](const std::string& widest_measure, const std::string& measure,
                     const std::string& bars, const std::vector<std::string>& badges,
                     const std::vector<std::optional<std::string>>& tags = {}) {
        std::vector<float> badge_ws;
        for (const std::string& b : badges) badge_ws.push_back(figure_w(b));
        std::vector<std::optional<float>> tag_ws;
        for (const std::optional<std::string>& t : tags)
            tag_ws.push_back(t ? std::optional<float>(figure_w(*t)) : std::nullopt);
        l = hydra::ui::activation_row_layout(figure_w(widest_measure), figure_w(bars), badge_ws,
                                             pill_text_w, row_w, line, scale, tag_ws);
        const float measure_end = l.measure_x + figure_w(measure);
        const float bars_end = l.bars_x + figure_w(bars);
        ctx->LogInfo("measure %s ends %.1f, bars at %.1f..%.1f, %d badges, pill from %.1f, "
                     "%d lines under the measure (row %.1f)",
                     measure.c_str(), measure_end, l.bars_x, bars_end, static_cast<int>(badges.size()),
                     l.badge_pill_min, l.badge_lines, row_w);
        IM_CHECK_LE_NO_RET(measure_end + gap, l.bars_x + 0.01f);
        IM_CHECK_GE_NO_RET(l.bars_x, hydra::ui::px(hydra::ui::kRowMinBarsX));
        // On the row's own line the pills start after the bars end.
        if (!badges.empty() && l.badge_lines == 0) IM_CHECK_LT_NO_RET(bars_end, l.badge_pill_min);
    };
    auto texts = [](const hydra::app::ActivationRowView& a) {
        std::vector<std::string> out;
        for (const hydra::app::ActivationBadge& b : a.badges) out.push_back(b.text);
        return out;
    };
    auto tags = [](const hydra::app::ActivationRowView& a) {
        std::vector<std::optional<std::string>> out;
        for (const hydra::app::ActivationBadge& b : a.badges)
            out.push_back(b.tag ? std::optional<std::string>(b.tag->text) : std::nullopt);
        return out;
    };
    const hydra::app::ActivationsView& view = shown_activations(*h.app);
    std::string widest;
    for (const hydra::app::ActivationRowView& a : view.acts)
        if (figure_w(a.measure) > figure_w(widest)) widest = a.measure;
    IM_CHECK_NO_RET(!view.acts.empty());
    if (view.acts.empty()) return;
    for (const hydra::app::ActivationRowView& a : view.acts)
        check(widest, a.measure, a.bars, texts(a), tags(a));
    // One, two and three of the longest badge beside the longest pieces. In
    // the mono font even one of them reaches the bars at the narrowest panel,
    // so all three cases go under the measure.
    check("m1024.1.120", "m1024.1.120", "12 bars", {longest});
    check("m1024.1.120", "m1024.1.120", "12 bars", {longest, longest});
    check("m1024.1.120", "m1024.1.120", "12 bars", {longest, longest, longest});
    IM_CHECK_GE_NO_RET(l.badge_lines, 2);  // three don't fit on one line under the measure

    // The drawn row: Burnout's row 1, closed, with its own badges is as tall
    // as the layout makes it with no tags (a closed row draws none,
    // render_activation_row), all in the mono font.
    const ImGuiStyle& style = ImGui::GetStyle();
    {
        const std::vector<char>& open = h.app->details_ui.paths_tab.ui().act_open;
        IM_CHECK_NO_RET(open.empty() || !open[0]);  // every row starts closed
    }
    if (ctx->IsError()) return;
    const ImRect row1_rect = ctx->ItemInfo("**/##act1").RectFull;
    const float row1_h = row1_rect.GetHeight();
    check(widest, view.acts[0].measure, view.acts[0].bars, texts(view.acts[0]));
    // The drawn row is as tall as the layout's row; the Selectable's rect
    // reaches half the item spacing past its size on each side.
    IM_CHECK_EQ_NO_RET(row1_h, l.row_h + style.ItemSpacing.y);
    {
        std::vector<std::string> pieces = texts(view.acts[0]);
        pieces.push_back(std::to_string(view.acts[0].number));
        pieces.push_back(view.acts[0].notation);
        pieces.push_back(view.acts[0].measure);
        pieces.push_back(view.acts[0].bars);
        IM_CHECK_NO_RET(row_text_all_mono(ctx, row1_rect, pieces));
    }
    // Three badges of different lengths, the longest among them, on row 1 of
    // the cached view the tab draws. The scratch library holds no row with
    // three, so the two shorter texts are
    // inputs shaped like an early fill and a squeeze in badge: they stand for
    // a row carrying both beside the longest, and the check reads that the
    // pills share one width. The cache is only rebuilt when its
    // inputs change, so they stay for the frames below and are put back after.
    hydra::app::PathsTabCache::Details* built = const_cast<hydra::app::PathsTabCache::Details*>(
        h.app->details_ui.paths_tab.built_details());
    IM_CHECK_NO_RET(built != nullptr);
    if (!built) return;
    hydra::app::ActivationRowView& row1 = built->activations.acts[0];
    const std::vector<hydra::app::ActivationBadge> kept = row1.badges;
    row1.badges = {hydra::app::ActivationBadge{"early fill 0.0 ms", false},
                   hydra::app::ActivationBadge{longest, false},
                   hydra::app::ActivationBadge{"squeeze in -224.0 ms", false}};
    check(widest, row1.measure, row1.bars, texts(row1));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    const ImRect grown_rect = ctx->ItemInfo("**/##act1").RectFull;
    // The taller row can bring in the list's scroll bar, which narrows every
    // row, so the expected layout is the one at the width the row now has.
    std::vector<float> three_ws;
    for (const std::string& b : texts(row1)) three_ws.push_back(figure_w(b));
    const hydra::ui::ActivationRowLayout three = hydra::ui::activation_row_layout(
        figure_w(widest), figure_w(row1.bars), three_ws, pill_text_w, grown_rect.GetWidth(), line,
        scale);
    const std::vector<ImRect> pills = drawn_pills(grown_rect);
    ctx->LogInfo("row 1 height %.1f with its own badge, %.1f with three (%d lines under the "
                 "measure, %d pills drawn, row %.1f wide, %.1f before)",
                 row1_h, grown_rect.GetHeight(), three.badge_lines, static_cast<int>(pills.size()),
                 grown_rect.GetWidth(), row_w);
    IM_CHECK_GE_NO_RET(three.badge_lines, 1);
    IM_CHECK_EQ_NO_RET(grown_rect.GetHeight(), three.row_h + style.ItemSpacing.y);
    IM_CHECK_EQ(static_cast<int>(pills.size()), 3);
    // The row's top, less the half spacing, to its first line's text is the
    // top padding; the bars' text bottom sits one line below that.
    const float row_top = grown_rect.Min.y + style.ItemSpacing.y * 0.5f;
    const float row_bottom = grown_rect.Max.y - style.ItemSpacing.y * 0.5f;
    const float top_pad = three.text_y;
    const float bars_bottom = row_top + three.text_y + line;
    for (const ImRect& p : pills) {
        ctx->LogInfo("pill %.1f,%.1f .. %.1f,%.1f", p.Min.x, p.Min.y, p.Max.x, p.Max.y);
        // Under the measure, clear of the first line by the top padding, inside
        // the row with that margin below, and no further right than a
        // flush-right pill.
        IM_CHECK_GE_NO_RET(p.Min.x + 0.5f, grown_rect.Min.x + three.measure_x - hydra::ui::px(hydra::ui::kRowBadgePad));
        IM_CHECK_GE_NO_RET(p.Min.y - bars_bottom + 0.5f, top_pad);
        IM_CHECK_GE_NO_RET(row_bottom - p.Max.y + 0.5f, top_pad);
        IM_CHECK_LE_NO_RET(p.Max.x, grown_rect.Max.x - hydra::ui::px(hydra::ui::kRowBadgeRight) +
                                 hydra::ui::px(hydra::ui::kRowBadgePad) + 0.5f);
    }
    // One width: every drawn pill is as wide as the layout's pill, and pills
    // on different lines share both edges.
    const float inset = drawn_pill_inset();
    ctx->LogInfo("row pill width %.3f (longest badge text %.3f), drawn %.3f, fill inset %.3f",
                 three.pill_w, pill_text_w, pills[0].GetWidth(), inset);
    for (const ImRect& p : pills) {
        IM_CHECK_LE_NO_RET(std::fabs(p.GetWidth() - pills[0].GetWidth()), 0.01f);
        IM_CHECK_LE_NO_RET(std::fabs(p.GetWidth() + inset - three.pill_w), 0.01f);
        if (p.Min.y != pills[0].Min.y) {
            IM_CHECK_LE_NO_RET(std::fabs(p.Min.x - pills[0].Min.x), 0.01f);
            IM_CHECK_LE_NO_RET(std::fabs(p.Max.x - pills[0].Max.x), 0.01f);
        }
    }
    // Each badge's text is centred in its pill: the text's middle is the
    // pill's middle. The text's left edge is its first glyph's leftmost vertex
    // less that glyph's offset in the font; its right edge is that plus the
    // text's measured width. ImFont::RenderText floors the text position, so
    // the text may sit up to a pixel left of the exact middle.
    {
        ImGuiWindow* details = window_named("##pathdetails");
        IM_CHECK_NO_RET(details != nullptr);
        if (!details) return;
        ImFontBaked* mono = hydra::ui::font_for(hydra::ui::TextRole::Figure)
                                .font->GetFontBaked(drawn_font_size());
        const ImU32 dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
        for (size_t k = 0; k < pills.size(); ++k) {
            const std::string& t = row1.badges[k].text;
            ImRect band = pills[k];
            band.Expand(inset + 1.0f);
            float xmin = FLT_MAX;
            for (const ImDrawVert& v : details->DrawList->VtxBuffer)
                if (v.col == dim && band.Contains(v.pos)) xmin = (std::min)(xmin, v.pos.x);
            const ImFontGlyph* first = mono->FindGlyph(static_cast<unsigned char>(t[0]));
            IM_CHECK_NO_RET(first != nullptr && xmin != FLT_MAX);
            if (!first || xmin == FLT_MAX) return;
            const float text_x = xmin - first->X0;
            const float text_end = text_x + figure_w(t);
            const float left = text_x - pills[k].Min.x;
            const float right = pills[k].Max.x - text_end;
            ctx->LogInfo("badge \"%s\" text %.2f..%.2f in pill %.2f..%.2f: %.2f left, %.2f right",
                         t.c_str(), text_x, text_end, pills[k].Min.x, pills[k].Max.x, left, right);
            const float off = (text_x + text_end) * 0.5f - pills[k].GetCenter().x;
            IM_CHECK_LE_NO_RET(off, 0.01f);
            IM_CHECK_GE_NO_RET(off, -1.0f);
        }
    }
    row1.badges = kept;
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(ctx->ItemInfo("**/##act1").RectFull.GetHeight(), row1_h);
}

// The GUI test library has no audio, but the click gives Burnout a length
// from its chart, so the timeline places a mark for every activation, each
// inside the song. The click works the length out with its analysis, so no
// other job reads the chart for it, and the length stays as it was while the
// song stays open.
void test_paths_length_from_click(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    if (!open_burnout(ctx)) return;
    hydra::ui::AppState& app = *h.app;
    IM_CHECK_NO_RET(app.viewed.ready());
    IM_CHECK_NO_RET(app.viewed.song_length_ms.has_value());
    if (!app.viewed.song_length_ms) return;
    const double length = *app.viewed.song_length_ms;
    // The length on screen is the owner's (app::analysis_song_length) for the
    // open chart: what the scan read for it and the chart's own notes.
    const std::optional<hydra::store::ChartLibraryEntry>& open = app.open_song_entry();
    IM_CHECK_NO_RET(open.has_value());
    if (!open) return;
    const hydra::Song song =
        hydra::load_songpath(open->notespath, app.settings.reading(), app.settings.rules,
                             app.settings.fill_rule);
    const hydra::store::SongLength owner =
        hydra::app::analysis_song_length(open->timing, open->notespath, song);
    IM_CHECK_NO_RET(owner.ms().has_value());
    if (!owner.ms()) return;
    IM_CHECK_EQ_NO_RET(length, *owner.ms());
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(app).held(JobKind::View));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    // Every activation falls inside the song, so each has its place on the
    // timeline and its own mark.
    const hydra::app::ActivationsView& view = shown_activations(app);
    IM_CHECK_NO_RET(!view.acts.empty());
    for (const hydra::app::ActivationRowView& a : view.acts) {
        IM_CHECK_NO_RET(a.song_fraction.has_value());
        if (!a.song_fraction) return;
        IM_CHECK_GE_NO_RET(*a.song_fraction, 0.0);
        IM_CHECK_LE_NO_RET(*a.song_fraction, 1.0);
    }
    if (ctx->IsError()) return;
    IM_CHECK_EQ_NO_RET(drawn_marks(ctx).size(), view.acts.size());
    const hydra::HydraRecord* record = &*app.viewed.record;

    // Nothing reads it again while the song stays open.
    if (ctx->IsError()) return;
    ctx->Yield(5);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(app).held(JobKind::View));
    IM_CHECK_NO_RET(&*app.viewed.record == record);
    IM_CHECK_NO_RET(app.viewed.song_length_ms == length);
}

// Opens Tapped Out in the app already running and waits for its Paths tab.
bool open_tapped_out(ImGuiTestContext* ctx) {
    open_titled(ctx, "tapped out", "Tapped Out");
    if (ctx->IsError()) return false;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return false;
    ctx->Yield(2);
    return true;
}

// Tapped Out's activation 4 row fits inside its box: the box's content is
// no wider than the box (the box's ##sq<act>_<k> child, its one squeeze).
void check_tapped_out_box_fits() {
    ImGuiWindow* box = window_named("##sq4_0");
    IM_CHECK_NO_RET(box != nullptr);
    if (!box) return;
    IM_CHECK_LE_NO_RET(box->ContentSize.x, box->ContentRegionRect.GetWidth() + 0.5f);
}

// The pieces a Dynamic Hit Window row draws, from the row view the tab drew
// (app::WindowRowView): the label, and each end's word when it has one, its
// window and its chord. The row's tag is drawn on the activation row
// instead (check_row_tags).
std::vector<std::string> window_pieces(const hydra::app::WindowRowView& w) {
    std::vector<std::string> out = {hydra::app::kDynamicHitWindowLabel};
    for (const hydra::app::WindowFigure& f : w.figures)
        out.push_back((f.word.empty() ? std::string() : f.word + " ") + f.figure + " " + f.chord);
    return out;
}

// Where each drawing of Dynamic Hit Window row `w` ends in `text`: each place
// its pieces (window_pieces) run from its label with nothing else between.
std::vector<size_t> window_line_ends(const std::string& text, const hydra::app::WindowRowView& w) {
    const std::vector<std::string> pieces = window_pieces(w);
    std::vector<size_t> ends;
    for (size_t p = text.find(pieces[0]); p != std::string::npos; p = text.find(pieces[0], p + 1))
        if (const size_t end = run_at(text, pieces, p); end != std::string::npos) ends.push_back(end);
    return ends;
}

// Whether `text` draws Dynamic Hit Window row `w`'s Effective line
// (WindowRowView::effective) right under one drawing of the row: its label,
// word and figure, with nothing else before them. False when the view holds
// no Effective line for the row.
bool effective_line_drawn_under(const std::string& text, const hydra::app::WindowRowView& w) {
    if (!w.effective) return false;
    for (const size_t end : window_line_ends(text, w))
        if (run_at(text, {hydra::app::kEffectiveLabel, w.effective->word, w.effective->figure}, end) !=
            std::string::npos)
            return true;
    return false;
}

// Two pill edges or sizes that come to the same pixel can differ by float
// rounding alone. The allowance is the one the row-pill width checks in
// test_paths_row_layout already use for "the same width".
constexpr float kSamePill = 0.01f;

// Every tag of activation row `a`, from the view the tab drew, is on screen
// and drawn under its own badge on the row: a pill in the tag's own fill
// (window_tag_pill), as wide and as tall as the badge's pill, sharing its
// left edge, and starting below the badge's pill, before another pill's
// height has passed. Returns how many tags it checked.
int check_row_tags(ImGuiTestContext* ctx, Harness& h, const hydra::app::ActivationRowView& a) {
    const std::string id = "**/##act" + std::to_string(a.number);
    const ImRect rect = ctx->ItemInfo(id.c_str()).RectFull;
    const std::vector<ImRect> badges = drawn_pills(rect);
    IM_CHECK_RETV(badges.size() == a.badges.size(), 0);
    int checked = 0;
    for (size_t b = 0; b < a.badges.size(); ++b) {
        if (!a.badges[b].tag) continue;
        const hydra::app::BadgeTag& tag = *a.badges[b].tag;
        IM_CHECK_RETV(on_screen(h, tag.text), checked);
        const ImRect& badge = badges[b];
        int under = 0;
        for (const ImRect& t : drawn_pills(rect, "##pathdetails",
                                           hydra::ui::window_tag_pill(tag.is_short).fill)) {
            if (std::fabs(t.Min.x - badge.Min.x) > kSamePill) continue;
            if (t.Min.y <= badge.Max.y || t.Min.y >= badge.Max.y + badge.GetHeight()) continue;
            ++under;
            ctx->LogInfo("badge \"%s\" pill %.1f,%.1f..%.1f,%.1f, tag \"%s\" pill %.1f,%.1f..%.1f,%.1f",
                         a.badges[b].text.c_str(), badge.Min.x, badge.Min.y, badge.Max.x,
                         badge.Max.y, tag.text.c_str(), t.Min.x, t.Min.y, t.Max.x, t.Max.y);
            IM_CHECK_RETV(std::fabs(t.GetWidth() - badge.GetWidth()) <= kSamePill, checked);
            IM_CHECK_RETV(std::fabs(t.GetHeight() - badge.GetHeight()) <= kSamePill, checked);
        }
        IM_CHECK_RETV(under == 1, checked);
        ++checked;
    }
    return checked;
}

// Closed activation row `a` of `view`, the view the tab drew, shows none of
// its tags (render_activation_row draws them only on an open row): no tag
// text is on screen, no pill in a tag's fill is inside the row, and the row
// is as tall as the layout makes it with no tags. Returns how many of its
// badges have a tag in the view, so a caller can see the check was not empty.
int check_closed_row_untagged(ImGuiTestContext* ctx, Harness& h,
                              const hydra::app::ActivationsView& view,
                              const hydra::app::ActivationRowView& a) {
    const std::string id = "**/##act" + std::to_string(a.number);
    const ImRect rect = ctx->ItemInfo(id.c_str()).RectFull;
    int tagged = 0;
    for (const hydra::app::ActivationBadge& b : a.badges) {
        if (!b.tag) continue;
        ++tagged;
        IM_CHECK_RETV(!on_screen(h, b.tag->text), tagged);
        IM_CHECK_RETV(
            drawn_pills(rect, "##pathdetails", hydra::ui::window_tag_pill(b.tag->is_short).fill)
                .empty(),
            tagged);
    }
    // The layout's inputs, measured as the Paths tab measures them.
    float widest = 0.0f;
    for (const hydra::app::ActivationRowView& r : view.acts)
        widest = (std::max)(widest, figure_w(r.measure));
    std::vector<float> badge_ws;
    for (const hydra::app::ActivationBadge& b : a.badges) badge_ws.push_back(figure_w(b.text));
    float line = 0.0f;
    {
        hydra::ui::ScopedFont font(hydra::ui::TextRole::Figure);
        line = ImGui::GetTextLineHeight();
    }
    const hydra::ui::ActivationRowLayout plain = hydra::ui::activation_row_layout(
        widest, figure_w(a.bars), badge_ws, figure_w(hydra::app::longest_activation_badge()),
        rect.GetWidth(), line, hydra::ui::px(1.0f));
    // The Selectable's rect reaches half the item spacing past its size on
    // each side.
    IM_CHECK_RETV(rect.GetHeight() == plain.row_h + ImGui::GetStyle().ItemSpacing.y, tagged);
    return tagged;
}

// Whether an activation's opened row holds any Dynamic Hit Window row.
bool has_window_row(const hydra::app::ActivationRowView& a) {
    if (a.early_fill_window) return true;
    for (const std::optional<hydra::app::WindowRowView>& w : a.squeeze_windows)
        if (w) return true;
    return false;
}

// An early fill's Dynamic Hit Window row on screen: its pieces, and no
// squeeze word (core::role_word) before its window, since its one note is
// neither end of a squeeze.
void check_early_fill_window(Harness& h, const hydra::app::WindowRowView& w) {
    for (const std::string& piece : window_pieces(w)) IM_CHECK_NO_RET(on_screen(h, piece));
    const std::string front = hydra::role_word(hydra::EndRole::Frontend);
    const std::string back = hydra::role_word(hydra::EndRole::Backend);
    for (const hydra::app::WindowFigure& f : w.figures) {
        IM_CHECK_NO_RET(!on_screen(h, front + " " + f.figure));
        IM_CHECK_NO_RET(!on_screen(h, back + " " + f.figure));
    }
}

// The Dynamic Hit Window row: on Burnout's squeeze out, on no activation
// without a timing badge, and on Tapped Out's squeeze out and both its early
// fills, each in a box, with each row's tag under its badge on the activation
// row while that row is open, and no tag on a closed row. Every expected text
// is the row view the tab drew.
void test_paths_hit_window(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    // It checks Tapped Out's short squeeze out, a path Safe paths drops.
    if (!open_burnout(ctx, /*safe_paths_off=*/true)) return;
    IM_CHECK_NO_RET(!on_screen(h, hydra::app::kDynamicHitWindowLabel));  // every row starts closed
    {
        // With every row closed, row 1 has a tag in the view but draws none,
        // and is as tall as a row with no tags.
        const hydra::app::ActivationsView& closed = shown_activations(*h.app);
        IM_CHECK_NO_RET(!closed.acts.empty());
        if (closed.acts.empty()) return;
        if (ctx->IsError()) return;
        IM_CHECK_GE_NO_RET(check_closed_row_untagged(ctx, h, closed, closed.acts[0]), 1);
    }

    // Burnout's activation 1 has a squeeze with a window row.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act1");
    ctx->Yield(2);
    const hydra::app::ActivationsView& burnout = shown_activations(*h.app);
    IM_CHECK_GE_NO_RET(burnout.acts.size(), static_cast<size_t>(2));
    if (burnout.acts.size() < 2) return;
    size_t k1 = burnout.acts[0].squeeze_windows.size();
    for (size_t k = 0; k < burnout.acts[0].squeeze_windows.size(); ++k)
        if (burnout.acts[0].squeeze_windows[k] && k1 == burnout.acts[0].squeeze_windows.size()) k1 = k;
    IM_CHECK_NO_RET(k1 < burnout.acts[0].squeeze_windows.size());
    if (k1 >= burnout.acts[0].squeeze_windows.size()) return;
    const hydra::app::WindowRowView w1 = *burnout.acts[0].squeeze_windows[k1];
    for (const std::string& piece : window_pieces(w1)) IM_CHECK_NO_RET(on_screen(h, piece));
    // The opened row keeps its tag under its badge, and the squeeze's box
    // draws no pill: nothing below the box's own background is in the shared
    // fill or in the row's tag fill (window_tag_pill).
    if (ctx->IsError()) return;
    IM_CHECK_GE_NO_RET(check_row_tags(ctx, h, burnout.acts[0]), 1);
    {
        const std::string box_id = "##sq1_" + std::to_string(k1);
        ImGuiWindow* box = window_named(box_id.c_str());
        IM_CHECK_NO_RET(box != nullptr);
        if (!box) return;
        // The box's own background, in the shared fill, starts at its top.
        int shared_below_top = 0;
        for (const ImRect& p : drawn_pills(box->Rect(), box_id.c_str()))
            if (p.Min.y > box->Pos.y + 2.0f) ++shared_below_top;
        IM_CHECK_EQ_NO_RET(shared_below_top, 0);
        // Fails if the box still draws the tag.
        IM_CHECK_NO_RET(drawn_pills(box->Rect(), box_id.c_str(), hydra::ui::window_tag_pill(w1.is_short).fill)
                     .empty());
    }

    // Activation 2 has no window row in the view, and none shows.
    IM_CHECK_NO_RET(!has_window_row(burnout.acts[1]));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act2");  // opens row 2, closes row 1
    ctx->Yield(2);
    IM_CHECK_NO_RET(only_row_open(h.app->details_ui.paths_tab.ui(), 1));
    IM_CHECK_NO_RET(!on_screen(h, hydra::app::kDynamicHitWindowLabel));
    // Closed again, row 1 drops its tag and its extra height.
    if (ctx->IsError()) return;
    IM_CHECK_GE_NO_RET(check_closed_row_untagged(ctx, h, burnout, burnout.acts[0]), 1);

    // Tapped Out's activation 4 has a squeeze with a window row and an early
    // fill with its own box and row; activation 3 has an early fill with its
    // own box and row.
    if (ctx->IsError()) return;
    if (!open_tapped_out(ctx)) return;
    const std::vector<hydra::app::ActivationRowView> tapped = shown_activations(*h.app).acts;
    IM_CHECK_GE_NO_RET(tapped.size(), static_cast<size_t>(4));
    if (tapped.size() < 4) return;
    const hydra::app::ActivationRowView& act4 = tapped[3];
    const hydra::app::ActivationRowView& act3 = tapped[2];
    IM_CHECK_NO_RET(!act4.squeeze_windows.empty() && act4.squeeze_windows[0].has_value());
    IM_CHECK_NO_RET(!act4.early_fill.empty() && act4.early_fill_window.has_value());
    IM_CHECK_NO_RET(!act3.early_fill.empty() && act3.early_fill_window.has_value());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act4");
    ctx->Yield(2);
    for (const std::string& piece : window_pieces(*act4.squeeze_windows[0]))
        IM_CHECK_NO_RET(on_screen(h, piece));
    IM_CHECK_NO_RET(on_screen(h, act4.early_fill));
    IM_CHECK_NO_RET(window_named("##ef4") != nullptr);
    check_early_fill_window(h, *act4.early_fill_window);
    // Its timings' tags, the squeeze's and the early fill's among them, sit
    // under their own badges.
    {
        int tagged = 0;
        for (const hydra::app::ActivationBadge& b : act4.badges) tagged += b.tag ? 1 : 0;
        IM_CHECK_GE_NO_RET(tagged, 2);
        if (ctx->IsError()) return;
        IM_CHECK_EQ_NO_RET(check_row_tags(ctx, h, act4), tagged);
    }
    if (ctx->IsError()) return;
    check_tapped_out_box_fits();
    if (ctx->IsError()) return;

    ctx->ItemClick("**/##act3");  // opens row 3, closes row 4
    ctx->Yield(2);
    IM_CHECK_NO_RET(on_screen(h, act3.early_fill));
    IM_CHECK_NO_RET(window_named("##ef3") != nullptr);
    check_early_fill_window(h, *act3.early_fill_window);
}

// At the narrowest panel, every piece of the Dynamic Hit Window row of Tapped
// Out (Mike Orlando)'s activation 4 squeeze is still on screen, and the row
// stays inside its box. The pieces are the row view the tab drew
// (window_pieces). It holds with the Effective figures switch off, as a fresh
// app has it, and again with it on, when the box also draws the squeeze's
// Effective line if the view holds one.
void test_paths_hit_window_narrow(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    // It checks Tapped Out's short squeeze out, a path Safe paths drops.
    h.app->settings.safe_paths = false;
    h.app->commit_settings();
    scan_library(ctx);
    if (ctx->IsError()) return;
    if (!open_tapped_out(ctx)) return;
    if (!narrowest_panel(ctx)) return;
    ctx->ItemClick("**/##act4");
    ctx->Yield(3);
    const std::vector<hydra::app::ActivationRowView> tapped = shown_activations(*h.app).acts;
    IM_CHECK_GE_NO_RET(tapped.size(), static_cast<size_t>(4));
    if (tapped.size() < 4) return;
    const hydra::app::ActivationRowView& act4 = tapped[3];
    IM_CHECK_NO_RET(!act4.squeeze_windows.empty() && act4.squeeze_windows[0].has_value());
    if (ctx->IsError()) return;
    const hydra::app::WindowRowView& w = *act4.squeeze_windows[0];
    // Logged, so a run shows whether the switch changes this box at all.
    ctx->LogInfo("the box's view holds an Effective line: %d", w.effective.has_value());
    IM_CHECK_NO_RET(!effective_figures_on(h));
    for (const bool on : {false, true}) {
        if (ctx->IsError()) return;
        if (!set_effective_switch(ctx, on)) return;
        ctx->Yield(3);
        ctx->LogInfo("switch %s", on ? "on" : "off");
        for (const std::string& piece : window_pieces(w)) IM_CHECK_NO_RET(on_screen(h, piece));
        // Fails if the switch on hides the box's Effective line, so the fit
        // below was measured without it.
        if (on && w.effective) IM_CHECK_NO_RET(effective_line_drawn_under(visible_text(h), w));
        check_tapped_out_box_fits();
        if (ctx->IsError()) return;
    }
}

// Whether an Effective line is the next thing drawn after `end`, the end of a
// Dynamic Hit Window line: its label with nothing else before it.
bool effective_label_follows(const std::string& text, size_t end) {
    return run_at(text, {hydra::app::kEffectiveLabel}, end) != std::string::npos;
}

// A squeeze whose priced side the engine says is worth showing
// (squeeze_window_ends' PricedScale::shown()), and where it is: the song's
// title, the path button it is on, and the activation and squeeze indexes.
struct ShownSqueeze {
    std::string title;
    size_t button = 0;
    size_t act = 0;
    size_t k = 0;
};

// The first squeeze of the open song, on any path button, whose priced side
// is shown, read from the engine (squeeze_window_ends) on each path's own
// activations.
std::optional<ShownSqueeze> shown_squeeze_in_open_song(hydra::ui::AppState& app) {
    const hydra::app::PathButtonsView& list = shown_buttons(app);
    for (size_t b = 0; b < list.buttons.size(); ++b) {
        const hydra::Path* path = list.buttons[b].path;
        if (path == nullptr) continue;
        const hydra::ActivationWalk acts = path->walk_activations();
        for (size_t a = 0; a < acts.size(); ++a)
            for (size_t k = 0; k < acts[a].sqinouts.size(); ++k) {
                const std::optional<hydra::WindowEnds> ends =
                    hydra::squeeze_window_ends(acts[a], k, *app.viewed.chords,
                                               app.viewed.timing ? &*app.viewed.timing : nullptr,
                                               app.settings.rules.sqout_rule);
                if (ends && ends->priced && ends->priced->shown())
                    return ShownSqueeze{app.open_song_entry() ? app.open_song_entry()->title : "", b, a, k};
            }
    }
    return std::nullopt;
}

// The library's song titles, each once, in the order the library lists them.
std::vector<std::string> library_titles(Harness& h) {
    std::vector<std::string> titles;
    for (size_t i = 0; i < h.app->library_shown_count(); ++i) {
        const std::string& title = h.app->library_row_at(i).title;
        if (std::find(titles.begin(), titles.end(), title) == titles.end()) titles.push_back(title);
    }
    return titles;
}

// Opens each of `titles` by searching its title, never by scrolling the
// library, and stops at the first song the engine gives a squeeze whose
// priced side is shown (shown_squeeze_in_open_song); that song stays open.
// The corpus has no song picked for it ahead of time. When no song has one
// the test fails loudly, naming how many songs it tried.
std::optional<ShownSqueeze> open_first_shown_squeeze(ImGuiTestContext* ctx,
                                                     const std::vector<std::string>& titles) {
    Harness& h = harness(ctx);
    for (const std::string& title : titles) {
        open_titled(ctx, title, title);
        if (ctx->IsError()) return std::nullopt;
        wait_song_analyzed(ctx);
        if (ctx->IsError()) return std::nullopt;
        if (std::optional<ShownSqueeze> found = shown_squeeze_in_open_song(*h.app)) {
            ctx->LogInfo("\"%s\": path button %zu, activation %d, squeeze %zu",
                         found->title.c_str(), found->button, hydra::app::activation_number(found->act),
                         found->k);
            IM_CHECK_RETV(h.app->open_song_entry() && h.app->open_song_entry()->title == found->title,
                          std::nullopt);
            return found;
        }
    }
    IM_ERRORF("none of the %zu corpus songs has a squeeze whose priced side is shown "
              "(PricedScale::shown()) on any path, so there is no scaled squeeze to check",
              titles.size());
    return std::nullopt;
}

// On the open song, shows `found`'s path and opens its activation's row
// alone. False when a step failed.
bool open_shown_squeeze(ImGuiTestContext* ctx, const ShownSqueeze& found) {
    Harness& h = harness(ctx);
    const hydra::app::PathButtonsView& list = shown_buttons(*h.app);
    IM_CHECK_RETV(found.button < list.buttons.size(), false);
    const hydra::Path* path = list.buttons[found.button].path;
    ctx->ItemClick(path_button_ref(found.button).c_str());
    ctx->Yield(2);
    IM_CHECK_RETV(h.app->details_ui.selected_path == path, false);
    const hydra::app::ActivationsView& view = shown_activations(*h.app);
    IM_CHECK_RETV(found.act < view.acts.size(), false);
    // A click on an open row closes it, so only a closed row is clicked.
    const hydra::app::PathsTabUi& ui = h.app->details_ui.paths_tab.ui();
    if (found.act >= ui.act_open.size() || !ui.act_open[found.act]) {
        const std::string row_ref = "**/##act" + std::to_string(view.acts[found.act].number);
        ctx->ItemClick(row_ref.c_str());
        ctx->Yield(2);
    }
    IM_CHECK_RETV(only_row_open(h.app->details_ui.paths_tab.ui(), found.act), false);
    return true;
}

// With the switch off, opened activation row `a` (the view the tab drew, its
// backend table open) draws none of its effective figures and every other
// word of its sentences and Ratings.
void check_effective_off(ImGuiTestContext* ctx, Harness& h, const hydra::app::ActivationRowView& a) {
    const std::string text = visible_text(h);
    // Fails if the Effective line is drawn with the switch off.
    IM_CHECK_NO_RET(text.find(hydra::app::kEffectiveLabel) == std::string::npos);
    // Fails if a scale line is drawn with the switch off.
    for (const hydra::app::InkRun& line : held_scale_lines(a)) {
        ctx->LogInfo("scale line \"%s\"", line.text.c_str());
        IM_CHECK_NO_RET(text.find(line.text) == std::string::npos);
    }
    // Fails if the switch off still hides a line it must not, the
    // unknown-scale guard: what the view gives for the switch off is drawn.
    for (const hydra::app::InkRun& line : hydra::app::scale_lines(a, false))
        IM_CHECK_NO_RET(text.find(line.text) != std::string::npos);
    // Fails if an "(eff. ...)" is drawn in a sentence or a Rating.
    for (const std::string& s : span_texts(a)) {
        ctx->LogInfo("figure \"%s\"", s.c_str());
        IM_CHECK_NO_RET(text.find(s) == std::string::npos);
    }
    // Fails if hiding the figure lost, moved or cut the words around it: each
    // sentence and each Rating is drawn whole with only its figure left out.
    // The Rating words are the view's, so they are those of the switch on.
    for (const hydra::app::TextLine& s : a.squeeze_sentences) {
        const std::vector<hydra::app::InkRun> runs = hydra::app::sentence_runs(s, false);
        ctx->LogInfo("sentence %s", describe_runs(runs).c_str());
        IM_CHECK_NO_RET(runs_drawn(text, runs, false));
    }
    for (const hydra::app::BackendRowView& r : a.backends) {
        const std::vector<hydra::app::InkRun> runs = hydra::app::rating_runs(r, false);
        ctx->LogInfo("rating %s", describe_runs(runs).c_str());
        IM_CHECK_NO_RET(runs_drawn(text, runs, false));
    }
}

// With the switch on, opened activation row `a` (the view the tab drew, its
// backend table open) draws every effective figure it holds where it belongs.
void check_effective_on(ImGuiTestContext* ctx, Harness& h, const hydra::app::ActivationRowView& a) {
    const std::string text = visible_text(h);
    // Fails if an Effective line the view holds is not drawn right under its
    // squeeze's Dynamic Hit Window line as its label, word and figure.
    for (const std::optional<hydra::app::WindowRowView>& w : a.squeeze_windows) {
        if (!w || !w->effective) continue;
        const bool under = effective_line_drawn_under(text, *w);
        ctx->LogInfo("Effective line \"%s %s\" under its window line: %d",
                     w->effective->word.c_str(), w->effective->figure.c_str(), under);
        IM_CHECK_NO_RET(under);
    }
    // Fails if a scale line the view gives for the switch on is not drawn.
    for (const hydra::app::InkRun& line : hydra::app::scale_lines(a, true)) {
        ctx->LogInfo("scale line \"%s\"", line.text.c_str());
        IM_CHECK_NO_RET(text.find(line.text) != std::string::npos);
    }
    // Fails if a sentence or a Rating is not drawn as its runs for the switch
    // on, in order: its "(eff. ...)" still hidden, or drawn away from its words.
    for (const hydra::app::TextLine& s : a.squeeze_sentences) {
        ctx->LogInfo("sentence \"%s\"", s.text.c_str());
        IM_CHECK_NO_RET(runs_drawn(text, hydra::app::sentence_runs(s, true), true));
    }
    for (const hydra::app::BackendRowView& r : a.backends) {
        ctx->LogInfo("rating \"%s\"", hydra::app::BackendRowViewTestDoor::rating(r).c_str());
        IM_CHECK_NO_RET(runs_drawn(text, hydra::app::rating_runs(r, true), true));
    }
}

// With the switch on, on the path the tab shows: opens the first activation
// whose view holds an effective figure (holds_effective_figure) and checks
// they are all drawn (check_effective_on). Returns whether the path had one;
// a path with none has nothing to draw.
bool check_first_holding_drawn(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const hydra::app::PathsTabCache::Details* d = h.app->details_ui.paths_tab.built_details();
    IM_CHECK_RETV(d != nullptr, false);
    const std::vector<hydra::app::ActivationRowView> acts = d->activations.acts;
    for (size_t i = 0; i < acts.size(); ++i) {
        if (!holds_effective_figure(acts[i])) continue;
        const hydra::app::PathsTabUi& ui = h.app->details_ui.paths_tab.ui();
        if (i >= ui.act_open.size() || !ui.act_open[i]) {
            const std::string row_ref = "**/##act" + std::to_string(acts[i].number);
            ctx->ItemClick(row_ref.c_str());
            ctx->Yield(2);
        }
        IM_CHECK_RETV(only_row_open(h.app->details_ui.paths_tab.ui(), i), false);
        IM_CHECK_RETV(h.app->details_ui.paths_tab.ui().backends_open[i] != 0, false);
        ctx->LogInfo("activation %d holds an effective figure", acts[i].number);
        check_effective_on(ctx, h, acts[i]);
        return true;
    }
    ctx->LogInfo("no activation on this path holds an effective figure");
    return false;
}

// The Effective line (WindowRowView::effective) on screen, with the Effective
// figures switch on. A scan at test time opens each corpus song and asks the
// engine for a squeeze whose priced side is shown (open_first_shown_squeeze).
// On that squeeze's activation, opened, every squeeze box's Dynamic Hit
// Window line is followed directly by an Effective line exactly when the
// engine's priced side is shown, and the found squeeze's line reads the
// engine's own product (WindowEnds::frontend_effective_ms) in the frontend's
// word. An early fill's box draws no Effective line, with the switch still
// on: Tapped Out's activation 3 is an early fill with a window row.
void test_paths_effective_line(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const std::optional<ShownSqueeze> found = open_first_shown_squeeze(ctx, library_titles(h));
    if (!found) return;

    // Show its path and open its activation.
    if (!open_shown_squeeze(ctx, *found)) return;
    const hydra::Path* path = h.app->details_ui.selected_path;
    const hydra::ActivationWalk acts = path->walk_activations();
    const std::vector<hydra::app::ActivationRowView> view = shown_activations(*h.app).acts;
    IM_CHECK_EQ_NO_RET(acts.size(), view.size());
    if (ctx->IsError()) return;
    const hydra::Activation& act = acts[found->act];
    const hydra::app::ActivationRowView& av = view[found->act];
    // The Effective line is an effective figure: it is drawn only with the
    // switch on.
    if (!set_effective_switch(ctx, true)) return;

    // The found squeeze's view holds the engine's product in the frontend's
    // word, and its box draws it right under its Dynamic Hit Window line.
    const std::optional<hydra::WindowEnds> ends =
        hydra::squeeze_window_ends(act, found->k, *h.app->viewed.chords,
                                   h.app->viewed.timing ? &*h.app->viewed.timing : nullptr,
                                   h.app->settings.rules.sqout_rule);
    IM_CHECK_NO_RET(ends && ends->frontend_effective_ms);
    IM_CHECK_EQ_NO_RET(av.squeeze_windows.size(), act.sqinouts.size());
    if (ctx->IsError()) return;
    const std::optional<hydra::app::WindowRowView>& w = av.squeeze_windows[found->k];
    IM_CHECK_NO_RET(w && w->effective);
    if (ctx->IsError()) return;
    const std::string word = hydra::role_word(hydra::EndRole::Frontend);
    const std::string figure = hydra::format_ms(*ends->frontend_effective_ms);
    IM_CHECK_STR_EQ_NO_RET(w->effective->word.c_str(), word.c_str());
    IM_CHECK_STR_EQ_NO_RET(w->effective->figure.c_str(), figure.c_str());
    {
        const std::string text = visible_text(h);
        const std::vector<size_t> line_ends = window_line_ends(text, *w);
        IM_CHECK_NO_RET(!line_ends.empty());
        for (const size_t end : line_ends)
            IM_CHECK_NO_RET(run_at(text, {hydra::app::kEffectiveLabel, word, figure}, end) !=
                     std::string::npos);
    }

    // Every squeeze box of the activation: an Effective line follows its
    // Dynamic Hit Window line exactly when the engine's priced side is shown.
    {
        const std::string text = visible_text(h);
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            if (!av.squeeze_windows[k]) continue;
            const std::optional<hydra::WindowEnds> e =
                hydra::squeeze_window_ends(act, k, *h.app->viewed.chords,
                                           h.app->viewed.timing ? &*h.app->viewed.timing : nullptr,
                                           h.app->settings.rules.sqout_rule);
            const bool shown = e && e->priced && e->priced->shown();
            const std::vector<size_t> line_ends = window_line_ends(text, *av.squeeze_windows[k]);
            IM_CHECK_NO_RET(!line_ends.empty());
            for (const size_t end : line_ends) IM_CHECK_NO_RET(effective_label_follows(text, end) == shown);
        }
    }

    // An early fill's box: Tapped Out's activation 3. The switch is still on,
    // so a missing Effective line there is the early fill having none, not
    // the switch hiding it.
    if (ctx->IsError()) return;
    if (!open_tapped_out(ctx)) return;
    IM_CHECK_NO_RET(effective_figures_on(h));
    const std::vector<hydra::app::ActivationRowView> tapped = shown_activations(*h.app).acts;
    IM_CHECK_GE_NO_RET(tapped.size(), static_cast<size_t>(3));
    if (tapped.size() < 3) return;
    const hydra::app::ActivationRowView& act3 = tapped[2];
    IM_CHECK_NO_RET(!act3.early_fill.empty() && act3.early_fill_window.has_value());
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!act3.early_fill_window->effective.has_value());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##act3");
    ctx->Yield(2);
    IM_CHECK_NO_RET(window_named("##ef3") != nullptr);
    {
        const std::string text = visible_text(h);
        const std::vector<size_t> line_ends = window_line_ends(text, *act3.early_fill_window);
        IM_CHECK_NO_RET(!line_ends.empty());
        for (const size_t end : line_ends) IM_CHECK_NO_RET(!effective_label_follows(text, end));
    }
}

// The Effective figures switch, all by clicking. A fresh app starts with it
// off. On the first corpus song with a squeeze whose priced side is shown
// (open_first_shown_squeeze), that squeeze's activation, opened, draws none
// of its effective figures with the switch off and every other word whole
// (check_effective_off); a click draws them all (check_effective_on); a
// second click hides them again. The clicks rebuild nothing. With the switch
// on, the choice is kept on another path and on another song, and the
// figures are drawn there. Every expected text is the view the tab drew
// (built_details) or the view's own runs (sentence_runs, rating_runs,
// scale_lines).
void test_paths_effective_switch(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    // Fails if the switch starts on.
    IM_CHECK_NO_RET(!effective_figures_on(h));
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    const std::vector<std::string> titles = library_titles(h);
    const std::optional<ShownSqueeze> found = open_first_shown_squeeze(ctx, titles);
    if (!found) return;
    if (!open_shown_squeeze(ctx, *found)) return;
    // Opening songs, a path and a row leaves it off.
    IM_CHECK_NO_RET(!effective_figures_on(h));

    const hydra::app::PathsTabCache& cache = h.app->details_ui.paths_tab;
    const hydra::app::PathsTabCache::Details* d = cache.built_details();
    IM_CHECK_NO_RET(d != nullptr && found->act < d->activations.acts.size());
    if (ctx->IsError()) return;
    const hydra::app::ActivationRowView av = d->activations.acts[found->act];
    // The activation has something to hide, so the checks below cannot pass
    // on an activation with nothing to hide: an Effective line, a scale line
    // and an "(eff. ...)" in a sentence or a Rating. Its backend table is
    // open, so its Ratings are drawn.
    IM_CHECK_NO_RET(holds_effective_line(av));
    IM_CHECK_NO_RET(!held_scale_lines(av).empty());
    IM_CHECK_NO_RET(!span_texts(av).empty());
    IM_CHECK_NO_RET(h.app->details_ui.paths_tab.ui().backends_open[found->act] != 0);
    if (ctx->IsError()) return;

    check_effective_off(ctx, h, av);
    if (ctx->IsError()) return;
    const int builds = cache.details_builds();
    // One click turns it on and draws every figure; a second turns it off and
    // hides them again, the Rating words unmoved.
    if (!click_effective_switch(ctx)) return;
    IM_CHECK_NO_RET(effective_figures_on(h));
    check_effective_on(ctx, h, av);
    if (ctx->IsError()) return;
    if (!click_effective_switch(ctx)) return;
    IM_CHECK_NO_RET(!effective_figures_on(h));
    check_effective_off(ctx, h, av);
    // Fails if a click rebuilt the details: the switch only chooses what is
    // drawn from the view already built.
    IM_CHECK_EQ_NO_RET(cache.details_builds(), builds);
    if (ctx->IsError()) return;

    // On again, then another path: the switch keeps the choice.
    if (!click_effective_switch(ctx)) return;
    IM_CHECK_EQ_NO_RET(cache.details_builds(), builds);
    {
        const hydra::app::PathButtonsView& list = shown_buttons(*h.app);
        IM_CHECK_GE_NO_RET(list.buttons.size(), static_cast<size_t>(2));
        if (ctx->IsError()) return;
        const size_t other = found->button == 0 ? 1 : 0;
        const hydra::Path* other_path = list.buttons[other].path;
        ctx->ItemClick(path_button_ref(other).c_str());
        ctx->Yield(2);
        IM_CHECK_NO_RET(h.app->details_ui.selected_path == other_path);
    }
    // Fails if a path change turns the switch off.
    IM_CHECK_NO_RET(effective_figures_on(h));
    if (ctx->IsError()) return;
    check_first_holding_drawn(ctx);
    if (ctx->IsError()) return;
    // Back on the found path, its figures are drawn with no click.
    if (!open_shown_squeeze(ctx, *found)) return;
    IM_CHECK_NO_RET(effective_figures_on(h));
    {
        const hydra::app::PathsTabCache::Details* back = cache.built_details();
        IM_CHECK_NO_RET(back != nullptr && found->act < back->activations.acts.size());
        if (ctx->IsError()) return;
        check_effective_on(ctx, h, back->activations.acts[found->act]);
    }
    if (ctx->IsError()) return;

    // Another song: the switch keeps the choice.
    const auto other_title = std::find_if(titles.begin(), titles.end(),
                                          [&](const std::string& t) { return t != found->title; });
    IM_CHECK_NO_RET(other_title != titles.end());
    if (ctx->IsError()) return;
    open_titled(ctx, *other_title, *other_title);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->title == *other_title);
    // Fails if a song change turns the switch off.
    IM_CHECK_NO_RET(effective_figures_on(h));
    if (ctx->IsError()) return;
    check_first_holding_drawn(ctx);
    if (ctx->IsError()) return;
    // Back on the found song, the found activation draws its figures with no
    // click.
    open_titled(ctx, found->title, found->title);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(effective_figures_on(h));
    if (ctx->IsError()) return;
    if (!open_shown_squeeze(ctx, *found)) return;
    const hydra::app::PathsTabCache::Details* again = cache.built_details();
    IM_CHECK_NO_RET(again != nullptr && found->act < again->activations.acts.size());
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(holds_effective_figure(again->activations.acts[found->act]));
    check_effective_on(ctx, h, again->activations.acts[found->act]);
}

}  // namespace

// Registers this file's tests; register_tests() (uitest_tests.cpp) calls it.
void register_paths_tests(Harness& h) {
    struct Entry {
        const char* name;
        void (*fn)(ImGuiTestContext*);
    };
    const Entry entries[] = {
        {"paths-list", test_paths_list},
        {"paths-rows", test_paths_rows},
        {"paths-backend-timings", test_paths_backend_timings},
        {"paths-folds-copy", test_paths_folds_copy},
        {"paths-uncounted", test_paths_uncounted},
        {"paths-fit-narrow", test_paths_fit_narrow},
        {"paths-long-path", test_paths_long_path},
        {"paths-backend-fit", test_paths_backend_fit},
        {"paths-row-layout", test_paths_row_layout},
        {"paths-length-from-click", test_paths_length_from_click},
        {"paths-hit-window", test_paths_hit_window},
        {"paths-hit-window-narrow", test_paths_hit_window_narrow},
        {"paths-effective-line", test_paths_effective_line},
        {"paths-effective-switch", test_paths_effective_switch},
    };
    for (const Entry& e : entries) {
        ImGuiTest* t = IM_REGISTER_TEST(h.engine, "hydra", e.name);
        t->UserData = &h;
        t->TestFunc = e.fn;
    }
}

}  // namespace uitest
