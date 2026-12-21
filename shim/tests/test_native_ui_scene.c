/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host text of a declarative menu (render/native_ui_text.h), the scene the game mod hands the engine
 * (render/native_ui_scene.h) and the pixels of the theme's skins (ui/mwui_skin.h). */
#include "render/native_font.h"
#include "render/native_ui_scene.h"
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

/* The game's font cache as the game fills it: every digit and capital but Q, each CELL by CELL texels. */
static void warm_font_cache(void) {
    uint8_t texels[CELL * CELL / 2];
    memset(texels, 0xFF, sizeof texels);
    for (unsigned code = '0'; code <= 'Z'; ++code) {
        if ((code > '9' && code < 'A') || code == 'Q')
            continue;
        n64c_native_font_remember(LANGUAGE, code, texels, CELL, CELL);
    }
}

typedef struct {
    int draws, vertices;
    float min_x, max_x, min_y, max_y;
} Taken;

static bool take(void *user, R_NativeDraw *draw) {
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
    R_NativeDrawFree(draw);
    return true;
}

static Taken fresh(void) { return (Taken){0, 0, 1e9f, -1e9f, 1e9f, -1e9f}; }

static void layout(void) {
    N64cUiTextRun run;
    const N64cUiTextBox box = {100, 50, 300, 62};
    check(n64c_native_ui_text_layout(5, box, CELL, CELL, true, &run), "a line lays out in a box");
    check(near(run.glyph_h, 12.0f * N64C_UI_TEXT_CAPITAL), "a capital takes its share of the box height");
    check(near(run.y0 + run.glyph_h * 0.5f, 56.0f), "the capital is centred in the box height");
    const float width = run.advance * 5.0f;
    check(near(run.x0, 100.0f + (200.0f - width) * 0.5f), "a centred line is centred across the box");
    N64cUiTextRun left;
    n64c_native_ui_text_layout(5, box, CELL, CELL, false, &left);
    check(near(left.x0, 100.0f), "a left line starts at the box's left edge");
    N64cUiTextRun right;
    n64c_native_ui_text_layout(5, box, CELL, CELL, N64C_UI_TEXT_RIGHT, &right);
    check(near(right.x0 + right.advance * 5.0f, 300.0f), "a right line ends at the box's right edge");
    N64cUiTextRun wide;
    check(n64c_native_ui_text_layout(500, box, CELL, CELL, true, &wide), "a long line lays out");
    check(near(wide.advance * 500.0f, 200.0f) && near(wide.x0, 100.0f) && wide.scale < run.scale,
          "a line wider than the box is shrunk evenly to fit it");
    check(!n64c_native_ui_text_layout(0, box, CELL, CELL, true, &run), "no characters is a refusal");
    check(!n64c_native_ui_text_layout(3, box, 0, CELL, true, &run) && !n64c_native_ui_text_layout(3, box, CELL, -1, true, &run),
          "a cell with no size is a refusal");
    check(!n64c_native_ui_text_layout(3, (N64cUiTextBox){10, 10, 10, 20}, CELL, CELL, true, &run) &&
              !n64c_native_ui_text_layout(3, box, CELL, CELL, true, NULL),
          "an empty box and no output are refusals");
}

