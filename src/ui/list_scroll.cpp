#include "ui/list_scroll.h"

#include "imgui.h"
#include "imgui_internal.h"  // ScrollToItem and ImGuiScrollFlags_ (work-in-progress API)

namespace hydra::ui {

// Keep the item in view at the nearest edge, and scroll only the list's own
// window, never the pane or report window around it.
const int kNearestEdgeScrollFlags = ImGuiScrollFlags_KeepVisibleEdgeY | ImGuiScrollFlags_NoScrollParent;

// The answers named below are the user's, in
// docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md (removed; git show d6666440:docs/superpowers/plans/2026-10-14-column-shares-scroll-left-align.md).
ScrollTo selection_scroll(SelectionSource source) {
    switch (source) {
        case SelectionSource::Click:
            // The row is under the pointer already; moving the list would put
            // a different song under the next click at the same spot.
            return ScrollTo::None;
        case SelectionSource::Step:       // answer 4
        case SelectionSource::Elsewhere:  // answer 5
            return ScrollTo::NearestEdge;
    }
    return ScrollTo::None;
}

void scroll_last_row(ScrollTo how) {
    switch (how) {
        case ScrollTo::None:
            return;
        case ScrollTo::NearestEdge:
            // ScrollToItem is marked work-in-progress in imgui_internal.h; if
            // ImGui renames it, this is the one line to change.
            ImGui::ScrollToItem(kNearestEdgeScrollFlags);
            return;
    }
}

void scroll_block_into_view(ScrollTo how, float left, float top, float right, float bottom) {
    switch (how) {
        case ScrollTo::None:
            return;
        case ScrollTo::NearestEdge:
            ImGui::ScrollToRect(ImGui::GetCurrentWindow(), ImRect(left, top, right, bottom),
                                kNearestEdgeScrollFlags);
            return;
    }
}

KeepRow row_keeps_place(const RowPlace& last, float row_h, std::uint64_t search,
                        const std::string& row) {
    if (row.empty()) return KeepRow::None;
    const bool was_on_screen = row == last.row && last.top.has_value();
    // A new search fills the list with other rows at the same scroll offset,
    // so the open song would land wherever that offset falls in the new list.
    // A list with no frame drawn yet has no place to keep.
    if (last.search && *last.search != search)
        return was_on_screen ? KeepRow::InPlace : KeepRow::IntoView;
    // A click never moves the song under the pointer (selection_scroll), and
    // a change of row height alone would.
    if (row_h != last.row_h && was_on_screen) return KeepRow::InPlace;
    return KeepRow::None;
}

void move_kept_row(KeepRow how, const RowPlace& last) {
    switch (how) {
        case KeepRow::None:
            return;
        case KeepRow::InPlace:
            keep_last_row_in_place(last);
            return;
        case KeepRow::IntoView:
            scroll_last_row(ScrollTo::NearestEdge);
            return;
    }
}

// The row's top is measured from the list window's top, the same way in
// place_of_last_row and here, so whatever sits above the rows (a frozen
// header) cancels out.
void keep_last_row_in_place(const RowPlace& last) {
    if (!last.top) return;
    const float top_now = ImGui::GetItemRectMin().y - ImGui::GetWindowPos().y;
    ImGui::SetScrollY(ImGui::GetScrollY() + top_now - *last.top);
}

RowPlace place_of_last_row(float row_h, std::uint64_t search, const std::string& row) {
    RowPlace place{row_h, row, std::nullopt, search};
    if (ImGui::IsItemVisible()) place.top = ImGui::GetItemRectMin().y - ImGui::GetWindowPos().y;
    return place;
}

}  // namespace hydra::ui
