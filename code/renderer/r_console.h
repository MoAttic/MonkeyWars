/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_CONSOLE_H
#define R_CONSOLE_H

#include "motech/status.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The drop down console as a frame overlay. It slides from the top edge to half the target height and back. The frame is
 * the metallic 9 rect spec with no top edge: the panel is flush at the top, a translucent obsidian fill sits between two
 * smooth gunmetal side edges 14 px wide at 720p, and a gunmetal lip 15 px tall at 720p closes the bottom with an amber
 * hairline and a small amber grip bar centred in it. Its text is the game's own font glyphs from the font cache
 * (r_font.h), one cell wide for every character. Every size comes from the target height, so the shape holds on any
 * aspect. Any thread may call the setters. */

/* Output rows above the prompt row. The panel holds these and the prompt above the bottom lip. */
enum { R_CONSOLE_ROWS = 18 };

/* The panel is this share of the target height: HEIGHT_NUM over HEIGHT_DEN. */
enum { R_CONSOLE_HEIGHT_NUM = 1, R_CONSOLE_HEIGHT_DEN = 2 };

typedef struct {
    float x0, y0, x1, y1;
} R_ConsoleRect;

typedef struct {
    R_ConsoleRect panel;    /* the whole drawer, flush at the top */
    R_ConsoleRect left;     /* the left edge, from the top to the lip */
    R_ConsoleRect right;    /* the right edge */
    R_ConsoleRect body;     /* the obsidian fill between the edges */
    R_ConsoleRect lip;      /* the bottom lip, the full width */
    R_ConsoleRect hairline; /* the amber line along the lip's top */
    R_ConsoleRect grip;     /* the grip bar, centred in the lip */
    R_ConsoleRect text;     /* the rows: between the edges and above the lip */
    float edge;               /* width of each side edge: 14 px at 720p */
    float lip_height;         /* 15 px at 720p */
    float row_height;
} R_ConsoleLayout;

/* The panel for a slide position progress (0 closed, 1 open). The panel is the full target width and the share of its
 * height above, and at progress 1 its bottom is that share exactly. At 0 the panel is wholly above the target. False for a
 * target with no size or a size that is not finite. */
bool R_ConsoleBuildLayout(float target_w, float target_h, float progress, R_ConsoleLayout *out);

/* The slide position after dt seconds toward open or closed: linear in time, clamped to 0..1. */
float R_ConsoleStep(float progress, bool open, double dt);

/* The eased position the layout is cut at (smooth step of the slide position). */
float R_ConsoleEase(float progress);

/* Seconds a full slide takes. */
double R_ConsoleSlideSeconds(void);

/* The frame loop's request each retrace: whether the console is open, and while it is, its rows as text lines separated by
 * newlines, the last being the prompt. A closed console keeps its last text so the panel can slide away with it. text may be
 * NULL when closed. */
void R_ConsoleSet(bool open, const char *text);

/* Whether the console takes any part of a frame: open, or still sliding. */
bool R_ConsoleWanted(void);

/* The characters the console needs that the font cache does not hold for language: they are drawn by the game once, at no
 * size, so the cache learns them. Returns the count written to out (cap includes the terminator), 0 when the cache is whole
 * or the console is not wanted. Also tells the console which language its glyphs are read under. */
size_t R_ConsoleMissingGlyphs(int language, char *out, size_t cap);
size_t R_FontMissingGlyphs(int language, char *out, size_t cap); /* the same scan, console open or not */

/* Whether the ROM font is trusted for a character: only the digits and the capitals. The game's font tables send the
 * other ASCII punctuation to slots that hold different pictures, so the console draws those from its own strokes. */
bool R_ConsoleGlyphFromRom(unsigned code);

/* The 5 by 7 strokes of a punctuation character: 7 rows, top first, bit 4 the left column. NULL for a character the
 * strokes do not draw (the digits, the capitals and anything outside 0x21 to 0x5f). */
enum { R_CONSOLE_STROKE_COLS = 5, R_CONSOLE_STROKE_ROWS = 7 };
const uint8_t *R_ConsoleStrokeRows(unsigned code);

/* How a row of text sits in the layout. A glyph is at most 0.70 of the row tall, centred in it, so rows never touch. */
typedef struct {
    float advance; /* pitch of one column */
    float glyph_h; /* height of a capital */
    float scale_x; /* texel to pixel for a ROM glyph, across */
    float scale_y; /* and down */
    float x0, x1;  /* where the text starts and ends, inside the rails with padding */
    float y_inset; /* clear space above and below a capital in its row */
    int columns;
} R_ConsoleText;

/* The metrics for a ROM cell of cell_w by cell_h texels (the biggest digit or capital). False for no cell. */
bool R_ConsoleTextMetrics(const R_ConsoleLayout *lay, int cell_w, int cell_h, R_ConsoleText *out);

/* The thin divider between the output rows and the prompt row, inside the text margins. */
R_ConsoleRect R_ConsoleDivider(const R_ConsoleLayout *lay);

/* Characters that fit one row of the last frame drawn, 0 before the first. */
int R_ConsoleColumns(void);

typedef struct R_Console R_Console;
R_Console *R_ConsoleOpen(void);
void R_ConsoleClose(R_Console *console);

/**
 * Draws the console into the open HUD pass (R_HudBegin over the whole target) for a target of target_w by target_h
 * pixels at wall clock time now in seconds. Draws nothing while the console is closed and slid away.
 * @param console Console from R_ConsoleOpen.
 * @param target_w Target width in pixels.
 * @param target_h Target height in pixels.
 * @param now Wall clock seconds.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no console, an empty target or a value that is not finite, MOTECH_ERR_IO when the renderer refused a
 *         skin texture, or the failure of the R_Hud call that was refused (MOTECH_ERR_CONTRACT without an open pass).
 */
int R_ConsoleEmit(R_Console *console, float target_w, float target_h, double now);

#ifdef __cplusplus
}
#endif

#endif
