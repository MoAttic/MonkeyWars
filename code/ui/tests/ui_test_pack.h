/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEST_PACK_H
#define UI_TEST_PACK_H

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "motech/fs.h"
#include "motech/pack.h"
#include "../steel_pack.h"
#include "../ui_text.h"
#include "../../../tests/source_tree.h"

/**
 * Loads the steel cap pack from the asset directory through a real VFS.
 * @behavior Mounts code/assets/ui as one layer and calls SteelPack_Load. Stops the test with a message on failure.
 * @invariant The pack keeps its own copy of every file, so the VFS ends with the call.
 */
static inline void ui_test_pack_load(void)
{
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    if (!vfs || motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: the asset directory does not mount\n");
        exit(EXIT_FAILURE);
    }
    const int status = SteelPack_Load(vfs);
    motech_vfs_destroy(vfs);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: the steel cap pack did not load, status %d\n", status);
        exit(EXIT_FAILURE);
    }
}

/**
 * Tells whether a picture is a bank of a font. The assets draw from copies of the atlases they are given.
 * @param image the picture, nullptr for none
 * @param font the font
 * @return true for the pixels of one of its banks
 */
[[maybe_unused]] static bool ui_test_is_bank(const MoTechImage *image, const UI_Font *font)
{
    for (int b = 0; image && b < font->metrics.bank_count; b++)
        if (image->rgba == font->banks[b]->rgba)
            return true;
    return false;
}

/** The style banks of a fixture font. */
enum { UI_TEST_FONT_BANKS = 3 };

/**
 * Fills an archive font record for a fixture.
 * @behavior Sets every one of the 96 glyph widths to the width, every baseline offset, the letter spacing and the vertical
 *           offset to 0, the line height to the given height and the bank count to UI_TEST_FONT_BANKS, the normal, highlight
 *           and disabled bank of the menu font.
 * @invariant The width is at most the cell width of the atlas the record goes with and the line height is above 0.
 */
static inline void ui_test_metrics_fill(UI_FontMetrics *metrics, int8_t width, int16_t line_height)
{
    memset(metrics, 0, sizeof *metrics);
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        metrics->widths[i] = width;
    metrics->line_height = line_height;
    metrics->bank_count = UI_TEST_FONT_BANKS;
}

/**
 * Gives the height the cell of a glyph quad has on the target. A glyph shows its whole cell.
 * @param dst_h the height of the quad on the target
 * @param src_h the height of its picture in texels
 * @param cell_h the height of a cell in texels
 * @return the height, or a negative value for a quad that is no glyph of such an atlas
 */
[[maybe_unused]] static float ui_test_cell_height(float dst_h, float src_h, float cell_h)
{
    return src_h == cell_h ? dst_h : -1.0f;
}

#endif
