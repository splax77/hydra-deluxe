#include "ui/details_parts.h"

#include "app/config.h"          // GameMode, game_rules
#include "app/display_format.h"  // kAverageMultiplierLabel
#include "core/model.h"          // group_thousands
#include "core/stars.h"
#include "imgui.h"
#include "ui/column_widths.h"
#include "ui/text_role.h"
#include "ui/widgets.h"  // overflow_tooltip

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace hydra::ui::detail {

// A number column, header as a Label and cells as Figures. Defined in
// dynamics_tab.cpp, the other table it serves.
ColumnSpec figure_column_spec(std::string header);

// ---- Stars tab -------------------------------------------------------------

namespace {

// Stage Tour's star cutoffs for this chart, in its approved mockup's words
// and columns. Every number is star_cutoffs()'s under Stage Tour's rules, and
// each factor is the game's own (GameRules::star_multipliers), written as
// short as it reads: "0.5", "1", "1.75".
void render_stage_tour_stars(AppState& app) {
    const GameRules& game = app::game_rules(app::GameMode::StageTour);
    const StarCutoffs sc = star_cutoffs(app.viewed.record->best_path(), game);

    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(
        "Stars come from the score without solo points. Each star needs the chart's base "
        "score times a fixed number, rounded up.");
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    // The view job sets the reading with the record, so a shown record has it.
    ImGui::TextDisabled("%s", app::stage_tour_base_score_line(app.viewed.record->best_path(),
                                                              *app.viewed.reading)
                                  .c_str());
    ImGui::Spacing();

    const std::vector<ColumnSpec> specs = {figure_column_spec("Stars"),
                                           figure_column_spec("Times base"),
                                           figure_column_spec("Score needed")};
    std::vector<std::vector<std::string>> rows;
    for (int stars = 1; stars <= sc.star_count; ++stars) {
        char factor[16];
        std::snprintf(factor, sizeof(factor), "%g",
                      static_cast<double>(game.star_multipliers[stars - 1]));
        rows.push_back({std::to_string(stars), factor, group_thousands(sc.cutoffs[stars - 1])});
    }
    if (begin_small_table("##startable", ImGuiTableFlags_RowBg, specs, rows.size(),
                          [&](size_t r, size_t c) { return rows[r][c]; })) {
        draw_table_headers(specs);
        for (const std::vector<std::string>& row : rows) {
            ImGui::TableNextRow();
            for (const std::string& cell : row) {
                ImGui::TableNextColumn();
                ScopedFont font(TextRole::Figure);
                ImGui::TextUnformatted(cell.c_str());
            }
        }
        ImGui::EndTable();
    }
}

}  // namespace

// The star cutoffs for this chart under the app's game. Every number is
// star_cutoffs()'s, read from the record's best path (the base score and solo
// bonus are the same on every path); this only draws them. The states before
// the table are render_record_state's, shared with the Paths tab. Clone
// Hero's table follows.
void render_stars_panel(AppState& app) {
    if (!render_record_state(app)) return;
    if (app.game_mode() == app::GameMode::StageTour) {
        render_stage_tour_stars(app);
        return;
    }

    const StarCutoffs sc = star_cutoffs(app.viewed.record->best_path());
    const bool has_solo = sc.solo_bonus > 0;

    ImGui::Text("Base score: %s", group_thousands(sc.chart_base_score).c_str());
    if (has_solo)
        ImGui::Text("Solo bonus: %s (not counted toward stars)",
                    group_thousands(sc.solo_bonus).c_str());
    ImGui::Spacing();

    // Every column is a number, a figure column, and never cuts. Each is as
    // wide as the width rule (ui/column_widths.h) says; the rows are a
    // handful, so they are measured each frame.
    constexpr size_t kMultiplierColumn = 1;
    std::vector<ColumnSpec> specs = {figure_column_spec("Stars"),
                                     figure_column_spec(app::kAverageMultiplierLabel),
                                     figure_column_spec("Cutoff")};
    if (has_solo) specs.push_back(figure_column_spec("With full solo bonus"));
    std::vector<std::vector<std::string>> rows;
    for (int stars = 1; stars <= kMaxStars; ++stars) {
        char multiplier[16];
        std::snprintf(multiplier, sizeof(multiplier), "%.1f",
                      static_cast<double>(kStarMultipliers[stars - 1]));
        rows.push_back({std::to_string(stars), multiplier, group_thousands(sc.cutoffs[stars - 1])});
        if (has_solo) rows.back().push_back(group_thousands(sc.with_solo[stars - 1]));
    }
    if (begin_small_table("##startable", ImGuiTableFlags_RowBg, specs, rows.size(),
                          [&](size_t r, size_t c) { return rows[r][c]; })) {
        // The headers, drawn one by one so the factor column can explain
        // itself on hover.
        draw_table_headers(specs, [&](size_t c) {
            if (c == kMultiplierColumn)
                overflow_tooltip(
                    "The average multiplier a path needs for this many stars. The cutoff is "
                    "the Base score times this factor.");
        });
        for (const std::vector<std::string>& row : rows) {
            ImGui::TableNextRow();
            for (const std::string& cell : row) {
                ImGui::TableNextColumn();
                ScopedFont font(TextRole::Figure);
                ImGui::TextUnformatted(cell.c_str());
            }
        }
        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::TextUnformatted(
        "A star counts once your score, without the solo bonus, reaches its cutoff.");
}

}  // namespace hydra::ui::detail
