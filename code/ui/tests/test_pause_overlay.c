/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pause_overlay.c
 * @brief The pause screens over a live match: a confirmation draws alone over the pause bay and closing it shows the bay
 *        again, and the Options pages dim the live match and never draw the rock wallpaper.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/split_combos.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../screens/pause_ids.h"
#include "../screens/title_state.h"
#include "../ui_assets.h"
#include "ui_test_pack.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include "../ui_text.h"

enum { CELL_W = 24, CELL_H = 24, INK_W = 9, ROCK_SIDE = 100, INSET_SIDE = 90 };

typedef struct Recorder {
    int glyphs;
    int slices;
    int rock_quads;
    int tint_quads;          /* flat quads in the pause tint that cover the whole target */
    int backing_slices;      /* nine slices drawn with the pause backing image */
    MoTechRect backing;      /* the last backing slice's rectangle */
    int dim_glyphs;          /* glyph quads that are not white at alpha 255 */
    int focus_quads;         /* flat quads in the pause focus colour */
    int sweep_quads;         /* pictures of the match start wipe */
    int black_quads;         /* flat opaque black quads that cover the whole target */
    bool cover_last;         /* the newest draw belongs to the wipe */
    float target_w, target_h;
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
    const bool whole = q->dst.x == 0.0f && q->dst.y == 0.0f && q->dst.w == r->target_w && q->dst.h == r->target_h;
    const bool sweep = q->image != nullptr && q->image->width == 1 && q->image->height == 1;
    const bool black = q->image == nullptr && whole && q->color.r == 0 && q->color.g == 0 && q->color.b == 0 && q->color.a == 255;
    r->sweep_quads += sweep;
    r->black_quads += black;
    r->cover_last = sweep || black;
    if (q->src.w == (float)INK_W && q->src.h == (float)CELL_H) {
        ++r->glyphs;
        if (q->color.r != 255 || q->color.g != 255 || q->color.b != 255 || q->color.a != 255)
            ++r->dim_glyphs;
    } else if (q->image != nullptr && q->image == UI_AssetsRock(g_assets)) {
        ++r->rock_quads;
    } else if (q->image == nullptr && whole) {
        const uint32_t tint = mwui_theme_shared()->color[MWUI_COLOR_PAUSE_TINT];
        if (q->color.r == (uint8_t)(tint >> 16) && q->color.g == (uint8_t)(tint >> 8) && q->color.b == (uint8_t)tint &&
            q->color.a == (uint8_t)(tint >> 24))
            ++r->tint_quads;
    } else if (q->image == nullptr) {
        const uint32_t bar = mwui_theme_shared()->color[MWUI_COLOR_PAUSE_FOCUS];
        if (q->color.r == (uint8_t)(bar >> 16) && q->color.g == (uint8_t)(bar >> 8) && q->color.b == (uint8_t)bar &&
            q->color.a == (uint8_t)(bar >> 24))
            ++r->focus_quads;
    }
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
    Recorder *r = self;
    ++r->slices;
    r->cover_last = false;
    if (s->image != nullptr && s->image == UI_AssetsSkin(g_assets, MWUI_SKIN_PAUSE_BACKING)) {
        ++r->backing_slices;
        r->backing = s->dst;
    }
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

static int s_skip_row = PAUSE_SKIP_HIDDEN;

void G_PauseSnapshot(PauseView *view)
{
    memset(view, 0, sizeof *view);
    view->skip_row = s_skip_row;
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
static void draw_frame_at(float width, float height)
{
    for (int i = 0; i < 2 * MWUI_OPEN_TICKS; ++i) {
        UI_ScreenTick(play_cue);
        UI_SceneTick(nullptr);
    }
    memset(&rec, 0, sizeof rec);
    rec.target_w = width;
    rec.target_h = height;
    Test_Check(UI_SceneEmit(g_assets, &g_api, width, height) == MOTECH_OK, "the frame draws");
}

/**
 * Settles the layers and draws one frame at 1920 by 1080.
 */
static void draw_frame(void)
{
    draw_frame_at(1920.0f, 1080.0f);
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

/**
 * Checks the match start wipe on the real registry, scene and trees: it opens over the notice at once, draws nothing but its
 * own frame above the notice, takes every built frame and leaves nothing behind.
 */
static void check_match_wipe(void)
{
    static uint8_t whoosh_px[TITLE_WHOOSH_LAST_FRAME][4];
    MoTechImage whoosh[TITLE_WHOOSH_LAST_FRAME];
    for (int i = 0; i < TITLE_WHOOSH_LAST_FRAME; ++i) {
        char key[16];
        (void)snprintf(key, sizeof key, "whoosh_%02d", i);
        whoosh[i] = (MoTechImage){1, 1, whoosh_px[i]};
        Test_Check(UI_AssetsAddImage(g_assets, key, &whoosh[i]) == MOTECH_OK, "a sweep picture is held");
    }
    const Recorder notice = draw_alone(PAUSE_SCREEN_START);
    MatchWipe_Start();
    Test_Check(UI_ScreenCut(TITLE_OWNER_MATCH_WIPE, UI_CUT_SETTLED) == MOTECH_OK, "the wipe opens over the notice");
    Test_Check(UI_ScreenTop(UI_LAYER_NOTICE) == PAUSE_SCREEN_START && UI_SceneTopLayer() == UI_LAYER_COVER,
               "the notice stays open under the wipe");
    for (int frame = 0; frame <= TITLE_WHOOSH_LAST_FRAME; ++frame) {
        Test_Check(MatchWipe_Frame() == frame, "the wipe stands on the frame");
        draw_frame();
        const bool solid = frame == TITLE_WHOOSH_LAST_FRAME;
        Test_Check(rec.glyphs == notice.glyphs && rec.backing_slices == notice.backing_slices && rec.rock_quads == 0,
                   "the notice shows through the clear backdrop");
        Test_Check(rec.sweep_quads == (solid ? 0 : 1) && rec.black_quads == (solid ? 1 : 0),
                   "one sweep picture draws, or the solid black of the last frame");
        Test_Check(rec.cover_last, "the wipe draws above everything");
        if (!solid) {
            Test_Check(MatchWipe_Step() == 0 && UI_ScreenRefresh(TITLE_OWNER_MATCH_WIPE) == MOTECH_OK, "the wipe moves on");
        }
    }
    Test_Check(MatchWipe_Step() == 1, "the wipe ends after its last frame");
    Test_Check(UI_ScreenClose(PAUSE_SCREEN_START) == MOTECH_OK && UI_ScreenClose(TITLE_OWNER_MATCH_WIPE) == MOTECH_OK,
               "the notice and the wipe close");
    draw_frame();
    Test_Check(!UI_SceneActive() && rec.glyphs == 0 && rec.slices == 0 && rec.sweep_quads == 0 && rec.black_quads == 0,
               "nothing is left on the screen");
}

/**
 * Checks that every menu of a paused match stands in the middle of the whole frame, over the point all panels share, in the
 * six split combos on 16:9 and on 4:3. The panels leave three reference rows clear at the bottom, so their middle lies at most
 * two of 360 rows above the middle of the frame.
 */
static void check_split_combos(void)
{
    static const int owners[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT,  PAUSE_SCREEN_SKIP, PAUSE_SCREEN_START,
                                 PAUSE_SCREEN_COMPACT, PAUSE_SCREEN_RULES, PAUSE_SCREEN_MATCH};
    const SplitGrid *grid = &split_grids[0];
    for (size_t f = 0; f < SPLIT_FRAME_COUNT; ++f) {
        const float w = split_frames[f].width, h = split_frames[f].height;
        for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
            Com_ViewRect views[SPLIT_COMBO_MAX_VIEWS];
            Split_ComboRects(&split_combos[c], grid, views);
            float left = grid->width, top = grid->height, right = 0.0f, bottom = 0.0f;
            for (int v = 0; v < split_combos[c].views; ++v) {
                left = fminf(left, views[v].left);
                top = fminf(top, views[v].top);
                right = fmaxf(right, views[v].left + views[v].width);
                bottom = fmaxf(bottom, views[v].top + views[v].height);
            }
            for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
                UI_ScreenReset();
                UI_SceneClearAll();
                Test_Check(UI_ScreenOpen(owners[i]) == MOTECH_OK, "the menu opens over the split match");
                draw_frame_at(w, h);
                UI_SceneRow rows[16];
                const int layer = owners[i] == PAUSE_SCREEN_START ? UI_LAYER_NOTICE : UI_LAYER_MENU;
                const int count = UI_SceneRows(layer, rows, 16);
                Test_Check(count > 0, "the menu lists its rows");
                for (int r = 0; r < count; ++r) {
                    Test_Check(fabsf((rows[r].x0 + rows[r].x1) * 0.5f - 0.5f) <= 0.001f, "a row stands in the middle of the frame");
                    Test_Check(rows[r].x0 >= 0.0f && rows[r].x1 <= 1.0f && rows[r].y0 >= 0.0f && rows[r].y1 <= 1.0f,
                               "a row stays in the frame");
                    Test_Check(fabsf((rows[r].x0 + rows[r].x1) * 0.5f - (left + right) * 0.5f / grid->width) <= 0.001f,
                               "a row stands over the middle of the panels");
                }
                if (rec.backing_slices == 1) {
                    const float middle = (rec.backing.y + rec.backing.h * 0.5f) / h;
                    Test_Check(fabsf(middle - 0.5f) <= 0.001f, "the pause box stands in the middle down");
                    Test_Check(fabsf(middle - (top + bottom) * 0.5f / grid->height) <= 2.0f / 360.0f,
                               "the pause box stands over the middle of the panels down");
                }
            }
        }
    }
}

int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, INK_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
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
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &g_assets) == MOTECH_OK && g_assets, "assets wrap images");
    g_api = (MoTechRendererApi){&rec,    r_begin, r_clear, r_viewport, r_camera, r_quad,
                                r_slice, r_mesh,  r_end,   r_read,     r_reload};

    UI_ScreensPause();
    UI_ScreensTitle();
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
    static const int pages[] = {PAUSE_SCREEN_COMPACT,PAUSE_SCREEN_RULES, PAUSE_SCREEN_MATCH};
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

    /* (c) the pause screens wear the measured tint over the whole target and a black backing fitted to their rows, at every
     * size of the matrix, and never the rock, with or without a match behind them. */
    static const int pause_screens[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP, PAUSE_SCREEN_START};
    const MwuiSkinPad pad = theme->skin_pad[MWUI_SKIN_PAUSE_BACKING];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        const float tol = 2e-5f * fmaxf(w, h) + 0.05f;
        for (int world = 0; world < 2; ++world) {
            UI_SceneSetWorld(world == 1);
            for (size_t i = 0; i < sizeof pause_screens / sizeof pause_screens[0]; ++i) {
                UI_ScreenReset();
                UI_SceneClearAll();
                Test_Check(UI_ScreenOpen(pause_screens[i]) == MOTECH_OK, "the pause screen opens");
                draw_frame_at(w, h);
                Test_Check(rec.tint_quads == 1, "the pause tint covers the whole target once");
                Test_Check(rec.rock_quads == 0, "a pause screen never draws the rock");
                Test_Check(rec.slices == 1 && rec.backing_slices == 1, "the only skin drawn is the one backing: no frame, bar or button");
                Test_Check(rec.dim_glyphs == 0, "every pause word draws white at full alpha");
                const int layer = pause_screens[i] == PAUSE_SCREEN_START ? UI_LAYER_NOTICE : UI_LAYER_MENU;
                UI_SceneRow rows[16];
                const int count = UI_SceneRows(layer, rows, 16);
                Test_Check(count > 0, "the pause screen lists its rows");
                float x0 = w, y0 = h, x1 = 0.0f, y1 = 0.0f;
                for (int r = 0; r < count; ++r) {
                    x0 = fminf(x0, rows[r].x0 * w);
                    y0 = fminf(y0, rows[r].y0 * h);
                    x1 = fmaxf(x1, rows[r].x1 * w);
                    y1 = fmaxf(y1, rows[r].y1 * h);
                }
                Test_Check(rec.backing.x <= x0 - pad.x * scale + tol && rec.backing.x + rec.backing.w >= x1 + pad.x * scale - tol,
                           "the backing holds the rows with 9.0 design units of pad across");
                Test_Check(rec.backing.y <= y0 - pad.y * scale + tol && rec.backing.y + rec.backing.h >= y1 + pad.y * scale - tol,
                           "the backing holds the rows with 5.4 design units of pad down");
                if (pause_screens[i] == PAUSE_SCREEN_ROOT) {
                    /* Every row of the root has an id, so the backing is exactly the rows union plus the pad. */
                    Test_Check(fabsf(rec.backing.x - (x0 - pad.x * scale)) <= tol && fabsf(rec.backing.y - (y0 - pad.y * scale)) <= tol &&
                                   fabsf(rec.backing.x + rec.backing.w - (x1 + pad.x * scale)) <= tol &&
                                   fabsf(rec.backing.y + rec.backing.h - (y1 + pad.y * scale)) <= tol,
                               "the root's backing is its rows box plus the pad, to the pixel");
                    Test_Check(rec.focus_quads == 1, "the focused row has one solid bar under its words");
                }
            }
        }
    }
    UI_SceneSetWorld(true);

    /* (d) the four row pause bay is the box v1.0.40 draws at 1920 by 1080: 540 by 345 pixels in the middle of the picture. */
    s_skip_row = PAUSE_SKIP_SHUFFLE;
    (void)draw_alone(PAUSE_SCREEN_ROOT);
    Test_Check(fabsf(rec.backing.w - 540.0f) <= 2.0f && fabsf(rec.backing.h - 345.0f) <= 2.0f, "the pause box has the v1.0.40 size");
    Test_Check(fabsf(rec.backing.x + rec.backing.w * 0.5f - 960.0f) <= 1.0f &&
                   fabsf(rec.backing.y + rec.backing.h * 0.5f - 540.0f) <= 1.0f,
               "the pause box sits in the middle");
    s_skip_row = PAUSE_SKIP_HIDDEN;

    check_split_combos();
    check_match_wipe();

    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(g_assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
