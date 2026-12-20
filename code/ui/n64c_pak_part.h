/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PAK_PART_H
#define N64C_PAK_PART_H
/* The parts of the Controller Pak page, by the identity the cartridge's screen resource gives each one.
 *
 * The page is one widget tree whose root's children are the same in every dump of the game (US, US Rev A, Europe and
 * Europe multi language read the same layout): the frame widgets have no resource id of their own, so each one is named
 * by its slot among the root's children, and each strip of the wood by its slot in the strip group. The game tags every
 * draw its widgets make with the part (n64c_native_menu_item), the display list carries the tag to the renderer, and the
 * widescreen placement places by the tag alone.
 *
 * The page's drawn picture, from the root's children in slot order:
 *    0 the rock backdrop's own draw   1 a full gradient       2 a corner icon off the frame
 *    3 the rock's inset               4 the rock strips       5, 6 the two gradient halves
 *    7 the group of wood strips       8 an empty node         9 the centre well's words
 *   10, 11 the right and left quarter columns (each holds two quarters)
 *   12, 13 the left and right halves of the grey bar with the centre well's frame */
#include "n64c_design.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum N64cPakPart {
    N64C_PAK_NONE = 0,    /* not a part of the page: it keeps its place */
    N64C_PAK_PANEL,       /* a gradient that darkens the rock into the wood: its edges go to the screen's */
    N64C_PAK_ROCK,        /* a rock strip: it stays as drawn */
    N64C_PAK_INSET,       /* the rock's own inset: it stays */
    N64C_PAK_SCAN_FULL,   /* a scanline strip across the frame: it reaches both screen edges */
    N64C_PAK_SCAN_TOP,    /* the frame's first strip: reaches both edges and is copied up to the screen's top */
    N64C_PAK_SCAN_BOTTOM, /* the frame's last strip: reaches both edges and is copied down to the screen's bottom */
    N64C_PAK_SCAN_LEFT,   /* the left quarters' strips: they reach the left edge */
    N64C_PAK_SCAN_RIGHT,  /* the right quarters' strips: they reach the right edge */
    N64C_PAK_SCAN_WELL,   /* the strips inside the centre well: they drop with it */
    N64C_PAK_WELL_SIDE,   /* the centre well's two sides: they drop with the bar */
    N64C_PAK_BAR_LEFT,    /* the left half of the grey bar and the well's frame: runs out to the left edge */
    N64C_PAK_BAR_RIGHT,   /* the right half: runs out to the right edge */
    N64C_PAK_CENTRE,      /* the centre well's words: they drop with the bar */
    N64C_PAK_QUARTER_0,   /* the four quarters, by the player's seat: upper left, upper right, lower left, lower right */
    N64C_PAK_QUARTER_1,
    N64C_PAK_QUARTER_2,
    N64C_PAK_QUARTER_3,
    N64C_PAK_COUNT
} N64cPakPart;

/* The page root has this many children and the strip group this many: a screen that differs is a different screen. */
enum { N64C_PAK_PAGE_SLOTS = 14, N64C_PAK_STRIP_SLOT = 7, N64C_PAK_STRIP_COUNT = 52 };

static inline int n64c_pak_part_is_quarter(N64cPakPart part)
{
    return part >= N64C_PAK_QUARTER_0 && part <= N64C_PAK_QUARTER_3;
}

static inline int n64c_pak_part_is_left_quarter(N64cPakPart part)
{
    return part == N64C_PAK_QUARTER_0 || part == N64C_PAK_QUARTER_2;
}

static inline int n64c_pak_part_is_right_quarter(N64cPakPart part)
{
    return part == N64C_PAK_QUARTER_1 || part == N64C_PAK_QUARTER_3;
}

/* The part of a strip group's slot: two sides of the well, five strips across the top, the right quarters' column of
 * thirteen, five across the bottom, the well's fourteen, then the left quarters' thirteen. */
static inline N64cPakPart n64c_pak_strip_part(unsigned slot)
{
    if (slot < 2) return N64C_PAK_WELL_SIDE;
    if (slot == 2) return N64C_PAK_SCAN_TOP;
    if (slot < 7) return N64C_PAK_SCAN_FULL;
    if (slot < 20) return N64C_PAK_SCAN_RIGHT;
    if (slot < 24) return N64C_PAK_SCAN_FULL;
    if (slot == 24) return N64C_PAK_SCAN_BOTTOM;
    if (slot < 39) return N64C_PAK_SCAN_WELL;
    if (slot < N64C_PAK_STRIP_COUNT) return N64C_PAK_SCAN_LEFT;
    return N64C_PAK_NONE;
}

/* The part of a page slot, or of a slot of the strip group when the page slot is the group's. The quarter columns
 * (10 and 11) hold quarters whose seat is the game's, so their widgets are tagged by seat instead. */
