// The library pane: the heading, the search box with its hint and errors,
// the status chips, and the sortable, scrolling table of every chart.
// What it shows comes from AppState::library (ui/library_model.h); this file
// draws it and hands clicks back.

#include "ui/library_parts.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "app/html_page.h"  // kNothingMatches, search_hint
#include "app/library_query.h"
#include "app/user_messages.h"  // stale_text, stale_chip_text, kNotAnalyzedText, stored_failure_text
#include "core/model.h"         // group_thousands, counted
#include "imgui.h"
#include "imgui_internal.h"  // ImGuiSelectableFlags_SpanAvailWidth
#include "ui/app_state.h"
#include "ui/column_widths.h"
#include "ui/library_model.h"
#include "ui/list_scroll.h"
#include "ui/text_role.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace hydra::ui::detail {

namespace {

// The chips' look, from the approved mockup: the selected chip is filled
// teal with an accent border, the others are outlined only. White on the
// selected fill is about 7:1.
const ImVec4 kChipOnColor{0 / 255.0f, 102 / 255.0f, 102 / 255.0f, 1.0f};
const ImVec4 kChipOnHoveredColor{0 / 255.0f, 122 / 255.0f, 122 / 255.0f, 1.0f};
const ImVec4 kChipOffColor{0.0f, 0.0f, 0.0f, 0.0f};
const ImVec4 kChipOffHoveredColor{60 / 255.0f, 60 / 255.0f, 64 / 255.0f, 1.0f};
const ImVec4 kChipOffBorderColor{74 / 255.0f, 74 / 255.0f, 80 / 255.0f, 1.0f};

// Matched text: a dark gold box behind it and light gold letters (the
// mockup's highlight).
const ImU32 kMatchBgColor = IM_COL32(0x4d, 0x42, 0x00, 0xff);
const ImU32 kMatchTextColor = IM_COL32(0xff, 0xe6, 0x80, 0xff);

// The colour of a row's Best path cell, by the row's status.
ImVec4 best_path_color(store::RecordStatus status) {
    switch (status) {
        case store::RecordStatus::Ready: return kBestPathColor;
        case store::RecordStatus::Stale: return kWarningColor;
        case store::RecordStatus::CantAnalyze: return kDimTextColor;
        case store::RecordStatus::NotAnalyzed: break;
    }
    return kNewSongColor;
}

// Whether the open game's songs come from its install rather than the user's
// chart folders (GameRules::song_source): then no song has a folder.
bool songs_from_install(const AppState& app) {
    return app::game_rules(app.game_mode()).song_source == LibraryKind::GameInstall;
}

void clear_search(AppState& app) {
    app.library_ui.search_buf[0] = '\0';
    app.library_ui.search_pending = false;
    app.library_ui.search_applied_at = ImGui::GetTime();
    app.set_search("");
}

// "Library", then library_heading_count's words.
void render_heading(AppState& app) {
    ImGui::TextUnformatted("Library");
    ImGui::SameLine();
    const std::string count = library_heading_count(app.library_shown_count(), app.library.rows().size(),
                                                    app::game_rules(app.game_mode()));
    ImGui::TextColored(kNewSongColor, "%s", count.c_str());
}

// The popup's two columns, laid out by the width rule (ui/column_widths.h).
// The key never cuts; the meaning, the one text column, takes all the room the
// key leaves and wraps inside it.
constexpr size_t kTipKeyColumn = 0;
constexpr size_t kTipMeaningColumn = 1;

std::vector<ColumnSpec> search_tips_column_specs() {
    std::vector<ColumnSpec> specs = {
        {"Key", false, 0.0f, measure_in_role(TextRole::Notation)},
        {"What it does", true, 0.0f, measure_in_role(TextRole::Label), 100}};
    const WidthOf label = measure_in_role(TextRole::Label);
    for (ColumnSpec& spec : specs) spec.header_width_of = label;
    return specs;
}

// Column `c`'s text in a tip's row, the text its cell draws.
std::string search_tip_cell(const app::SearchTip& tip, size_t c) {
    return std::string(c == kTipKeyColumn ? tip.example : tip.meaning);
}

// How tall each tip's meaning is once it wraps at the width the rule gave
// that column, for begin_small_table's table height.
std::vector<float> search_tip_meaning_heights(const std::vector<app::SearchTip>& tips,
                                              const ColumnLayout& layout) {
    ScopedFont font(TextRole::Label);
    std::vector<float> heights;
    heights.reserve(tips.size());
    for (const app::SearchTip& tip : tips)
        heights.push_back(ImGui::CalcTextSize(search_tip_cell(tip, kTipMeaningColumn).c_str(),
                                              nullptr, false, layout.widths[kTipMeaningColumn])
                              .y);
    return heights;
}

}  // namespace

