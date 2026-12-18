// The one column-width rule every table in the app uses (D243 to D245).
// place_columns is its owner.
//
// A column that never cuts is as wide as the widest thing it shows: its
// header or its widest cell, each measured in the font it draws in
// (ColumnSpec::header_width_of and width_of), with any per-cell padding. Columns that may cut their text (text columns) split what is left
// by the fixed shares their table's column list gives them
// (ColumnSpec::share), so a text column's width never follows its text. A
// column the user dragged holds the drag until its table's rows reload
// (table_room's reset key). No column goes below its header's width; when
// even the headers do not fit, the table scrolls sideways instead.
//
// Two small forms stay outside the rule on purpose (the user's answer 2 in
// docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md (removed; git show d6666440:docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md)):
// the batch confirm box's settings table and the Analysis settings panel's
// form. Each lets ImGui fit its columns to their cells and never cuts. The
// grey bars a building report draws hold no text.
//
// The rule has three steps, and only the last one touches ImGui:
//
//   1. Measure, when MeasuredWidths::stale() says so or the cells
//      measure_widths() reads change. measure_widths() reads every row of
//      the number columns and the headers of all. The
//      result is a MeasuredWidths the table keeps beside its rows.
//   2. Place, every frame. place_columns() turns the measure and the room
//      the table has into one width per column and the table's inner width.
//      It is plain arithmetic.
//   3. Apply, every frame. table_room() before BeginTable, setup_column()
//      in place of TableSetupColumn, and apply_column_widths() right after.
//
// A table's frame, in order:
//
//   if (cache.stale()) cache = measure_widths(specs, rows.size(), text);
//   const TableRoom room = table_room("##id", size.x, specs.size(), reset_key);
//   const ColumnLayout layout = place_columns(cache, specs, room);
//   if (ImGui::BeginTable("##id", n, table_flags(), size, layout.inner_width)) {
//       for (int c = 0; c < n; ++c) setup_column(specs[c], layout, c, flags[c]);
//       apply_column_widths(layout);
//       ...headers and rows...
//   }
//
// Every width here is in whole pixels of the current UI scale.

#ifndef HYDRA_UI_COLUMN_WIDTHS_H
#define HYDRA_UI_COLUMN_WIDTHS_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "imgui.h"

namespace hydra::ui {

// A text's width in pixels, in the font a column draws its cells with.
using WidthOf = std::function<float(std::string_view)>;

struct ColumnLayout;
struct MeasuredWidths;
struct TableRoom;

// One column, as the table describes it to the rule.
struct ColumnSpec {
    // A number column with no header, no padding and no measure yet; the
    // caller fills in the public fields.
    ColumnSpec() = default;
    // A column with its share: a text column's whole-percent share of the
    // room, or 0 (the default) for a number column.
    ColumnSpec(std::string header_text, bool cuts, float cell_padding, WidthOf cells,
               int text_share = 0)
        : header(std::move(header_text)),
          may_cut(cuts),
          padding(cell_padding),
          width_of(std::move(cells)),
          share(text_share) {}

    std::string header;
    // True for a text column that may shrink and cut its cells with "…"
    // (Title, Artist, Song, Path...). Numbers and chips never cut.
    bool may_cut = false;
    // Extra width every cell adds beside its text: a chip's outline padding
    // (report_frame::column_spec sets it, from the same chip_pad the chip is
    // drawn with). The header does not get it.
    float padding = 0.0f;
    // Measures this column's cells, and its header too when header_width_of is
    // empty. In the app, measure_in_role() with the cells' text role; in a unit
    // test, a fake.
    WidthOf width_of;
    // Measures this column's header, which draws in a different font from its
    // cells. In the app, measure_in_role(TextRole::Label). Empty: width_of
    // measures the header too.
    WidthOf header_width_of;

private:
    // A text column's whole-percent share of the room the number columns
    // leave. Every text column in a table has one, and a table's shares sum
    // to 100. A number column's stays 0. Set only through the constructor;
    // read only by the rule's two functions below.
    int share = 0;
    friend bool text_shares_sum_to_100(const std::vector<ColumnSpec>& specs);
    friend ColumnLayout place_columns(const MeasuredWidths& measured,
                                      const std::vector<ColumnSpec>& specs, const TableRoom& room);
    friend struct ColumnSpecTestDoor;
};

// Whether `specs` is a well-formed column list: it has no text column, or its
// text columns' shares sum to 100. place_columns asserts it in a debug build;
// a test calls it on a real column list, since the test builds are release.
bool text_shares_sum_to_100(const std::vector<ColumnSpec>& specs);

// Column `column`'s text for row `row`.
using CellText = std::function<std::string(std::size_t row, std::size_t column)>;

// What one measure found, kept beside the rows it measured.
struct MeasuredWidths {
    // Per column: the header's width or the widest cell's (padding
    // included), whichever is wider. ImGui's CellPadding is not in it.
    std::vector<float> widths;
    // Per column: the header's width alone. A cut column never goes below it.
    std::vector<float> header_widths;
    // Per column: the row whose cell is the widest. Empty when the header is
    // at least as wide as every cell (or there are no rows), and always for
    // a text column, whose cells are not measured.
    std::vector<std::optional<std::size_t>> widest_row;
    // g_ui_scale (ui/fonts.h) when the measure was taken. Zero: never measured.
    float scale = 0.0f;

