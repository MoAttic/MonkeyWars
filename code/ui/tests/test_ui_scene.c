/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host text of a declarative menu (ui/ui_text.h), the scene the game mod hands the engine
 * (ui/ui_scene.h) and the pixels of the theme's skins (ui/mwui_skin.h). */
#include "renderer/r_font.h"
#include "ui/ui_scene.h"
#include "ui/rail_plate.h"
#include "ui/ui_layout.h"
#include "ui/mwui_screen_notice.h"
#include "ui/mwui_skin.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static int near(float a, float b) { return fabsf(a - b) < 0.01f; }

enum { LANGUAGE = 3, CELL = 8 };

/* The game hands a glyph it drew to the font cache. */
static void remember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    R_FontRemember(language, code, texels, width, height);
}

/* The game's font cache as the game fills it: every digit and capital but Q, each CELL by CELL texels. */
static void warm_font_cache(void) {
    uint8_t texels[CELL * CELL / 2];
    memset(texels, 0xFF, sizeof texels);
    for (unsigned code = '0'; code <= 'Z'; ++code) {
        if ((code > '9' && code < 'A') || code == 'Q')
            continue;
        remember(LANGUAGE, code, texels, CELL, CELL);
    }
}

typedef struct {
    int draws, vertices;
    float min_x, max_x, min_y, max_y;
} Taken;

static bool take(void *user, R_Draw *draw) {
    Taken *t = user;
    t->draws++;
    t->vertices += (int)draw->vertex_count;
    for (size_t i = 0; i < draw->vertex_count; ++i) {
        const float x = (draw->vertices[i].position[0] + 1.0f) * 0.5f * draw->ref_width;
        const float y = (1.0f - draw->vertices[i].position[1]) * 0.5f * draw->ref_height;
        if (x < t->min_x) t->min_x = x;
        if (x > t->max_x) t->max_x = x;
        if (y < t->min_y) t->min_y = y;
        if (y > t->max_y) t->max_y = y;
    }
    R_DrawFree(draw);
    return true;
}

static Taken fresh(void) { return (Taken){0, 0, 1e9f, -1e9f, 1e9f, -1e9f}; }

static void layout(void) {
    UI_TextRun run;
    const UI_TextBox box = {100, 50, 300, 62};
    check(UI_TextLayout(5, box, CELL, CELL, true, &run), "a line lays out in a box");
    check(near(run.glyph_h, 12.0f * UI_TEXT_CAPITAL), "a capital takes its share of the box height");
    check(near(run.y0 + run.glyph_h * 0.5f, 56.0f), "the capital is centred in the box height");
    const float width = run.advance * 5.0f;
    check(near(run.x0, 100.0f + (200.0f - width) * 0.5f), "a centred line is centred across the box");
    UI_TextRun left;
    UI_TextLayout(5, box, CELL, CELL, false, &left);
    check(near(left.x0, 100.0f), "a left line starts at the box's left edge");
    UI_TextRun right;
    UI_TextLayout(5, box, CELL, CELL, UI_TEXT_RIGHT, &right);
    check(near(right.x0 + right.advance * 5.0f, 300.0f), "a right line ends at the box's right edge");
    UI_TextRun wide;
    check(UI_TextLayout(500, box, CELL, CELL, true, &wide), "a long line lays out");
    check(near(wide.advance * 500.0f, 200.0f) && near(wide.x0, 100.0f) && wide.aspect < run.aspect &&
              near(wide.glyph_h, run.glyph_h),
          "a line wider than the box is squeezed across to fit it and keeps its height");
    check(!UI_TextLayout(0, box, CELL, CELL, true, &run), "no characters is a refusal");
    check(!UI_TextLayout(3, box, 0, CELL, true, &run) && !UI_TextLayout(3, box, CELL, -1, true, &run),
          "a cell with no size is a refusal");
    check(!UI_TextLayout(3, (UI_TextBox){10, 10, 10, 20}, CELL, CELL, true, &run) &&
              !UI_TextLayout(3, box, CELL, CELL, true, NULL),
          "an empty box and no output are refusals");
}

