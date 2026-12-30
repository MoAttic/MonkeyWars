/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_players_options.c
 * @brief A device page draws every row word at one text size for the keyboard and for a gamepad: a label never
 *        shrinks to fit its row and no row leaves the picture, at any window shape.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../../input/in_script.h"
#include "../archive_art.h"
#include "../screens/players_state.h"
#include "../ui_assets.h"
#include "ui_test_pack.h"
#include "../ui_scene.h"
#include "../ui_text.h"

/* A cell of 24 by 24 with a glyph ink of 9, a letter spacing of 2 and a line height of 39 draws a glyph at 0.62 of the row
 * with an advance of about 0.28 of the row, the proportion the page width was sized for. */
enum { CELL_W = 24, CELL_H = 24, INK_W = 9, LINE_HEIGHT = 39, LETTER_SPACING = 2, MAX_QUADS = 4096 };

typedef struct Recorder {
    int count;
    float glyph_h[MAX_QUADS];
    float level_h; /* the tallest glyph of the levels in the bars, 0 for none */
} Recorder;

static Recorder rec;

#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

OK_CALLBACK(r_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(r_clear, void *, MoTechColor);
OK_CALLBACK(r_viewport, void *, MoTechViewport);
OK_CALLBACK(r_camera, void *, const MoTechCamera *);
OK_CALLBACK(r_slice, void *, const MoTech9Slice *);
OK_CALLBACK(r_mesh, void *, const MoTechMesh *);
OK_CALLBACK(r_end, void *);
OK_CALLBACK(r_reload, void *);

/**
 * Records the height of every glyph quad of the font atlas. A level in a bar is the one line in plain white and black.
 * @param self the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    Recorder *r = self;
    const float height = ui_test_cell_height(q->dst.h, q->src.h, CELL_H);
    if (q->src.w != (float)INK_W || height < 0.0f)
        return MOTECH_OK;
    const bool level = q->color.r == q->color.b && (q->color.r == 0 || q->color.r == 255);
    if (level)
        r->level_h = fmaxf(r->level_h, height);
    else if (r->count < MAX_QUADS)
        r->glyph_h[r->count++] = height;
    return MOTECH_OK;
}

/**
 * Answers a read of the picture with success.
 * @return MOTECH_OK
 */
static int r_read(void *self, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)self; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/* The screen registry reports to the game through these three, which this page test has no game to answer. */
int G_MenuAction(int owner, const MwuiAction *action)
{
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner)
{
    (void)owner;
}

void G_MenuClosed(int owner)
{
    (void)owner;
}

static const UI_ScreenDef *g_def;

/**
 * Gives the words of the page, with a fixed level for every value so the test needs no cvar.
 * @param user the screen state
 * @param key the text key
 * @return the words
 */
static const char *words(void *user, const char *key)
{
    if (strncmp(key, "device.value.", 13) == 0)
        return "100";
    return g_def->text(user, key);
}

/**
 * Gives the level of every slider.
 * @return one half
 */
static float level_half(void *user, int id)
{
    (void)user;
    (void)id;
    return 0.5f;
}

/**
 * Draws a page as it stands at every window shape and checks its text size and its width.
 * @param assets the assets
 * @param theme the theme
 * @param width the width the page asks for in design units
 */
static void check_page(const UI_Assets *assets, const MwuiTheme *theme, float width)
{
    int focus = 0;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root != nullptr, "the device tree builds");
    const UI_Scene scene = {.root = root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = focus, .text = words, .level = level_half, .user = g_def->state};
    const MoTechRendererApi api = {&rec,    r_begin, r_clear, r_viewport, r_camera, r_quad,
                                   r_slice, r_mesh,  r_end,   r_read,     r_reload};
    static const float sizes[][2] = {{1920, 1080}, {2560, 1080}, {1280, 720},   {1024, 768},
                                     {3840, 2160}, {1337, 777},  {419, 1999},  {20000, 10984}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        UI_SceneClearAll();
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the page sets");
        for (int i = 0; i < STEPS_IN; ++i)
            UI_SceneStep(MENU_STEP, nullptr);
        rec.count = 0;
        rec.level_h = 0.0f;
        Test_Check(UI_SceneEmit(assets, &api, tw, th) == MOTECH_OK, "the page draws");
        Test_Check(rec.count > 0, "the page draws words");
        float lo = rec.glyph_h[0], hi = rec.glyph_h[0];
        for (int i = 1; i < rec.count; ++i) {
            lo = fminf(lo, rec.glyph_h[i]);
            hi = fmaxf(hi, rec.glyph_h[i]);
        }
        /* Both edges of a glyph round to a pixel, so two rows of one size part by one pixel at most. */
        Test_Check(hi - lo <= fmaxf(1.0f, 0.01f * hi) + 0.01f, "every word of the page draws at one text size");
        Test_Check(rec.level_h <= lo, "a level in a bar is no larger than the words of its row");
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        UI_SceneRow rows[20];
        const int n = UI_SceneRows(UI_LAYER_MENU, rows, 20);
        Test_Check(n > 0, "the rows are listed");
        for (int i = 1; i < n; ++i)
            Test_Check(rows[i].y0 >= rows[i - 1].y1 && rows[i].y1 <= 1.0f, "the rows stand under each other inside the picture");
        /* A row fills the inside of the panel, so the page is as wide as it asks when a row is its width less both borders. */
        const float border = theme->spacing.pad;
        Test_Check((rows[0].x1 - rows[0].x0) * tw / scale >= width - 2.0f * border - 0.05f,
                   "the page is as wide as its longest slider label asks");
    }
}

