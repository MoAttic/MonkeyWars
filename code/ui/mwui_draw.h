/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw adapter of the declarative menu: it turns solved boxes (mwui_menu.h) into quads and text of a renderer UI
 * builder (renderer/r_ui.h). Every skinned box becomes its nine cells, cut by the theme's insets, and every label, button
 * and slider with a text key becomes one line of text. No guest node, no archive page and no display list is read or
 * written.
 *
 * The builder is begun with one image per skin: images[skin - 1] holds the pixels of the skin whose id is skin, for the
 * ids MWUI_SKIN_PANEL to MWUI_SKIN_COUNT - 1, so MWUI_SKIN_COUNT - 1 images in all. */
#ifndef MWUI_DRAW_H
#define MWUI_DRAW_H

#include "mwui_menu.h"
#include "renderer/r_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The text of a string table key, or NULL when the table has none. */
typedef const char *(*MwuiTextLookup)(const void *context, const char *key);

typedef struct {
    const R_UIFont *font;     /* NULL draws no text */
    uint32_t style;           /* the font style index of every line */
    MwuiTextLookup text;      /* required when a drawn node has a text key and font is set */
    const void *text_context;
    int focus_id;             /* the focused button wears the focus skin and the focus text color; 0 for none */
} MwuiDraw;

/* Draws boxes in tree order. Returns false at the first thing it cannot draw: a skin image whose size is not the theme's
 * size for that skin, a text key the table lacks or a quad the builder refuses. The builder keeps what it drew before. */
bool mwui_draw(R_UIBuilder *ui, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
               const MwuiDraw *draw);

/* The number of quads a tree takes with no text: the cells of every skinned box. Sizes the builder's buffers. */
int mwui_draw_cell_count(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale);

#ifdef __cplusplus
}
#endif

#endif
