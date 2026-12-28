/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pause_overlay.c
 * @brief The pause screens over a live match: a confirmation draws alone over the pause bay and closing it shows the bay
 *        again, and the Options pages dim the live match and never draw the rock wallpaper. The Rumble Pak notice stands on
 *        the rock in place of the menu that opened it: one box, amber lines and the keycap of the confirm key. The notice and
 *        the Controller Pak menu open and close on the measured curve, also between two menu ticks.
 */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/split_combos.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/tests/in_test_support.h"
#include "../screens/expansions_screen.h"
#include "../screens/pak_pages.h"
#include "../screens/pause_ids.h"
#include "../screens/title_state.h"
#include "../archive_art.h"
#include "../ui_assets.h"
#include "ui_test_pack.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include "../ui_text.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))
/* The built frames a sweep has stood for. */
#define SWEPT(seconds) ((int)lround((seconds) * 30.0))

enum { CELL_W = 24, CELL_H = 24, INK_W = 9, ROCK_SIDE = 100, INSET_SIDE = 90, SEEN_GLYPHS = 256 };

/** What a frame draws after the last opaque rock that covers the whole target: all that can be seen of it. */
typedef struct Seen {
    int glyphs;
    int amber_glyphs;        /* glyphs of the normal bank in the tint of an idle row */
    float glyph_h_min, glyph_h_max;
    int panel_quads;
    float panel_x0, panel_y0, panel_x1, panel_y1; /* the box every panel quad lies in */
    int row_skins;           /* draws of the focus bar and the button skins */
    int caps;                /* pictures that are no glyph, rock or skin */
    MoTechQuad cap;
    float before_cap_x1, after_cap_x0; /* the end of the glyph before the cap and the start of the glyph after it */
    MoTechRect at[SEEN_GLYPHS]; /* where the glyphs stand: the words are drawn before the caps among them */
} Seen;

typedef struct Recorder {
    Seen seen;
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
    int steel_quads;         /* halves of the Controller Pak frame */
    MoTechRect steel[2];     /* where they stand */
    float target_w, target_h;
} Recorder;

static Recorder rec;
static UI_Assets *g_assets;
/** The pixels of the highlight bank, its own copy so a glyph tells its bank. */
static uint8_t g_white_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];

/** The one picture every record of the Controller Pak pages has here, and the width of a half of their frame in it. */
enum { PAK_ART_WIDE = 150, PAK_ART_HIGH = 120, PAK_FRAME_HALF = 149 };
static uint8_t g_pak_px[PAK_ART_WIDE * PAK_ART_HIGH * 4];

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
 * Tells whether an image is a skin that only a row wears.
 * @param image the image
 * @return true for the focus bar and the button skins
 */
static bool row_skin(const MoTechImage *image)
{
    return image != nullptr && (image == UI_AssetsSkin(g_assets, MWUI_SKIN_FOCUS_BAR) ||
                                image == UI_AssetsSkin(g_assets, MWUI_SKIN_BUTTON) ||
                                image == UI_AssetsSkin(g_assets, MWUI_SKIN_BUTTON_FOCUS));
}

/**
 * Finds the glyphs beside the cap on its own line: the right edge of those before it and the left edge of those after.
 * @param s what was seen, its cap just drawn
 */
static void see_neighbors(Seen *s)
{
    const MoTechRect cap = s->cap.dst;
    s->before_cap_x1 = 0.0f;
    s->after_cap_x0 = 0.0f;
    for (int i = 0; i < s->glyphs && i < SEEN_GLYPHS; ++i) {
        const MoTechRect g = s->at[i];
        const float mid_y = g.y + g.h * 0.5f;
        if (mid_y < cap.y || mid_y > cap.y + cap.h)
            continue;
        if (g.x + g.w * 0.5f < cap.x + cap.w * 0.5f)
            s->before_cap_x1 = fmaxf(s->before_cap_x1, g.x + g.w);
        else if (s->after_cap_x0 == 0.0f || g.x < s->after_cap_x0)
            s->after_cap_x0 = g.x;
    }
}

/**
 * Keeps what a quad leaves to be seen. An opaque rock over the whole target covers all that was drawn before it.
 * @param r the recorder
 * @param q the quad
 */
