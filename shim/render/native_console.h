/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_CONSOLE_H
#define N64C_NATIVE_CONSOLE_H

#include "renderer/r_native.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The drop down console as a frame overlay. It slides from the top edge to half the target height and back. The frame is
 * the metallic 9 rect spec with no top edge: the panel is flush at the top, a translucent obsidian fill sits between two
 * smooth gunmetal side edges 14 px wide at 720p, and a gunmetal lip 15 px tall at 720p closes the bottom with an amber
 * hairline and a small amber grip bar centred in it. Its text is the game's own font glyphs from the font cache
 * (native_font.h), one cell wide for every character. Every size comes from the target height, so the shape holds on any
 * aspect. Any thread may call the setters. */

/* Output rows above the prompt row. The panel holds these and the prompt above the bottom lip. */
enum { N64C_CONSOLE_ROWS = 18 };

/* The panel is this share of the target height: HEIGHT_NUM over HEIGHT_DEN. */
enum { N64C_CONSOLE_HEIGHT_NUM = 1, N64C_CONSOLE_HEIGHT_DEN = 2 };

typedef struct {
    float x0, y0, x1, y1;
} N64cConsoleRect;

typedef struct {
    N64cConsoleRect panel;    /* the whole drawer, flush at the top */
    N64cConsoleRect left;     /* the left edge, from the top to the lip */
    N64cConsoleRect right;    /* the right edge */
    N64cConsoleRect body;     /* the obsidian fill between the edges */
    N64cConsoleRect lip;      /* the bottom lip, the full width */
    N64cConsoleRect hairline; /* the amber line along the lip's top */
    N64cConsoleRect grip;     /* the grip bar, centred in the lip */
    N64cConsoleRect text;     /* the rows: between the edges and above the lip */
    float edge;               /* width of each side edge: 14 px at 720p */
    float lip_height;         /* 15 px at 720p */
    float row_height;
} N64cConsoleLayout;

/* The panel for a slide position progress (0 closed, 1 open). The panel is the full target width and the share of its
 * height above, and at progress 1 its bottom is that share exactly. At 0 the panel is wholly above the target. False for a
 * target with no size. */
bool n64c_native_console_layout(float target_w, float target_h, float progress, N64cConsoleLayout *out);

/* The slide position after dt seconds toward open or closed: linear in time, clamped to 0..1. */
float n64c_native_console_step(float progress, bool open, double dt);

/* The eased position the layout is cut at (smooth step of the slide position). */
float n64c_native_console_ease(float progress);

/* Seconds a full slide takes. */
double n64c_native_console_slide_seconds(void);

/* The frame loop's request each retrace: whether the console is open, and while it is, its rows as text lines separated by
 * newlines, the last being the prompt. A closed console keeps its last text so the panel can slide away with it. text may be
 * NULL when closed. */
void n64c_native_console_set(bool open, const char *text);

/* Whether the console takes any part of a frame: open, or still sliding. */
bool n64c_native_console_wanted(void);

/* The characters the console needs that the font cache does not hold for language: they are drawn by the game once, at no
 * size, so the cache learns them. Returns the count written to out (cap includes the terminator), 0 when the cache is whole
 * or the console is not wanted. Also tells the console which language its glyphs are read under. */
size_t n64c_native_console_missing_glyphs(int language, char *out, size_t cap);
size_t native_font_missing_glyphs(int language, char *out, size_t cap); /* the same scan, console open or not */

/* Whether the ROM font is trusted for a character: only the digits and the capitals. The game's font tables send the
 * other ASCII punctuation to slots that hold different pictures, so the console draws those from its own strokes. */
bool n64c_native_console_glyph_from_rom(unsigned code);

/* The 5 by 7 strokes of a punctuation character: 7 rows, top first, bit 4 the left column. NULL for a character the
 * strokes do not draw (the digits, the capitals and anything outside 0x21 to 0x5f). */
enum { N64C_CONSOLE_STROKE_COLS = 5, N64C_CONSOLE_STROKE_ROWS = 7 };
const uint8_t *n64c_native_console_stroke_rows(unsigned code);

/* How a row of text sits in the layout. A glyph is at most 0.70 of the row tall, centred in it, so rows never touch. */
typedef struct {
    float advance; /* pitch of one column */
    float glyph_h; /* height of a capital */
    float scale_x; /* texel to pixel for a ROM glyph, across */
    float scale_y; /* and down */
    float x0, x1;  /* where the text starts and ends, inside the rails with padding */
    float y_inset; /* clear space above and below a capital in its row */
    int columns;
} N64cConsoleText;

/* The metrics for a ROM cell of cell_w by cell_h texels (the biggest digit or capital). False for no cell. */
bool n64c_native_console_text_metrics(const N64cConsoleLayout *lay, int cell_w, int cell_h, N64cConsoleText *out);

/* The thin divider between the output rows and the prompt row, inside the text margins. */
N64cConsoleRect n64c_native_console_divider(const N64cConsoleLayout *lay);

/* Characters that fit one row of the last frame drawn, 0 before the first. */
int n64c_native_console_columns(void);

typedef struct N64cNativeConsole N64cNativeConsole;
N64cNativeConsole *n64c_native_console_open(void);
void n64c_native_console_close(N64cNativeConsole *console);

/* Hands the sink each owned draw of the console (it takes ownership, true when it did) for a frame target_w by target_h
 * at wall clock time now (seconds). Nothing while the console is closed and slid away. False when the sink refused. */
typedef bool (*N64cConsoleSink)(void *user, R_NativeDraw *draw);
bool n64c_native_console_emit(N64cNativeConsole *console, float target_w, float target_h, double now,
                              N64cConsoleSink sink, void *user);

#ifdef __cplusplus
}
#endif

#endif
