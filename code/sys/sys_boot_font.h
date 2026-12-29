/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_BOOT_FONT_H
#define SYS_BOOT_FONT_H
#include <stdbool.h>
#include <stdint.h>

#include "sys_boot_bar.h"

/* The two fonts the loading bar sets its text in before the engine mounts any pack. The menu font is Sprite 2, the bold
 * font of the game, and comes from a .pk3: the installed one, or the first one the start extracts. The default font is the
 * Metropolis distance field font built into MoTech, which needs no file, so a start that has no pack yet has text from its
 * first frame. The menu font takes over on the first frame after it is held. Each has a clear gutter around every cell of
 * its atlas, wide enough for the smallest text of the bar, so no glyph shows a part of the next one at any size. */

/**
 * Takes Sprite 2, the bold menu font of the ROM, as the bar's font: a copy of the atlas without its colour, with a gutter
 * around each cell.
 * @param rgba The atlas, 16 by 6 cells of the characters 32 to 127 side by side.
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
 * The font the bar is set in now.
 * @return The menu font once it is held, else the default font, nullptr with neither.
 */
const SysBootFont *Sys_BootFontNow(void);

/**
 * The built in font, which the opening extraction screen sets its font step in.
 * @return The default font, or nullptr when none was made.
 */
const SysBootFont *Sys_BootFontBuiltin(void);

/** Frees both fonts. */
void Sys_BootFontRelease(void);

#endif
