/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Container layout of the menu consoles (MonkeyWarsMenuAspectScaling Rev 4). Pure C, no SDL, no GL, no file reads.
 *
 * Every rect comes back normalized 0.0 to 1.0 of the live window, so no cartridge pixel table (284 by 222, 320 by 240,
 * 480 by 360) appears anywhere in the solve. The 3D preview viewport and its scissor read the same solved bay rect.
 *
 *   landscape  (width / height >= 0.72) The console fills the safe area up to 16:9 and centres in the dark backdrop, so
 *              21:9 and 64:9 windows show backdrop on both sides and never a boxed 4:3.
 *   portrait   (width / height < 0.72, 9:32 included) A vertical reflow stack: the two bays in a top strip, the medallion
 *              bar under it, the amber glass pane filling the rest at full width.
 *
 * Rail art is the ROM's own (100 by 217 per rail) and keeps that aspect at any window shape. Its bay cutouts are the
 * fractions of the rail the art measures. */
#ifndef N64C_CONTAINER_H
#define N64C_CONTAINER_H

#include "n64c_ninepatch.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    N64C_CONTAINER_SPLIT_RAIL,     /* a left rail with two bays, the right edge closed by a bezel */
    N64C_CONTAINER_THREE_COLUMN,   /* a rail with two bays on each side of the glass */
    N64C_CONTAINER_FLOATING_PANEL, /* one glass panel over the backdrop, no rails */
} N64cContainerKind;

typedef struct {
    double cx, cy, r; /* normalized to the window width on x and r, to the window height on cy */
} N64cContainerMedallion;

typedef struct {
    bool valid;      /* false for a window with no area, a non finite size or a safe area with none left */
    bool portrait;   /* the vertical reflow stack */
    N64cContainerKind kind;
    N64cRect safe;   /* the window less its safe inset */
    N64cRect console;/* the console on landscape, the safe area on portrait */
    N64cRect glass;  /* the amber scanline glass, where the healed rock lives */
    N64cRect left_rail, right_rail;   /* the rail art rects (the bezel for the right edge of a split rail) */
    N64cRect upper_bay, lower_bay;    /* the left rail's two 3D bays (the strip's two bays on portrait) */
    N64cRect right_upper_bay, right_lower_bay; /* three column only */
    N64cRect medallion_bar;           /* portrait only */
    N64cContainerMedallion medallion;       /* the left rail's round socket, r > 0 when the kind has one */
    N64cContainerMedallion right_medallion; /* the right rail's socket, three column only */
} N64cContainerLayout;

/* The window shape under which the stack reflows. */
#define N64C_CONTAINER_PORTRAIT_BELOW 0.72
/* The widest a console grows. */
#define N64C_CONTAINER_MAX_ASPECT (16.0 / 9.0)

/* Solves one layout. safe_zone_pct is the display's safe zone as a fraction of the shorter side (0.0 to 0.5). */
void n64c_container_solve(N64cContainerLayout *out, N64cContainerKind kind, double window_w, double window_h,
                          double safe_zone_pct);

/* A normalized rect as an integer scissor or viewport in window pixels, rounded inward so a preview never paints past
 * its bay. Returns false and zeros out[] when the rect is empty or the window has no area. out is x, y, w, h. */
bool n64c_container_scissor(N64cRect normalized, int window_w, int window_h, int out[4]);

#ifdef __cplusplus
}
#endif

#endif