std::vector<app::SearchTip> shown_search_tips(app::GameMode game) {
    std::vector<app::SearchTip> out;
    for (const app::SearchTip& tip : app::search_tips(game)) {
        // The query parser, not a spelling of the key, says which tip is the
        // folder one.
        bool folder_tip = false;
        const GameRules& rules = app::game_rules(game);
        for (const app::QueryTerm& term : app::parse_library_query(tip.example, rules).terms)
            folder_tip = folder_tip || term.field == app::QueryField::Folder;
        if (folder_tip && rules.song_source == LibraryKind::GameInstall) continue;
        out.push_back(tip);
    }
    return out;
}

const char* library_table_id(const AppState& app) {
    return songs_from_install(app) ? "##stagetourtable" : "##librarytable";
}

namespace {

// The "Search tips" link after the line under the search box, and the popup
// it opens: each of shown_search_tips() on its own row, then
// search_tips_note(). The popup starts at `line_left` under the link and is
// `pane_w` wide, the library pane's width, so its meanings wrap inside the
// pane. Escape or a click outside closes it; neither touches the search text.
void render_search_tips(float line_left, float pane_w) {
    static constexpr const char* kLink = "Search tips##searchtips";
    static constexpr const char* kPopup = "##searchtipspopup";
    const ImGuiID popup_id = ImGui::GetID(kPopup);

    // Dear ImGui closes an open popup on Esc in NewFrame, but the key still
    // reads as pressed for the rest of the frame. Claim it, so the song
    // panel's own Esc (details_panel.cpp) doesn't close that too. The same
    // claim as the settings panel's (settings_bar.cpp); whether the popup was
    // open last frame is kept in this window's ImGui storage.
    ImGuiStorage* storage = ImGui::GetStateStorage();
    if (storage->GetBool(popup_id) && !ImGui::IsPopupOpen(popup_id, ImGuiPopupFlags_None) &&
        ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        ImGui::SetKeyOwner(ImGuiKey_Escape, popup_id, ImGuiInputFlags_LockThisFrame);

    if (fits_on_line(ImGui::CalcTextSize(kLink, nullptr, true).x, ImGui::GetStyle().ItemSpacing.x))
        ImGui::SameLine();
    if (ImGui::TextLink(kLink)) ImGui::OpenPopup(kPopup);

    ImGui::SetNextWindowPos(ImVec2(line_left, ImGui::GetItemRectMax().y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(pane_w, 0.0f), ImGuiCond_Always);
    if (ImGui::BeginPopup(kPopup)) {
        const std::vector<app::SearchTip> tips = shown_search_tips(app::game_mode());
        if (begin_small_table(
                "##searchtipstable", ImGuiTableFlags_None, search_tips_column_specs(), tips.size(),
                [&](size_t r, size_t c) { return search_tip_cell(tips[r], c); },
                [&](const ColumnLayout& layout) {
                    return search_tip_meaning_heights(tips, layout);
                })) {
            {
                ScopedFont font(TextRole::Label);
                ImGui::TableHeadersRow();
            }
            for (const app::SearchTip& tip : tips) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                {
                    ScopedBaselineFont font(TextRole::Notation);
                    ImGui::TextUnformatted(search_tip_cell(tip, kTipKeyColumn).c_str());
                }
                ImGui::TableNextColumn();
                ScopedFont font(TextRole::Label);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(search_tip_cell(tip, kTipMeaningColumn).c_str());
                ImGui::PopTextWrapPos();
            }
            ImGui::EndTable();
        }
        {
            const std::string_view note = app::search_tips_note();
            ScopedFont font(TextRole::Prose);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(note.data(), note.data() + note.size());
            ImGui::PopTextWrapPos();
        }
        ImGui::EndPopup();
    }
    storage->SetBool(popup_id, ImGui::IsPopupOpen(popup_id, ImGuiPopupFlags_None));
}

void render_search_box(AppState& app) {
    LibraryViewState& ui = app.library_ui;
    char (&buf)[256] = ui.search_buf;
    if (!ui.search_synced) {
        std::snprintf(buf, sizeof(buf), "%s", app.search.c_str());
        ui.search_synced = true;
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    const float clear_w = button_slot_width("X##clearsearch");
    ImGui::SetNextItemWidth(-(clear_w + style.ItemSpacing.x));

    // Ctrl+F jumps here from anywhere except behind a dialog: focusing a
    // control behind an open popup would fight its focus.
    const bool any_popup =
        ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (!any_popup && !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F))
        ImGui::SetKeyboardFocusHere();

    const std::string& search_hint = library_search_hint(songs_from_install(app));
    // EscapeClearsAll: the first Escape empties the box, the next leaves it.
    bool edited = false;
    {
        ScopedFont font(TextRole::Control);
        edited = ImGui::InputTextWithHint("##search", search_hint.c_str(), buf, sizeof(buf),
                                          ImGuiInputTextFlags_EscapeClearsAll);
    }
    hint("Ctrl+F jumps here. Esc clears it.");
    if (edited) ui.search_pending = true;

    // An emptied box applies at once; typing applies at most once per the
    // named constant's interval.
    const double now = ImGui::GetTime();
    if (ui.search_pending &&
        (buf[0] == '\0' || now - ui.search_applied_at >= AppState::kSearchThrottleSeconds)) {
        ui.search_pending = false;
        ui.search_applied_at = now;
        app.set_search(buf);
    }
    if (ui.search_pending) app.deadlines.add(ui.search_applied_at + AppState::kSearchThrottleSeconds);

    ImGui::SameLine();
    if (ImGui::Button("X##clearsearch")) clear_search(app);
    hint("Clear search (Esc)");

    // One short line and the Search tips link, then what the box couldn't
    // read. The keys themselves live in the popup (decision 10 of
    // docs/superpowers/plans/2026-10-24-album-search.md (removed; git show 444631e6:docs/superpowers/plans/2026-10-24-album-search.md)),
    // so this line never grows.
    const float line_left = ImGui::GetCursorScreenPos().x;
    const float pane_w = ImGui::GetContentRegionAvail().x;
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kNewSongColor, "%s", kSearchLineText);
    ImGui::PopTextWrapPos();
    render_search_tips(line_left, pane_w);
    ImGui::PushTextWrapPos(0.0f);
    for (const std::string& error : app.library.query().errors)
        ImGui::TextColored(kWarningColor, "%s", error.c_str());
    ImGui::PopTextWrapPos();
}

bool chip_button(const char* label, bool on, bool disabled) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ImGui::GetFrameHeight() * 0.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, on ? kChipOnColor : kChipOffColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? kChipOnHoveredColor : kChipOffHoveredColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, on ? kChipOnHoveredColor : kChipOffHoveredColor);
    ImGui::PushStyleColor(ImGuiCol_Border, on ? kAccentColor : kChipOffBorderColor);
    begin_disabled_button(disabled);
    const bool clicked = ImGui::Button(label);
    end_disabled_button(disabled);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
    return clicked;
}

