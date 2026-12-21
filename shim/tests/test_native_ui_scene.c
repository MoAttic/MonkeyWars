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

static void skin_pixels(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t rgba[68 * 64 * 4];
    const MwuiSkinSpec *panel = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
    const size_t bytes = (size_t)panel->width * (size_t)panel->height * 4u;
    check(mwui_skin_pixels(theme, MWUI_SKIN_PANEL, rgba, sizeof rgba) == bytes, "a skin writes its theme sized texels");
    check(rgba[3] > 0 && rgba[(size_t)(panel->width / 2) * 4u + (size_t)(panel->height / 2) * (size_t)panel->width * 4u + 3u] > 0,
          "the rim and the body of a panel have opacity");
    check(rgba[0] == (uint8_t)((theme->color[MWUI_COLOR_RIM] >> 16) & 0xFF), "the rim takes the theme's rim color");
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
    n64c_native_ui_scene_clear();
    t = fresh();
    check(n64c_native_ui_scene_emit(draw, 320, 240, take, &t, &skipped) && t.draws == 0 && !n64c_native_ui_scene_active(),
          "a cleared scene draws nothing");
    n64c_native_ui_scene_close(draw);
    n64c_native_ui_scene_close(NULL);
}

int main(void) {
    layout();
    text_from_the_cache();
    skin_pixels();
    scene();
    return failures ? 1 : 0;
}