static void text_from_the_cache(void) {
    int w = 0, h = 0, missing = 0;
    const float white[4] = {1, 1, 1, 1};
    const N64cUiTextBox box = {0, 0, 200, 12};
    Taken t = fresh();
    N64cUiText *text = n64c_native_ui_text_open();
    check(text != NULL, "the text cache opens");
    check(!n64c_native_ui_text_cell(LANGUAGE, &w, &h), "a cold font cache has no cell");
    check(n64c_native_ui_text_emit(text, "READY", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 0,
          "a cold font cache draws nothing and is no failure");
    warm_font_cache();
    check(n64c_native_ui_text_cell(LANGUAGE, &w, &h) && w == CELL && h == CELL, "a warm font cache gives its cell");
    t = fresh();
    check(n64c_native_ui_text_emit(text, "AB 12", box, true, white, LANGUAGE, 320, 240, take, &t, &missing), "a line is emitted");
    check(t.draws == 4 && t.vertices == 16 && missing == 0, "each distinct character is one draw and a space is blank");
    check(t.min_x >= 0.0f && t.max_x <= 200.0f && t.min_y >= 0.0f && t.max_y <= 12.0f, "the line stays inside its box");
    check(near((t.min_x + t.max_x) * 0.5f, 100.0f), "the line is centred in its box");
    t = fresh();
    check(n64c_native_ui_text_emit(text, "aab", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) &&
              t.draws == 2 && t.vertices == 12,
          "lower case is drawn as capitals and a repeated letter shares one draw");
    t = fresh();
    check(n64c_native_ui_text_emit(text, "Q QUIT", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && missing == 2,
          "the letter the cache lacks is counted as missing for each place it stands");
    t = fresh();
    check(n64c_native_ui_text_emit(text, "A.", box, false, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 2 &&
              missing == 0,
          "punctuation is drawn from the console's strokes");
    t = fresh();
    check(n64c_native_ui_text_emit(text, "", box, true, white, LANGUAGE, 320, 240, take, &t, &missing) && t.draws == 0,
          "an empty line draws nothing");
    check(!n64c_native_ui_text_emit(NULL, "A", box, true, white, LANGUAGE, 320, 240, take, &t, NULL) &&
              !n64c_native_ui_text_emit(text, NULL, box, true, white, LANGUAGE, 320, 240, take, &t, NULL) &&
              !n64c_native_ui_text_emit(text, "A", box, true, NULL, LANGUAGE, 320, 240, take, &t, NULL) &&
              !n64c_native_ui_text_emit(text, "A", box, true, white, LANGUAGE, 320, 240, NULL, &t, NULL) &&
              !n64c_native_ui_text_emit(text, "A", box, true, white, LANGUAGE, 0, 240, take, &t, NULL),
          "missing arguments are refusals");
    n64c_native_ui_text_close(text);
    n64c_native_ui_text_close(NULL);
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

static void skin_pixels(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t rgba[72 * 72 * 4];
    const MwuiSkinSpec *panel = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
    const size_t bytes = (size_t)panel->width * (size_t)panel->height * 4u;
    check(mwui_skin_pixels(theme, MWUI_SKIN_PANEL, rgba, sizeof rgba) == bytes, "a skin writes its theme sized texels");
    /* The metallic frame, rule by rule (the Artist's MonkeyWars 1.1 spec). */
    check(texel(rgba, 72, 0, 36, 110, 114, 120, 255), "rule 1: the outer bevel's left is the highlight 6E7278");
    check(texel(rgba, 72, 71, 36, 27, 29, 32, 255), "rule 1: the outer bevel's right is the shadow 1B1D20");
    check(texel(rgba, 72, 36, 0, 110, 114, 120, 255) && texel(rgba, 72, 36, 71, 27, 29, 32, 255),
          "rule 1: the top is the highlight and the bottom the shadow");
    check(texel(rgba, 72, 0, 0, 0, 0, 0, 0) && texel(rgba, 72, 1, 1, 0, 0, 0, 0) && texel(rgba, 72, 71, 71, 0, 0, 0, 0),
          "rule 2: a corner is chamfered at its outer point");
    check(texel(rgba, 72, 5, 5, 74, 77, 82, 255) && texel(rgba, 72, 66, 66, 74, 77, 82, 255), "rule 2: a corner is brushed gunmetal 4A4D52");
    check(texel(rgba, 72, 16, 17, 137, 119, 78, 255), "rule 2: a corner holds the amber notch C8A24A at 50 percent");
    check(texel(rgba, 72, 8, 8, 35, 38, 42, 255) && texel(rgba, 72, 9, 9, 35, 38, 42, 255) && texel(rgba, 72, 62, 62, 35, 38, 42, 255),
          "rule 2: a corner holds a 2 texel rivet 23262A");
    check(texel(rgba, 72, 6, 36, 68, 72, 77, 255), "rule 3: an edge is a smooth gradient from 5C6066 toward 27292D");
    check(texel(rgba, 72, 36, 6, 68, 72, 77, 255), "rule 3: the top edge takes the same gradient and no rib");
    int ribs = 0;
    for (int d = 3; d < 16; ++d) {
        const uint8_t *a = &rgba[((size_t)36 * 72 + (size_t)d) * 4u], *b = &rgba[((size_t)36 * 72 + (size_t)d + 1u) * 4u];
        ribs += a[0] < b[0] || a[1] < b[1] || a[2] < b[2];
    }
    check(ribs == 0, "rule 3: the edge only darkens inward, so stretching it shows no rib");
    check(texel(rgba, 72, 17, 36, 177, 137, 56, 255), "rule 4: the hairline D4A13B at 80 percent lies between frame and bay");
    check(texel(rgba, 72, 36, 36, 14, 16, 21, 230), "rule 5: the glass is 0E1015 at 90 percent");
    check(texel(rgba, 72, 36, 38, 11, 13, 17, 230), "rule 5: a scanline darkens the glass by 18 percent");
    /* The owner's review of the cartridge panels (card U-YYIMWIMNtv): a stretched interior shows vertical stripes, an outer
     * corner throws a stray shadow, and scanlines stop at the 4:3 frame. The frame has none of them: every row of the bay is
     * the same across its width, the ring is opaque or clear and never a half shadow, and the scanlines run the whole bay. */
    int stripes = 0, shadow = 0;
    for (int y = 18; y < 54; ++y)
        for (int x = 19; x < 54; ++x)
            stripes += memcmp(&rgba[((size_t)y * 72 + (size_t)x) * 4u], &rgba[((size_t)y * 72 + 18u) * 4u], 4) != 0;
    for (int y = 0; y < 72; ++y)
        for (int x = 0; x < 72; ++x) {
            const int ring = x < 18 || x >= 54 || y < 18 || y >= 54;
            const uint8_t a = rgba[((size_t)y * 72 + (size_t)x) * 4u + 3u];
            shadow += ring && a != 0 && a != 255;
        }
    check(stripes == 0, "the bay of the frame has no vertical stripes: each row is the same across its width");
    check(shadow == 0, "the frame's ring is opaque or clear at every texel, so no corner throws a stray shadow");
    check(texel(rgba, 72, 36, 36, 14, 16, 21, 230) && texel(rgba, 72, 36, 38, 11, 13, 17, 230) &&
              texel(rgba, 72, 36, 52, 14, 16, 21, 230) && texel(rgba, 72, 36, 51, 11, 13, 17, 230),
          "the scanlines run from the top of the bay to its bottom, and never stop short of the frame");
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
    const N64cUiScene good = {.root = &root, .theme = mwui_theme_shared(), .design_w = 320, .design_h = 240,
                              .language = LANGUAGE, .skin_pixels = skin_source, .text = words};
    N64cUiScene bad = good;
    n64c_native_ui_scene_clear();
    check(!n64c_native_ui_scene_active(), "no scene is up at the start");
    bad.root = NULL;
    check(!n64c_native_ui_scene_set(&bad), "a scene with no tree is a refusal");
    bad = good;
    bad.theme = NULL;
    check(!n64c_native_ui_scene_set(&bad), "a scene with no theme is a refusal");
    bad = good;
    bad.skin_pixels = NULL;
    check(!n64c_native_ui_scene_set(&bad), "a scene with no skin source is a refusal");
    bad = good;
    bad.text = NULL;
    check(!n64c_native_ui_scene_set(&bad), "a scene with no words is a refusal");
    bad = good;
    bad.design_h = 0;
    check(!n64c_native_ui_scene_set(&bad) && !n64c_native_ui_scene_set(NULL) && !n64c_native_ui_scene_active(),
          "a scene with no design size and no scene are refusals");

    N64cUiSceneDraw *draw = n64c_native_ui_scene_open();
    check(draw != NULL, "the scene draw opens");
    Taken t = fresh();
    int skipped = -1;
    check(n64c_native_ui_scene_emit(draw, 320, 240, take, &t, &skipped) && t.draws == 0 && skipped == 0,
          "no scene draws nothing");
    check(n64c_native_ui_scene_set(&good) && n64c_native_ui_scene_active(), "a good scene is set");
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped), "the scene is emitted");
    /* The panel's one draw, the glyph draws of "READY 1" (R E A D Y 1) and "GO" (G O), one line with no words. */
    check(t.draws == 1 + 6 + 2 && skipped == 0, "the panel and the glyphs of the first two lines are drawn");
    check(near((t.min_x + t.max_x) * 0.5f, 960.0f) && near((t.min_y + t.max_y) * 0.5f, 540.0f),
          "the scene is centred in the target");
    check(t.min_x >= 0.0f && t.max_x <= 1920.0f && t.min_y >= 0.0f && t.max_y <= 1080.0f, "the scene stays in the target");
    root = mwui_screen_notice(3);
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 450, 1600, take, &t, &skipped) && skipped == 1,
          "a line with no words is counted as skipped and not drawn");
    check(t.min_x >= 0.0f && t.max_x <= 450.0f, "a tall narrow target keeps the scene inside it");
    check(!n64c_native_ui_scene_emit(NULL, 320, 240, take, &t, NULL) && !n64c_native_ui_scene_emit(draw, 320, 240, NULL, &t, NULL) &&
              !n64c_native_ui_scene_emit(draw, 0, 240, take, &t, NULL),
          "missing arguments are refusals");
    /* An animated scene: no extent draws nothing, a part open draws the frame alone, full size draws its words as well. */
    root = mwui_screen_notice(2);
    N64cUiScene moving = good;
    moving.animated = true;
    moving.open_x = 0.0f;
    moving.open_y = 0.05f;
    check(n64c_native_ui_scene_set(&moving), "an animated scene is set");
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 0, "a panel with no width draws nothing");
    n64c_native_ui_scene_set_open(0.5f, 0.5f);
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 && skipped == 0,
          "a half open panel draws its frame and no words");
    const float half_w = t.max_x - t.min_x;
    n64c_native_ui_scene_set_open(1.0f, 1.0f);
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2, "a panel at full size draws its words too");
    check(near((t.max_x - t.min_x), 2.0f * half_w), "the open fractions scale the panel about its centre");
    n64c_native_ui_scene_set_open(1.0f, 1.2f);
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2, "the overshoot tick keeps the words up");
    n64c_native_ui_scene_clear();
    n64c_native_ui_scene_set_open(0.5f, 0.5f);
    check(!n64c_native_ui_scene_active(), "setting the open fractions of no scene does nothing");
    n64c_native_ui_scene_set(&good);
    n64c_native_ui_scene_set_open(0.1f, 0.1f);
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped) && t.draws == 1 + 6 + 2,
          "a scene that is not animated ignores the open fractions");
    /* The input bridge: a two button question driven by directions, accept, back and the pointer. */
    static const MwuiNode answers[] = {{.kind = MWUI_BUTTON, .id = 986, .text_key = "notice.line0"},
                                       {.kind = MWUI_BUTTON, .id = 987, .text_key = "notice.line1"}};
    static const MwuiNode question = {.kind = MWUI_PANEL, .min_w = 120.0f, MWUI_CHILDREN(answers)};
    MwuiAction action;
    n64c_native_ui_scene_clear();
    check(!n64c_native_ui_scene_input(MWUI_IN_DOWN, 0, 0, &action) && action.kind == MWUI_ACT_NONE &&
              n64c_native_ui_scene_focus() == 0,
          "with no scene up an input is refused and nothing has focus");
    N64cUiScene ask = good;
    ask.root = &question;
    check(n64c_native_ui_scene_set(&ask), "a question scene is set");
    check(n64c_native_ui_scene_input(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 986 &&
              n64c_native_ui_scene_focus() == 986,
          "the first input finds the first button focused");
    check(n64c_native_ui_scene_input(MWUI_IN_DOWN, 0, 0, &action) && action.kind == MWUI_ACT_FOCUS && action.id == 987 &&
              n64c_native_ui_scene_focus() == 987,
          "down moves the engine's focus to the second button");
    t = fresh();
    const bool emitted = n64c_native_ui_scene_emit(draw, 1920, 1080, take, &t, &skipped);
    check(emitted && t.draws >= 3,
          "the next frame draws the panel, the focused button's skin and the words");
    check(n64c_native_ui_scene_input(MWUI_IN_BACK, 0, 0, &action) && action.kind == MWUI_ACT_BACK, "back is answered");
    float px = 1.0f, py = 1.0f;
    check(n64c_native_ui_scene_input(MWUI_IN_POINTER_PRESS, px, py, &action) && action.kind == MWUI_ACT_NONE,
          "a press away from every button does nothing");
    N64cUiScene hidden = ask;
    hidden.animated = true;
    hidden.open_x = 0.0f;
    hidden.open_y = 0.05f;
    n64c_native_ui_scene_set(&hidden);
    check(n64c_native_ui_scene_input(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 986,
          "a panel still opening takes input as one at full size does");
    /* The pointer as window fractions: the middle of the first button, found by a press at fractions that hit it. */
    n64c_native_ui_scene_set(&ask);
    bool pressed = false;
    for (int step = 1; step < 100 && !pressed; ++step)
        pressed = n64c_native_ui_scene_input_at(MWUI_IN_POINTER_PRESS, 0.5f, (float)step / 100.0f, &action) &&
                  action.kind == MWUI_ACT_ACTIVATE;
    check(pressed && (action.id == 986 || action.id == 987), "a press at window fractions finds a button down the middle");
    n64c_native_ui_scene_input_at(MWUI_IN_POINTER_MOVE, 0.5f, 0.5f, NULL); /* a missing output is allowed */
    n64c_native_ui_scene_clear();
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 320, 240, take, &t, &skipped) && t.draws == 0 && !n64c_native_ui_scene_active(),
          "a cleared scene draws nothing");
    n64c_native_ui_scene_close(draw);
    n64c_native_ui_scene_close(NULL);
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
    N64cUiScene scene = {.root = &page, .theme = mwui_theme_shared(), .design_w = 320, .design_h = 240,
                         .language = LANGUAGE, .skin_pixels = skin_source, .text = row_words, .level = level_of};
    N64cUiSceneDraw *draw = n64c_native_ui_scene_open();
    int skipped = -1;
    Taken half = fresh(), none = fresh(), plain = fresh();
    n64c_native_ui_scene_clear();
    check(n64c_native_ui_scene_set(&scene), "a page of value rows is set");
    g_level = 0.5f;
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &half, &skipped) && skipped == 0,
          "the page is emitted with every word found");
    /* the panel, three rows, the track and the fill of the slider, and the glyphs of five words */
    check(half.draws >= 1 + 3 + 2 + 1, "the panel, the three rows, the slider's track and fill and the words are drawn");
    g_level = 0.0f;
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &none, &skipped), "a slider at level zero is emitted");
    check(none.draws == half.draws - 1, "a slider at level zero draws no fill");
    scene.level = NULL;
    n64c_native_ui_scene_set(&scene);
    check(n64c_native_ui_scene_emit(draw, 1920, 1080, take, &plain, &skipped) && plain.draws == none.draws - 1,
          "a scene with no level callback draws no track either");
    check(half.min_x >= 0.0f && half.max_x <= 1920.0f && half.min_y >= 0.0f && half.max_y <= 1080.0f,
          "the value rows stay inside the target");
    n64c_native_ui_scene_clear();
    n64c_native_ui_scene_close(draw);
}

int main(void) {
    layout();
    text_from_the_cache();
    skin_pixels();
    scene();
    rows_with_values();
    return failures ? 1 : 0;
}