// All, then one chip per record status, each with its count over what the
// search matches. A status chip shows status_label's word; All keeps its
// own. A group with nothing in it can't be picked.
void render_chips(AppState& app) {
    static constexpr StatusChip kChips[] = {StatusChip::All, StatusChip::NotAnalyzed,
                                            StatusChip::Stale, StatusChip::Analyzed,
                                            StatusChip::CantAnalyze};
    const ChipCounts& counts = app.library.counts();
    // A chip that doesn't fit after the last one starts a new line. A
    // button's width is known before it is drawn (button_slot_width).
    const ImGuiStyle& style = ImGui::GetStyle();
    for (size_t i = 0; i < std::size(kChips); ++i) {
        const StatusChip chip = kChips[i];
        const size_t n = counts.of(chip);
        const std::string label = chip_label(chip, n);
        if (i > 0 && fits_on_line(button_slot_width(label.c_str()), style.ItemSpacing.x))
            ImGui::SameLine();
        const bool on = app.library.chip() == chip;
        if (chip_button(label.c_str(), on, !on && n == 0)) app.library.set_chip(chip);
        if (chip == StatusChip::Stale) hint(app::stale_chip_text().c_str());
    }
}

// Draws the matched parts of text already drawn at `pos` again, in the
// highlight colours, clipped at max_x.
void overlay_matches(ImVec2 pos, const std::string& text, const std::vector<app::MatchSpan>& spans,
                     float max_x) {
    if (spans.empty()) return;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float h = ImGui::GetTextLineHeight();
    draw->PushClipRect(pos, ImVec2(max_x, pos.y + h), true);
    for (const app::MatchSpan& s : spans) {
        const float x0 = pos.x + ImGui::CalcTextSize(text.data(), text.data() + s.begin).x;
        const float x1 = pos.x + ImGui::CalcTextSize(text.data(), text.data() + s.end).x;
        if (x0 >= max_x) break;
        draw->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x1, pos.y + h), kMatchBgColor, 2.0f);
        draw->AddText(ImVec2(x0, pos.y), kMatchTextColor, text.data() + s.begin,
                      text.data() + s.end);
    }
    draw->PopClipRect();
}

