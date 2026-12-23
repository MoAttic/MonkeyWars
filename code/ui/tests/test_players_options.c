/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_players_options.c
 * @brief The Player Options page draws every row word at one text size: a slider label never shrinks to fit its row, at any
 *        window shape.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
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
 * Records the height of every glyph quad of the font atlas.
 * @param self the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    Recorder *r = self;
    if (q->src.w == (float)INK_W && q->src.h == (float)CELL_H && r->count < MAX_QUADS)
        r->glyph_h[r->count++] = q->dst.h;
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
    if (strncmp(key, "options.value.", 14) == 0)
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
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");

    UI_ScreensPlayers();
    g_def = Players_ScreenDef(PLAYERS_SCREEN_OPTIONS);
    Test_Check(g_def != nullptr, "the Player Options screen is registered");
    int focus = 0;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root != nullptr, "the Player Options tree builds");
    const UI_Scene scene = {.root = root, .theme = theme, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = focus, .text = words, .level = level_half, .user = g_def->state};
    const MoTechRendererApi api = {&rec,    r_begin, r_clear, r_viewport, r_camera, r_quad,
                                   r_slice, r_mesh,  r_end,   r_read,     r_reload};

    static const float sizes[5][2] = {{1920, 1080}, {2560, 1080}, {1280, 720}, {1024, 768}, {3840, 2160}};
    for (int s = 0; s < 5; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        UI_SceneClearAll();
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the page sets");
        for (int i = 0; i < MWUI_OPEN_TICKS; ++i)
            UI_SceneTick(nullptr);
        rec.count = 0;
        Test_Check(UI_SceneEmit(assets, &api, tw, th) == MOTECH_OK, "the page draws");
        Test_Check(rec.count > 0, "the page draws words");
        float lo = rec.glyph_h[0], hi = rec.glyph_h[0];
        for (int i = 1; i < rec.count; ++i) {
            lo = fminf(lo, rec.glyph_h[i]);
            hi = fmaxf(hi, rec.glyph_h[i]);
        }
        Test_Check(hi - lo <= 0.01f * hi, "every word of the page draws at one text size");
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        UI_SceneRow rows[16];
        const int n = UI_SceneRows(UI_LAYER_MENU, rows, 16);
        Test_Check(n > 0, "the rows are listed");
        /* A row fills the inside of the panel, so the page is as wide as it asks when a row is its width less both borders. */
        const MwuiSkinSpec *panel = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
        const float border = theme->spacing.pad + (float)panel->inset_left * mwui_skin_texel(panel);
        Test_Check((rows[0].x1 - rows[0].x0) * tw / scale >= PLAYERS_OPTIONS_PANEL_W - 2.0f * border - 0.05f,
                   "the page is as wide as its longest slider label asks");
    }
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
