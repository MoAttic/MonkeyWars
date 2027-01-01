/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BAY_EXTRA_H
#define UI_BAY_EXTRA_H
/* The extra width of a fighter bay that has a rack of weapons beside it.
 *
 * A 4:3 window has no room for more than the bay of the cartridge. Every column a wider window adds is shared by the consoles of
 * the page, up to a bay twice as wide, and the rack and the glass beside the bay move inward by as much. A window of 4:3 or
 * slimmer gives nothing, so the bay is the one of the cartridge there.
 * Pure C: no renderer, no clock and no state. */
#include <math.h>

#include "mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The columns of a 4:3 page, from which on a bay widens, and the most columns it gains, which are those of a bay itself. */
enum { BAY_EXTRA_FROM = MWUI_PAGE_ROWS * 4 / 3, BAY_EXTRA_MOST = 34 };

/* The whole columns every bay gains on a page that fills a window of w by h: what the page is wider than at 4:3, shared by its
 * consoles and never over most. 0 for a page with no console or a window with no size. */
static inline int bay_extra_columns(float w, float h, const MwuiWiden *widen, int consoles, int most)
{
    const bool sized = w > 0.0f && h > 0.0f;
    if (consoles < 1 || most < 1 || !sized)
        return 0;
    const float spare = fmaxf(mwui_square_columns(w, h, widen) - (float)BAY_EXTRA_FROM, 0.0f);
    return (int)(fminf(floorf(spare / (float)consoles), (float)most));
}

/* The cells of a box of such a page, moved and widened as it says for each column a bay gains. */
static inline MwuiCells bay_extra_cells(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiGrow grow)
{
    const float extra =
        (float)(bay_extra_columns(page.x1 - page.x0, page.y1 - page.y0, widen, widen->consoles, widen->extra));
    return (MwuiCells){cells.x + grow.x * extra, cells.y + grow.y * extra, cells.w + grow.w * extra, cells.h + grow.h * extra};
}

#ifdef __cplusplus
}
#endif
#endif
