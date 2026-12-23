/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_BOOT_FONT_H
#define SYS_BOOT_FONT_H
#include <stdbool.h>
#include <stdint.h>

#include "sys_boot_bar.h"

/* The thin prompt font (Font 1 of the menu resource archive, the Accessing Controller Pak font) that the loading bar sets
 * its text in before the engine mounts any pack. It comes from the ROM while an import runs, or from the installed .pk3. */

/**
 * Takes a copy of the prompt font atlas and makes it the boot font with the archive's metrics.
 * @param rgba The bank 0 atlas pixels, 16 by 6 cells of the characters 32 to 127.
 * @param width Atlas width in pixels.
 * @param height Atlas height in pixels.
 * @param metrics The 200 byte metrics file (data/ui_prompt_font.bin): 96 signed widths, 96 signed baselines, then the
 *        letter spacing, line height, vertical offset and bank count as little endian 16 bit words.
 * @return True when the font was taken. False leaves the previous boot font.
 */
bool Sys_BootFontSet(const uint8_t *rgba, uint32_t width, uint32_t height, const uint8_t metrics[SYS_BOOT_FONT_METRICS_BYTES]);

/**
 * The boot font.
 * @return The font, or nullptr when none was set yet.
 */
const SysBootFont *Sys_BootFontGet(void);

/** Frees the boot font. */
void Sys_BootFontRelease(void);

#endif
