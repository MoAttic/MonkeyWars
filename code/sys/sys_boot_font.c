/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file sys_boot_font.c
 * @brief The prompt font of the loading bar, held from the first frame of the start, before any pack is mounted.
 */
#include "sys_boot_font.h"

#include <stdlib.h>
#include <string.h>

static SysBootFont boot_font;
static uint8_t *boot_pixels;
static bool boot_ready;

bool Sys_BootFontSet(const uint8_t *rgba, uint32_t width, uint32_t height, const uint8_t metrics[SYS_BOOT_FONT_METRICS_BYTES]) {
    if (!rgba || !metrics || width == 0 || height == 0 || width > 4096 || height > 4096)
        return false;
    /* The widths are signed in the archive: a glyph with no width has no ink. */
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        widths[i] = metrics[i] <= INT8_MAX ? metrics[i] : 0;
    const unsigned raw_spacing = (unsigned)metrics[192] | ((unsigned)metrics[193] << 8u);
    const int spacing = (int16_t)(uint16_t)raw_spacing;
    const size_t bytes = (size_t)width * height * 4u;
    uint8_t *copy = malloc(bytes);
    if (!copy)
        return false;
    memcpy(copy, rgba, bytes);
    SysBootFont next;
    if (!sys_boot_font_init(&next, copy, width, height, widths, spacing)) {
        free(copy);
        return false;
    }
    free(boot_pixels);
    boot_pixels = copy;
    boot_font = next;
    boot_ready = true;
    return true;
}

const SysBootFont *Sys_BootFontGet(void) {
    return boot_ready ? &boot_font : nullptr;
}

void Sys_BootFontRelease(void) {
    free(boot_pixels);
    boot_pixels = nullptr;
    boot_font = (SysBootFont){0};
    boot_ready = false;
}
