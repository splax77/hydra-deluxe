// The "Analysis settings" button at the start of the action row and the
// column it opens on the window's left edge: every setting an analysis runs
// with, for every song. Locked while a batch
// runs, because a result is filed under the settings it ran with -- changing
// SP cap mid-run would hide the result it had just made.

#include "app/config.h"     // Settings::clamp, the one range each box asks
#include "app/depth_mode_int.h"  // the combo's index for the score range's mode
#include "app/report.h"     // timing_step_text
#include "core/fill_rule.h"  // fill_rule_for, legacy_fills_for
#include "core/game_rules.h"
#include "core/model.h"     // has_early_fill
#include "imgui.h"
#include "imgui_internal.h"  // the open popups, a window's laid-out size, SetKeyOwner
#include "parse/song.h"    // display_title
#include "search/graph.h"  // fill_rule_name
#include "ui/app_state.h"
#include "ui/fonts.h"
#include "ui/library_parts.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace hydra::ui::detail {

std::string legacy_fills_help_text() {
    const std::string old_rule = fill_rule_name(FillDeadlineRule::Ch10, FillRuleNameStyle::Long);
    const std::string new_rule = fill_rule_name(FillDeadlineRule::Ch11, FillRuleNameStyle::Long);
    return "Follow " + old_rule + "'s rules instead of " + new_rule +
           "'s for when drum fills spawn, where disco sections swap red and yellow, which pads "
           "a flam becomes and how " +
           kNoteShuffleName + " rearranges a chart. Tick this only for runs played on " +
           old_rule + ".";
}

std::string early_fill_window_help_text() {
    return "How far from a fill's deadline your Star Power may come ready and still count as "
           "an early fill. Ready up to this many ms after the deadline, you can still summon the "
           "fill by hitting early; later than that, the fill never spawns. Ready less than this "
           "many ms before the deadline, the activation is marked E. At 0 no activation is an "
           "early fill. " +
           app::report::timing_step_text() + " ms is the most it allows.";
}

std::string difficulty_help_text(app::GameMode mode) {
    const std::string help = "Analyze and preview the chart at this difficulty.";
    if (app::game_rules(mode).difficulty_list != DifficultyList::Six) return help;
    const std::vector<Difficulty>& offered = app::offered_difficulties(mode);
    const std::string beginner = difficulty_name(Difficulty::Beginner);
    const std::string expert_plus = difficulty_name(Difficulty::ExpertPlus);
    return help + " Difficulty offers " + difficulty_name(offered.back()) + " to " +
           difficulty_name(offered.front()) + ". " + beginner + " plays the " +
           difficulty_name(Difficulty::Easy) + " notes. " + expert_plus + " plays the " +
           difficulty_name(Difficulty::Expert) + " notes and keeps a different set of kicks.";
}

std::string song_speed_help_text(app::GameMode mode) {
    const GameRules& rules = app::game_rules(mode);
    return std::string("Analyze the chart as ") + app::game_name(mode) +
           " plays it at this song speed. " + std::to_string(kNormalSpeedPercent) +
           "% is the chart's own speed. The box takes " + std::to_string(rules.min_speed_percent) +
           "% to " + std::to_string(rules.max_speed_percent) + "%.";
}

// The rule cap is the one app::cap_value_text calls each game's rule
// (is_clone_hero_cap), in the box's unit (app::bars_text).
std::string sp_cap_help_text(app::GameMode mode) {
    return app::bars_text(kCloneHeroSpCap) + " is " + app::game_name(mode) +
           "'s rule. Any other cap is a what-if: its scores can't be reached in the game.";
}

// Which game version's shuffle it follows is app::note_shuffle_version_text's
// sentence.
std::string note_shuffle_help_text() {
    return std::string("Score the chart as the ") + kNoteShuffleName +
           " modifier rearranges it. " + app::note_shuffle_version_text() +
           " The rearrangement is the same every time for a given chart and drum setting.";
}

std::string default_settings_button_label() {
    return settings_button_label(app::Settings::defaults(app::game_mode()), false);
}

