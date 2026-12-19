/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Machine Console Frame: the metal console that frames Trials Level Select, Gauntlet, Character Select and Weapon
 * Loadout. This unit is its layout, resolution independent and pure C (no SDL, no GL, no file reads).
 *
 * The frame lives on the cartridge's menu grid, 284 columns by 222 rows. The grid always covers one centred 4:3 rect of
 * the window (the fit), whatever the window's shape. Every box of the frame is a span of grid cells, mapped to window
 * pixels by that fit alone. No fixed pixel size appears anywhere, so the layout holds from a 1 pixel window to a
 * 100000 pixel one (Ruling 2409), and two boxes that share a cell edge share the pixel edge with no gap.
 *
 * Two kinds of Machine Console Frame:
 *   asymmetric  Trials Level Select and Gauntlet: the left console holds the portrait or text bay, the OPTIONS strap
 *               and the 3D preview bay. A narrow bar closes the right edge of the screen.
 *   symmetric   Character Select and Weapon Loadout (N64C_NEEDS_WIDE_RIGHT_BAR): the right console mirrors the left
 *               one about the centre column, with the screen between them.
 *
 * The cover is the rock behind the frame. It fills the whole window at one uniform scale and never moves a box. */
#ifndef N64C_CONSOLE_FRAME_H
#define N64C_CONSOLE_FRAME_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_CONSOLE_FRAME_COLUMNS = 284, /* the menu grid across the fit */
    N64C_CONSOLE_FRAME_ROWS = 222,    /* and down it */
};

/* A span of menu grid cells, right and bottom exclusive. Cells are fractional: the art is measured to a tenth. */
typedef struct {
    double left, top, right, bottom;
} N64cConsoleCells;

/* A box in window pixels, right and bottom exclusive. Empty when right <= left or bottom <= top. */
typedef struct {
    int64_t x0, y0, x1, y1;
} N64cConsoleBox;

/* The named parts of a Machine Console Frame. The Right variants exist on a symmetric frame only. */
typedef enum {
    N64C_CONSOLE_PART_FRAME,         /* the whole metal, every console and the screen between */
    N64C_CONSOLE_PART_LEFT_CONSOLE,  /* the left console, outer rail to inner rail */
    N64C_CONSOLE_PART_RIGHT_CONSOLE, /* the right console (symmetric) or the narrow right bar (asymmetric) */
    N64C_CONSOLE_PART_SCREEN,        /* the columns between the consoles, where the rock screen and its map live */
    N64C_CONSOLE_PART_UPPER_BAY,     /* the left console's upper opening: portrait, skins or description text */
    N64C_CONSOLE_PART_STRAP,         /* the OPTIONS strap across the left console, never beyond it */
    N64C_CONSOLE_PART_LOWER_BAY,     /* the left console's lower opening: the 3D arena or skull preview */
    N64C_CONSOLE_PART_RIGHT_UPPER_BAY, /* symmetric only: the mirror of the upper bay */
    N64C_CONSOLE_PART_RIGHT_STRAP,     /* symmetric only: the mirror of the strap */
    N64C_CONSOLE_PART_RIGHT_LOWER_BAY, /* symmetric only: the mirror of the lower bay */
    N64C_CONSOLE_PART_TITLE,         /* the title band over the screen, such as TRIAL OF TUROK or GAUNTLET */
    N64C_CONSOLE_PART_LABEL,         /* the label band under the screen, such as PROVING GROUNDS or CROSSROADS */
    N64C_CONSOLE_PART_COUNT
} N64cConsolePart;

/* The gap, in grid columns, between the screen's left edge and the start of the title and label text. */
#define N64C_CONSOLE_TEXT_MARGIN_COLUMNS 4.0
/* The gap, in grid rows, between the label band's bottom and the frame's bottom edge. The label is never clipped. */
#define N64C_CONSOLE_LABEL_BOTTOM_MARGIN_ROWS 3.0

/* One frame laid out for one window. Fill it with n64c_console_frame_init. */
typedef struct {
    bool valid;            /* false for a window with no area or a non finite size: every box is then empty */
    bool symmetric;        /* the kind: Character Select and Weapon Loadout */
    double window_w, window_h;
    double fit_x, fit_y, fit_w, fit_h; /* the centred 4:3 rect the grid covers, in window pixels */
    double pitch_x, pitch_y;           /* pixels per grid column and per grid row */
} N64cConsoleFrame;

/* Lays the frame out for a window_w by window_h window. symmetric picks the kind. */
void n64c_console_frame_init(N64cConsoleFrame *frame, double window_w, double window_h, bool symmetric);

/* The fitted 4:3 rect of a target_w by target_h surface as four floats: x, y, width, height in surface pixels. The
 * native placement against the frame calls this. A surface with no area answers four zeros. */
void n64c_console_frame_fit_rect(double target_w, double target_h, float out[4]);

/* The kind a screen needs, from the N64C_NEEDS_* bits of its registry entry (n64c_screens.h). */
bool n64c_console_frame_symmetric_for_needs(unsigned needs);

/* The cells of a part. An empty span (right <= left) when the kind has no such part. */
N64cConsoleCells n64c_console_frame_cells(bool symmetric, N64cConsolePart part);

/* The pixels of a span of cells under this layout. Edges round to the nearest pixel from one formula, so boxes that
 * share a cell edge share a pixel edge. An invalid layout answers an empty box. */
N64cConsoleBox n64c_console_frame_cells_box(const N64cConsoleFrame *frame, N64cConsoleCells cells);

/* The pixels of a part. */
N64cConsoleBox n64c_console_frame_box(const N64cConsoleFrame *frame, N64cConsolePart part);

/* The width of the black or rock pillar left of the fit and right of it (equal), and the bar above and below it. One of
 * the two is zero at any window shape. */
double n64c_console_frame_pillar(const N64cConsoleFrame *frame);
double n64c_console_frame_letterbox(const N64cConsoleFrame *frame);

/* The rect the rock cover paints: a 4:3 rect centred on the fit at the one uniform scale that covers the whole window.
 * It may overrun the window on one axis and never falls short on either. scale is pixels per grid column of the cover
 * (w / 284). The cover never moves a box of the frame. */
typedef struct {
    double scale, x, y, w, h;
} N64cConsoleCover;
N64cConsoleCover n64c_console_frame_cover(const N64cConsoleFrame *frame);

#ifdef __cplusplus
}
#endif

#endif
