/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_assets.c
 * @brief Asset sizes: a borrowed picture with no pixels or a size past the renderer is refused before any byte of it is
 *        read, odd and tall rocks composite at their own size, and a huge added image keeps its size.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../menu_rock.h"
#include "../portrait_key.h"
#include "../ui_assets.h"
#include "ui_test_pack.h"

enum { CELL_W = 4, CELL_H = 8, INSET_W = 67, INSET_H = 73 };

static uint8_t g_one[4];

/** The pictures every borrow here starts from: one texel skins and a small font. */
typedef struct Fixture {
    MoTechImage skins[MWUI_SKIN_COUNT];
    MoTechImage atlas;
    const MoTechImage *banks[UI_TEST_FONT_BANKS];
    UI_FontMetrics metrics;
} Fixture;

/**
 * Fills the fixture.
 * @param fixture receives the pictures
 */
static void fixture_fill(Fixture *fixture)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    *fixture = (Fixture){.atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px}};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++)
        fixture->skins[i] = (MoTechImage){1, 1, g_one};
    for (int b = 0; b < UI_TEST_FONT_BANKS; b++)
        fixture->banks[b] = &fixture->atlas;
    ui_test_metrics_fill(&fixture->metrics, CELL_W, CELL_H);
}

/**
 * Checks that a skin or a rock with no pixels, or too large to draw, is refused with nothing returned.
 * @param fixture the pictures
 */
static void check_refused_sizes(Fixture *fixture)
{
    const struct {
        uint32_t w, h;
        int status;
    } refused[] = {{0, 1, MOTECH_ERR_NOT_FOUND},
                   {1, 0, MOTECH_ERR_NOT_FOUND},
                   {MOTECH_RENDER_MAX_DIMENSION + 1u, 1, MOTECH_ERR_FORMAT},
                   {1, MOTECH_RENDER_MAX_DIMENSION + 1u, MOTECH_ERR_FORMAT},
                   {0x80000000u, 0x80000000u, MOTECH_ERR_FORMAT},
                   {UINT32_MAX, UINT32_MAX, MOTECH_ERR_FORMAT}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        const MoTechImage bad = {refused[i].w, refused[i].h, g_one};
        const MoTechImage bad_rock[UI_ART_COUNT] = {bad, {1, 1, g_one}};
        const MoTechImage good_art[UI_ART_COUNT] = {{1, 1, g_one}, {1, 1, g_one}};
        UI_Assets *assets = nullptr;
        Test_Check(UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, bad_rock, &assets) ==
                           refused[i].status && !assets,
                   "a rock of no usable size is refused");
        fixture->skins[MWUI_SKIN_BUTTON] = bad;
        Test_Check(UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, good_art, &assets) ==
                           refused[i].status && !assets,
                   "a skin of no usable size is refused");
        fixture->skins[MWUI_SKIN_BUTTON] = (MoTechImage){1, 1, g_one};
    }
}

/**
 * Checks that an added image keeps a huge size, and that a second key, a size past the renderer and an empty key are
 * refused.
 * @param assets the assets
 */
static void check_added_sizes(UI_Assets *assets)
{
    const MoTechImage huge = {20000, 10984, g_one};
    const MoTechImage past = {MOTECH_RENDER_MAX_DIMENSION + 1u, 1, g_one};
    Test_Check(UI_AssetsAddImage(assets, "huge", &huge) == MOTECH_OK, "a huge image is added");
    const MoTechImage *held = UI_AssetsImage(assets, "huge");
    Test_Check(held && held->width == 20000 && held->height == 10984, "a huge image is held at its size");
    Test_Check(UI_AssetsAddImage(assets, "huge", &huge) == MOTECH_ERR_EXISTS &&
                   UI_AssetsAddImage(assets, "past", &past) == MOTECH_ERR_INVALID &&
                   UI_AssetsAddImage(assets, "", &huge) == MOTECH_ERR_INVALID && !UI_AssetsImage(assets, "past"),
               "a second key, a size past the renderer and an empty key are refused");
}

/**
 * Checks the composite of a rock of an odd and of a tall size.
 * @param fixture the pictures
 * @param width the rock width
 * @param height the rock height
 */
static void check_rock(const Fixture *fixture, uint32_t width, uint32_t height)
{
    const size_t bytes = (size_t)width * height * 4u;
    uint8_t *rock_px = malloc(bytes);
    static uint8_t inset_px[INSET_W * INSET_H * 4];
    Test_Check(rock_px != nullptr, "rock pixels");
    memset(rock_px, 90, bytes);
    memset(inset_px, 200, sizeof inset_px);
    const MoTechImage art[UI_ART_COUNT] = {{width, height, rock_px}, {INSET_W, INSET_H, inset_px}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "an odd or tall rock composites");
    const MoTechImage *rock = UI_AssetsRock(assets);
    Test_Check(rock && rock->width == width && rock->height == height, "the rock keeps its size");
    /* Clear of the inset and its seam the stone is one flat colour, lifted the same in the first texel and the last. */
    const uint8_t flat[3] = {90 + MENU_ROCK_LIFT, 90 + MENU_ROCK_LIFT, 90 + MENU_ROCK_LIFT};
    Test_Check(memcmp(rock->rgba, flat, 3) == 0 && memcmp(rock->rgba + bytes - 4u, flat, 3) == 0,
               "the composite lifts the whole rock, to its last texel");
    check_added_sizes(assets);
    UI_AssetsFree(assets);
    free(rock_px);
}