namespace {

// The column's child window, inside the Hydra window. Its ID also claims the
// Esc that closed one of its lists (render_settings_button).
constexpr const char* kColumnId = "##settingscolumn";

// How long the column takes to slide open or shut: the approved settings
// placement page's own time (docs/mockups/settings-placement/index.html,
// the side column's "transition: width .15s").
constexpr float kSlideSeconds = 0.15f;

// The form's five columns, left to right. Every row puts each of its parts in
// its own column, so each kind of part starts on one edge down the whole form.
// A row with no part for a column leaves that cell empty.
enum FormColumn : int {
    kOnOffColumn,    // the checkbox
    kNameColumn,     // the setting's name
    kHelpColumn,     // its (?)
    kControlColumn,  // a number box, or the Difficulty list
    kUnitColumn,     // "bars", "ms", "%", or Score range's scores/points list
    kFormColumns
};

// The name column's width: the widest name of any panel setting in the open
// game or the other one (setting_name), so the column, and every box after
// it, sits in the same place whichever game is open.
float name_column_width(app::GameMode open) {
    float widest = 0.0f;
    for (const app::GameMode game : {open, app::other_game(open)})
        for (const app::AnalysisField& field : app::kAnalysisFields)
            widest = std::max(widest, ImGui::CalcTextSize(setting_name(field.setting, game).c_str()).x);
    return widest;
}

// The width of every number box and of the Difficulty list: room for six
// digits beside an InputInt's two step buttons (each a frame-height square
// after an inner gap), never less than 90 px.
float control_width() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float six_digits = ImGui::CalcTextSize(widest_digits(6).c_str()).x +
                             style.FramePadding.x * 2.0f +
                             (ImGui::GetFrameHeight() + style.ItemInnerSpacing.x) * 2.0f;
    return std::max(px(90), six_digits);
}

// A group of the panel: its heading (group_heading), then the five-column
// form. The three groups' tables share one ID, so Dear ImGui keeps their
// columns one width (synced tables), each fitted to its widest cell.
bool begin_group(SettingGroup group, app::GameMode game) {
    group_heading(setting_group_title(group, game).c_str());
    return ImGui::BeginTable("##settingsform", kFormColumns, ImGuiTableFlags_SizingFixedFit);
}

// A new form row, with the cursor in its on/off cell. A row with a checkbox
// draws it there (setting_checkbox) before its name_cells.
void begin_row() {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(kOnOffColumn);
}

// The row's name and its (?), each in its own column. The name's cell keeps
// room for the widest name (name_column_width), so ImGui fits the name column
// to that whichever game is open.
void name_cells(app::AnalysisSetting setting, app::GameMode game, const std::string& help) {
    ImGui::TableSetColumnIndex(kNameColumn);
    ImGui::AlignTextToFramePadding();
    const std::string name = setting_name(setting, game);
    ImGui::TextUnformatted(name.c_str());
    const float rest = name_column_width(game) - ImGui::CalcTextSize(name.c_str()).x;
    if (rest > 0.0f) {
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::Dummy(ImVec2(rest, 0.0f));
    }
    ImGui::TableSetColumnIndex(kHelpColumn);
    ImGui::AlignTextToFramePadding();
    help_marker(help.c_str());
}

// Moves to the row's control cell and gives the next item every box's width.
void begin_control_cell() {
    ImGui::TableSetColumnIndex(kControlColumn);
    ImGui::SetNextItemWidth(control_width());
}

// Moves to the row's unit cell.
void begin_unit_cell() { ImGui::TableSetColumnIndex(kUnitColumn); }

// A bare checkbox (its name sits in the name column), greyed out while the
// settings are locked. True when the user changed it.
bool setting_checkbox(const char* id, bool* value, bool locked) {
    begin_disabled_checkbox(locked);
    const bool changed = ImGui::Checkbox(id, value);
    end_disabled_checkbox(locked);
    return changed;
}

// The Difficulty row. The list is the open mode's offered_difficulties.
void render_difficulty_row(AppState& app, bool locked) {
    begin_row();
    name_cells(app::AnalysisSetting::Difficulty, app.game_mode(), difficulty_help_text(app.game_mode()));
    begin_control_cell();
    const std::vector<Difficulty>& offered = app::offered_difficulties(app.game_mode());
    std::vector<const char*> names;
    for (Difficulty d : offered) names.push_back(difficulty_name(d));
    int idx = static_cast<int>(
        std::find(offered.begin(), offered.end(), app.settings.difficulty()) - offered.begin());
    begin_disabled_input(locked);
    if (ImGui::Combo("##difficulty", &idx, names.data(), static_cast<int>(names.size()))) {
        app.settings.view_difficulty = names[idx];
        // A different difficulty is a different chartmode: commit_settings
        // re-reads the library and rewrites the INI.
        app.commit_settings();
    }
    end_disabled_input(locked);
}

