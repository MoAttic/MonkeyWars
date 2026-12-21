/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_UI_TEXT_H
#define NATIVE_UI_TEXT_H

#include "native_ui_mesh.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Host text for a declarative menu: a line of text laid out in a box and drawn from the game's own font glyphs (the font
 * cache of native_font.h), one cell wide for every character as the console does. The digits and capitals come from the
 * ROM font and the punctuation from the console's strokes, so a line reads in the language the font cache holds. Lower case
 * letters are drawn as capitals, as the menu font has no other letters. Any other character leaves a blank cell. */

typedef struct {
    float x0, y0, x1, y1;
} NativeUiTextBox;

/* Where a line sits. scale is pixels per ROM texel down a glyph, aspect the share of that a glyph takes across (the menu
 * font is drawn narrower than its texels are wide), advance the pitch of one column, glyph_h the height of a capital. */
typedef struct {
    float scale, aspect, advance, glyph_h, x0, y0;
} NativeUiTextRun;

/* The share of the box height a capital takes, the share of a texel's height it takes across and the column pitch as a share
 * of a glyph's width. A line wider than its box is squeezed across and keeps its height, so every row of a page reads at one
 * size. */
#define NATIVE_UI_TEXT_CAPITAL 0.70f
#define NATIVE_UI_TEXT_ASPECT 0.70f
#define NATIVE_UI_TEXT_PITCH 1.08f
/* The gap between two letters and the room of a blank, as shares of the capital height. */
#define NATIVE_UI_TEXT_GAP 0.10f
#define NATIVE_UI_TEXT_SPACE 0.45f

/* Where a line sits across its box. */
enum { NATIVE_UI_TEXT_LEFT = 0, NATIVE_UI_TEXT_CENTRE = 1, NATIVE_UI_TEXT_RIGHT = 2 };

/* Lays length characters out in the box for a ROM cell of cell_w by cell_h texels. The line starts at the box's left edge,
 * is centred across it or ends at its right edge by align, and is shrunk evenly when it is wider than the box. The capital
 * is centred in the box height. False for an empty box, a cell with no size or a length of zero. */
bool native_ui_text_layout(size_t length, NativeUiTextBox box, int cell_w, int cell_h, int align,
                                NativeUiTextRun *run);

/* The biggest digit or capital of the font cache under language: the ROM cell the layout is cut for. False when the cache
 * holds none yet. */
bool native_ui_text_cell(int language, int *cell_w, int *cell_h);

typedef struct NativeUiText NativeUiText;
NativeUiText *native_ui_text_open(void);
void native_ui_text_close(NativeUiText *text);

/* Hands the sink each owned draw of the line (it takes ownership, true when it did). color is RGBA 0..1. *missing, when not
 * NULL, counts the characters whose ROM glyph the cache lacks, which are left blank. A cold font cache draws nothing and
 * is not a failure. False for a missing argument or a sink that refused a draw. */
bool native_ui_text_emit(NativeUiText *text, const char *line, NativeUiTextBox box, int align, const float color[4],
                              int language, float target_w, float target_h, NativeUiSink sink, void *user,
                              int *missing);

#ifdef __cplusplus
}
#endif

#endif
