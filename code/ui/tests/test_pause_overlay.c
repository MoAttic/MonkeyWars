/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pause_overlay.c
 * @brief The pause screens over a live match: a confirmation draws alone over the pause bay and closing it shows the bay
 *        again, and the Options pages dim the live match and never draw the rock wallpaper.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../screens/pause_ids.h"
#include "../ui_assets.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include "../ui_text.h"

enum { CELL_W = 24, CELL_H = 24, INK_W = 9, ROCK_SIDE = 100, INSET_SIDE = 90 };

typedef struct Recorder {
    int glyphs;
    int slices;
    int rock_quads;
} Recorder;

static Recorder rec;
static UI_Assets *g_assets;

#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

OK_CALLBACK(r_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(r_clear, void *, MoTechColor);
OK_CALLBACK(r_viewport, void *, MoTechViewport);
OK_CALLBACK(r_camera, void *, const MoTechCamera *);
OK_CALLBACK(r_mesh, void *, const MoTechMesh *);
OK_CALLBACK(r_end, void *);
OK_CALLBACK(r_reload, void *);

/**
 * Counts the glyph quads of the font atlas and the quads of the rock wallpaper.
 * @param self the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    Recorder *r = self;
    if (q->src.w == (float)INK_W && q->src.h == (float)CELL_H)
        ++r->glyphs;
    else if (q->image != nullptr && q->image == UI_AssetsRock(g_assets))
        ++r->rock_quads;
    return MOTECH_OK;
}

/**
 * Counts one nine slice, the draw of a panel.
 * @param self the recorder
 * @param s the slice
 * @return MOTECH_OK
 */
static int r_slice(void *self, const MoTech9Slice *s)
{
    (void)s;
    ++((Recorder *)self)->slices;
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

/* The pause screens report to the game through these, which this test has no game to answer. */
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

void G_PauseSnapshot(PauseView *view)
{
    memset(view, 0, sizeof *view);
}

static MoTechRendererApi g_api;

/**
 * Swallows a menu cue.
 * @return MOTECH_OK
 */
static int play_cue(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

/**
 * Settles the layers and draws one frame, leaving its counts in rec.
 */
static void draw_frame(void)
{
    for (int i = 0; i < 2 * MWUI_OPEN_TICKS; ++i) {
        UI_ScreenTick(play_cue);
        UI_SceneTick(nullptr);
    }
    memset(&rec, 0, sizeof rec);
    Test_Check(UI_SceneEmit(g_assets, &g_api, 1920.0f, 1080.0f) == MOTECH_OK, "the frame draws");
}

/**
 * Opens a screen on a clean registry and draws it alone.
 * @param owner the screen
 * @return the counts of the frame
 */
static Recorder draw_alone(int owner)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    draw_frame();
    return rec;
}

int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    uint8_t widths[96];
    memset(widths, INK_W, sizeof widths);
    static uint8_t rock_px[ROCK_SIDE * ROCK_SIDE * 4], inset_px[INSET_SIDE * INSET_SIDE * 4];
    const MoTechImage art[UI_ART_COUNT] = {[UI_ART_ROCK] = {ROCK_SIDE, ROCK_SIDE, rock_px},
                                           [UI_ART_ROCK_INSET] = {INSET_SIDE, INSET_SIDE, inset_px}};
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
    Test_Check(UI_AssetsBorrow(skins, &atlas, widths, art, &g_assets) == MOTECH_OK && g_assets, "assets wrap images");
    g_api = (MoTechRendererApi){&rec,    r_begin, r_clear, r_viewport, r_camera, r_quad,
                                r_slice, r_mesh,  r_end,   r_read,     r_reload};

    UI_ScreensPause();
    UI_SceneSetWorld(true);

    /* (a) a confirmation draws alone over the pause bay, and closing it shows the bay again. */
    const Recorder bay = draw_alone(PAUSE_SCREEN_ROOT);
    Test_Check(bay.glyphs > 0 && bay.slices > 0, "the pause bay draws its panel and words");
    static const int confirms[] = {PAUSE_SCREEN_SKIP, PAUSE_SCREEN_QUIT};
    for (size_t i = 0; i < sizeof confirms / sizeof confirms[0]; ++i) {
        const int owner = confirms[i];
        const Recorder alone = draw_alone(owner);
        Test_Check(alone.glyphs > 0 && alone.slices > 0, "the confirmation draws its panel and words");
        Test_Check(alone.glyphs != bay.glyphs, "the confirmation words differ from the bay words");

        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_ROOT) == MOTECH_OK, "the bay opens");
        draw_frame();
        Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the confirmation opens over the bay");
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == owner, "the confirmation is the top of the menu layer");
        Test_Check(UI_ScreenTop(UI_LAYER_NOTICE) == -1, "the notice layer holds no pause screen");
        draw_frame();
        Test_Check(rec.slices == alone.slices, "only the confirmation panel is drawn");
        Test_Check(rec.glyphs == alone.glyphs, "no word of the bay is drawn under the confirmation");

        Test_Check(UI_ScreenClose(owner) == MOTECH_OK, "the confirmation closes");
        draw_frame();
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT, "closing shows the bay again");
        Test_Check(rec.slices == bay.slices && rec.glyphs == bay.glyphs, "the bay draws again after the close");

        /* A confirmed answer takes both the confirmation and the bay down. */
        Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the confirmation opens again");
        Test_Check(UI_ScreenClose(owner) == MOTECH_OK && UI_ScreenClose(PAUSE_SCREEN_ROOT) == MOTECH_OK,
                   "both screens close");
        draw_frame();
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1, "the menu layer is empty");
        Test_Check(rec.slices == 0 && rec.glyphs == 0, "nothing of the pause is drawn once both closed");
    }

    /* (b) the Options pages dim the live match and never draw the rock wallpaper. */
    static const int pages[] = {PAUSE_SCREEN_TAB, PAUSE_SCREEN_COMPACT, PAUSE_SCREEN_RULES, PAUSE_SCREEN_ROOT};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        UI_SceneSetWorld(true);
        const Recorder live = draw_alone(pages[i]);
        Test_Check(live.glyphs > 0, "the page draws its words");
        Test_Check(live.rock_quads == 0, "no rock wallpaper over the live match");
        UI_SceneSetWorld(false);
        const Recorder dead = draw_alone(pages[i]);
        Test_Check(dead.rock_quads > 0, "the rock quads are detected when no match runs");
    }
    UI_SceneSetWorld(true);

    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(g_assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
