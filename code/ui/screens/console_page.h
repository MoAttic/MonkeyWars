/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The parts every console page of the cartridge shares, as nodes of an MWUI_PAGE.
 *
 * Every box is in cells of the menu grid, read from pages 7, 8 and 20 of the menu resource archive.
 */
#ifndef UI_SCREENS_CONSOLE_PAGE_H
#define UI_SCREENS_CONSOLE_PAGE_H

#include "ui/archive_art.h"
#include "ui/mwui_menu.h"
#include "ui/ui_text.h"

/** The alpha of the dark glass behind the scanlines. */
#define PAGE_GLASS_ALPHA 200

/** A picture of the archive stretched over a box. */
#define PAGE_PICTURE(key, bx, by, bw, bh)                                                                               \
    {.kind = MWUI_IMAGE, .text_key = (key), .fit = MWUI_FIT_STRETCH, .cells = {(bx), (by), (bw), (bh)}}

/** The dark glass of a bay: a shade with scanlines over it. */
#define PAGE_BAY_GLASS(bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {(bx), (by), (bw), (bh)}},                                  \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .cells = {(bx), (by), (bw), (bh)}}

/** The glass between the consoles, from bx, bw cells wide: a shade that clears downward, scanlines and the gold edges. */
#define PAGE_SCREEN_GLASS(bx, bw)                                                                                       \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .cells = {(bx), 18, (bw), 184}},                     \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .cells = {(bx) + 22, 18, (bw) - 44, 184}}, \
    PAGE_PICTURE(UI_ART_GLASS_LEFT, (bx), 18, 22, 183),                                                                 \
    PAGE_PICTURE(UI_ART_GLASS_RIGHT, (bx) + (bw) - 22, 18, 22, 183)

/** Words of the thin font from one of its banks. */
#define PAGE_WORDS(key, bank_of_font, place, bx, by, bw, bh)                                                            \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = (bank_of_font), .align = (place),             \
     .cells = {(bx), (by), (bw), (bh)}}

#endif
