/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two kinds of cartridge menu font, bound to the screen registry for the tests of the name editors.
 */
#ifndef WHEEL_FONTS_H
#define WHEEL_FONTS_H

#include <stdio.h>
#include <stdlib.h>

#include "motech/pack.h"
#include "ui_test_pack.h"
#include "../ui_assets.h"
#include "../ui_screen.h"

/** The cell side of the fixture font, and one above the last picture record that stands in. */
enum { WHEEL_CELL = 8, WHEEL_PICTURES = 200 };

/** The assets and the file system bound to the screens. */
typedef struct WheelFont {
    UI_Assets *assets;
    MoTechVfs *vfs;
} WheelFont;

/**
 * Binds a menu font to the screens.
 * @param accents true for the font of the cartridges eu-x and de, whose À rises above its A, false for the American one.
 * @return What wheel_font_unbind takes back. The test stops with a message on failure.
 */
static inline WheelFont wheel_font_bind(bool accents)
{
    static uint8_t pixels[UI_FONT_COLUMNS * WHEEL_CELL * UI_FONT_ROWS * WHEEL_CELL * 4];
    static const uint8_t one[4] = {255, 255, 255, 255};
    static const MoTechImage atlas = {UI_FONT_COLUMNS * WHEEL_CELL, UI_FONT_ROWS * WHEEL_CELL, pixels};
    static const MoTechImage dot = {1, 1, one};
    const MoTechImage *banks[UI_TEST_FONT_BANKS];
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, one}, {1, 1, one}};
    UI_FontMetrics metrics;
    for (int b = 0; b < UI_TEST_FONT_BANKS; ++b)
        banks[b] = &atlas;
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i)
        skins[i] = (MoTechImage){1, 1, one};
    ui_test_metrics_fill(&metrics, WHEEL_CELL, WHEEL_CELL);
    if (accents)
        metrics.baselines['f' - UI_FONT_FIRST] = -3;
    WheelFont font = {nullptr, motech_vfs_create()};
    if (!font.vfs || UI_AssetsBorrow(skins, banks, &metrics, art, &font.assets) != MOTECH_OK ||
        UI_ScreenBind(font.assets, font.vfs) != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: the fixture font does not bind\n");
        exit(EXIT_FAILURE);
    }
    /* The pages are built again at a turn, so each picture of the archive they name stands in as one dot. */
    for (int record = 1; record < WHEEL_PICTURES; ++record) {
        char key[8];
        const int length = snprintf(key, sizeof key, "%04d", record);
        if (length != 4 || UI_AssetsAddImage(font.assets, key, &dot) != MOTECH_OK) {
            (void)fprintf(stderr, "FAIL: the fixture picture %s does not bind\n", key);
            exit(EXIT_FAILURE);
        }
    }
    return font;
}

/**
 * Takes the font from the screens and frees it.
 * @param font What wheel_font_bind gave.
 */
static inline void wheel_font_unbind(WheelFont font)
{
    (void)UI_ScreenBind(nullptr, nullptr);
    UI_AssetsFree(font.assets);
    motech_vfs_destroy(font.vfs);
}

#endif
