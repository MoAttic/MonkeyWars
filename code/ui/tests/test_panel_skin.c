/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu panel skin: black glass in a gold rim with cut corners and a ribbed grip rail down each side, cut into nine so
 * the corners and rails keep their size at every window size. */
#include "motech/ui.h"
#include "mwui_theme.h"
#include "skin_pixels.h"
#include "test_matrix.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

enum { W = 64, H = 64, EDGE = 8, CUT = 6, TILE_ROWS = 48, RIB = 6, RIB_LIT = 3 };
static uint8_t g_px[W * H * 4];

static const uint8_t *at(int x, int y) {
    return g_px + 4 * ((size_t)y * W + (size_t)x);
}

static int is_gold(int x, int y, uint32_t gold) {
    const uint8_t *p = at(x, y);
    return p[0] == (uint8_t)(gold >> 16u) && p[1] == (uint8_t)(gold >> 8u) && p[2] == (uint8_t)gold && p[3] == 255;
}

/* The four corners are cut on the diagonal and the gold rim follows the cut and every edge. */
static void cut_corners(uint32_t gold) {
    int clear = 1, mirrored = 1;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const int cx = x < W - 1 - x ? x : W - 1 - x, cy = y < H - 1 - y ? y : H - 1 - y;
            clear = clear && (at(x, y)[3] == 0) == (cx + cy < CUT);
            mirrored = mirrored && at(x, y)[3] == at(W - 1 - x, y)[3] && at(x, y)[3] == at(x, H - 1 - y)[3];
        }
    }
    check(clear, "exactly the corner triangles are cut away, so no shadow or square corner is left");
    check(mirrored, "the four corners are one cut");
    check(is_gold(CUT, 0, gold) && is_gold(0, CUT, gold) && is_gold(CUT / 2, CUT / 2, gold), "the rim follows the cut");
    check(is_gold(32, 0, gold) && is_gold(32, 1, gold) && is_gold(32, H - 1, gold) && is_gold(32, H - 2, gold),
          "the top and bottom rim are two texels of gold");
    check(is_gold(0, 32, gold) && is_gold(1, 32, gold) && is_gold(W - 1, 32, gold), "the sides carry the rim");
    check(!is_gold(32, 2, gold) && at(32, 32)[3] == 192 && at(32, 32)[0] == 0, "the middle is black glass at alpha 192");
}

/* The grip rails: ribs down both side cells, whole across the tiled rows and absent from the middle and the corners. */
static void grip_rails(void) {
    int ribs = 0, matched = 1, periodic = 1;
    for (int y = EDGE; y < EDGE + TILE_ROWS; ++y) {
        ribs += y > EDGE && at(3, y)[0] != at(3, y - 1)[0];
        matched = matched && at(3, y)[0] == at(W - 4, y)[0] && at(3, y)[3] == 255;
        periodic = periodic && at(3, y)[0] == at(3, EDGE + (y - EDGE) % RIB)[0];
    }
    check(ribs == TILE_ROWS / RIB_LIT - 1, "a rib is three texels lit and three dark");
    check(matched, "both sides carry the same opaque rail");
    check(periodic && TILE_ROWS % RIB == 0, "the tiled rows hold a whole number of ribs");
    check(at(32, EDGE)[0] == 0 && at(3, H - 3)[0] == 0, "no rib stands in the middle or in a corner cell");
}

/* Cut into nine at every matrix size: the corners and rails keep their share of the window and never fall under a pixel. */
static void sizes(const MwuiTheme *theme, const MwuiSkinSpec *spec) {
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        const float texel = mwui_skin_texel(spec) * scale;
        const float edge = (float)EDGE * texel;
        const MoTechRect box = {0.0f, 0.0f, theme->spacing.panel_min_w * scale, theme->design_h * 0.5f * scale};
        MoTechRect cell[9];
        motech_ui_nine_slice(box, (MoTechInsets){edge, edge, edge, edge}, cell);
        check(fabsf(cell[0].w - edge) <= 1e-3f * edge && fabsf(cell[0].h - edge) <= 1e-3f * edge,
              test_matrix_sizes[i].label);
        check(cell[3].w > 0.0f && cell[3].h > 0.0f && cell[5].x + cell[5].w <= box.w + 1e-3f * box.w,
              "both rails stand inside the panel");
        check((float)RIB_LIT * texel >= 1.0f, "a rib covers at least a pixel");
    }
}