// A cell's text, ellipsized, with the query's matches highlighted.
void cell_text(const std::string& text, const std::vector<app::MatchSpan>& spans) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float max_x = pos.x + ImGui::GetContentRegionAvail().x;
    text_ellipsized(text.c_str());
    overlay_matches(pos, text, spans, max_x);
}

// Draws a row's cut title at `pos`. It goes straight to the draw list: the
// row's Selectable already gave the text log the full title.
void draw_cut_title(ImVec2 pos, const std::string& shown) {
    ImGui::GetWindowDrawList()->AddText(pos, ImGui::GetColorU32(ImGuiCol_Text), shown.c_str());
}

// A second line in a row, drawn dim under a cell's text, with the search's
// matches on it. render_table's title_line and artist_line say when each one
// is drawn.
struct SecondLine {
    std::string text;
    std::vector<app::MatchSpan> spans;
};

// The line under a title: the row's folder, with the query's folder matches.
// A song from the game's install has no folder (songs_from_install), and its
// line is the song's length (length_line), which no search matches.
SecondLine second_line(const app::LibraryQuery& q, const LibraryRow& row, bool from_install) {
    SecondLine line;
    if (from_install) {
        line.text = length_line(row);
        return line;
    }
    line.text = library_cell_text(row, kColumnFolder);
    line.spans = app::match_spans(q, app::QueryField::Folder, line.text);
    return line;
}

// The line under a row's artist: the row's album, blank for a blank album,
// with the query's album matches while a word search is on.
SecondLine album_line(const app::LibraryQuery& q, const LibraryRow& row, bool searching_words) {
    SecondLine line;
    line.text = library_cell_text(row, kColumnAlbum);
    if (searching_words) line.spans = app::match_spans(q, app::QueryField::Album, line.text);
    return line;
}