static void see_quad(Recorder *r, const MoTechQuad *q)
{
    Seen *s = &r->seen;
    if (q->image == nullptr) {
        /* A pane of glass is its bands and its sides, flat dim warm colors that together fill its whole box. */
        if (q->color.r > 0 && q->color.r <= 140 && q->color.r >= q->color.g && q->color.g >= q->color.b && q->color.a < 255) {
            s->panel_x0 = s->panel_quads == 0 ? q->dst.x : fminf(s->panel_x0, q->dst.x);
            s->panel_y0 = s->panel_quads == 0 ? q->dst.y : fminf(s->panel_y0, q->dst.y);
            s->panel_x1 = fmaxf(s->panel_x1, q->dst.x + q->dst.w);
            s->panel_y1 = fmaxf(s->panel_y1, q->dst.y + q->dst.h);
            ++s->panel_quads;
        }
        return;
    }
    if (q->image == UI_AssetsRock(g_assets)) {
        if (q->dst.x <= 0.0f && q->dst.y <= 0.0f && q->dst.w >= r->target_w && q->dst.h >= r->target_h && q->color.a == 255)
            *s = (Seen){0};
    } else if (q->src.w == (float)INK_W && ui_test_cell_height(q->dst.h, q->src.h, CELL_H) >= 0.0f) {
        const float height = ui_test_cell_height(q->dst.h, q->src.h, CELL_H);
        const uint32_t row = mwui_theme_shared()->color[MWUI_COLOR_ROW];
        s->glyph_h_min = s->glyphs == 0 ? height : fminf(s->glyph_h_min, height);
        s->glyph_h_max = fmaxf(s->glyph_h_max, height);
        if (s->glyphs < SEEN_GLYPHS)
            s->at[s->glyphs] = q->dst;
        ++s->glyphs;
        s->amber_glyphs += q->image->rgba != g_white_px && q->color.r == (uint8_t)(row >> 16u) &&
                           q->color.g == (uint8_t)(row >> 8u) && q->color.b == (uint8_t)row &&
                           q->color.a == (uint8_t)(row >> 24u);
    } else if (row_skin(q->image)) {
        ++s->row_skins;
    } else {
        s->cap = *q;
        ++s->caps;
        see_neighbors(s);
    }
}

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
    see_quad(r, q);
    if (q->image != nullptr && q->image->rgba == g_pak_px && q->src.w == (float)PAK_FRAME_HALF && r->steel_quads < 2)
        r->steel[r->steel_quads++] = q->dst;
    if (q->src.w == (float)INK_W && ui_test_cell_height(q->dst.h, q->src.h, CELL_H) >= 0.0f) {
        ++r->glyphs;
        if (q->color.r != 255 || q->color.g != 255 || q->color.b != 255 || q->color.a != 255)
            ++r->dim_glyphs;
    } else if (q->image != nullptr && q->image == UI_AssetsRock(g_assets)) {
        ++r->rock_quads;
    } else if (q->image == nullptr && whole) {
        const uint32_t tint = mwui_theme_shared()->color[MWUI_COLOR_PAUSE_TINT];
        if (q->color.r == (uint8_t)(tint >> 16u) && q->color.g == (uint8_t)(tint >> 8u) && q->color.b == (uint8_t)tint &&
            q->color.a == (uint8_t)(tint >> 24u))
            ++r->tint_quads;
    } else if (q->image == nullptr) {
        const uint32_t bar = mwui_theme_shared()->color[MWUI_COLOR_PAUSE_FOCUS];
        if (q->color.r == (uint8_t)(bar >> 16u) && q->color.g == (uint8_t)(bar >> 8u) && q->color.b == (uint8_t)bar &&
            q->color.a == (uint8_t)(bar >> 24u))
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
    r->seen.row_skins += row_skin(s->image);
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
static int s_notice = PAUSE_NOTICE_BOX;
static bool s_notice_leaves;

void G_PauseSnapshot(PauseView *view)
{
    memset(view, 0, sizeof *view);
    view->skip_row = s_skip_row;
    view->notice = s_notice;
    view->notice_leaves = s_notice_leaves;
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
    static uint8_t whoosh_px[MENU_SWEEP_SOLID][4];
    MoTechImage whoosh[MENU_SWEEP_SOLID];
    for (int i = 0; i < MENU_SWEEP_SOLID; ++i) {
        char key[16];
        Test_Check(snprintf(key, sizeof key, "whoosh_%02d", i) > 0, "a sweep key is formatted");
        whoosh[i] = (MoTechImage){1, 1, whoosh_px[i]};
        Test_Check(UI_AssetsAddImage(g_assets, key, &whoosh[i]) == MOTECH_OK, "a sweep picture is held");
    }
    const Recorder notice = draw_alone(PAUSE_SCREEN_START);
    MatchWipe_Start(MENU_SWEEP_MATCH);
    Test_Check(UI_ScreenCut(TITLE_OWNER_MATCH_WIPE, UI_CUT_SETTLED) == MOTECH_OK, "the wipe opens over the notice");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START && UI_SceneTopLayer() == UI_LAYER_COVER,
               "the notice stays open under the wipe");
    for (int frame = 0; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); ++frame) {
        Test_Check(SWEPT(MatchWipe_Seconds()) == frame, "the wipe stands on the frame");
        draw_frame();
        const bool solid = frame >= SWEPT(menu_sweep_dark_seconds(MENU_SWEEP_MATCH));
        Test_Check(rec.glyphs == notice.glyphs && rec.seen.panel_quads == notice.seen.panel_quads &&
                       notice.seen.panel_quads > 0 && rec.rock_quads == 1 && notice.rock_quads == 1,
                   "the notice on its one rock shows through the clear backdrop");
        Test_Check(rec.sweep_quads == (solid ? 0 : 1) && rec.black_quads == (solid ? 1 : 0),
                   "one sweep picture draws, or the solid black of the last frame");
        Test_Check(rec.cover_last, "the wipe draws above everything");
        if (frame < SWEEP_STEPS(MENU_SWEEP_MATCH) - 1) {
            Test_Check(MatchWipe_Step(SWEEP_FRAME) == 0 && UI_ScreenRefresh(TITLE_OWNER_MATCH_WIPE) == MOTECH_OK, "the wipe moves on");
        }
    }
    Test_Check(MatchWipe_Step(SWEEP_FRAME) == 1, "the wipe ends after its last frame");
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
                                 PAUSE_SCREEN_RULES, PAUSE_SCREEN_MATCH};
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
                const int count = UI_SceneRows(UI_LAYER_MENU, rows, 16);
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