/**
 * Checks that room stands between the last setting of a device page and BACK.
 */
static void check_margin(void)
{
    int focus = 0;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root && root->child_count > 2, "the device tree builds");
    const MwuiNode *back = &root->children[root->child_count - 1];
    const MwuiNode *gap = &root->children[root->child_count - 2];
    Test_Check(back->id == PLAYERS_ID_BACK && gap->kind == MWUI_SPACER && gap->min_h >= MWUI_SUBPAGE_FOOT_GAP,
               "a bottom margin stands above BACK");
}

int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, INK_W, LINE_HEIGHT);
    metrics.letter_spacing = LETTER_SPACING;
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};

    static uint8_t rock_px[16 * 16 * 4], inset_px[16 * 16 * 4];
    const MoTechImage art[UI_ART_COUNT] = {[UI_ART_ROCK] = {16, 16, rock_px}, [UI_ART_ROCK_INSET] = {16, 16, inset_px}};
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    /* The arrows beside a tab row are pictures of the archive. */
    static uint8_t arrow_px[4 * 10 * 4];
    static const MoTechImage arrow = {4, 10, arrow_px};
    Test_Check(UI_AssetsAddImage(assets, UI_ART_ARROW_LEFT, &arrow) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_ARROW_RIGHT, &arrow) == MOTECH_OK,
               "the assets hold the two arrows");

    UI_ScreensPlayers();
    g_def = Players_ScreenDef(PLAYERS_SCREEN_KEYBOARD);
    Test_Check(g_def != nullptr, "the mouse and keyboard screen is registered");
    check_page(assets, theme, MWUI_SUBPAGE_W);
    Test_Check(Players_Device() == PLAYERS_DEVICE_KEYBOARD, "it shows the keyboard and mouse of the first player");
    check_margin();
    /* The second player plays on a pad, whose page has the slider and the longest labels. */
    Test_Check(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK, "the second player has a pad");
    g_def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    Test_Check(g_def != nullptr, "the gamepad screen is registered");
    Players_PlayerTurn(PLAYERS_SCREEN_GAMEPAD, 1);
    Test_Check(Players_Device() == PLAYERS_DEVICE_PAD, "the page shows the pad of the second player");
    check_page(assets, theme, MWUI_SUBPAGE_W);
    check_margin();
    /* The question of the reset confirmation is as tall as its two answers. */
    g_def = Players_ScreenDef(PLAYERS_SCREEN_RESET);
    Test_Check(g_def != nullptr, "the reset confirmation is registered");
    check_page(assets, theme, theme->spacing.panel_min_w);
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
