/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_png.c
 * @brief The PNG decoder: a real compressed file, every skin PNG of the asset directory and the refusals.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../mwui_theme.h"
#include "../ui_png.h"

#ifndef UI_ASSET_DIR
#error "UI_ASSET_DIR names code/assets/ui"
#endif

/* 3 by 2 RGBA, the first row filtered with Sub, deflate compressed. */
static const unsigned char k_png[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x9D, 0x74, 0x66, 0x1A, 0x00, 0x00, 0x00, 0x22, 0x49,
    0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0xE4, 0x12, 0x91, 0xFB, 0xCF, 0xC8, 0xC8, 0xC8, 0xC0, 0xC4, 0xC4, 0xC4, 0xC0,
    0x70, 0x22, 0xC5, 0xE8, 0x3F, 0xC3, 0x7F, 0x86, 0x06, 0x76, 0x0E, 0x4E, 0x2E, 0x00, 0x3E, 0xA6, 0x05, 0x44, 0x5E,
    0x04, 0xA8, 0x58, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
/**
 * Reads a whole file.
 * @return the malloc block, nullptr when the file is missing
 * @param path the path
 * @param size the size
 */
static unsigned char *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return nullptr;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = malloc((size_t)n);
    Test_Check(data && fread(data, 1, (size_t)n, f) == (size_t)n, "file read");
    fclose(f);
    *size = (size_t)n;
    return data;
}

/**
 * Decodes a compressed PNG, every skin PNG of the asset directory and the refusals.
 * @return MOTECH_OK or a negative MoTechStatus
 */
int main(void)
{
    UI_Pixmap p;
    Test_Check(UI_PngDecode(k_png, sizeof k_png, &p) == MOTECH_OK, "a compressed PNG decodes");
    Test_Check(p.width == 3 && p.height == 2, "the size is read");
    const unsigned char expect[] = {10, 20, 30, 255, 11, 21, 31, 255, 13, 23, 33, 255,
                                    200, 100, 50, 255, 0, 255, 0, 128, 7, 8, 9, 10};
    /* row 0 is Sub: each byte adds the byte one pixel to the left */
    Test_Check(p.rgba[0] == expect[0] && p.rgba[3] == 255, "the first texel is exact");
    Test_Check(memcmp(p.rgba + 12, expect + 12, 12) == 0, "an unfiltered row is exact");
    UI_PixmapFree(&p);
    Test_Check(p.rgba == nullptr && p.width == 0, "free empties the pixmap");

    unsigned char cut[40];
    memcpy(cut, k_png, sizeof cut);
    Test_Check(UI_PngDecode(cut, sizeof cut, &p) == MOTECH_ERR_FORMAT && !p.rgba, "a truncated file is a format error");
    unsigned char bad[sizeof k_png];
    memcpy(bad, k_png, sizeof bad);
    bad[0] = 0;
    Test_Check(UI_PngDecode(bad, sizeof bad, &p) == MOTECH_ERR_FORMAT, "a bad signature is a format error");
    Test_Check(UI_PngDecode(nullptr, 0, &p) == MOTECH_ERR_INVALID, "no data is invalid");
    Test_Check(UI_PngDecode(k_png, sizeof k_png, nullptr) == MOTECH_ERR_INVALID, "no output is invalid");

    const MwuiTheme *theme = mwui_theme_shared();
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        char path[512];
        snprintf(path, sizeof path, "%s/%s", UI_ASSET_DIR, spec->pack_path);
        size_t size = 0;
        unsigned char *file = slurp(path, &size);
        Test_Check(file != nullptr, "every skin of the theme has its PNG in the asset directory");
        Test_Check(UI_PngDecode(file, size, &p) == MOTECH_OK, "every skin PNG decodes");
        Test_Check(p.width == (uint32_t)spec->width && p.height == (uint32_t)spec->height,
                   "every skin PNG has the size the theme names");
        UI_PixmapFree(&p);
        free(file);
    }
    return 0;
}