void render_pro_drums_row(AppState& app, bool locked) {
    begin_row();
    if (setting_checkbox("##prodrums", &app.settings.view_prodrums, locked)) app.commit_settings();
    name_cells(app::AnalysisSetting::ProDrums, app.game_mode(),
               std::string("Analyze with cymbals and toms as separate notes, the way ") +
                   app::game_name(app.game_mode()) + " scores Pro Drums.");
}

void render_bass2x_row(AppState& app, bool locked) {
    // 2x Bass works at every difficulty, like Clone Hero's Double Kick (D20):
    // each difficulty has its own 2x kicks.
    begin_row();
    bool bass2x_shown = app.settings.effective_bass2x();
    if (setting_checkbox("##bass2x", &bass2x_shown, locked)) {
        app.settings.view_bass2x = bass2x_shown;
        app.commit_settings();
    }
    name_cells(app::AnalysisSetting::Bass2x, app.game_mode(),
               "Include the chart's 2x kicks, like Clone Hero's Double Kick.");
}

// Part of a result's key, like the two before it (D104 item 1).
void render_note_shuffle_row(AppState& app, bool locked) {
    begin_row();
    if (setting_checkbox("##noteshuffle", &app.settings.view_noteshuffle, locked))
        app.commit_settings();
    name_cells(app::AnalysisSetting::NoteShuffle, app.game_mode(), note_shuffle_help_text());
}

void render_song_speed_row(AppState& app, bool locked) {
    begin_row();
    name_cells(app::AnalysisSetting::SongSpeed, app.game_mode(), song_speed_help_text(app.game_mode()));
    begin_disabled_input(locked);
    begin_control_cell();
    int speed = app.settings.speed_percent;
    if (ImGui::InputInt("##songspeed", &speed)) {
        app.settings.speed_percent = app::Settings::clamp(&app::Settings::speed_percent, speed);
        app.edit_settings();
    }
    begin_unit_cell();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("%");
    end_disabled_input(locked);
}

void render_sp_cap_row(AppState& app, bool locked) {
    begin_row();
    name_cells(app::AnalysisSetting::SpCap, app.game_mode(), sp_cap_help_text(app.game_mode()));
    begin_disabled_input(locked);
    begin_control_cell();
    // Number boxes apply every step live but save the INI once the edit ends
    // (AppState::edit_settings, flushed by run_frame).
    int cap = app.settings.sp_cap;
    if (ImGui::InputInt("##spcap", &cap)) {
        app.settings.sp_cap = app::Settings::clamp(&app::Settings::sp_cap, cap);
        app.edit_settings();
    }
    begin_unit_cell();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("bars");
    end_disabled_input(locked);
}

void render_legacy_fills_row(AppState& app, bool locked) {
    begin_row();
    // The checkbox draws a true/false; legacy_fills_for and fill_rule_for
    // (core/fill_rule.h) are the crossings between it and the rule.
    bool on = legacy_fills_for(app.settings.fill_rule);
    if (setting_checkbox("##legacyfills", &on, locked)) {
        app.settings.fill_rule = fill_rule_for(on);
        app.commit_settings();
    }
    name_cells(app::AnalysisSetting::Fills, app.game_mode(), legacy_fills_help_text());
}

void render_early_fill_window_row(AppState& app, bool locked) {
    begin_row();
    name_cells(app::AnalysisSetting::EarlyFillWindow, app.game_mode(), early_fill_window_help_text());
    begin_disabled_input(locked);
    begin_control_cell();
    int window = app.settings.early_fill_window_ms;
    if (ImGui::InputInt("##earlyfillwindow", &window)) {
        app.settings.early_fill_window_ms =
            app::Settings::clamp(&app::Settings::early_fill_window_ms, window);
        app.edit_settings();
    }
    begin_unit_cell();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("ms");
    end_disabled_input(locked);
}

// The help beside "Path limit". A game with no early fills (has_early_fill)
// leaves out the clause that names them.
std::string path_limit_help_text(const AppState& app) {
    const bool early_fills = has_early_fill(app::game_rules(app.game_mode()));
    return std::string("Keep extra paths only when every squeeze ") +
           (early_fills ? "and required early fill " : "") +
           "on them is within this many ms. A path that ties the best score is kept whatever "
           "its timing. Lower or negative values demand more slack.";
}

