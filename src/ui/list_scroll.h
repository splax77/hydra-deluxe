#pragma once

// Whether a list scrolls, and how far: when the selected row changes, when
// every row changes height under a selected row, and when the search changes
// which rows the list shows. The one owner of that question for every list in
// the app (the user's rulings, D242 and D247). selection_scroll and
// row_keeps_place decide; scroll_last_row, keep_last_row_in_place and
// move_kept_row are the only places that ask ImGui to scroll.
//
// A table that moves its view to the selected row calls, right after that
// row's Selectable:
//
//   scroll_last_row(selection_scroll(source));

#include <cstdint>
#include <optional>
#include <string>

namespace hydra::ui {

// Why the selection changed.
enum class SelectionSource {
    Click,      // the user clicked the row itself
    Step,       // Previous / Next in the song panel, or the Up / Down keys
    Elsewhere,  // picked from another window, such as a report row's click
};

// How a list moves to show the newly selected row.
enum class ScrollTo {
    None,         // the list stays where it is
    NearestEdge,  // the row is brought fully into view, moving the list as
                  // little as it can; a row already on screen moves nothing
};

ScrollTo selection_scroll(SelectionSource source);

// Applies `how` to the item ImGui drew last (the row's Selectable).
void scroll_last_row(ScrollTo how);

// Brings a block of the current window fully into view, moving it as little
// as it can (the top first when the block is taller than the window). It is
// for a row that opens into more than its Selectable, such as a step that
// shows its sentence beneath it; the rectangle is in screen coordinates.
// `how` is selection_scroll's answer, or NearestEdge when the opening itself
// is what asks for the scroll.
void scroll_block_into_view(ScrollTo how, float left, float top, float right, float bottom);

// The ImGui scroll flags scroll_last_row passes for NearestEdge. Exposed so a
// test can pin them.
extern const int kNearestEdgeScrollFlags;

// Where a list's selected row sat on screen the last frame the list was
// drawn. A list whose rows all change height at once (the Library's, when the
// song panel opens or closes) keeps the same scroll offset in pixels, which
// would carry the selected song away from under the pointer; so does a list
// whose search changes which rows it shows. This is what it needs to put the
// song back.
struct RowPlace {
    float row_h = 0.0f;        // the height the list gave every row
    std::string row;           // the caller's key for the selected row; empty for none
    std::optional<float> top;  // that row's top below the list window's top;
                               // none when it was not on screen
    // The caller's count of search changes when the list was drawn (the
    // Library's LibraryModel::query_version); none before the list's first
    // frame.
    std::optional<std::uint64_t> search;
};

// How the selected row moves this frame, apart from what a new selection
// asks of selection_scroll.
enum class KeepRow {
    None,       // the list stays where it is
    InPlace,    // the row goes back to where `last` saw it on screen
    IntoView,   // the row comes fully into view at its nearest edge
};

// Whether the selected row, keyed `row`, moves now that the list's rows are
// `row_h` tall and its search count is `search`. Rows of a new height put a
// row that was on screen back in its place; a row off screen stays off
// screen. A new search puts a row that was on screen back in its place, and
// brings a row that was not on screen (scrolled away, or hidden by the old
// search) into view. When the answer is not None, the list draws that row this
// frame even off screen, and calls move_kept_row right after its Selectable;
// a list that no longer holds the row moves nothing.
KeepRow row_keeps_place(const RowPlace& last, float row_h, std::uint64_t search,
                        const std::string& row);

// Applies `how` to the item ImGui drew last (the selected row's Selectable).
// ImGui applies the scroll on the next frame.
void move_kept_row(KeepRow how, const RowPlace& last);

// Scrolls the list so the item ImGui drew last sits where `last` saw it.
// ImGui applies the scroll on the next frame.
void keep_last_row_in_place(const RowPlace& last);

// Where the item ImGui drew last sits, as the place of row `row` in a list
// whose rows are `row_h` tall and whose search count is `search`.
RowPlace place_of_last_row(float row_h, std::uint64_t search, const std::string& row);

}  // namespace hydra::ui
