/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The held boot font (sys/sys_boot_font.h): the atlas copy, the archive metrics, and every atlas size that is refused. */
#include "sys/sys_boot_font.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

enum { ATLAS_W = 192, ATLAS_H = 72, ATLAS_BYTES = ATLAS_W * ATLAS_H * 4 };

static uint8_t atlas[ATLAS_BYTES];
static uint8_t metrics[SYS_BOOT_FONT_METRICS_BYTES];

static void make_inputs(void) {
    memset(atlas, 0xff, sizeof atlas);
    memset(metrics, 0, sizeof metrics);
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        metrics[i] = 5;
    metrics[0] = 0;
    metrics[1] = 0x80; /* -128 in the archive: no ink */
    metrics[2] = 0xff; /* -1 in the archive: no ink */
    metrics[192] = 0xfe;
    metrics[193] = 0xff; /* a letter spacing of -2 */
}

static void refused_inputs_hold_no_font(void) {
    Test_Check(!Sys_BootFontSet(NULL, ATLAS_W, ATLAS_H, metrics), "no pixels is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, NULL), "no metrics is refused");
    Test_Check(!Sys_BootFontSet(atlas, 0, ATLAS_H, metrics), "no width is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, 0, metrics), "no height is refused");
    /* Refused on the size alone, before any pixel is read. */
    Test_Check(!Sys_BootFontSet(atlas, 20000, 10984, metrics), "20000x10984 is past the atlas limit");
    Test_Check(!Sys_BootFontSet(atlas, 4097, ATLAS_H, metrics), "a width past 4096 is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, UINT32_MAX, metrics), "a huge height is refused");
    Test_Check(Sys_BootFontGet() == NULL, "a refused atlas holds no font");
}

static void check_font(const SysBootFont *font) {
    Test_Check(font && font->cell_w == 12 && font->cell_h == 12, "the held font has 12 pixel cells");
    Test_Check(font->rgba != atlas, "the font holds its own copy");
    Test_Check(font->widths[0] == 0 && font->widths[1] == 0 && font->widths[2] == 0 && font->widths[3] == 5,
               "a width of zero or below has no ink");
    Test_Check(font->letter_spacing == -2, "the spacing is a signed little endian word");
}

/* Atlas sizes that are inside the limit and are not a whole number of cells. */
static void odd_sizes_keep_the_previous_font(void) {
    static const struct {
        uint32_t width, height;
    } sizes[] = {{1337, 777}, {419, 1999}, {4080, 1536}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        uint8_t *pixels = calloc((size_t)sizes[i].width * sizes[i].height, 4);
        Test_Check(pixels != NULL, "the odd atlas allocates");
        Test_Check(!Sys_BootFontSet(pixels, sizes[i].width, sizes[i].height, metrics), "an odd atlas size is refused");
        free(pixels);
        check_font(Sys_BootFontGet());
    }
    uint8_t wide[SYS_BOOT_FONT_METRICS_BYTES];
    memcpy(wide, metrics, sizeof wide);
    wide[10] = 13;
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, wide), "a glyph wider than its cell is refused");
    check_font(Sys_BootFontGet());
}

int main(void) {
    make_inputs();
    Sys_BootFontRelease();
    refused_inputs_hold_no_font();
    Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, metrics), "a whole atlas is taken");
    check_font(Sys_BootFontGet());
    odd_sizes_keep_the_previous_font();
    const SysBootFont *held = Sys_BootFontGet();
    Test_Check(Sys_BootFontSet(held->rgba, held->width, held->height, metrics), "the held pixels can be set again");
    check_font(Sys_BootFontGet());
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontGet() == NULL, "release drops the font");
    Sys_BootFontRelease();
    return 0;
}