// The help beside "Safe paths". A game with no early fills (has_early_fill)
// leaves out the clause that names them, and a game with one fixed hit window
// (has_per_note_window) names that window instead of the Dynamic Hit Window
// row. The safe test (has_short_row, search/engine.cpp) drops a squeeze whose
// row reads short against either.
std::string safe_paths_help_text(const AppState& app) {
    const GameRules& rules = app::game_rules(app.game_mode());
    return std::string("Drop every path that holds a squeeze ") +
           (has_early_fill(rules) ? "or early fill " : "") +
           (has_per_note_window(rules) ? "whose Dynamic Hit Window row reads short"
                                       : "the game's fixed hit window can't fit") +
           ", even the best path. Separate from the Path limit.";
}

void render_score_range_row(AppState& app, bool locked) {
    begin_row();
    name_cells(app::AnalysisSetting::ScoreRange, app.game_mode(),
               "How many extra paths below optimal to keep: a number of scores, or of "
               "points. More paths take longer to analyze.");
    begin_disabled_input(locked);
    begin_control_cell();
    if (ImGui::InputInt("##depthvalue", &app.settings.depth_value)) {
        app.settings.depth_value =
            app::Settings::clamp(&app::Settings::depth_value, app.settings.depth_value);
        app.edit_settings();
    }
    begin_unit_cell();
    ImGui::SetNextItemWidth(px(80));
    int mode_idx = depth_mode_int(app.settings.depth_mode);
    const char* modes[] = {"scores", "points"};
    if (ImGui::Combo("##depthmode", &mode_idx, modes, 2)) {
        app.settings.depth_mode = depth_mode_from_int(mode_idx);
        app.commit_settings();
    }
    end_disabled_input(locked);
}

// The ms box is greyed while the checkbox is off, as well as while locked.
void render_path_limit_row(AppState& app, bool locked) {
    begin_row();
    if (setting_checkbox("##mslimit", &app.settings.mslimit_enabled, locked))
        app.commit_settings();
    name_cells(app::AnalysisSetting::PathLimit, app.game_mode(), path_limit_help_text(app));
    const bool off = locked || !app.settings.mslimit_enabled;
    begin_disabled_input(off);
    begin_control_cell();
    if (ImGui::InputInt("##mslimitvalue", &app.settings.mslimit_value)) {
        app.settings.mslimit_value =
            app::Settings::clamp(&app::Settings::mslimit_value, app.settings.mslimit_value);
        app.edit_settings();
    }
    begin_unit_cell();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("ms");
    end_disabled_input(off);
}

// Its own switch: the Path limit neither reads it nor is read by it.
void render_safe_paths_row(AppState& app, bool locked) {
    begin_row();
    if (setting_checkbox("##safepaths", &app.settings.safe_paths, locked)) app.commit_settings();
    name_cells(app::AnalysisSetting::SafePaths, app.game_mode(), safe_paths_help_text(app));
}

// A setting's row in the form.
void render_setting_row(AppState& app, app::AnalysisSetting setting, bool locked) {
    using app::AnalysisSetting;
    switch (setting) {
    case AnalysisSetting::Difficulty: render_difficulty_row(app, locked); return;
    case AnalysisSetting::ProDrums: render_pro_drums_row(app, locked); return;
    case AnalysisSetting::Bass2x: render_bass2x_row(app, locked); return;
    case AnalysisSetting::NoteShuffle: render_note_shuffle_row(app, locked); return;
    case AnalysisSetting::SpCap: render_sp_cap_row(app, locked); return;
    case AnalysisSetting::Fills: render_legacy_fills_row(app, locked); return;
    case AnalysisSetting::EarlyFillWindow: render_early_fill_window_row(app, locked); return;
    case AnalysisSetting::SongSpeed: render_song_speed_row(app, locked); return;
    case AnalysisSetting::ScoreRange: render_score_range_row(app, locked); return;
    case AnalysisSetting::PathLimit: render_path_limit_row(app, locked); return;
    case AnalysisSetting::SafePaths: render_safe_paths_row(app, locked); return;
    }
}

// The form: each group (setting_group) under its heading, in SettingGroup's
// order, holding each setting of that group the open game offers
// (game_offers_setting), once, in app::kAnalysisFields' order.
void render_form(AppState& app, bool locked) {
    const app::GameMode game = app.game_mode();
    for (const SettingGroup group : {SettingGroup::Chart, SettingGroup::Rules, SettingGroup::PathsKept}) {
        std::vector<app::AnalysisSetting> rows;
        for (const app::AnalysisField& field : app::kAnalysisFields) {
            if (setting_group(field.setting) != group || !game_offers_setting(field.setting, game)) continue;
            if (std::find(rows.begin(), rows.end(), field.setting) != rows.end()) continue;
            rows.push_back(field.setting);
        }
        if (rows.empty() || !begin_group(group, game)) continue;
        for (const app::AnalysisSetting setting : rows) render_setting_row(app, setting, locked);
        ImGui::EndTable();
    }
}