    // True when this measure has to be taken again: it never was, or the UI
    // scale has changed since (every width is in pixels of the current font).
    bool stale() const;
};

// Measures every header, and every row of each column that never cuts. This
// is the slow step: one width_of call per number cell. A text column's cells
// are never read. Call it when the rows are replaced or stale() says so.
MeasuredWidths measure_widths(const std::vector<ColumnSpec>& specs, std::size_t row_count,
                              const CellText& text);

// The room a table has this frame, as ImGui will lay it out.
struct TableRoom {
    // The table's visible width: what its columns and ImGui's spacing between
    // and around them must fit in to need no horizontal scrollbar.
    float available = 0.0f;
    // ImGui's own width around and between the shown columns: cell padding
    // and spacing, for the shown columns only.
    float spacing = 0.0f;
    // Per column, whether ImGui shows it (the user can hide columns). Empty:
    // every column is shown. Hidden columns take no room.
    std::vector<bool> shown;
    // Per column, how wide ImGui drew the column's header last frame, with
    // the room it keeps for the sort arrow and sort-order digit, which text
    // alone does not give. place_columns never goes below it, so a sorted
    // column is never cut in its header. Empty, or 0 for a column: not known
    // yet (the table's first frame); the header's text width stands alone.
    std::vector<float> header_drawn;
    // Per column, the width the user dragged it to, held until the table's
    // reset key changes (table_room). Empty, or no value for a column: not
    // dragged.
    std::vector<std::optional<float>> pinned;
};

// This frame's widths.
struct ColumnLayout {
    // One width per column, whole pixels. A hidden column keeps its measured
    // width, for when it comes back.
    std::vector<float> widths;
    // The width the table lays its shown columns out in: their widths plus
    // the spacing. More than room.available means the table scrolls sideways.
    float inner_width = 0.0f;
    // The inner width with every text column at its header's width (a drag
    // on one not counted): the narrowest the table gets before it scrolls.
    // This is the whole table's
    // minimum. A report window's own minimum width is only its first five
    // columns (D103 item 14), so it does not read this; see
    // report_frame::note_min_size.
    float min_inner_width = 0.0f;
};

// This frame's width for every column: the rule in the header comment above,
// worked out in whole pixels. Hidden columns take no room, and the shown
// text columns split by the shares of the shown ones alone. A header's width
// is its text or, when wider, room.header_drawn; a column is never narrower
// than it. In a debug build it asserts that a table's text shares sum to 100.
ColumnLayout place_columns(const MeasuredWidths& measured, const std::vector<ColumnSpec>& specs,
                           const TableRoom& room);

// ---- The ImGui side -------------------------------------------------------

// The flags the rule needs from any table that goes through it. ScrollX lets
// the table scroll sideways when its columns don't fit; the rule sets every
// column's width itself, so ImGui's own sizing policy has nothing left to
// decide. A table with its own look (borders, no sorting) adds its own flags
// to these.
ImGuiTableFlags scroll_fixed_flags();

// The flags the Library and the report tables start from: scroll_fixed_flags
// plus the list look they share (sorting, hiding, resizing, row stripes).
ImGuiTableFlags table_flags();

// A WidthOf that measures in `font` at `size`, as ImGui would draw it. The
// one-argument form uses the current font size; with no font, the current
// font. Call it inside a frame; keep the result only for one measure, since
// a UI scale change changes the size.
WidthOf measure_in_font(ImFont* font, float size);
WidthOf measure_in_font(ImFont* font = nullptr);

// The room table `str_id` has this frame, for place_columns. Call it before
// BeginTable, in the window the table goes in, with the outer width that
// BeginTable gets (0 or less: ImGui's usual "the rest of the line" rule). It
// reads what ImGui knew of the table last frame: its spacing, its hidden
// columns, the width each header was drawn at and whether it showed a
// vertical scrollbar. It also reads the columns the user dragged
// (TableRoom::pinned), which apply_column_widths remembers. `reset_key` is a
// number that changes when the table's rows do; a new one lets every drag
// go. Before the table's first frame it assumes no spacing, every column
// shown, no header wider than its text and no drag.
TableRoom table_room(const char* str_id, float outer_width, std::size_t column_count,
                     std::uint64_t reset_key = 0);

// The width the first `count` columns take with no room to share: each at its
// narrowest (a cut column at its header's width) plus ImGui's cell padding on
// both sides, every one counted as shown. Only `room.header_drawn` is read.
// The report window's minimum width asks for its first five columns (D103
// item 14).
float first_columns_min_width(const MeasuredWidths& measured, const std::vector<ColumnSpec>& specs,
                              const TableRoom& room, std::size_t count);

// How tall each row's tallest wrapped cell is, given this frame's layout (for
// begin_small_table's table height).
using CellHeights = std::function<std::vector<float>(const ColumnLayout&)>;

// The whole frame of a small table whose rows are all at hand, up to and
// including BeginTable and the column setup: it measures `rows` rows now
// (they are a handful, so there is no cache to keep), reads the room, places
// the columns, opens table `str_id` with `look` added to scroll_fixed_flags(),
// sets every column up and applies the widths. A table of more rows keeps its
// measure and runs the frame in the header comment by hand. Returns what
// BeginTable returned; when true, the caller draws the headers and rows and
// calls EndTable. Call it with the font the cells draw in pushed.
//
// The table is opened tall enough to show its header and all `rows` rows, so
// it never scrolls up and down. A table that scrolls sideways is a child
// window, and an outer height of 0 would stretch it to the bottom of its box.
// Each row is one line high, or taller where `wrapped_heights` says so: if
// given, it is called with the layout and returns each row's tallest wrapped
// cell (rows past the end of its list, and an empty list, are one line). When
// the columns are wider than the room, the horizontal scrollbar's height is
// added.
bool begin_small_table(const char* str_id, ImGuiTableFlags look,
                       const std::vector<ColumnSpec>& specs, std::size_t rows,
                       const CellText& text, const CellHeights& wrapped_heights = {});

// TableSetupColumn for column `column`, as a fixed-width column at the
// rule's width. `flags` adds the table's own column flags (sort, hide); any
// sizing flag in it is replaced.
void setup_column(const ColumnSpec& spec, const ColumnLayout& layout, int column,
                  ImGuiTableColumnFlags flags = 0, ImGuiID user_id = 0);

// The header row, one TableHeader per column in `specs`, for a table that
// wants a hover tooltip on some headers. `after_header(column)`, if given, runs
// right after that column's header is drawn, so the last item is the header and
// the caller can show its tooltip. A table with no tooltips calls
// ImGui::TableHeadersRow() instead.
void draw_table_headers(const std::vector<ColumnSpec>& specs,
                        const std::function<void(std::size_t column)>& after_header = {});

// Whether the current table is past its first frame. A table's first frame
// loads its saved state from hydra_ui.ini after the caller's setup, so
// whatever must win over that state waits until this is true. False when
// there is no current table.
bool table_settled();

// Hands the rule's widths to the current table. Call it right after the
// setup_column calls, before the first row. It waits until the table has
// settled (its first frame loads saved widths from hydra_ui.ini over
// anything set earlier). Then it sets every column to the rule's width,
// putting back anything ImGui changed by itself (its own auto-fit, a UI
// scale change). A hidden column gets its width too, so it has it the frame
// it shows. A column the user is dragging keeps the drag, and the width it
// is let go at becomes its pin (TableRoom::pinned), kept in the table's
// window state, never in hydra_ui.ini.
void apply_column_widths(const ColumnLayout& layout);

}  // namespace hydra::ui

#endif  // HYDRA_UI_COLUMN_WIDTHS_H
