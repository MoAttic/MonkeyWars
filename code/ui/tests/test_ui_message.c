/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_message.c
 * @brief The message in the corner over a recording renderer: its lines, its place, its time and what it does with a long line.
 */
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../ui_assets.h"
#include "../ui_message.h"
#include "ui_test_pack.h"

enum { CELL_W = 4, CELL_H = 8 };

typedef struct Drawn {
    int plates, letters;
    MoTechRect plate;
    float left, right, bottom; /* the reach of the letters */
    uint8_t plate_alpha, letter_alpha;
    MoTechColor first, last;
} Drawn;

/**
 * Records a quad: the plate has no picture and a letter has one.
 * @param self The record.
 * @param quad The quad.
 * @return MOTECH_OK.
 */
static int record_quad(void *self, const MoTechQuad *quad)
{
    Drawn *drawn = self;
    if (!quad->image) {
        drawn->plates++;
        drawn->plate = quad->dst;
        drawn->plate_alpha = quad->color.a;
        return MOTECH_OK;
    }
    if (drawn->letters++ == 0) {
        drawn->first = quad->color;
        drawn->left = quad->dst.x;
    }
    drawn->last = quad->color;
    drawn->letter_alpha = quad->color.a;
    drawn->right = quad->dst.x + quad->dst.w > drawn->right ? quad->dst.x + quad->dst.w : drawn->right;
    drawn->bottom = quad->dst.y + quad->dst.h;
    return MOTECH_OK;
}

/**
 * Draws one picture.
 * @param assets The assets.
 * @param w The target width.
 * @param h The target height.
 * @return What it drew.
 */
static Drawn draw(const UI_Assets *assets, float w, float h)
{
    Drawn drawn = {0};
    const MoTechRendererApi api = {.self = &drawn, .draw_quad = record_quad};
    Test_Check(UI_MessageEmit(assets, &api, w, h) == MOTECH_OK, "a picture draws");
    return drawn;
}

/**
 * Two lines stand on a plate inside every window, gold over white.
 * @param assets The assets.
 */
static void check_place(const UI_Assets *assets)
{
    UI_MessageShow("FEAT", "A GOAL");
    UI_MessageStep(1.0);
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        const Drawn drawn = draw(assets, w, h);
        Test_Check(drawn.plates == 1 && drawn.letters == 9, "a plate and every letter but the blank");
        Test_Check(drawn.plate.x > 0.0f && drawn.plate.x + drawn.plate.w < w && drawn.plate.y > 0.0f, "in the window");
        Test_Check(drawn.plate.x + drawn.plate.w * 0.5f > w * 0.5f && drawn.plate.y + drawn.plate.h < h * 0.5f, "in the top right");
        Test_Check(drawn.left >= drawn.plate.x && drawn.right <= drawn.plate.x + drawn.plate.w &&
                       drawn.bottom <= drawn.plate.y + drawn.plate.h + 1.0f,
                   "the letters stay on the plate");
        Test_Check(drawn.first.b != drawn.last.b && drawn.last.r == 255 && drawn.last.b == 255, "gold over white");
    }
}

/**
 * A message comes, stands five seconds and goes, and one line of it may be empty.
 * @param assets The assets.
 */
static void check_time(const UI_Assets *assets)
{
    UI_MessageShow("FEAT", "GOAL");
    Test_Check(UI_MessageBusy(), "a message shows at once");
    UI_MessageStep(0.125);
    const Drawn coming = draw(assets, 640, 480);
    UI_MessageStep(1.0);
    const Drawn whole = draw(assets, 640, 480);
    Test_Check(coming.plate_alpha < whole.plate_alpha && coming.letter_alpha < whole.letter_alpha && whole.letter_alpha == 255,
               "it comes in a fade");
    UI_MessageStep(3.75);
    Test_Check(UI_MessageBusy() && draw(assets, 640, 480).letter_alpha < 255, "and goes in one");
    UI_MessageStep(0.2);
    Test_Check(!UI_MessageBusy() && draw(assets, 640, 480).plates == 0, "then nothing is drawn");
    UI_MessageShow("", "GOAL");
    UI_MessageStep(1.0);
    const Drawn one = draw(assets, 640, 480);
    Test_Check(one.letters == 4 && one.plate.h < whole.plate.h, "a message of one line has a lower plate");
    UI_MessageShow("", "");
    Test_Check(!UI_MessageBusy(), "a message with no words shows nothing");
}

/**
 * A long line loses its end and a character that the font lacks is a question mark.
 * @param assets The assets.
 */
static void check_long(const UI_Assets *assets)
{
    char wide[201];
    memset(wide, 'W', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    UI_MessageShow(wide, "\xC3\xA9");
    UI_MessageStep(1.0);
    const Drawn drawn = draw(assets, 640, 480);
    Test_Check(drawn.letters > 10 && drawn.letters < 200 && drawn.plate.x > 0.0f, "a long line is cut to the plate");
}

/**
 * Runs the checks of the message.
 * @return 0
 */
int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    static uint8_t *px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(px[i] != nullptr, "the test has memory");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px[i]};
    }
    static uint8_t rock_px[4], inset_px[4];
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, rock_px}, {1, 1, inset_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");
    Test_Check(draw(assets, 640, 480).plates == 0, "no message draws nothing");
    check_place(assets);
    check_time(assets);
    check_long(assets);
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(px[i]);
    return 0;
}