/**
 * Binds one key to confirm and nothing else.
 * @param key the key name
 */
static void bind_confirm(const char *key)
{
    motech_config_unbind_all(IN_Config());
    Test_Check(IN_KeymapAssignMenu(IN_Config(), key, IN_MENU_CONFIRM) == MOTECH_OK, "the key binds to confirm");
}

/**
 * Draws the menus at 1920 by 1080 between the menu tick before and the newest one, leaving its counts in rec.
 * @param phase 0 for the tick before to 1 for the newest
 */
static void draw_between(float phase)
{
    UI_ScenePhaseSet((double)phase);
    memset(&rec, 0, sizeof rec);
    rec.target_w = 1920.0f;
    rec.target_h = 1080.0f;
    Test_Check(UI_SceneEmit(g_assets, &g_api, 1920.0f, 1080.0f) == MOTECH_OK, "a moving menu draws");
}

/** The height of the pane of the notice as a share of its rest height, at a menu tick of its way in or out. */
static float notice_share(bool entering, int tick)
{
    const MenuGlass glass = menu_glass(MENU_GLASS_SPRING, entering, tick);
    return glass.y1 - glass.y0;
}

/** The ways into and out of the notice: it opens, Back closes it, and START changes it to the bare rock. */
typedef enum NoticeWay { NOTICE_IN = 0, NOTICE_BACK, NOTICE_START, NOTICE_WAYS } NoticeWay;

/** Starts one way of the notice from where the way before left it. */
static int notice_go(NoticeWay way)
{
    if (way == NOTICE_BACK)
        return UI_ScreenClose(PAUSE_SCREEN_START);
    if (way == NOTICE_START) {
        (void)draw_alone(PAUSE_SCREEN_START);
        s_notice_leaves = true;
    }
    return UI_ScreenOpen(PAUSE_SCREEN_START);
}

/**
 * The box of the Rumble Pak notice springs in and folds out on the measured curve. Renders between two menu ticks draw the way
 * between them, so no render repeats the one before it while the box moves, whatever the rate of the screen.
 */
static void check_notice_tween(void)
{
    enum { RENDERS = 4 };
    const Recorder still = draw_alone(PAUSE_SCREEN_START);
    const float full = still.seen.panel_y1 - still.seen.panel_y0;
    UI_ScreenReset();
    UI_SceneClearAll();
    for (int way = 0; way < NOTICE_WAYS; ++way) {
        const bool entering = way == NOTICE_IN;
        const int ticks = entering ? MENU_ENTER_TICKS : MENU_EXIT_TICKS;
        Test_Check(notice_go((NoticeWay)way) == MOTECH_OK, "the notice starts to move");
        for (int tick = 0; tick < ticks; ++tick) {
            UI_SceneTick(nullptr);
            const float from = notice_share(entering, tick - 1), to = notice_share(entering, tick);
            for (int render = 1; render <= RENDERS; ++render) {
                const float phase = (float)render / (float)RENDERS;
                draw_between(phase);
                const float height = rec.seen.panel_y1 - rec.seen.panel_y0;
                Test_Check(fabsf(height - full * (from + (to - from) * phase)) <= 2.0f, "the box follows the curve between ticks");
                Test_Check(rec.seen.glyphs == still.seen.glyphs || rec.seen.glyphs == 0, "its lines move with it");
            }
        }
    }
    UI_ScenePhaseSet(1.0);
    draw_frame();
    Test_Check(rec.rock_quads > 0 && rec.seen.glyphs == 0 && rec.seen.panel_quads == 0, "START leaves the rock alone");
    s_notice_leaves = false;
}

