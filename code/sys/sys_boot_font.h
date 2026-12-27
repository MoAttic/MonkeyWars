/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_BOOT_FONT_H
#define SYS_BOOT_FONT_H
#include <stdbool.h>
#include <stdint.h>

#include "sys_boot_bar.h"

/* The two fonts the loading bar sets its text in before the engine mounts any pack. The menu font is Sprite 2, the bold
 * font of the game, and comes from the ROM while an import runs, or from the installed .pk3. The default font is the
 * Metropolis distance field font built into MoTech, which needs no file, so a start that has no pack yet has text from its
 * first frame. Such a start changes to the menu font as the bar passes SYS_BOOT_FONT_SWAP. */

/** The fraction of the whole bar at which the menu font takes over from the default font. */
#define SYS_BOOT_FONT_SWAP 0.5f

/**
 * Takes Sprite 2, the bold menu font of the ROM, as the bar's font: a copy of the atlas without its colour.
 * @param rgba The atlas, 16 by 6 cells of the characters 32 to 127.
 * @param width The width of the atlas in pixels, at most 4096.
 * @param height The height of the atlas in pixels, at most 4096.
 * @param widths The inked columns of each character, as data/ui_hud_font_widths.bin holds them.
 * @return True when the font was taken. False leaves the previous menu font.
 */
bool Sys_BootFontSet(const uint8_t *rgba, uint32_t width, uint32_t height, const uint8_t widths[SYS_BOOT_FONT_COUNT]);

/**
 * The menu font of the ROM.
 * @return The font, or nullptr when none was set yet.
 */
const SysBootFont *Sys_BootFontGet(void);

/**
 * Draws the default font into an atlas of its own, at the size its capitals show at, so the text stays sharp.
 * @param ink_h The height of a capital on the target in pixels, held to 8 through 64.
 * @return True when the default font is ready. False leaves the previous one.
 */
bool Sys_BootFontDefault(float ink_h);

/**
 * The font one frame of the bar is set in.
 * @param fraction The fraction of the whole bar, 0 to 1.
 * @return The default font below SYS_BOOT_FONT_SWAP and while no menu font is held. The menu font from there on, from
 *         the first frame when no default font was made, and on every frame after one that showed it. nullptr with no font.
 */
const SysBootFont *Sys_BootFontAt(float fraction);

/** Frees both fonts and forgets which one was shown. */
void Sys_BootFontRelease(void);

#endif