// Draws a second line at `pos` in the dim colour, its matches highlighted up
// to max_x.
void draw_second_line(ImVec2 pos, const SecondLine& line, float max_x) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushStyleColor(ImGuiCol_Text, kNewSongColor);
    text_ellipsized(line.text.c_str());
    ImGui::PopStyleColor();
    overlay_matches(pos, line.text, line.spans, max_x);
}

// The table's columns as the width rule (ui/column_widths.h) sees them. Each
// one is text that ends in "…" when its cell is too short, so each may cut,
// and each takes its share of the room (D263 item 2).
std::vector<ColumnSpec> library_column_specs() {
    std::vector<ColumnSpec> specs(kLibraryColumnCount);
    specs[kColumnTitle] = {"Title", true, 0.0f, {}, 17};
    specs[kColumnArtist] = {"Artist", true, 0.0f, {}, 10};
    specs[kColumnAlbum] = {"Album", true, 0.0f, {}, 14};
    specs[kColumnCharter] = {"Charter", true, 0.0f, {}, 9};
    specs[kColumnFolder] = {"Folder", true, 0.0f, {}, 25};
    specs[kColumnBestPath] = {"Best path", true, 0.0f, {}, 25};
    // The header row draws in Label, each cell in its column's role.
    const WidthOf label = measure_in_role(TextRole::Label);
    for (int c = 0; c < kLibraryColumnCount; ++c) {
        ColumnSpec& spec = specs[static_cast<size_t>(c)];
        spec.header_width_of = label;
        spec.width_of =
            measure_in_role(c == kColumnBestPath ? TextRole::Notation : TextRole::Title);
    }
    return specs;
}

// Brings the table's cached measure up to date when the UI scale changed.
// Every column is text, and measure_widths never reads a text column's cells,
// so the measure takes no rows: new rows or new summaries change nothing.
void update_column_widths(AppState& app) {
    LibraryViewState::ColumnWidths& cache = app.library_ui.column_widths;
    if (cache.measured.stale()) {
        cache.specs = library_column_specs();
        cache.measured = measure_widths(cache.specs, 0, CellText());
    }
}

// The ImGui id of the library table drawn last frame (render_table), so a
// frame that draws the other mode's table knows it is new.
ImGuiID last_table_id = 0;

