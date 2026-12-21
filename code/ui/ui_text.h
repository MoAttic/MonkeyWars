/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEXT_H
#define UI_TEXT_H

#include "ui_mesh.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Host text for a declarative menu: a line of text laid out in a box and drawn from the game's own font glyphs (the font
 * cache of r_font.h), one cell wide for every character as the console does. The digits and capitals come from the
 * ROM font and the punctuation from the console's strokes, so a line reads in the language the font cache holds. Lower case
 * letters are drawn as capitals, as the menu font has no other letters. Any other character leaves a blank cell. */

typedef struct {
    float x0, y0, x1, y1;
} UI_TextBox;

/* Where a line sits. scale is pixels per ROM texel down a glyph, aspect the share of that a glyph takes across (the menu
 * font is drawn narrower than its texels are wide), advance the pitch of one column, glyph_h the height of a capital. */
typedef struct {
    float scale, aspect, advance, glyph_h, x0, y0;
} UI_TextRun;

/* The share of the box height a capital takes, the share of a texel's height it takes across and the column pitch as a share
 * of a glyph's width. A line wider than its box is squeezed across and keeps its height, so every row of a page reads at one
 * size. */
#define UI_TEXT_CAPITAL 0.70f
#define UI_TEXT_ASPECT 0.70f
#define UI_TEXT_PITCH 1.08f
/* The gap between two letters and the room of a blank, as shares of the capital height. */
#define UI_TEXT_GAP 0.10f
#define UI_TEXT_SPACE 0.45f

/* Where a line sits across its box. */
enum { UI_TEXT_LEFT = 0, UI_TEXT_CENTRE = 1, UI_TEXT_RIGHT = 2 };

/* Lays length characters out in the box for a ROM cell of cell_w by cell_h texels. The line starts at the box's left edge,
 * is centred across it or ends at its right edge by align, and is shrunk evenly when it is wider than the box. The capital
 * is centred in the box height. False for an empty box, a cell with no size or a length of zero. */
bool UI_TextLayout(size_t length, UI_TextBox box, int cell_w, int cell_h, int align,
                                UI_TextRun *run);

/* The biggest digit or capital of the font cache under language: the ROM cell the layout is cut for. False when the cache
 * holds none yet. */
bool UI_TextCell(int language, int *cell_w, int *cell_h);

typedef struct UI_Text UI_Text;
UI_Text *UI_TextOpen(void);
void UI_TextClose(UI_Text *text);

/* Hands the sink each owned draw of the line (it takes ownership, true when it did). color is RGBA 0..1. *missing, when not
 * NULL, counts the characters whose ROM glyph the cache lacks, which are left blank. A cold font cache draws nothing and
 * is not a failure. False for a missing argument or a sink that refused a draw. */
bool UI_TextEmit(UI_Text *text, const char *line, UI_TextBox box, int align, const float color[4],
                              int language, float target_w, float target_h, UI_Sink sink, void *user,
                              int *missing);

#ifdef __cplusplus
}
#endif

#endif
