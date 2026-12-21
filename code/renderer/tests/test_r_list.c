/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_list.h"
#undef NDEBUG
#include <assert.h>

int main(void) {
    R_List list = {0};
    R_ListPlace place = {.panel_slot = -1};
    R_ListSpan(&place, R_MARK_PANEL_BEGIN_BASE + 3, 80 | (640 << 12));
    R_ListSpan(&place, R_MARK_MENU_ZOOM_BEGIN, 98304);
    R_ListSpan(&place, R_MARK_BORDER_TOP_BEGIN, 0);
    R_ListSpan(&place, R_MARK_PREVIEW_BEGIN, 0);
    assert(place.preview);
    for (unsigned i = 1; i <= 8193; ++i)
        R_ListAppend(&list, (R_ListItem){.kind = R_LIST_DRAW, .draw = i, .place = place});
    R_ListSpan(&place, R_MARK_PREVIEW_END, 0);
    R_ListSpan(&place, R_MARK_BORDER_END, 0);
    R_ListSpan(&place, R_MARK_PANEL_END, 0);
    R_ListSpan(&place, R_MARK_MENU_ZOOM_END, 0);
    assert(!place.preview && !place.menu_zoom && !place.panel_known && place.panel_slot == -1 && !place.border);
    assert(list.count == 8193);
    for (size_t i = 0; i < list.count; ++i) {
        R_ListItem item = list.items[i];
        assert(item.draw == i + 1 && item.place.border == R_PLACE_TOP && item.place.preview);
        assert(item.place.panel_slot == 3 && item.place.panel_left == 20 && item.place.panel_right == 160);
        assert(item.place.menu_zoom && item.place.zoom == 1.5f);
    }
    R_ListFree(&list);
    assert(!list.items && !list.count && !list.capacity);
    return 0;
}