/**
 * The Rumble Pak notice, screen 25, after an open menu at every size of the matrix: the menu gives way to it, one box holds
 * seven amber lines of one size, no line wears a bar, and the prompt draws the keycap of the confirm key between its words.
 * @param theme the theme
 */
static void check_rumble_notice(const MwuiTheme *theme)
{
    /* the glyphs of the notice, blanks left out: its five lines, PRESS THE, KEY and TO CONTINUE */
    enum { NOTICE_GLYPHS = 16 + 14 + 16 + 14 + 20 + 8 + 3 + 10 };
    bind_confirm("enter");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        for (int world = 0; world < 2; ++world) {
            UI_SceneSetWorld(world == 1);
            UI_ScreenReset();
            UI_SceneClearAll();
            Test_Check(UI_ScreenOpen(PAUSE_SCREEN_RULES) == MOTECH_OK, "a menu opens");
            draw_frame_at(w, h);
            Test_Check(rec.seen.glyphs > 0 && rec.seen.panel_quads > 0, "the menu is seen before the notice opens");
            Test_Check(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK, "the menu changes to the notice");
            draw_frame_at(w, h);
            const Seen *seen = &rec.seen;
            Test_Check(rec.glyphs == NOTICE_GLYPHS && seen->glyphs == NOTICE_GLYPHS,
                       "no word of the menu is left and every word of the notice shows");
            Test_Check(rec.tint_quads == 0 && rec.backing_slices == 0, "the notice wears no pause tint and no pause backing");
            Test_Check(seen->amber_glyphs == seen->glyphs, "every word is amber: the normal bank at the idle row's alpha");
            Test_Check(seen->glyph_h_max - seen->glyph_h_min <= 1.0f, "every line has one size");
            Test_Check(seen->row_skins == 0 && rec.focus_quads == 0, "no line wears a bar or a button");
            const float tol = 2e-5f * fmaxf(w, h) + 0.05f;
            const float box_w = seen->panel_x1 - seen->panel_x0, box_h = seen->panel_y1 - seen->panel_y0;
            /* A pane of glass stands on whole pixels, so each of its edges may move by half of one. */
            Test_Check(seen->panel_quads > 0 && fabsf(box_w - 188.2f * scale) <= 1.0f + 2.0f * tol &&
                           fabsf(box_h - 145.8f * scale) <= 1.0f + 2.0f * tol,
                       "one pane holds the notice");
            Test_Check(fabsf(seen->panel_x0 + seen->panel_x1 - w) <= 1.0f + 2.0f * tol &&
                           fabsf(seen->panel_y0 + seen->panel_y1 - h) <= 1.0f + 2.0f * tol,
                       "the box stands in the middle");
            const MoTechRect cap = seen->cap.dst;
            Test_Check(seen->caps == 1 && fabsf(seen->cap.src.w / seen->cap.src.h - 28.0f / 13.0f) < 1e-3f,
                       "the prompt draws the one Enter keycap");
            Test_Check(fabsf(cap.w / cap.h - 28.0f / 13.0f) < 1e-2f && fabsf(cap.h - seen->glyph_h_max) <= 1.0f,
                       "the cap keeps its shape and is as tall as its line");
            Test_Check(seen->before_cap_x1 <= cap.x + 1.0f && seen->after_cap_x0 >= cap.x + cap.w - 1.0f,
                       "the cap stands between PRESS THE and KEY and touches neither");
            Test_Check(seen->cap.color.a == (uint8_t)(theme->color[MWUI_COLOR_ROW] >> 24u) && seen->cap.color.r == 255,
                       "the cap has the opacity of the words and its own colors");
        }
    }
    /* The box is the one of a native frame at 1920 by 1080, x 534 to 1381 and y 209 to 865. */
    (void)draw_alone(PAUSE_SCREEN_START);
    Test_Check(fabsf(rec.seen.panel_x0 - 534.0f) <= 5.0f && fabsf(rec.seen.panel_x1 - 1381.0f) <= 5.0f &&
                   fabsf(rec.seen.panel_y0 - 209.0f) <= 5.0f && fabsf(rec.seen.panel_y1 - 865.0f) <= 5.0f,
               "the notice box has the native place and size");
    /* A rebind shows at the next draw, and with no key bound the line is plain words. */
    bind_confirm("f5");
    draw_frame();
    Test_Check(rec.seen.caps == 1 && fabsf(rec.seen.cap.src.w / rec.seen.cap.src.h - 28.0f / 13.0f) > 1e-3f,
               "a rebind draws the new keycap with no rebuild");
    motech_config_unbind_all(IN_Config());
    draw_frame();
    Test_Check(rec.seen.caps == 0 && rec.seen.glyphs == NOTICE_GLYPHS - 11 + 19, "NO KEY BOUND TO CONFIRM draws no cap");

    UI_ScreenReset();
    UI_SceneClearAll();
    UI_SceneSetWorld(true);
}