static void text_from_the_cache(void) {
    int w = 0, h = 0, missing = 0;
    const float white[4] = {1, 1, 1, 1};
    const UI_TextBox box = {0, 0, 200, 12};
    Taken t = fresh();
    UI_Text *text = UI_TextOpen();
    check(text != NULL, "the text cache opens");
    check(!UI_TextCell(LANGUAGE, &w, &h), "a cold font cache has no cell");
    check(UI_TextEmit(text, "READY", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 0,
          "a cold font cache draws nothing and is no failure");
    warm_font_cache();
    check(UI_TextCell(LANGUAGE, &w, &h) && w == CELL && h == CELL, "a warm font cache gives its cell");
    t = fresh();
    check(UI_TextEmit(text, "AB 12", box, true, white, LANGUAGE, 320, 240, take, &t, &missing), "a line is emitted");
    check(t.draws == 4 && t.vertices == 16 && missing == 0, "each distinct character is one draw and a space is blank");
    check(t.min_x >= 0.0f && t.max_x <= 200.0f && t.min_y >= 0.0f && t.max_y <= 12.0f, "the line stays inside its box");
    check(near((t.min_x + t.max_x) * 0.5f, 100.0f), "the line is centred in its box");
    t = fresh();
    check(UI_TextEmit(text, "aab", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) &&
              t.draws == 2 && t.vertices == 12,
          "lower case is drawn as capitals and a repeated letter shares one draw");
    t = fresh();
    check(UI_TextEmit(text, "Q QUIT", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && missing == 2,
          "the letter the cache lacks is counted as missing for each place it stands");
    t = fresh();
    check(UI_TextEmit(text, "A.", box, false, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 2 &&
              missing == 0,
          "punctuation is drawn from the console's strokes");
    /* The game drew its letters at different sizes (a narrow I, a wide W, a G from a larger font). Each keeps its own
     * proportions at one capital height, and none is stretched to the widest cell. */
    {
        uint8_t texels[16 * 16 / 2];
        memset(texels, 0xFF, sizeof texels);
        remember(LANGUAGE + 1, 'I', texels, 4, 8);
        remember(LANGUAGE + 1, 'W', texels, 12, 8);
        remember(LANGUAGE + 1, 'G', texels, 16, 16);
        Taken narrow = fresh(), wide = fresh(), big = fresh();
        const UI_TextBox tall = {0, 0, 400, 20};
        check(UI_TextEmit(text, "I", tall, false, white, LANGUAGE + 1, 640, 480, take, &narrow, &missing) &&
                  UI_TextEmit(text, "W", tall, false, white, LANGUAGE + 1, 640, 480, take, &wide, &missing) &&
                  UI_TextEmit(text, "G", tall, false, white, LANGUAGE + 1, 640, 480, take, &big, &missing),
              "letters of different cached sizes are emitted");
        check(near(narrow.max_y - narrow.min_y, wide.max_y - wide.min_y) &&
                  near(wide.max_y - wide.min_y, big.max_y - big.min_y),
              "every letter stands at the one capital height");
        check(near((wide.max_x - wide.min_x) / (narrow.max_x - narrow.min_x), 3.0f),
              "a wide letter is three times a narrow one, not the same cell");
        check(near((big.max_x - big.min_x) / (big.max_y - big.min_y), UI_TEXT_ASPECT),
              "a square glyph keeps its proportion at the menu font's narrowing");
        Taken pair = fresh();
        check(UI_TextEmit(text, "IW", tall, true, white, LANGUAGE + 1, 640, 480, take, &pair, &missing) &&
                  pair.max_x - pair.min_x < (wide.max_x - wide.min_x) + (narrow.max_x - narrow.min_x) + 20.0f * 0.2f &&
                  near((pair.min_x + pair.max_x) * 0.5f, 200.0f),
              "a line is as wide as its letters and a small gap, and is centred");
    }
    t = fresh();
    check(UI_TextEmit(text, "", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 0,
          "an empty line draws nothing");
    check(!UI_TextEmit(NULL, "A", box, true, white, LANGUAGE, 320, 240, take, &t, NULL) &&
              !UI_TextEmit(text, NULL, box, true, white, LANGUAGE, 320, 240, take, &t, NULL) &&
              !UI_TextEmit(text, "A", box, true, NULL, LANGUAGE, 320, 240, take, &t, NULL) &&
              !UI_TextEmit(text, "A", box, true, white, LANGUAGE, 320, 240, NULL, &t, NULL) &&
              !UI_TextEmit(text, "A", box, true, white, LANGUAGE, 0, 240, take, &t, NULL),
          "missing arguments are refusals");
    UI_TextClose(text);
    UI_TextClose(NULL);
}

static size_t skin_source(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity) {
    (void)user;
    return mwui_skin_pixels(mwui_theme_shared(), skin, rgba, capacity);
}

static const char *words(void *user, const char *key) {
    (void)user;
    if (strcmp(key, "notice.line0") == 0) return "READY 1";
    if (strcmp(key, "notice.line1") == 0) return "GO";
    return NULL;
}

/* Whether the texel at (x, y) of a w wide RGBA image is the color, within one step of rounding. */
static int texel(const uint8_t *img, int w, int x, int y, int r, int g, int b, int a) {
    const uint8_t *p = &img[((size_t)y * (size_t)w + (size_t)x) * 4u];
    return abs(p[0] - r) <= 1 && abs(p[1] - g) <= 1 && abs(p[2] - b) <= 1 && abs(p[3] - a) <= 1;
}

/* Whether a texel's color is one of the cartridge's tex_006 gunmetal entries. */
static int on_gunmetal(const uint8_t *p) {
    static const uint32_t k_gun[10] = {0x080000u, 0x101010u, 0x181818u, 0x202020u, 0x292929u,
                                       0x313131u, 0x393931u, 0x414141u, 0x524A4Au, 0x626262u};
    const uint32_t rgb = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    for (int i = 0; i < 10; ++i)
        if (k_gun[i] == rgb)
            return 1;
    return 0;
}

static void skin_pixels(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t rgba[8 * 1080 * 4];
    const MwuiSkinSpec *panel = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
    const size_t bytes = (size_t)panel->width * (size_t)panel->height * 4u;
    check(mwui_skin_pixels(theme, MWUI_SKIN_PANEL, rgba, sizeof rgba) == bytes, "a skin writes its theme sized texels");
    /* Target 2, the Controller Pak frame: 16 texel corners and a 32 texel edge strip that tiles, 1 to 1 mitered riveted
     * corners, an inner hair trim in DA9822 and no stray shadow. */
    check(panel->width == 64 && panel->inset_left == 16 && (panel->width - 2 * panel->inset_left) % 8 == 0 &&
              (panel->tile & MWUI_TILE_EDGES),
          "the frame has 16 texel corners and an edge strip of a whole 8 texel dither period that tiles");
    check(texel(rgba, 64, 0, 32, 98, 98, 98, 255) && texel(rgba, 64, 63, 32, 16, 16, 16, 255) &&
              texel(rgba, 64, 32, 0, 98, 98, 98, 255) && texel(rgba, 64, 32, 63, 16, 16, 16, 255),
          "the outer bevel is the light 626262 top and left and the dark 101010 bottom and right");
    check(texel(rgba, 64, 0, 0, 0, 0, 0, 0) && texel(rgba, 64, 1, 1, 0, 0, 0, 0) && texel(rgba, 64, 63, 63, 0, 0, 0, 0),
          "a corner is mitered at its outer point");
    check(texel(rgba, 64, 7, 7, 98, 98, 98, 255) && texel(rgba, 64, 8, 8, 16, 16, 16, 255) &&
              texel(rgba, 64, 55, 55, 16, 16, 16, 255),
          "a corner holds a 2 texel rivet with its highlight");
    check(texel(rgba, 64, 15, 32, 218, 152, 34, 255) && texel(rgba, 64, 32, 15, 218, 152, 34, 255),
          "the inner hair trim DA9822 lies between the frame and the bay");
    check(texel(rgba, 64, 32, 32, 12, 16, 20, 232), "the bay is the dark steel 0C1014");
    int off_clut = 0, shadow = 0, seams = 0, stripes = 0;
    for (int y = 2; y < 14; ++y)
        for (int x = 16; x < 48; ++x) {
            off_clut += !on_gunmetal(&rgba[((size_t)y * 64 + (size_t)x) * 4u]);
            if (x + 8 < 48)
                seams += memcmp(&rgba[((size_t)y * 64 + (size_t)x) * 4u], &rgba[((size_t)y * 64 + (size_t)x + 8u) * 4u], 4) != 0;
        }
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int ring = x < 16 || x >= 48 || y < 16 || y >= 48;
            const uint8_t a = rgba[((size_t)y * 64 + (size_t)x) * 4u + 3u];
            shadow += ring && a != 0 && a != 255;
            if (!ring && x > 16)
                stripes += memcmp(&rgba[((size_t)y * 64 + (size_t)x) * 4u], &rgba[((size_t)y * 64 + 16u) * 4u], 4) != 0;
        }
    check(off_clut == 0, "every texel of an edge strip is a tex_006 gunmetal entry");
    check(seams == 0, "the edge strip repeats every 8 texels, so a tile joins the next with no seam");
    check(shadow == 0 && stripes == 0, "the ring is opaque or clear and the bay has no stripes");
    /* The edge is a dither: the same row holds two neighbouring entries side by side. */
    int pairs = 0;
    for (int x = 16; x < 24; ++x)
        pairs += memcmp(&rgba[((size_t)3 * 64 + (size_t)x) * 4u], &rgba[((size_t)3 * 64 + 16u) * 4u], 3) != 0;
    check(pairs > 0, "a wide gradient is dithered across its row");
    /* Target 5, the inset frame and the backdrop. */
    static uint8_t other[8 * 1080 * 4];
    const MwuiSkinSpec *inset = mwui_theme_skin(theme, MWUI_SKIN_FRAME_INSET);
    check(mwui_skin_pixels(theme, MWUI_SKIN_FRAME_INSET, other, sizeof other) == (size_t)inset->width * (size_t)inset->height * 4u &&
              inset->inset_left == 14 && (inset->width - 28) % 8 == 0 && texel(other, inset->width, 30, 30, 12, 16, 20, 0) &&
              texel(other, inset->width, 13, 30, 218, 152, 34, 255),
          "the inset frame has 14 texel edges, a clear bay and the hair trim");
    check(mwui_skin_pixels(theme, MWUI_SKIN_BACKDROP, other, sizeof other) == sizeof other &&
              texel(other, 8, 3, 0, 42, 54, 66, 255) && texel(other, 8, 3, 1079, 12, 16, 20, 255),
          "the backdrop runs the dark steel ramp from 2A3642 at the top to 0C1014 at the bottom");
    int off_bay = 0;
    for (int y = 0; y < 1080; ++y)
        for (int x = 0; x < 8; ++x) {
            const uint8_t *p = &other[((size_t)y * 8 + (size_t)x) * 4u];
            const uint32_t rgb = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
            off_bay += !(rgb == 0x2A3642u || rgb == 0x202A34u || rgb == 0x182028u || rgb == 0x12181Eu || rgb == 0x0C1014u);
        }
    check(off_bay == 0, "every texel of the backdrop is one of the 5 dark steel entries");
    static uint8_t lines[4 * 4 * 4];
    check(mwui_skin_pixels(theme, MWUI_SKIN_SCANLINES, lines, sizeof lines) == sizeof lines && texel(lines, 4, 0, 0, 0, 0, 0, 8) &&
              texel(lines, 4, 3, 1, 0, 0, 0, 8) && texel(lines, 4, 0, 2, 0, 0, 0, 0) && texel(lines, 4, 3, 3, 0, 0, 0, 0),
          "the scanlines are 2 dark texel rows in every 4 and darken white by about 8");
    /* Target 4, the keycap socket: a rectangular 10 texel socket with a DA9822 inset. */
    const MwuiSkinSpec *socket = mwui_theme_skin(theme, MWUI_SKIN_SOCKET);
    check(mwui_skin_pixels(theme, MWUI_SKIN_SOCKET, other, sizeof other) == (size_t)socket->width * (size_t)socket->height * 4u &&
              socket->inset_left == 10 && socket->inset_top == 10 && (socket->width - 20) % 8 == 0 &&
              texel(other, 36, 0, 18, 16, 16, 16, 255) && texel(other, 36, 35, 18, 98, 98, 98, 255) &&
              texel(other, 36, 9, 18, 218, 152, 34, 255) && texel(other, 36, 18, 18, 18, 24, 30, 255) &&
              texel(other, 36, 0, 0, 16, 16, 16, 255),
          "the socket is a rectangle: a 10 texel dark bevel, a DA9822 inset and a steel bay, with no round hole");
    /* Target 3, the Trial Catalog sidebar: a diagonal cut, a 3 texel F8CC58 trim and a 20 texel gunmetal bevel. */
    const MwuiSkinSpec *side = mwui_theme_skin(theme, MWUI_SKIN_SIDEBAR);
    check(mwui_skin_pixels(theme, MWUI_SKIN_SIDEBAR, other, sizeof other) == (size_t)side->width * (size_t)side->height * 4u &&
              side->inset_left == 20 && texel(other, 80, 0, 0, 0, 0, 0, 0) && texel(other, 80, 19, 0, 248, 204, 88, 255) &&
              texel(other, 80, 10, 10, 248, 204, 88, 255) && texel(other, 80, 40, 2, 248, 204, 88, 255) &&
              !texel(other, 80, 40, 3, 248, 204, 88, 255) && texel(other, 80, 40, 40, 18, 24, 30, 240),
          "the sidebar cuts its corner on the diagonal, trims it 3 texels in F8CC58 and bevels 20 texels in");
    check(texel(other, 80, 9, 9, 248, 204, 88, 128), "the diagonal has a half covered edge");
    int diag_off = 0;
    for (int d = 3; d < 20; ++d) { /* down the top edge, then down the corner's own diagonal at x = d, y = 20 */
        diag_off += !on_gunmetal(&other[((size_t)d * 80 + 40u) * 4u]);
        diag_off += !on_gunmetal(&other[((size_t)(d + 1) * 80 + (size_t)(20 - d + 18)) * 4u]);
    }
    check(diag_off == 0, "the sidebar bevel is gunmetal from the cartridge CLUT");
    /* The console drawer. */
    static uint8_t console[36 * 40 * 4];
    check(mwui_skin_pixels(theme, MWUI_SKIN_CONSOLE, console, sizeof console) == sizeof console, "the console skin has its theme size");
    check(texel(console, 36, 0, 10, 110, 114, 120, 255) && texel(console, 36, 35, 10, 27, 29, 32, 255),
          "rule 6: the console's side edges carry the bevel");
    check(texel(console, 36, 18, 10, 11, 12, 16, 235) && texel(console, 36, 18, 2, 11, 12, 16, 235),
          "rule 6: the console glass is 0B0C10 at 92 percent and open to the top of the window");
    check(texel(console, 36, 18, 25, 177, 137, 56, 255), "rule 6: the lip carries the 1 texel hairline D4A13B");
    check(texel(console, 36, 18, 39, 27, 29, 32, 255), "rule 6: the lip's bottom is the shadow");
    check(texel(console, 36, 7, 10, 57, 60, 65, 255), "rule 6: the side edge is the gradient");
    static uint8_t grip[40 * 3 * 4];
    check(mwui_skin_pixels(theme, MWUI_SKIN_CONSOLE_GRIP, grip, sizeof grip) == sizeof grip && texel(grip, 40, 0, 0, 200, 162, 74, 153) &&
              texel(grip, 40, 39, 2, 200, 162, 74, 153),
          "rule 6: the grip bar is 40 by 3 C8A24A at 60 percent");
    check(mwui_theme_skin(theme, MWUI_SKIN_CONSOLE)->inset_top == 0 && mwui_theme_skin(theme, MWUI_SKIN_CONSOLE)->inset_left == 14 &&
              mwui_theme_skin(theme, MWUI_SKIN_CONSOLE)->inset_bottom == 15,
          "rule 6: the console has no top edge, 14 texel sides and a 15 texel lip");
    check(mwui_skin_pixels(theme, MWUI_SKIN_PANEL, rgba, bytes - 1) == 0, "a buffer too small writes nothing");
    check(mwui_skin_pixels(theme, MWUI_SKIN_NONE, rgba, sizeof rgba) == 0 && mwui_skin_pixels(NULL, MWUI_SKIN_PANEL, rgba, sizeof rgba) == 0 &&
              mwui_skin_pixels(theme, MWUI_SKIN_PANEL, NULL, sizeof rgba) == 0,
          "no skin, no theme and no buffer write nothing");
    for (int skin = MWUI_SKIN_PANEL; skin < MWUI_SKIN_COUNT; ++skin) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        check(mwui_skin_pixels(theme, (MwuiSkin)skin, rgba, sizeof rgba) == (size_t)spec->width * (size_t)spec->height * 4u,
              "every skin of the theme has pixels");
    }
}

static void scene(void) {
    static MwuiNode root;
    root = mwui_screen_notice(2);
    const UI_Scene good = {.root = &root, .theme = mwui_theme_shared(), .design_w = 320, .design_h = 240,
                              .language = LANGUAGE, .skin_pixels = skin_source, .text = words};
    UI_Scene bad = good;
    UI_SceneClear();
    check(!UI_SceneActive(), "no scene is up at the start");
    bad.root = NULL;
    check(!UI_SceneSet(&bad), "a scene with no tree is a refusal");
    bad = good;
    bad.theme = NULL;
    check(!UI_SceneSet(&bad), "a scene with no theme is a refusal");
    bad = good;
    bad.skin_pixels = NULL;
    check(!UI_SceneSet(&bad), "a scene with no skin source is a refusal");
    bad = good;
    bad.text = NULL;
    check(!UI_SceneSet(&bad), "a scene with no words is a refusal");
    bad = good;
    bad.design_h = 0;
    check(!UI_SceneSet(&bad) && !UI_SceneSet(NULL) && !UI_SceneActive(),
          "a scene with no design size and no scene are refusals");

    UI_SceneDraw *draw = UI_SceneOpen();
    check(draw != NULL, "the scene draw opens");
    Taken t = fresh();
    int skipped = -1;
    check(UI_SceneEmit(draw, 320, 240, take, &t, &skipped) && t.draws == 0 && skipped == 0,
          "no scene draws nothing");
    check(UI_SceneSet(&good) && UI_SceneActive(), "a good scene is set");
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped), "the scene is emitted");
    /* The panel's one draw, the glyph draws of "READY 1" (R E A D Y 1) and "GO" (G O), one line with no words. */
    check(t.draws == 1 + 6 + 2 && skipped == 0, "the panel and the glyphs of the first two lines are drawn");
    check(near((t.min_x + t.max_x) * 0.5f, 960.0f) && near((t.min_y + t.max_y) * 0.5f, 540.0f),
          "the scene is centred in the target");
    /* The game's whoosh sweep is in its own list, which this scene is drawn after: while it sweeps the scene draws nothing. */
    UI_SceneWhooshNote();
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 0,
          "while the whoosh sweep is on screen the scene waits so the sweep covers the old page");
    UI_SceneWhooshClear();
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2,
          "the scene draws again once the sweep is gone");
    check(t.min_x >= 0.0f && t.max_x <= 1920.0f && t.min_y >= 0.0f && t.max_y <= 1080.0f, "the scene stays in the target");
    root = mwui_screen_notice(3);
    t = fresh();
    check(UI_SceneEmit(draw, 450, 1600, take, &t, &skipped) && skipped == 1,
          "a line with no words is counted as skipped and not drawn");
    check(t.min_x >= 0.0f && t.max_x <= 450.0f, "a tall narrow target keeps the scene inside it");
    check(!UI_SceneEmit(NULL, 320, 240, take, &t, NULL) && !UI_SceneEmit(draw, 320, 240, NULL, &t, NULL) &&
              !UI_SceneEmit(draw, 0, 240, take, &t, NULL),
          "missing arguments are refusals");
    /* An animated scene: no extent draws nothing, a part open draws the frame alone, full size draws its words as well. */
    root = mwui_screen_notice(2);
    UI_Scene moving = good;
    moving.animated = true;
    moving.open_x = 0.0f;
    moving.open_y = 0.05f;
    check(UI_SceneSet(&moving), "an animated scene is set");
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 0, "a panel with no width draws nothing");
    UI_SceneSetOpen(0.5f, 0.5f);
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 && skipped == 0,
          "a half open panel draws its frame and no words");
    const float half_w = t.max_x - t.min_x;
    UI_SceneSetOpen(1.0f, 1.0f);
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2, "a panel at full size draws its words too");
    check(near((t.max_x - t.min_x), 2.0f * half_w), "the open fractions scale the panel about its centre");
    UI_SceneSetOpen(1.0f, 1.2f);
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2, "the overshoot tick keeps the words up");
    UI_SceneClear();
    UI_SceneSetOpen(0.5f, 0.5f);
    check(!UI_SceneActive(), "setting the open fractions of no scene does nothing");
    UI_SceneSet(&good);
    UI_SceneSetOpen(0.1f, 0.1f);
    t = fresh();
    check(UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2,
          "a scene that is not animated ignores the open fractions");
    /* The input bridge: a two button question driven by directions, accept, back and the pointer. */
    static const MwuiNode answers[] = {{.kind = MWUI_BUTTON, .id = 986, .text_key = "notice.line0"},
                                       {.kind = MWUI_BUTTON, .id = 987, .text_key = "notice.line1"}};
    static const MwuiNode question = {.kind = MWUI_PANEL, .min_w = 120.0f, MWUI_CHILDREN(answers)};
    MwuiAction action;
    UI_SceneClear();
    check(!UI_SceneInput(MWUI_IN_DOWN, 0, 0, &action) && action.kind == MWUI_ACT_NONE &&
              UI_SceneFocus() == 0,
          "with no scene up an input is refused and nothing has focus");
    UI_Scene ask = good;
    ask.root = &question;
    check(UI_SceneSet(&ask), "a question scene is set");
    check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 986 &&
              UI_SceneFocus() == 986,
          "the first input finds the first button focused");
    check(UI_SceneInput(MWUI_IN_DOWN, 0, 0, &action) && action.kind == MWUI_ACT_FOCUS && action.id == 987 &&
              UI_SceneFocus() == 987,
          "down moves the engine's focus to the second button");
    t = fresh();
    const bool emitted = UI_SceneEmit(draw, 1920, 1080, take, &t, &skipped);
    check(emitted && t.draws >= 3,
          "the next frame draws the panel, the focused button's skin and the words");
    check(UI_SceneInput(MWUI_IN_BACK, 0, 0, &action) && action.kind == MWUI_ACT_BACK, "back is answered");
    float px = 1.0f, py = 1.0f;
    check(UI_SceneInput(MWUI_IN_POINTER_PRESS, px, py, &action) && action.kind == MWUI_ACT_NONE,
          "a press away from every button does nothing");
    UI_Scene hidden = ask;
    hidden.animated = true;
    hidden.open_x = 0.0f;
    hidden.open_y = 0.05f;
    UI_SceneSet(&hidden);
    check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 986,
          "a panel still opening takes input as one at full size does");
    /* The pointer as window fractions: the middle of the first button, found by a press at fractions that hit it. */
    UI_SceneSet(&ask);
    bool pressed = false;
    for (int step = 1; step < 100 && !pressed; ++step)
        pressed = UI_SceneInputAt(MWUI_IN_POINTER_PRESS, 0.5f, (float)step / 100.0f, &action) &&
                  action.kind == MWUI_ACT_ACTIVATE;
    check(pressed && (action.id == 986 || action.id == 987), "a press at window fractions finds a button down the middle");
    UI_SceneInputAt(MWUI_IN_POINTER_MOVE, 0.5f, 0.5f, NULL); /* a missing output is allowed */
    UI_SceneClear();
    t = fresh();
    check(UI_SceneEmit(draw, 320, 240, take, &t, &skipped) && t.draws == 0 && !UI_SceneActive(),
          "a cleared scene draws nothing");
    UI_SceneClose(draw);
    UI_SceneClose(NULL);
}