void render_table(AppState& app, ImVec2 size) {
    update_column_widths(app);
    LibraryViewState::ColumnWidths& widths = app.library_ui.column_widths;
    const std::vector<ColumnSpec>& columns = widths.specs;
    // A library of songs from the game's install has every column but Folder,
    // with each song's length under its title when that line is drawn
    // (title_line below), in a table of its own (library_table_id).
    const bool from_install = songs_from_install(app);
    const char* table_id = library_table_id(app);
    // A dragged column holds until the rows reload or the search changes.
    // Both counters only ever go up, so their sum moves whenever either does.
    const std::uint64_t reset_key = app.library.rows_version() + app.library.query_version();
    widths.room = table_room(table_id, size.x, columns.size(), reset_key);
    const ColumnLayout layout = place_columns(widths.measured, columns, widths.room);
    if (!ImGui::BeginTable(table_id, kLibraryColumnCount, table_flags(), size, layout.inner_width))
        return;

    ImGui::TableSetupScrollFreeze(0, 1);  // the header row stays on screen
    // Each column's user ID is its LibrarySort value (sort_of), which the
    // sort spec hands back below.
    const auto user_id = [](int column) { return static_cast<ImGuiID>(sort_of(column)); };
    // A song from the install has no folder, so its table leaves the Folder
    // column out: off, and out of the header's menu.
    const ImGuiTableColumnFlags no_folder = from_install ? ImGuiTableColumnFlags_Disabled : 0;
    setup_column(columns[kColumnTitle], layout, kColumnTitle,
                 ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_NoHide,
                 user_id(kColumnTitle));
    setup_column(columns[kColumnArtist], layout, kColumnArtist, 0, user_id(kColumnArtist));
    setup_column(columns[kColumnAlbum], layout, kColumnAlbum, 0, user_id(kColumnAlbum));
    setup_column(columns[kColumnCharter], layout, kColumnCharter, 0, user_id(kColumnCharter));
    setup_column(columns[kColumnFolder], layout, kColumnFolder, no_folder, user_id(kColumnFolder));
    // Highest score first on the first click.
    setup_column(columns[kColumnBestPath], layout, kColumnBestPath,
                 ImGuiTableColumnFlags_PreferSortDescending, user_id(kColumnBestPath));

    // The columns always stay in the order set up above (imgui#9519).
    keep_table_column_order();

    // Album, Charter and Folder make way for the song panel: hidden when it
    // opens, shown when it closes. In between, the header's right-click menu
    // shows or hides any column but Title.
    // On the table's first frame ImGui loads hydra_ui.ini's saved column state
    // after this point, so a column saved hidden would win over the panel.
    // The panel's choice goes in once that frame is over, as the report
    // tables wait to push their sort (report_frame::table).
    // Both tables take the panel's choice. columns_for_panel is the table's
    // drawn last frame, so a table drawn in place of the other one (a mode
    // switch) takes the choice afresh. A Disabled column (Folder, in the
    // install's table) stays off whatever this sets.
    if (last_table_id != ImGui::GetCurrentTable()->ID) app.library_ui.columns_for_panel.reset();
    last_table_id = ImGui::GetCurrentTable()->ID;
    const bool panel_open = app.details_open();
    if (table_settled() && app.library_ui.columns_for_panel != panel_open) {
        ImGui::TableSetColumnEnabled(kColumnAlbum, !panel_open);
        ImGui::TableSetColumnEnabled(kColumnCharter, !panel_open);
        ImGui::TableSetColumnEnabled(kColumnFolder, !panel_open);
        app.library_ui.columns_for_panel = panel_open;
    }
    apply_column_widths(layout);
    ImGui::TableHeadersRow();

    if (ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs()) {
        if ((specs->SpecsDirty || !app.library_ui.sort_synced) && specs->SpecsCount > 0) {
            const ImGuiTableColumnSortSpecs& s = specs->Specs[0];
            app.library.set_sort(static_cast<LibrarySort>(s.ColumnUserID),  // user_id above
                                 s.SortDirection != ImGuiSortDirection_Descending);
        }
        specs->SpecsDirty = false;
        app.library_ui.sort_synced = true;
    }

    const app::LibraryQuery& q = app.library.query();
    const bool folder_shown =
        (ImGui::TableGetColumnFlags(kColumnFolder) & ImGuiTableColumnFlags_IsEnabled) != 0;
    const bool album_shown =
        (ImGui::TableGetColumnFlags(kColumnAlbum) & ImGuiTableColumnFlags_IsEnabled) != 0;
    const bool artist_shown =
        (ImGui::TableGetColumnFlags(kColumnArtist) & ImGuiTableColumnFlags_IsEnabled) != 0;
    const bool searching_words = !q.terms.empty();
    // Which second lines this frame draws. The title's (second_line) is for
    // any frame with a song open and the folder hidden, search or not, in
    // either table; the install's table never shows its Folder column, so
    // there it follows only whether a song is open. The artist's (album_line)
    // is for any frame where the album has no column of its own but Artist
    // is there to carry it.
    const bool title_line = panel_open && !folder_shown;
    const bool artist_line = !album_shown && artist_shown;
    // Every row gets the same height (the clipper needs that): two lines
    // while either second line is drawn.
    const bool two_lines = title_line || artist_line;
    const float line_h = ImGui::GetTextLineHeight();
    const float line_gap = ImGui::GetStyle().ItemSpacing.y;
    const float row_h = two_lines ? line_h * 2.0f + line_gap : line_h;

    const std::vector<size_t>& order = app.library_view_order();
    const std::vector<LibraryRow>& rows = app.library.rows();
    const std::optional<store::ChartLibraryEntry>& open_song = app.open_song_entry();
    const std::string selected_path = open_song ? row_key(*open_song) : std::string();

    // A new selection asks the scroll owner (ui/list_scroll.h), once, how to
    // move the list to its row. Only a change of the selected song counts: a
    // reload that keeps the open song (follow_selected_row) moves nothing.
    // Rows of a new height (row_h above, which the song panel changes by
    // hiding Album) and a new search text (the model's query_version, which
    // only the search box moves) ask the same owner whether the selected row
    // moves, and how. The panel's click and the new height can land on the
    // same frame, so a clicked row's place counts too.
    const std::uint64_t search = app.library.query_version();
    const bool new_selection = selected_path != app.library_ui.scrolled_to;
    const RowPlace last_place = app.library_ui.row_place;
    const KeepRow keep = row_keeps_place(last_place, row_h, search, selected_path);
    std::optional<size_t> scroll_to;
    std::optional<size_t> keep_at;
    if (new_selection) app.library_ui.scrolled_to = selected_path;
    if (new_selection || keep != KeepRow::None)
        for (size_t k = 0; k < order.size(); ++k)
            if (app.is_selected_row(rows[order[k]].entry)) {
                if (new_selection) scroll_to = k;
                if (keep != KeepRow::None) keep_at = k;
                break;
            }
    // This frame's place of the selected row, filled in when that row is drawn.
    RowPlace place{row_h, std::string(), std::nullopt, search};

    // Only the rows on screen are drawn, and the row a scroll is aimed at.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(order.size()));
    if (scroll_to) clipper.IncludeItemByIndex(static_cast<int>(*scroll_to));
    if (keep_at) clipper.IncludeItemByIndex(static_cast<int>(*keep_at));
    while (clipper.Step()) {
        for (int k = clipper.DisplayStart; k < clipper.DisplayEnd; ++k) {
            const size_t index = order[static_cast<size_t>(k)];
            const LibraryRow& row = rows[index];
            ImGui::TableNextRow(ImGuiTableRowFlags_None, row_h);
            ImGui::PushID(static_cast<int>(index));

            // The row's Selectable goes first, spanning every column, so the
            // whole row is one click target. Its label is the title; GUI tests
            // click a row by its own ID path (library_row_ref), since rows
            // that share a title share the label.
            ImGui::TableSetColumnIndex(kColumnTitle);
            const ImVec2 title_pos = ImGui::GetCursorScreenPos();
            const float title_w = ImGui::GetContentRegionAvail().x;
            const bool selected = app.is_selected_row(row.entry);
            // A title too long for its cell ends in "..." like the other
            // columns: the Selectable keeps its label (its ID, and the text
            // log) but draws it invisibly and lays out only the cell's width,
            // and the cut title is drawn over it. The cut is the one cutting
            // rule (render::ellipsize, measured with text_width), which hands
            // a title that fits back unchanged: that is the fit test. Its
            // kept width is where the search highlight stops, before the "…".
            float title_kept_w = 0.0f;
            const std::string title = library_cell_text(row, kColumnTitle);
            const std::string title_shown =
                render::ellipsize(title, title_w, text_width, title_kept_w);
            const bool title_cut = title_shown != title;
            if (title_cut) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGuiSelectableFlags row_flags = ImGuiSelectableFlags_SpanAllColumns;
            if (title_cut) row_flags |= ImGuiSelectableFlags_SpanAvailWidth;
            const bool clicked = ImGui::Selectable(title.c_str(), selected, row_flags,
                                                   ImVec2(title_cut ? title_w : 0.0f, row_h));
            if (title_cut) ImGui::PopStyleColor();
            if (clicked) app.select(row.entry, SelectionSource::Click);
            if (ImGui::TableGetHoveredColumn() == kColumnTitle && title_cut)
                overflow_tooltip(title.c_str());
            if (title_cut) draw_cut_title(title_pos, title_shown);
            const float title_text_w = title_cut ? title_kept_w : title_w;
            if (scroll_to && *scroll_to == static_cast<size_t>(k))
                scroll_last_row(selection_scroll(app.last_selection_source));
            if (keep_at && *keep_at == static_cast<size_t>(k)) move_kept_row(keep, last_place);
            if (selected || clicked) place = place_of_last_row(row_h, search, row_key(row.entry));
            if (searching_words)
                overlay_matches(title_pos, title,
                                app::match_spans(q, app::QueryField::Title, title),
                                title_pos.x + title_text_w);
            if (title_line) {
                const SecondLine line = second_line(q, row, from_install);
                draw_second_line(ImVec2(title_pos.x, title_pos.y + line_h + line_gap), line,
                                 title_pos.x + title_w);
            }

            // Every column but Title can be hidden from the header menu, and a
            // hidden column's TableSetColumnIndex returns false. Each cell
            // draws library_cell_text, the text its column is measured from.
            const auto searched_cell = [&](int column, app::QueryField field) {
                if (!ImGui::TableSetColumnIndex(column)) return;
                const std::string text = library_cell_text(row, column);
                cell_text(text, searching_words ? app::match_spans(q, field, text)
                                                : std::vector<app::MatchSpan>{});
            };
            if (ImGui::TableSetColumnIndex(kColumnArtist)) {
                const ImVec2 artist_pos = ImGui::GetCursorScreenPos();
                const float artist_w = ImGui::GetContentRegionAvail().x;
                searched_cell(kColumnArtist, app::QueryField::Artist);
                // The album goes under the artist when artist_line says so.
                if (artist_line) {
                    const SecondLine line = album_line(q, row, searching_words);
                    draw_second_line(ImVec2(artist_pos.x, artist_pos.y + line_h + line_gap),
                                     line, artist_pos.x + artist_w);
                }
            }
            searched_cell(kColumnAlbum, app::QueryField::Album);
            searched_cell(kColumnCharter, app::QueryField::Charter);
            searched_cell(kColumnFolder, app::QueryField::Folder);

            if (!ImGui::TableSetColumnIndex(kColumnBestPath)) {
                ImGui::PopID();
                continue;
            }
            ImGui::PushStyleColor(ImGuiCol_Text, best_path_color(row.status));
            {
                ScopedBaselineFont font(TextRole::Notation);
                text_ellipsized(library_cell_text(row, kColumnBestPath).c_str());
            }
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                switch (row.status) {
                    case store::RecordStatus::NotAnalyzed:
                        ImGui::SetTooltip("%s", app::kNotAnalyzedText);
                        break;
                    case store::RecordStatus::Stale:
                        // This one row's real cause, from the store.
                        ImGui::SetTooltip(
                            "%s", app::stale_text(row.stale_build, row.stale_rules).c_str());
                        break;
                    case store::RecordStatus::CantAnalyze:
                        // This one chart's stored reason, worded as a live
                        // failure of that kind would be.
                        if (row.failure_kind)
                            ImGui::SetTooltip("%s", app::stored_failure_text(*row.failure_kind,
                                                                             row.failure_text)
                                                        .c_str());
                        break;
                    case store::RecordStatus::Ready: break;
                }
            }
            ImGui::PopID();
        }
    }
    app.library_ui.row_place = place;
    ImGui::EndTable();
}

}  // namespace

void render_library(AppState& app) {
    // Job-driven refreshes first, every frame, whatever is drawn below.
    app.tick_library(ImGui::GetTime());
    // An empty library shows the main window's "no songs" message instead.
    if (app.library.rows().empty()) return;

    render_heading(app);
    render_search_box(app);
    render_chips(app);
    ImGui::Spacing();

    if (app.library_shown_count() == 0) {
        // The chips fall back to All when their group empties, so nothing
        // shown means the search matched nothing.
        ImGui::TextUnformatted(app::html::kNothingMatches);
        return;
    }

    const float table_h = std::max(ImGui::GetContentRegionAvail().y,
                                   ImGui::GetTextLineHeightWithSpacing() * 4.0f);
    render_table(app, ImVec2(0.0f, table_h));
}

}  // namespace hydra::ui::detail