/** The words of the broken cap marks scene. */
static const char *g_line;

/**
 * Answers the line under test.
 * @return the line
 */
static const char *one_line(void *user, const char *key)
{
    (void)user;
    (void)key;
    return g_line;
}

/**
 * A line with a broken cap mark is refused by the draw, never drawn as words, and a cap at either end of a line draws.
 * @param theme the theme
 */
static void check_cap_marks(const MwuiTheme *theme)
{
    static const MwuiNode label = {.kind = MWUI_LABEL, .text_key = "line"};
    const UI_Scene scene = {.root = &label, .theme = theme, .design_w = theme->design_w, .design_h = theme->design_h,
                            .text = one_line, .backdrop = UI_BACKDROP_BLACK};
    static const struct {
        const char *line;
        int status, caps;
    } cases[] = {
        {MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK, MOTECH_OK, 1},
        {MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY", MOTECH_OK, 1},
        {"PRESS " MWUI_CAP_MARK "cap/=XYZ" MWUI_CAP_MARK, MOTECH_OK, 1},
        {"PRESS " MWUI_CAP_MARK "cap/kb_enter", MOTECH_ERR_FORMAT, 0},
        {"PRESS " MWUI_CAP_MARK "kb_enter" MWUI_CAP_MARK, MOTECH_ERR_FORMAT, 0},
        {"PRESS " MWUI_CAP_MARK "cap/no_such_key" MWUI_CAP_MARK, MOTECH_ERR_FORMAT, 0},
        {MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " OR " MWUI_CAP_MARK "cap/kb_f5" MWUI_CAP_MARK, MOTECH_ERR_FORMAT, 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        g_line = cases[i].line;
        UI_SceneClearAll();
        Test_Check(UI_SceneShow(UI_LAYER_MENU, &scene), "the one line scene shows");
        memset(&rec, 0, sizeof rec);
        Test_Check(UI_SceneEmit(g_assets, &g_api, 1920.0f, 1080.0f) == cases[i].status, "a cap mark is whole or refused");
        Test_Check(rec.seen.caps == cases[i].caps, "a whole mark draws its cap and a broken one draws none");
    }
    UI_SceneClearAll();
}

/**
 * A snapshot value outside its range refuses every pause screen, and a refresh that meets one keeps what was drawn.
 */
static void check_snapshot_bounds(void)
{
    static const struct {
        int *field;
        int bad;
    } cases[] = {
        {&s_skip_row, -1}, {&s_skip_row, PAUSE_SKIP_MAP + 1}, {&s_notice, -1}, {&s_notice, PAUSE_NOTICE_TRIAL + 1},
    };
    static const int owners[] = {PAUSE_SCREEN_ROOT,  PAUSE_SCREEN_MATCH, PAUSE_SCREEN_RULES,
                                 PAUSE_SCREEN_START, PAUSE_SCREEN_QUIT,  PAUSE_SCREEN_SKIP};
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        const int good = *cases[c].field;
        *cases[c].field = cases[c].bad;
        for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
            UI_ScreenReset();
            UI_SceneClearAll();
            Test_Check(UI_ScreenOpen(owners[i]) == MOTECH_ERR_CONTRACT, "a value out of range refuses the screen");
        }
        *cases[c].field = good;
    }
    const Recorder before = draw_alone(PAUSE_SCREEN_MATCH);
    s_notice = INT_MAX;
    Test_Check(UI_ScreenRefresh(PAUSE_SCREEN_MATCH) == MOTECH_ERR_CONTRACT, "a refresh refuses the value");
    draw_frame();
    Test_Check(rec.glyphs == before.glyphs, "the open screen still draws the values it held");
    s_notice = PAUSE_NOTICE_BOX;
    Test_Check(UI_ScreenRefresh(PAUSE_SCREEN_MATCH) == MOTECH_OK, "a good value refreshes");
}

/**
 * Draws one screen at every size of the matrix, twice, and requires the same rows in the frame both times.
 * @param owner the screen
 * @param rows_wanted the rows the screen lists
 */