static float g_level = 0.5f;

static float level_of(void *user, int id) {
    (void)user;
    return id == 22 ? g_level : 0.0f;
}

static const char *row_words(void *user, const char *key) {
    (void)user;
    return strcmp(key, "other") == 0 ? NULL : "A";
}

/* A page of a choice, a slider and a button: each row is a button skin, a slider adds its track and the fill its level says,
 * a row that holds a value draws its caption and its value, and a slider with no fill at level zero draws one less. */
static void rows_with_values(void) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_CHOICE, .id = 21, .text_key = "mode", .value_key = "mode.value"},
        {.kind = MWUI_SLIDER, .id = 22, .text_key = "volume", .value_key = "volume.value"},
        {.kind = MWUI_BUTTON, .id = 23, .text_key = "back"},
    };
    static const MwuiNode page = {.kind = MWUI_PANEL, .min_w = 200.0f, MWUI_CHILDREN(rows)};
    UI_Scene scene = {.root = &page, .theme = mwui_theme_shared(), .design_w = 320, .design_h = 240,
                         .language = LANGUAGE, .skin_pixels = skin_source, .text = row_words, .level = level_of};
    UI_SceneDraw *draw = UI_SceneOpen();
    int skipped = -1;
    Taken half = fresh(), none = fresh(), plain = fresh();
    UI_SceneClear();
    check(UI_SceneSet(&scene), "a page of value rows is set");
    g_level = 0.5f;
    check(UI_SceneEmit(draw, 1920, 1080, take, &half, &skipped) && skipped == 0,
          "the page is emitted with every word found");
    /* the panel, three rows, the track and the fill of the slider, and the glyphs of five words */
    check(half.draws >= 1 + 3 + 2 + 1, "the panel, the three rows, the slider's track and fill and the words are drawn");
    g_level = 0.0f;
    check(UI_SceneEmit(draw, 1920, 1080, take, &none, &skipped), "a slider at level zero is emitted");
    check(none.draws == half.draws - 1, "a slider at level zero draws no fill");
    scene.level = NULL;
    UI_SceneSet(&scene);
    check(UI_SceneEmit(draw, 1920, 1080, take, &plain, &skipped) && plain.draws == none.draws - 1,
          "a scene with no level callback draws no track either");
    check(half.min_x >= 0.0f && half.max_x <= 1920.0f && half.min_y >= 0.0f && half.max_y <= 1080.0f,
          "the value rows stay inside the target");
    UI_SceneClear();
    UI_SceneClose(draw);
}

