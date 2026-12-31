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
#include "assets/pack_texture.h"
#include "ui_test_pack.h"
#include "../../../tests/source_tree.h"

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
    static const uint8_t stone[4] = {63, 55, 42, 255};
    for (size_t i = 0; i < bytes; i += sizeof stone)
        memcpy(rock_px + i, stone, sizeof stone);
    memset(inset_px, 200, sizeof inset_px);
    const MoTechImage art[UI_ART_COUNT] = {{width, height, rock_px}, {INSET_W, INSET_H, inset_px}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "an odd or tall rock composites");
    const MoTechImage *rock = UI_AssetsRock(assets);
    Test_Check(rock && rock->width == width && rock->height == height, "the rock keeps its size");
    /* Clear of the inset and its seam the stone has the colour of its picture, in the first texel and the last. */
    Test_Check(memcmp(rock->rgba, stone, 3) == 0 && memcmp(rock->rgba + bytes - 4u, stone, 3) == 0,
               "the composite keeps the colour of the rock, to its last texel");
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

/**
 * Checks that an ink keeps the white of a picture and drops its glow, and that a picture finer than the menus is halved, each
 * texel the mean of the four it stands for.
 */
static void check_ink(void)
{
    static const size_t side = 64;
    /* The first texel of the glow in the ink, and the last of the white in its last line. */
    static const size_t glow = (size_t)4 * 16, last = (size_t)4 * (size_t)1007;
    static uint8_t px[64 * 64 * 4];
    for (size_t i = 0; i < side * side; ++i)
        memcpy(px + 4 * i, i % side < side / 2 ? (const uint8_t[4]){231, 231, 231, 255} : (const uint8_t[4]){99, 148, 41, 170}, 4);
    px[3] = 0; /* one clear texel among the first four */
    Pack_Image fine = {64, 64, px};
    UI_AssetsInk(&fine);
    Test_Check(fine.width == 32 && fine.height == 32, "a fine picture comes down to the lines of the menus");
    Test_Check(memcmp(px, (const uint8_t[4]){255, 255, 255, 191}, 4) == 0, "a texel is the mean of the four it stands for");
    Test_Check(memcmp(px + 4, (const uint8_t[4]){255, 255, 255, 255}, 4) == 0 &&
                   memcmp(px + last, (const uint8_t[4]){255, 255, 255, 255}, 4) == 0,
               "the white is solid to the last line");
    Test_Check(px[glow + 3] < 32 && px[glow] == 255, "the glow is all but gone");
    /* The amber figure of the archive: its edge is opaque and only darker. */
    uint8_t amber[] = {239, 156, 0, 255, 115, 74, 0, 255, 24, 16, 0, 255, 0, 255, 0, 0};
    Pack_Image figure = {4, 1, amber};
    UI_AssetsInk(&figure);
    Test_Check(amber[3] == 255 && amber[7] > 115 && amber[7] < 125 && amber[11] < 30 && amber[15] == 0 && amber[4] == 255,
               "a darker edge is a softer one");
    uint8_t dark[4] = {0, 0, 0, 255};
    Pack_Image one = {1, 1, dark};
    UI_AssetsInk(&one);
    Test_Check(one.width == 1 && one.height == 1 && dark[3] == 0, "a black picture has no ink");
}

/* A cast whose first is fixture:scout, with a portrait that is a picture of the port's own. The last one names a portrait that
 * is not there. All of the cast is faked, so none of the real one is linked. */
static const Pack_Character g_scout = {
    .pack = "fixture", .id = "scout", .title = "SCOUT", .portrait = "textures/ui/button.png"};
static const Pack_Character g_torn = {.pack = "fixture", .id = "torn", .title = "TORN", .portrait = "textures/ui/torn.png"};
enum { CAST_MOST = UI_ASSETS_PORTRAITS + 20 };
static size_t g_cast = 1;
static int g_hidden; /* the number that was hidden last */

size_t Pack_CastCount(void)
{
    return g_cast;
}

const Pack_Character *Pack_CastAt(size_t index)
{
    if (index == CAST_MOST - 1 && index < g_cast)
        return &g_torn;
    return index < g_cast ? &g_scout : nullptr;
}

const Pack_Character *Pack_CastByNumber(int number)
{
    return number < PACK_CHARACTER_FIRST ? nullptr : Pack_CastAt((size_t)(number - PACK_CHARACTER_FIRST));
}

void Pack_CastHide(int number, const char *why)
{
    Test_Check(strcmp(why, "its portrait does not decode") == 0, "a hidden character has its reason");
    g_hidden = number;
}

int Pack_CastFind(const char *name)
{
    return strcmp(name, "fixture:scout") == 0 ? PACK_CHARACTER_FIRST : -1;
}

const char *Pack_CastName(int number)
{
    return number == PACK_CHARACTER_FIRST ? "fixture:scout" : nullptr;
}

/* One pack with two arenas: one brings a view of itself, the other names one that is not there. */
static const Pack_Arena g_places[] = {{.level = 64, .portrait = "textures/ui/button.png"},
                                      {.level = 65, .portrait = "textures/ui/torn.png"}};
static const Pack_Additive g_views = {.id = "fixture", .arenas = g_places, .arena_count = 2};

size_t Pack_AdditiveCount(void)
{
    return 1;
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index == 0 ? &g_views : nullptr;
}