static void check_rows_at_every_size(int owner, int rows_wanted)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        UI_SceneRow first[16], again[16];
        draw_frame_at(w, h);
        const Recorder drawn = rec;
        Test_Check(UI_SceneRows(UI_LAYER_MENU, first, 16) == rows_wanted, "the screen lists its rows");
        draw_frame_at(w, h);
        Test_Check(rec.glyphs == drawn.glyphs && rec.slices == drawn.slices, "a second draw is the same");
        Test_Check(UI_SceneRows(UI_LAYER_MENU, again, 16) == rows_wanted, "the rows stay");
        for (int r = 0; r < rows_wanted; ++r) {
            Test_Check(first[r].id == again[r].id && first[r].x0 == again[r].x0 && first[r].y0 == again[r].y0 &&
                           first[r].x1 == again[r].x1 && first[r].y1 == again[r].y1,
                       "a row keeps its place");
            Test_Check(first[r].x0 >= 0.0f && first[r].x1 <= 1.0f && first[r].y0 >= 0.0f && first[r].y1 <= 1.0f &&
                           first[r].x1 > first[r].x0 && first[r].y1 > first[r].y0,
                       "a row has room in the frame");
        }
    }
}

/**
 * The main menu sweep moves on game ticks alone, so every display rate shows the same frames, and it ends on the solid one.
 */
static void check_whoosh_at_every_rate(void)
{
    enum { TICKS_PER_SECOND = 60 };
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        TitleWhoosh_Reset();
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(TITLE_OWNER_MAIN) == MOTECH_OK && TitleWhoosh_Start(TITLE_EXIT_TITLE) == 1,
                   "the sweep starts over the main menu");
        unsigned ticks = 0;
        for (unsigned draw = 0; TitleWhoosh_Phase() != TITLE_WHOOSH_DONE; ++draw) {
            while (TitleWhoosh_Phase() != TITLE_WHOOSH_DONE && ticks < draw * TICKS_PER_SECOND / hz) {
                (void)TitleWhoosh_Step(1.0 / TICKS_PER_SECOND, 0);
                ++ticks;
            }
            Test_Check(UI_ScreenRefresh(TITLE_OWNER_MAIN) == MOTECH_OK, "the menu follows the sweep");
            const unsigned total = (unsigned)lround(menu_sweep_seconds(MENU_SWEEP_MATCH) * TICKS_PER_SECOND);
            const unsigned shown = ticks < total ? ticks : total;
            Test_Check(lround(TitleWhoosh_Seconds() * TICKS_PER_SECOND) == (long)shown, "a draw never moves the sweep");
        }
        Test_Check(ticks == (unsigned)lround(menu_sweep_seconds(MENU_SWEEP_MATCH) * TICKS_PER_SECOND), "the sweep ends after the same ticks at every rate");
    }
    TitleWhoosh_Reset();
}

/** The hooks the expansions page called, and how. */
static struct {
    int cycles, last_delta, roms, refreshes;
    bool hostile;
} s_expansions;

/** A status with every string filled to the brim. */
static void expansions_query(void *ctx, ExpansionsStatus *out)
{
    (void)ctx;
    if (!s_expansions.hostile)
        return;
    memset(out->active_mod, 'A', sizeof out->active_mod);
    memset(out->active_mod_label, 'B', sizeof out->active_mod_label);
    memset(out->notice, 'C', sizeof out->notice);
}

static int expansions_add_rom(void *ctx)
{
    (void)ctx;
    ++s_expansions.roms;
    return MOTECH_OK;
}

static int expansions_cycle(void *ctx, int delta)
{
    (void)ctx;
    ++s_expansions.cycles;
    s_expansions.last_delta = delta;
    return MOTECH_OK;
}

static int expansions_refresh(void *ctx)
{
    (void)ctx;
    ++s_expansions.refreshes;
    return MOTECH_OK;
}

/**
 * The expansions page takes a status at its limits, draws at every size and sends each row to its own hook.
 */