static void menu_surfaces(void) {
    UI_SceneDraw *draw = UI_SceneOpen();
    for (int width = 1920; width <= 2560; width += 640) {
        const float w = (float)width;
        MenuLayout layout;
        check(UI_LayoutSolve(&layout, SCREEN_CONTAINER_THREE_COLUMN, w, 1080), "character layout");
        float uv[2];
        check(UI_GlassTiles(&layout, 150, uv) && uv[0] < -1 && uv[1] > 2 &&
                  near((uv[1] - uv[0]) * 150, layout.glass_fill[2] - layout.glass_fill[0]),
              "partial cells fill both sides without stretching");
        float strip[4] = {118, 20, 202, 28};
        check(UI_LayoutPlace2d(&layout, MENU_ROLE_GLASS_PANEL, false, 320, 240, strip, NULL) &&
                  near(strip[0], layout.glass_fill[0]) && near(strip[2], layout.glass_fill[2]), "strip meets both rails");
        UI_Layers layers = {UI_BACKDROP_SCANLINES, UI_LAYER_OVER, {0}};
        Taken t = fresh();
        int skipped = 0;
        check(UI_LayersEmit(draw, &layers, w, 1080, take, &t, &skipped) && !skipped && t.draws == 1 &&
                  near(t.min_x, 0) && near(t.max_x, w) && near(t.min_y, 0) && near(t.max_y, 1080),
              "scanline vertices cover the target");
        check(UI_LayoutSolve(&layout, SCREEN_CONTAINER_NINE_PAGE, w, 1080), "Pak layout");
        float bar[4] = {1, 90, 160, 120}, src[4] = {0, 0, 159, 30};
        check(UI_LayoutPlace2d(&layout, MENU_ROLE_NONE, false, 320, 240, bar, src) &&
                  near(bar[0], 0) && near(src[0], 1), "left rail reaches the edge without sampling its shadow");
    }
    UI_SceneClose(draw);
    check(UI_PakWellStrip((float[4]){116, 59, 127, 177}) && UI_PakWellStrip((float[4]){127, 70, 195, 80}) &&
              !UI_PakWellStrip((float[4]){140, 70, 148, 80}), "replace side and horizontal strips but keep glyphs");
    RailPatch trial, pause;
    check(rail_empty_bay(RAIL_OWNER_TRIAL_CATALOG, &trial) && rail_empty_bay(RAIL_OWNER_PAUSE_BAY, &pause) &&
              trial.kind == pause.kind && trial.rail == pause.rail && near(trial.rect[0], pause.rect[0]) &&
              near(trial.rect[1], pause.rect[1]) && near(trial.rect[2], pause.rect[2]) && near(trial.rect[3], pause.rect[3]),
          "shared empty weapon bay");
    for (unsigned players = 1; players <= 4; ++players) {
        RailPatch p[RAIL_CHARACTER_PATCH_MAX];
        const int n = rail_character_patches((1u << players) - 1u, p);
        unsigned blank = 0, trim = 0;
        for (int i = 0; i < n; ++i) {
            blank += p[i].kind == RAIL_PATCH_BLANK;
            trim += p[i].kind == RAIL_PATCH_TRIM;
        }
        check(blank == 4u - players && trim == players * 4u, "only active bays keep their portraits");
    }
}

int main(void) {
    menu_surfaces();
    layout();
    text_from_the_cache();
    skin_pixels();
    scene();
    rows_with_values();
    return failures ? 1 : 0;
}