/** The key of a level loads the view its arena names. A view that is not there is clear, and a number of none is refused. */
static void check_level_views(const Fixture *fixture)
{
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, g_one}, {1, 1, g_one}};
    UI_Assets *assets = nullptr;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    Test_Check(vfs && motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK &&
                   UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "the view fixture mounts");
    const MwuiNode view = {.kind = MWUI_IMAGE, .text_key = "level/64"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &view) == MOTECH_OK, "a level view loads");
    const MoTechImage *drawn = UI_AssetsImage(assets, "level/64");
    Test_Check(drawn && drawn->width > 1, "with its own picture");
    const MwuiNode torn = {.kind = MWUI_IMAGE, .text_key = "level/65"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &torn) == MOTECH_OK, "a view that is not there closes no page");
    const MwuiNode none = {.kind = MWUI_IMAGE, .text_key = "level/66"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &none) == MOTECH_ERR_NOT_FOUND, "a number of no arena is refused");
    UI_AssetsFree(assets);
    motech_vfs_destroy(vfs);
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
    Test_Check(vfs && motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK &&
                   UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "the icon fixture mounts");
    const MwuiNode scout = {.kind = MWUI_IMAGE, .text_key = "icon/64"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &scout) == MOTECH_OK && UI_AssetsImage(assets, "icon/64"),
               "the icon of a pack character loads");
    const MwuiNode ink = {.kind = MWUI_IMAGE, .text_key = "ink/ui/button"};
    Test_Check(UI_AssetsPrepare(assets, vfs, &ink) == MOTECH_OK, "an ink loads from its path under textures");
    const MoTechImage *drawn = UI_AssetsImage(assets, "ink/ui/button");
    Test_Check(drawn && drawn->height <= UI_ASSETS_INK_LINES && drawn->rgba[0] == 255 && drawn->rgba[2] == 255, "and is white");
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
 * Prepares a tree of two portraits.
 * @param assets the assets
 * @param vfs the vfs
 * @param first the number of one character
 * @param second the number of the other
 */
static void prepare_two(UI_Assets *assets, MoTechVfs *vfs, int first, int second)
{
    char keys[2][16];
    UI_PortraitKey(PACK_PORTRAIT_FIRST + first, keys[0]);
    UI_PortraitKey(PACK_PORTRAIT_FIRST + second, keys[1]);
    const MwuiNode pair[] = {{.kind = MWUI_IMAGE, .text_key = keys[0]}, {.kind = MWUI_IMAGE, .text_key = keys[1]}};
    const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(pair)};
    Test_Check(UI_AssetsPrepare(assets, vfs, &page) == MOTECH_OK && UI_AssetsImage(assets, keys[0]) &&
                   UI_AssetsImage(assets, keys[1]),
               "the portraits a tree names are there");
}

/**
 * Checks that a walk through a large cast keeps a bounded number of portraits, that the ones in use stay and that a portrait
 * that is not there hides its character and no page.
 * @param fixture the pictures
 */
static void check_portrait_bound(const Fixture *fixture)
{
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, g_one}, {1, 1, g_one}};
    const MoTechImage plan = {1, 1, g_one};
    UI_Assets *assets = nullptr;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    Test_Check(vfs && motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK &&
                   UI_AssetsBorrow(fixture->skins, fixture->banks, &fixture->metrics, art, &assets) == MOTECH_OK,
               "the cast fixture mounts");
    Test_Check(UI_AssetsAddImage(assets, "plan/64", &plan) == MOTECH_OK, "a plan is held beside them");
    g_cast = CAST_MOST;
    for (int i = 1; i < CAST_MOST; i++)
        prepare_two(assets, vfs, PACK_CHARACTER_FIRST, PACK_CHARACTER_FIRST + i);
    int held = 0;
    for (int i = 0; i < CAST_MOST; i++) {
        char key[16];
        UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + i, key);
        held += UI_AssetsImage(assets, key) != nullptr;
    }
    Test_Check(held == UI_ASSETS_PORTRAITS, "the loaded portraits have a bound");
    Test_Check(UI_AssetsImage(assets, "icon/64") && !UI_AssetsImage(assets, "icon/65"),
               "the one in use stays and the longest unused leaves");
    Test_Check(g_hidden == PACK_CHARACTER_FIRST + CAST_MOST - 1, "a character whose portrait is not there is hidden");
    g_cast = 1;

    Test_Check(UI_AssetsImage(assets, "plan/64") && UI_AssetsRemoveImage(assets, "plan/64") == MOTECH_OK &&
                   !UI_AssetsImage(assets, "plan/64") && UI_AssetsImage(assets, "icon/64"),
               "a plan is let go alone");
    Test_Check(UI_AssetsRemoveImage(assets, "plan/64") == MOTECH_ERR_NOT_FOUND &&
                   UI_AssetsRemoveImage(assets, nullptr) == MOTECH_ERR_INVALID &&
                   UI_AssetsRemoveImage(nullptr, "plan/64") == MOTECH_ERR_INVALID,
               "a key that is not held and no key are refused");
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
    check_level_views(&fixture);
    check_portrait_bound(&fixture);
    check_edge_fill();
    check_ink();
    /* A wide and a tall rock of odd sides, past the enlargement limit, thin so the healing of each texel stays quick. */
    check_rock(&fixture, 1337, 199);
    check_rock(&fixture, 137, 1999);
    return 0;
}