static void check_expansions(void)
{
    enum { MOD = 1, ADD_ROM, REFRESH, BACK, ROWS };
    const ExpansionsHooks hooks = {.query = expansions_query, .add_rom = expansions_add_rom,
                                   .cycle_mod = expansions_cycle, .refresh = expansions_refresh};
    UI_ScreensExpansions();
    Expansions_Bind(nullptr);
    check_rows_at_every_size(EXPANSIONS_SCREEN_OWNER, ROWS - 1);
    Expansions_Bind(&hooks);
    s_expansions.hostile = true;
    check_rows_at_every_size(EXPANSIONS_SCREEN_OWNER, ROWS - 1);
    s_expansions.hostile = false;

    Test_Check(Expansions_Action(nullptr) == MOTECH_ERR_INVALID, "no action is refused");
    const MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = MOD, .delta = -1};
    const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = MOD};
    const MwuiAction rom = {.kind = MWUI_ACT_ACTIVATE, .id = ADD_ROM};
    const MwuiAction again = {.kind = MWUI_ACT_ACTIVATE, .id = REFRESH};
    const MwuiAction stranger = {.kind = MWUI_ACT_ACTIVATE, .id = INT_MAX};
    const MwuiAction back = {.kind = MWUI_ACT_ACTIVATE, .id = BACK};
    Test_Check(Expansions_Action(&turn) == MOTECH_OK && s_expansions.last_delta == -1, "a turn cycles its way");
    Test_Check(Expansions_Action(&press) == MOTECH_OK && s_expansions.last_delta == 1 && s_expansions.cycles == 2,
               "a press cycles forward");
    Test_Check(Expansions_Action(&rom) == MOTECH_OK && s_expansions.roms == 1, "INSTALL calls the picker");
    Test_Check(Expansions_Action(&again) == MOTECH_OK && s_expansions.refreshes == 1, "RESCAN calls the reload");
    Test_Check(Expansions_Action(&stranger) == MOTECH_OK && s_expansions.roms == 1 && s_expansions.refreshes == 1,
               "a stranger row calls nothing");
    Test_Check(Expansions_Action(&back) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) != EXPANSIONS_SCREEN_OWNER,
               "BACK closes the page");
    Expansions_Bind(nullptr);
}

/**
 * The Controller Pak pages refuse a state that would index past their tables or read past a string.
 */
static void check_pak_state_bounds(void)
{
    PakState *state = Pak_State();
    const PakState good = *state;
    int focus = 0;
    int *const fields[] = {&state->slot, &state->profile, &state->cursor, &state->note};
    static const int limits[] = {PAK_SLOTS, PAK_PROFILES, PAK_NAME_CHARS, PAK_NOTES};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        const int bad[] = {INT_MIN, -1, limits[i], INT_MAX};
        for (size_t b = 0; b < sizeof bad / sizeof bad[0]; ++b) {
            *state = good;
            *fields[i] = bad[b];
            state->page = PAK_PAGE_NAME;
            Test_Check(Pak_PageBuild(nullptr, &focus) == nullptr, "an index out of range refuses the page");
        }
    }
    *state = good;
    memset(state->message, 'A', sizeof state->message);
    state->page = PAK_PAGE_RESULT;
    Test_Check(Pak_PageBuild(nullptr, &focus) == nullptr, "a message that does not end refuses the page");
    *state = good;
    memset(state->profile_names[PAK_PROFILES - 1], 'A', sizeof state->profile_names[0]);
    state->page = PAK_PAGE_MENU;
    Test_Check(Pak_PageBuild(nullptr, &focus) == nullptr, "a name that does not end refuses the page");
    *state = good;
    state->page = PAK_PAGE_COUNT;
    Test_Check(Pak_PageBuild(nullptr, &focus) == nullptr, "a page past the last refuses");
    *state = good;
}

/** The box every glyph of the last frame lies in. */
static MwuiRect words_box(void)
{
    MwuiRect box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < rec.seen.glyphs && i < SEEN_GLYPHS; ++i) {
        const MoTechRect at = rec.seen.at[i];
        box = (MwuiRect){fminf(box.x0, at.x), fminf(box.y0, at.y), fmaxf(box.x1, at.x + at.w), fmaxf(box.y1, at.y + at.h)};
    }
    return box;
}