// "Reset to defaults": puts every panel setting (app::kAnalysisFields) back
// in one change, so the open song re-analyzes once. Greyed out while locked or when there
// is nothing to undo; the tooltip says which, or what the click undoes.
void render_reset_button(AppState& app, bool locked) {
    const bool off = locked || settings_at_defaults(app.settings);
    begin_disabled_button(off);
    if (ImGui::Button(app::kResetToDefaultsLabel)) {
        app.settings = app.settings.with_analysis_defaults();
        app.commit_settings();
    }
    end_disabled_button(off);
    overflow_tooltip(reset_settings_tooltip(app.settings, locked).c_str());
}

// The panel's body: the three groups, the reset button under a line, then
// the lock line while a batch holds the settings (only a batch locks them,
// D90 item 2).
void render_panel(AppState& app, bool locked) {
    render_form(app, locked);
    ImGui::Separator();
    render_reset_button(app, locked);
    if (locked) {
        ImGui::PushStyleColor(ImGuiCol_Text, kSubtleTextColor);
        ImGui::TextUnformatted(kSettingsLockedText);
        ImGui::PopStyleColor();
    }
}

// A small arrow in a slot `w` wide that ends `right` px in from the button's
// right edge: pointing right while the column is folded, left while it is
// open.
void draw_column_arrow(const ImVec2& min, const ImVec2& max, float w, float right, bool open) {
    const float centre = max.x - right - w * 0.5f;
    const float mid = (min.y + max.y) * 0.5f;
    const float h = w * 0.5f;  // from its flat side to its tip
    const float base = open ? centre + h * 0.5f : centre - h * 0.5f;
    const float tip = open ? centre - h * 0.5f : centre + h * 0.5f;
    ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(base, mid - w * 0.5f),
                                                  ImVec2(base, mid + w * 0.5f), ImVec2(tip, mid),
                                                  ImGui::GetColorU32(kSubtleTextColor));
}

// Steps the slide one frame toward the open flag, so it takes kSlideSeconds
// to go all the way.
void step_slide(LibraryViewState& ui) {
    const float target = ui.settings_column_open ? 1.0f : 0.0f;
    const float step = ImGui::GetIO().DeltaTime / kSlideSeconds;
    float& slide = ui.settings_column_slide;
    slide = slide < target ? std::min(target, slide + step) : std::max(target, slide - step);
}

// True when a popup the column's form opened (one of its lists) is open.
// A popup's parent window is the window it was begun in.
bool column_list_open(const ImGuiWindow* column) {
    for (const ImGuiPopupData& popup : GImGui->OpenPopupStack)
        if (popup.Window != nullptr && popup.Window->ParentWindow == column) return true;
    return false;
}

}  // namespace

void render_settings_column(AppState& app) {
    LibraryViewState& ui = app.library_ui;
    // At the slide's fraction of the full width, read from an earlier frame.
    // Before the column has drawn once that width is unknown, so it is drawn
    // 1 px wide for a frame, which lays the form out to be read.
    const bool measured = ui.settings_column_w > 0.0f;
    const float slid_w = ui.settings_column_w * ui.settings_column_slide;
    // A slide that leaves less than a pixel of the column draws none of it.
    // Dear ImGui would widen so narrow a child to its smallest window width
    // (IMGUI_WINDOW_HARD_MIN_SIZE), a strip left of the library on a frame
    // when the column is all but folded: step_slide's float steps can stop a
    // hair above 0 on the frame before they reach it.
    if (ui.settings_column_slide <= 0.0f || (measured && slid_w < 1.0f)) {
        ui.settings_list_was_open = false;
        return;
    }
    const float w = measured ? slid_w : 1.0f;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kPanelBg);
    const bool shown = ImGui::BeginChild(kColumnId, ImVec2(w, 0.0f),
                                         ImGuiChildFlags_AlwaysUseWindowPadding,
                                         ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleColor();
    bool list_open = false;
    if (shown) {
        render_panel(app, ui.settings_lock_this_frame);
        // The full width is what the form asked for, whatever the slide cut
        // off. The form's tables report the width ImGui fitted them to as the
        // window's ideal size (ui/column_widths.h leaves this form to ImGui);
        // the column adds its own padding, and its scrollbar when the form is
        // taller than the room.
        const ImGuiWindow* column = ImGui::GetCurrentWindow();
        const float content =
            std::max(column->DC.CursorMaxPos.x, column->DC.IdealMaxPos.x) - column->DC.CursorStartPos.x;
        ui.settings_column_w =
            content + ImGui::GetStyle().WindowPadding.x * 2.0f + column->ScrollbarSizes.x;
        list_open = column_list_open(column);
    }
    ImGui::EndChild();
    ui.settings_list_was_open = list_open;
    ImGui::SameLine(0.0f, 0.0f);
}