/**
 * Checks that the key green of the clear texels goes: one beside ink takes the colour of that ink, one away from it is black,
 * and both stay clear while the ink stands.
 */
static void check_edge_fill(void)
{
    enum { W = 4, H = 2 };
    uint8_t px[W * H * 4];
    for (size_t i = 0; i < (size_t)W * H; ++i)
        memcpy(px + 4 * i, (const uint8_t[4]){0, 255, 0, 0}, 4);
    memcpy(px, (const uint8_t[4]){100, 60, 20, 255}, 4);
    memcpy(px + 4 * (size_t)W, (const uint8_t[4]){200, 80, 40, 255}, 4);
    UI_AssetsEdgeFill(px, W, H);
    Test_Check(memcmp(px, (const uint8_t[4]){100, 60, 20, 255}, 4) == 0 &&
                   memcmp(px + 4 * (size_t)W, (const uint8_t[4]){200, 80, 40, 255}, 4) == 0,
               "the ink stands");
    Test_Check(memcmp(px + 4, (const uint8_t[4]){150, 70, 30, 0}, 4) == 0, "a clear texel beside ink has its colour");
    Test_Check(memcmp(px + 8, (const uint8_t[4]){0, 0, 0, 0}, 4) == 0 && memcmp(px + 12, (const uint8_t[4]){0, 0, 0, 0}, 4) == 0,
               "a clear texel away from ink is black");
    UI_AssetsEdgeFill(nullptr, W, H);
    UI_AssetsEdgeFill(px, 0, 0);
}

/* A cast of one, fixture:scout, whose portrait is a picture of the port's own. All of the cast is faked, so none of the
 * real one is linked. */
static const Pack_Character g_scout = {
    .pack = "fixture", .id = "scout", .title = "SCOUT", .portrait = "textures/ui/button.png"};

size_t Pack_CastCount(void)
{
    return 1;
}

const Pack_Character *Pack_CastAt(size_t index)
{
    return index == 0 ? &g_scout : nullptr;
}

const Pack_Character *Pack_CastByNumber(int number)
{
    return number == PACK_CHARACTER_FIRST ? &g_scout : nullptr;
}

int Pack_CastFind(const char *name)
{
    return strcmp(name, "fixture:scout") == 0 ? PACK_CHARACTER_FIRST : -1;
}

const char *Pack_CastName(int number)
{
    return number == PACK_CHARACTER_FIRST ? "fixture:scout" : nullptr;
}

/** A portrait number has its picture key, and the key of a pack character loads the icon its pack names. */
static void check_portraits(const Fixture *fixture)
{
    char key[16];
    UI_PortraitKey(35, key);
    Test_Check(strcmp(key, "0035") == 0, "a menu portrait is its archive record");
    UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST, key);
    Test_Check(strcmp(key, "icon/64") == 0, "a pack portrait is its character number");

    const MoTechImage art[UI_ART_COUNT] = {{1, 1, g_one}, {1, 1, g_one}};
    UI_Assets *assets = nullptr;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    Test_Check(vfs && motech_vfs_add_layer(vfs, "ui", UI_ASSET_DIR) == MOTECH_OK &&
                   UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "the icon fixture mounts");
    const MwuiNode scout = {.kind = MWUI_IMAGE, .text_key = "icon/64"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &scout) == MOTECH_OK && UI_AssetsImage(assets, "icon/64"),
               "the icon of a pack character loads");
    static const char *const refused[] = {"icon/65", "icon/0", "icon/64x", "icon/"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        const MwuiNode node = {.kind = MWUI_IMAGE, .text_key = refused[i]};
        Test_Check(UI_AssetsPrepare(assets, vfs, &node) == MOTECH_ERR_NOT_FOUND && !UI_AssetsImage(assets, refused[i]),
                   "a number that names no pack character is refused");
    }
    UI_AssetsFree(assets);
    motech_vfs_destroy(vfs);
}

/**
 * Runs the asset size checks.
 * @return 0 when every check passes
 */
int main(void)
{
    static Fixture fixture;
    fixture_fill(&fixture);
    check_refused_sizes(&fixture);
    check_portraits(&fixture);
    check_edge_fill();
    /* A wide and a tall rock of odd sides, past the enlargement limit, thin so the healing of each texel stays quick. */
    check_rock(&fixture, 1337, 199);
    check_rock(&fixture, 137, 1999);
    return 0;
}