/** Tells whether two rectangles are the same. */
static bool same_rect(MoTechRect a, MoTechRect b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

/**
 * The menu of the Controller Pak opens and closes on the measured curve: its words spring in and fold out about the middle of the
 * picture, also between two menu ticks, and its steel frame stands in its place in every picture of both ways.
 */
static void check_pak_tween(void)
{
    enum { RENDERS = 4 };
    static const char *const records[] = {UI_ART_PAK_FRAME_LEFT, UI_ART_PAK_FRAME_RIGHT, UI_ART_PAK_GLOW_LEFT,
                                          UI_ART_PAK_GLOW_RIGHT, UI_ART_PAK_CARD,        UI_ART_PAK_LOAD,
                                          UI_ART_ARROW_LEFT,     UI_ART_ARROW_RIGHT,     UI_ART_SCANLINE};
    static const MoTechImage picture = {PAK_ART_WIDE, PAK_ART_HIGH, g_pak_px};
    for (size_t i = 0; i < sizeof records / sizeof records[0]; ++i)
        if (!UI_AssetsImage(g_assets, records[i]))
            Test_Check(UI_AssetsAddImage(g_assets, records[i], &picture) == MOTECH_OK, "a record of the pages is held");
    UI_ScreensPak();
    const Recorder still = draw_alone(PAK_OWNER_PAGES);
    const MwuiRect full = words_box();
    Test_Check(still.seen.glyphs > 0 && still.steel_quads == 2, "the menu shows its words in its frame");
    UI_ScreenReset();
    UI_SceneClearAll();
    for (int way = 0; way < 2; ++way) {
        const bool entering = way == 0;
        const int ticks = entering ? MENU_ENTER_TICKS : MENU_EXIT_TICKS;
        const int status = entering ? UI_ScreenOpen(PAK_OWNER_PAGES) : UI_ScreenClose(PAK_OWNER_PAGES);
        Test_Check(status == MOTECH_OK, "the menu starts to move");
        for (int tick = 0; tick < ticks; ++tick) {
            UI_SceneTick(nullptr);
            const MenuScale from = menu_rows(entering, tick - 1), to = menu_rows(entering, tick);
            for (int render = 1; render <= RENDERS; ++render) {
                const float phase = (float)render / (float)RENDERS;
                const float x = from.x + (to.x - from.x) * phase, y = from.y + (to.y - from.y) * phase;
                draw_between(phase);
                const MwuiRect box = words_box();
                Test_Check(rec.seen.glyphs == still.seen.glyphs, "every word is on the page while it moves");
                Test_Check(fabsf(box.x0 - 960.0f - (full.x0 - 960.0f) * x) <= 1.0f && fabsf(box.x1 - 960.0f - (full.x1 - 960.0f) * x) <= 1.0f,
                           "the words follow the curve across");
                Test_Check(fabsf(box.y0 - 540.0f - (full.y0 - 540.0f) * y) <= 1.0f && fabsf(box.y1 - 540.0f - (full.y1 - 540.0f) * y) <= 1.0f,
                           "and down");
                Test_Check(rec.steel_quads == 2 && same_rect(rec.steel[0], still.steel[0]) &&
                               same_rect(rec.steel[1], still.steel[1]),
                           "the frame never moves");
            }
        }
    }
    UI_ScenePhaseSet(1.0);
}

int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    memset(g_white_px, 255, sizeof g_white_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    const MoTechImage white = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, g_white_px};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, INK_W, CELL_H);
    metrics.bank_count = UI_FONT_STYLE_THIN_GOLD + 1; /* the headings of the Controller Pak pages read this bank */
    const MoTechImage *const banks[UI_FONT_STYLE_THIN_GOLD + 1] = {&atlas, &white, &atlas, &atlas, &atlas, &atlas};
    static uint8_t rock_px[ROCK_SIDE * ROCK_SIDE * 4], inset_px[INSET_SIDE * INSET_SIDE * 4];
    const MoTechImage art[UI_ART_COUNT] = {[UI_ART_ROCK] = {ROCK_SIDE, ROCK_SIDE, rock_px},
                                           [UI_ART_ROCK_INSET] = {INSET_SIDE, INSET_SIDE, inset_px}};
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
    static const int pages[] = {PAUSE_SCREEN_RULES, PAUSE_SCREEN_MATCH};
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
    static const int pause_screens[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP};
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
                UI_SceneRow rows[16];
                const int count = UI_SceneRows(UI_LAYER_MENU, rows, 16);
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

    /* (d) the four row pause bay is the box of a native frame at 1920 by 1080: 540 by 345 pixels in the middle of the picture. */
    s_skip_row = PAUSE_SKIP_MAP;
    (void)draw_alone(PAUSE_SCREEN_ROOT);
    Test_Check(fabsf(rec.backing.w - 540.0f) <= 2.0f && fabsf(rec.backing.h - 345.0f) <= 2.0f, "the pause box has the native size");
    Test_Check(fabsf(rec.backing.x + rec.backing.w * 0.5f - 960.0f) <= 1.0f &&
                   fabsf(rec.backing.y + rec.backing.h * 0.5f - 540.0f) <= 1.0f,
               "the pause box sits in the middle");
    s_skip_row = PAUSE_SKIP_HIDDEN;

    check_split_combos();
    check_match_wipe();

    /* (e) the Rumble Pak notice over an open menu, and the keycap a line of any scene may hold. */
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the test engine builds before the plugin that reads it");
    const MoTechPluginInfo input = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &input) == MOTECH_OK, "the input plugin registers");
    check_rumble_notice(theme);
    check_notice_tween();
    check_cap_marks(theme);
    check_snapshot_bounds();
    check_rows_at_every_size(TITLE_OWNER_BOOT, 1);
    check_rows_at_every_size(TITLE_OWNER_MAIN, 5);
    check_rows_at_every_size(TITLE_OWNER_NEW_GAME, 3);
    check_rows_at_every_size(TITLE_OWNER_SIX, 6);
    check_rows_at_every_size(TITLE_OWNER_PAIR, 2);
    check_whoosh_at_every_rate();
    check_expansions();
    check_pak_state_bounds();
    check_pak_tween();
    IN_Shutdown();
    InTest_Destroy();

    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(g_assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