static inline N64cPakPart n64c_pak_page_part(unsigned page_slot, unsigned strip_slot)
{
    switch (page_slot) {
    case 1: case 5: case 6: return N64C_PAK_PANEL;
    case 3: return N64C_PAK_INSET;
    case 4: return N64C_PAK_ROCK;
    case N64C_PAK_STRIP_SLOT: return n64c_pak_strip_part(strip_slot);
    case 9: return N64C_PAK_CENTRE;
    case 12: return N64C_PAK_BAR_LEFT;
    case 13: return N64C_PAK_BAR_RIGHT;
    default: return N64C_PAK_NONE;
    }
}

/* The part of a quarter's seat (0 to 3), or none for a seat outside the page. */
static inline N64cPakPart n64c_pak_seat_part(int seat)
{
    return seat >= 0 && seat < 4 ? (N64cPakPart)(N64C_PAK_QUARTER_0 + seat) : N64C_PAK_NONE;
}

/* The page's frame is 284 by 222 surface pixels shown over 1080 screen rows: the words of the left quarters move half
 * the widening left and the right quarters' half of it right, both upper quarters move up 27 rows, the lower quarters
 * down 72, and the bar with the well down 9 (one scanline period). The cartridge lays both upper quarters on the same
 * rows, so they take one lift: the Quarter 0 prompt (NO RAGE WARS PLAYERS DETECTED., CREATE PLAYER?, YES and NO) fills
 * native rows 26 to 90, and the lift leaves it about as far under the wood's top as over the dropped bar. */
#define N64C_PAK_FRAME_W ((float)N64C_DESIGN_MENU_W)
#define N64C_PAK_FRAME_H ((float)N64C_DESIGN_MENU_H)
#define N64C_PAK_ROW_PX ((float)N64C_DESIGN_REFERENCE_ROWS / N64C_PAK_FRAME_H)
#define N64C_PAK_DROP (9.0f / N64C_PAK_ROW_PX)
#define N64C_PAK_UPPER_UP (27.0f / N64C_PAK_ROW_PX)
#define N64C_PAK_LOWER_DOWN (72.0f / N64C_PAK_ROW_PX)

/* Aspect ratios within 1% of 4:3 (including portrait windows whose fitted height truncates by a pixel and odd 4:3
 * widths) stay in the unshifted 4:3 layout instead of triggering full widescreen vertical shifts. */
#define N64C_PAK_WIDE_MIN_K 1.01f

/* How far the wood grows past each side of the frame, in surface pixels, on a window k times wider than 4:3. */
static inline float n64c_pak_extend(float k)
{
    return k > N64C_PAK_WIDE_MIN_K ? N64C_PAK_FRAME_W * 0.5f * (k - 1.0f) : 0.0f;
}

/* Where a part moves on a window whose wood grows by extend: a quarter's words to the middle of its wider quarter and
 * to its block's row, the centre well's parts down with the bar. Returns 0 for a part this does not move or when
 * extend is non-positive (4:3 and portrait windows). */
static inline int n64c_pak_part_shift(N64cPakPart part, float extend, float *dx, float *dy)
{
    *dx = *dy = 0.0f;
    if (extend <= 0.0f) return 0;
    switch (part) {
    case N64C_PAK_CENTRE: case N64C_PAK_WELL_SIDE: case N64C_PAK_SCAN_WELL: *dy = N64C_PAK_DROP; return 1;
    case N64C_PAK_QUARTER_0: *dx = -extend * 0.5f; *dy = -N64C_PAK_UPPER_UP; return 1;
    case N64C_PAK_QUARTER_1: *dx = extend * 0.5f; *dy = -N64C_PAK_UPPER_UP; return 1;
    case N64C_PAK_QUARTER_2: *dx = -extend * 0.5f; *dy = N64C_PAK_LOWER_DOWN; return 1;
    case N64C_PAK_QUARTER_3: *dx = extend * 0.5f; *dy = N64C_PAK_LOWER_DOWN; return 1;
    default: return 0;
    }
}

/* Coordinate bias (surface pixels) added to left quarter sliding draws whose native x < 0 so unsigned 12 bit U10.2
 * gDPTexRect coordinates carry off-4:3-frame left-pillar positions cleanly to the renderer without clipping at x = 0. */
#define N64C_PAK_SLIDE_BIAS 256.0f
/* Bit OR'd into a Controller Pak part tag when the draw's x coordinates carry +N64C_PAK_SLIDE_BIAS. */
#define N64C_PAK_PART_BIASED_FLAG UINT32_C(0x80)

/* Outer horizontal margin (native surface pixels past 0 or N64C_PAK_FRAME_W) that stays visible on a wide window for a
 * sliding quarter after its half-extend shift. */
static inline float n64c_pak_quarter_slide_margin(float extend)
{
    float half;
    if (extend <= 0.0f) return 0.0f;
    half = extend * 0.5f;
    return half < N64C_PAK_SLIDE_BIAS ? half : N64C_PAK_SLIDE_BIAS;
}

/* Host display list marker: a command pair with the host marker word and kPakPartMarker + the part (optionally OR'd
 * with N64C_PAK_PART_BIASED_FLAG) begins the draws of that part, kPakPartMarker alone (part none) ends them. */
#define N64C_PAK_PART_MARKER UINT32_C(0x100)
#ifdef __cplusplus
}
#endif
#endif