void render_settings_button(AppState& app, float room_after) {
    // Read once: a batch that ends on its worker mid-frame must not leave the
    // button saying "(locked)" over a panel of enabled controls.
    const AppState::SettingsLock lock = app.settings_lock();
    const bool locked = lock != AppState::SettingsLock::None;
    LibraryViewState& ui = app.library_ui;
    // The column draws later this frame (render_settings_column), from this
    // same read.
    ui.settings_lock_this_frame = locked;

    // Dear ImGui closes an open list on Esc in NewFrame, but the key still
    // reads as pressed for the rest of the frame. With no popup left open
    // behind it, the song panel's own Esc (details_panel.cpp) would close the
    // song too, so claim the Esc that closed one of the column's lists. Any
    // other Esc is left to the song panel: Esc does nothing to the column.
    if (ui.settings_list_was_open && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        ImGui::SetKeyOwner(ImGuiKey_Escape, ImGui::GetID(kColumnId), ImGuiInputFlags_LockThisFrame);

    step_slide(ui);
    const float slide = ui.settings_column_slide;

    const ImGuiStyle& style = ImGui::GetStyle();
    const std::string label = settings_button_label(app.settings, locked);
    const float arrow_w = ImGui::GetFontSize() * 0.5f;
    const float chrome = style.FramePadding.x * 2.0f + style.ItemInnerSpacing.x + arrow_w;
    // Folded, the button gets the room the rest of the row leaves, and never
    // less than the default label needs; a longer label is cut to that room.
    // When even the default label leaves the rest no room, the rest starts a
    // line of its own and the button has this whole line.
    const float least = ImGui::CalcTextSize(default_settings_button_label().c_str()).x + chrome;
    const float avail = ImGui::GetContentRegionAvail().x;
    const bool rest_beside = fits_in_row(ImGui::GetCursorScreenPos().x,
                                         least + style.ItemSpacing.x + room_after,
                                         ImGui::GetCurrentWindow()->WorkRect.Max.x);
    const float room =
        std::max(rest_beside ? avail - room_after - style.ItemSpacing.x : avail, least);
    const float folded_w = std::min(ImGui::CalcTextSize(label.c_str()).x, room - chrome) + chrome;
    // Open, it is as wide as the column; on the way it follows the slide.
    // Before the column has drawn once its width is unknown, so the button
    // keeps its folded width until then.
    const float open_w = ui.settings_column_w > 0.0f ? ui.settings_column_w : folded_w;
    const float button_w = folded_w + (open_w - folded_w) * slide;
    const float text_room = std::max(0.0f, button_w - chrome);
    const std::string shown = render::ellipsize(label, text_room, text_width);

    // Open, the button wears the theme's pressed-frame colour.
    const ImGuiCol face = ui.settings_column_open ? ImGuiCol_FrameBgActive : ImGuiCol_FrameBg;
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(face));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    // The one button whose label starts at the left, so its cut label reads
    // from the start: the exception the user's answer 6 keeps to
    // apply_theme's centred button labels (ui/theme.cpp).
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
    const bool clicked =
        ImGui::Button((shown + "###analysissettings").c_str(), ImVec2(button_w, 0.0f));
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    draw_column_arrow(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), arrow_w, style.FramePadding.x,
                      ui.settings_column_open);
    if (shown != label) overflow_tooltip(label.c_str());

    if (clicked) {
        ui.settings_column_open = !ui.settings_column_open;
        remember_settings_column_open(ui.settings_column_open);
    }
    // The rest of the row follows on this line when it fits; below that it
    // starts a line of its own.
    if (fits_on_line(room_after, style.ItemSpacing.x)) ImGui::SameLine();
}

}  // namespace hydra::ui::detail
