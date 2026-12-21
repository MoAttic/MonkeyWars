/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_UI_TEXT_H
#define N64C_NATIVE_UI_TEXT_H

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
} N64cUiTextBox;

/* Where a line sits. scale is pixels per ROM texel, advance the pitch of one column, glyph_h the height of a capital. */
typedef struct {
    float scale, advance, glyph_h, x0, y0;
} N64cUiTextRun;

/* The share of the box height a capital takes, and the column pitch as a share of a ROM cell's width. */
#define N64C_UI_TEXT_CAPITAL 0.70f
#define N64C_UI_TEXT_PITCH 1.15f

/* Where a line sits across its box. */
enum { N64C_UI_TEXT_LEFT = 0, N64C_UI_TEXT_CENTRE = 1, N64C_UI_TEXT_RIGHT = 2 };

/* Lays length characters out in the box for a ROM cell of cell_w by cell_h texels. The line starts at the box's left edge,
 * is centred across it or ends at its right edge by align, and is shrunk evenly when it is wider than the box. The capital
 * is centred in the box height. False for an empty box, a cell with no size or a length of zero. */
bool n64c_native_ui_text_layout(size_t length, N64cUiTextBox box, int cell_w, int cell_h, int align,
                                N64cUiTextRun *run);

/* The biggest digit or capital of the font cache under language: the ROM cell the layout is cut for. False when the cache
 * holds none yet. */
bool n64c_native_ui_text_cell(int language, int *cell_w, int *cell_h);

typedef struct N64cUiText N64cUiText;
N64cUiText *n64c_native_ui_text_open(void);
void n64c_native_ui_text_close(N64cUiText *text);

/* Hands the sink each owned draw of the line (it takes ownership, true when it did). color is RGBA 0..1. *missing, when not
 * NULL, counts the characters whose ROM glyph the cache lacks, which are left blank. A cold font cache draws nothing and
 * is not a failure. False for a missing argument or a sink that refused a draw. */
bool n64c_native_ui_text_emit(N64cUiText *text, const char *line, N64cUiTextBox box, int align, const float color[4],
                              int language, float target_w, float target_h, N64cUiSink sink, void *user,
                              int *missing);

#ifdef __cplusplus
}
#endif

#endif