int main(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
    if (!spec) {
        check(0, "the theme has a panel skin");
        return 1;
    }
    check(spec->width == W && spec->height == H, "the panel skin is 64 by 64 texels");
    check(skin_pixels(theme, MWUI_SKIN_PANEL, g_px, sizeof g_px) == sizeof g_px, "the panel renders");

    check(spec->inset_left == EDGE && spec->inset_right == EDGE && spec->inset_top == EDGE && spec->inset_bottom == EDGE,
          "the corner and rail cells are 8 texels");
    cut_corners(theme->color[MWUI_COLOR_GOLD]);
    grip_rails();
    sizes(theme, spec);

    /* The pause backing: one texel across and two down, black, alpha 0x38 on the top texel and 0x49 on the bottom one. */
    const MwuiSkinSpec *backing = mwui_theme_skin(theme, MWUI_SKIN_PAUSE_BACKING);
    check(backing && backing->width == 1 && backing->height == 2, "the pause backing skin is 1 by 2 texels");
    check(backing && backing->inset_left == 0 && backing->inset_right == 0 && backing->inset_top == 0 &&
              backing->inset_bottom == 0 && backing->tile == 0,
          "the pause backing is one stretched cell");
    uint8_t two[2 * 4];
    check(skin_pixels(theme, MWUI_SKIN_PAUSE_BACKING, two, sizeof two) == sizeof two, "the pause backing renders");
    check(two[0] == 0 && two[1] == 0 && two[2] == 0 && two[3] == 0x38, "the top texel is black at alpha 0x38");
    check(two[4] == 0 && two[5] == 0 && two[6] == 0 && two[7] == 0x49, "the bottom texel is black at alpha 0x49");

    /* The tint and the backing over a grey 100 match, as measured on a native frame: 61 outside the box, 48 at the top of the
     * box and 44 at its bottom. */
    const uint32_t tint = theme->color[MWUI_COLOR_PAUSE_TINT];
    check((tint >> 24u) == 0x63u && (tint & 0xFFFFFFu) == 0, "the tint is black at alpha 0x63");
    const float outside = 100.0f * (1.0f - (float)(tint >> 24u) / 255.0f);
    check(fabsf(outside - 61.0f) <= 1.0f, "outside the box a grey 100 match reads 61");
    check(fabsf(outside * (1.0f - (float)two[3] / 255.0f) - 48.0f) <= 1.0f, "the top of the box reads 48");
    check(fabsf(outside * (1.0f - (float)two[7] / 255.0f) - 44.0f) <= 1.0f, "the bottom of the box reads 44");
    uint8_t small[4];
    check(skin_pixels(theme, MWUI_SKIN_PAUSE_BACKING, small, sizeof small) == 0, "a buffer of one texel is refused");
    check(two[3] < two[7], "the backing darkens toward the bottom");

    /* The backing pad is 6 columns and 5 rows of the 284 by 222 grid at every size, including the awkward ones. */
    const MwuiSkinPad pad = theme->skin_pad[MWUI_SKIN_PAUSE_BACKING];
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        const float picture_w = theme->design_h * 4.0f / 3.0f * scale, picture_h = theme->design_h * scale;
        /* the 4:3 picture holds 284 grid columns across and 222 rows down: the pad is that share of it */
        const float want_x = 6.0f / 284.0f * (theme->design_w * scale), want_y = 5.0f / 222.0f * picture_h;
        check(fabsf(pad.x * scale - want_x) <= 0.002f * want_x + 0.01f, test_matrix_sizes[i].label);
        check(fabsf(pad.y * scale - want_y) <= 0.02f * want_y + 0.01f, test_matrix_sizes[i].label);
        check(picture_w > 0.0f && pad.x * scale < picture_w, "the pad fits in the picture");
    }
    printf("panel_skin: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
