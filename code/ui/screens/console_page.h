/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The parts every console page of the cartridge shares, as nodes of an MWUI_PAGE.
 *
 * Every box is in cells of the menu grid, read from pages 7, 8, 20 and 25 of the menu resource archive.
 */
#ifndef UI_SCREENS_CONSOLE_PAGE_H
#define UI_SCREENS_CONSOLE_PAGE_H

#include "ui/archive_art.h"
#include "ui/mwui_menu.h"
#include "ui/ui_text.h"

/** The alpha of the dark glass behind the scanlines. */
#define PAGE_GLASS_ALPHA 200

/** The alpha of the scanlines. Their picture is opaque and the cartridge blends it in half, so what is under it shows. */
#define PAGE_SCAN_ALPHA 128

/** Scanlines over a box. */
#define PAGE_SCANLINES(bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,              \
     .cells = {(bx), (by), (bw), (bh)}}

/** A picture of the archive stretched over a box. */
#define PAGE_PICTURE(key, bx, by, bw, bh)                                                                               \
    {.kind = MWUI_IMAGE, .text_key = (key), .fit = MWUI_FIT_STRETCH, .cells = {(bx), (by), (bw), (bh)}}

/** The glow on an edge of the glass. It carries scanlines of its own, so it is blended as they are and runs on into them. */
#define PAGE_GLOW(key, bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_IMAGE, .text_key = (key), .fit = MWUI_FIT_STRETCH, .alpha = PAGE_SCAN_ALPHA,                          \
     .cells = {(bx), (by), (bw), (bh)}}

/** The dark glass of a bay: a shade with scanlines over it. */
#define PAGE_BAY_GLASS(bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {(bx), (by), (bw), (bh)}},                                  \
    PAGE_SCANLINES(bx, by, bw, bh)

/** The glass between the consoles, from bx, bw cells wide: a shade that clears downward, scanlines and the gold edges. */
#define PAGE_SCREEN_GLASS(bx, bw)                                                                                       \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .cells = {(bx), 18, (bw), 184}},                     \
    PAGE_SCANLINES((bx) + 22, 18, (bw) - 44, 184),                                                                      \
    PAGE_GLOW(UI_ART_GLASS_LEFT, (bx), 18, 22, 183),                                                                    \
    PAGE_GLOW(UI_ART_GLASS_RIGHT, (bx) + (bw) - 22, 18, 22, 183)

/** Words of the thin font from one of its banks. */
#define PAGE_WORDS(key, bank_of_font, place, bx, by, bw, bh)                                                            \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = (bank_of_font), .align = (place),             \
     .cells = {(bx), (by), (bw), (bh)}}

/** The chrome of the match setup pages: the glass, the left console with its strap and the narrow bar. */
#define PAGE_SETUP_CONSOLE(strap_key)                                                                                   \
    PAGE_SCREEN_GLASS(90, 187), PAGE_BAY_GLASS(18, 15, 66, 80), PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217),      \
        PAGE_PICTURE(UI_ART_CONSOLE_BAR, 264, 5, 26, 209),                                                              \
        PAGE_WORDS(strap_key, UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 17, 108, 33, 9)

/** The lower bay of the left console, a window on the arena the game draws under the page. */
#define PAGE_ARENA_BAY(view) {.kind = MWUI_VIEWPORT, .id = (view), .window = 1, .cells = {18, 128, 66, 79}}
/** The lower bay for a Gauntlet, which has no one arena: glass the game draws the head of its category in front of. */
#define PAGE_GAUNTLET_BAY PAGE_BAY_GLASS(18, 128, 66, 79)

#endif
