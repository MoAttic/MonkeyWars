/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The drop down console overlay (render/native_console.h): the half screen 9 slice on 4:3, 16:9 and 21:9, the slide open and
 * closed, and the draws it hands the present. */
#include "render/native_console.h"
#include "render/native_font.h"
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

static const float k_aspect = 183.0f / 22.0f;

static void geometry(float w, float h, const char *name) {
    char what[96];
    N64cConsoleLayout open, shut, mid;
    snprintf(what, sizeof what, "%s: the layout is made", name);
    check(n64c_native_console_layout(w, h, 1.0f, k_aspect, &open), what);
    n64c_native_console_layout(w, h, 0.0f, k_aspect, &shut);
    n64c_native_console_layout(w, h, 0.5f, k_aspect, &mid);

    snprintf(what, sizeof what, "%s: open, the panel is the full width and half the height", name);
    check(near(open.panel.x0, 0.0f) && near(open.panel.x1, w) && near(open.panel.y0, 0.0f) &&
              near(open.panel.y1, h * 0.5f),
          what);

    /* The nine cells tile the panel with no gap and no overlap. */
    int tiled = 1;
    float area = 0.0f;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            const N64cConsoleRect *cell = &open.slice[r * 3 + c];
            area += (cell->x1 - cell->x0) * (cell->y1 - cell->y0);
            if (c < 2 && cell->x1 != open.slice[r * 3 + c + 1].x0)
                tiled = 0;
            if (r < 2 && cell->y1 != open.slice[(r + 1) * 3 + c].y0)
                tiled = 0;
            if (cell->x1 <= cell->x0 || cell->y1 <= cell->y0)
                tiled = 0;
        }
    snprintf(what, sizeof what, "%s: the nine cells meet edge to edge", name);
    check(tiled && fabsf(area - w * h * 0.5f) < w * h * 1e-4f && open.slice[0].x0 == open.panel.x0 && open.slice[8].x1 == open.panel.x1 &&
              open.slice[0].y0 == open.panel.y0 && open.slice[8].y1 == open.panel.y1,
          what);

    snprintf(what, sizeof what, "%s: the corners are square bars of one row", name);
    check(near(open.slice[0].x1 - open.slice[0].x0, open.edge) && near(open.slice[0].y1 - open.slice[0].y0, open.edge) &&
              near(open.edge, open.row_height),
          what);

    snprintf(what, sizeof what, "%s: the pull tab is centred under the bottom bar", name);
    check(near((open.tab.x0 + open.tab.x1) * 0.5f, w * 0.5f) && near(open.tab.y0, open.panel.y1) &&
              near(open.tab.y1 - open.tab.y0, open.edge) && open.tab.x0 >= 0.0f && open.tab.x1 <= w,
          what);

    snprintf(what, sizeof what, "%s: the text lies inside the four bars and holds the rows and the prompt", name);
    check(open.text.x0 >= open.edge && open.text.x1 <= w - open.edge && near(open.text.y0, open.edge) &&
              near(open.text.y1, h * 0.5f - open.edge) &&
              near((open.text.y1 - open.text.y0) / open.row_height, (float)(N64C_CONSOLE_ROWS + 1)),
          what);

    snprintf(what, sizeof what, "%s: closed, the panel and its tab are above the target", name);
    check(near(shut.panel.y1, -shut.edge) && shut.tab.y1 <= 0.001f, what);

    snprintf(what, sizeof what, "%s: half way, the panel is partly down and keeps its size", name);
    check(mid.panel.y1 > 0.0f && mid.panel.y1 < open.panel.y1 && near(mid.panel.y1 - mid.panel.y0, h * 0.5f), what);
}

static int draws;

static bool sink(void *user, R_NativeDraw *draw) {
    (void)user;
    ++draws;
    R_NativeDrawFree(draw);
    return true;
}

static bool refusing_sink(void *user, R_NativeDraw *draw) {
    (void)user;
    R_NativeDrawFree(draw);
    return false;
}

static uint8_t *strip(unsigned index, int *width, int *height) {
    if (index != N64C_CONSOLE_TEXTURE_LEFT && index != N64C_CONSOLE_TEXTURE_RIGHT)
        return NULL;
    *width = 22;
    *height = 183;
    uint8_t *rgba = malloc((size_t)22 * 183 * 4);
    if (rgba)
        for (size_t i = 0; i < (size_t)22 * 183; ++i) {
            rgba[i * 4] = (uint8_t)(index == N64C_CONSOLE_TEXTURE_LEFT ? 200 : 180);
            rgba[i * 4 + 1] = 120;
            rgba[i * 4 + 2] = 30;
            rgba[i * 4 + 3] = (i % 22) < 18 ? 255 : 0;
        }
    return rgba;
}

int main(void) {
    geometry(1024.0f, 768.0f, "4:3");
    geometry(1920.0f, 1080.0f, "16:9");
    geometry(2560.0f, 1080.0f, "21:9");

    N64cConsoleLayout wide, normal;
    n64c_native_console_layout(1920.0f, 1080.0f, 1.0f, k_aspect, &normal);
    n64c_native_console_layout(2560.0f, 1080.0f, 1.0f, k_aspect, &wide);
    check(near(wide.edge, normal.edge) && near(wide.row_height, normal.row_height) &&
              near(wide.tab.x1 - wide.tab.x0, normal.tab.x1 - normal.tab.x0),
          "the bars and the tab depend on the height alone, so the aspect only widens the panel");
    check(!n64c_native_console_layout(0.0f, 1080.0f, 1.0f, k_aspect, &wide) &&
              !n64c_native_console_layout(1920.0f, 0.0f, 1.0f, k_aspect, &wide) &&
              !n64c_native_console_layout(1920.0f, 1080.0f, 1.0f, 0.5f, &wide) &&
              !n64c_native_console_layout(1920.0f, 1080.0f, 1.0f, k_aspect, NULL),
          "a target with no size, a strip shorter than wide or no result is refused");

    /* The slide. */
    const double slide = n64c_native_console_slide_seconds();
    check(slide > 0.0, "a slide takes time");
    check(n64c_native_console_step(0.0f, true, slide * 0.5) == 0.5f, "open moves up at a steady rate");
    check(n64c_native_console_step(0.0f, true, slide * 10.0) == 1.0f, "and stops at fully open");
    check(n64c_native_console_step(1.0f, false, slide * 0.25) == 0.75f, "closed moves down");
    check(n64c_native_console_step(0.25f, false, slide * 10.0) == 0.0f, "and stops at closed");
    check(n64c_native_console_ease(0.0f) == 0.0f && n64c_native_console_ease(1.0f) == 1.0f &&
              near(n64c_native_console_ease(0.5f), 0.5f) && n64c_native_console_ease(0.25f) < 0.25f &&
              n64c_native_console_ease(-3.0f) == 0.0f && n64c_native_console_ease(3.0f) == 1.0f,
          "the ease runs 0 to 1 and slows at the ends");

    /* The font cache: the console asks for what it lacks only while it is wanted. */
    char missing[96];
    check(!n64c_native_console_wanted() && n64c_native_console_missing_glyphs(0, missing, sizeof missing) == 0,
          "a closed console asks for no glyphs");
    n64c_native_console_set(true, "AB\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n]A_");
    check(n64c_native_console_wanted(), "an open console is wanted");
    const size_t lacking = n64c_native_console_missing_glyphs(0, missing, sizeof missing);
    check(lacking == 0x5f - 0x21 + 1 && missing[0] == '!' && missing[lacking - 1] == '_',
          "an empty font cache lacks every glyph of the range");
    const uint8_t texels[8] = {0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f};
    for (unsigned code = 0x21; code <= 0x5f; ++code)
        n64c_native_font_remember(0, code, texels, 4, 4);
    check(n64c_native_console_missing_glyphs(0, missing, sizeof missing) == 0, "a whole cache lacks none");
    check(n64c_native_console_missing_glyphs(1, missing, sizeof missing) == lacking, "the cache is per language");
    n64c_native_console_missing_glyphs(0, missing, sizeof missing);

    /* The draws. */
    n64c_native_console_texture_source = NULL;
    N64cNativeConsole *console = n64c_native_console_open();
    check(console != NULL, "the console opens");
    check(!n64c_native_console_emit(NULL, 100.0f, 100.0f, 0.0, sink, NULL) &&
              !n64c_native_console_emit(console, 100.0f, 100.0f, 0.0, NULL, NULL),
          "no console or no sink is refused");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, 0.0, sink, NULL) && draws == 0,
          "the first frame of an open console has not slid in yet");
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 0.5, sink, NULL) && draws == 0,
          "without the ROM images there is no console to draw");
    n64c_native_console_texture_source = strip;
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 0.75, sink, NULL), "a sliding frame is drawn");
    const int sliding = draws;
    check(sliding >= 5, "a frame draws the glass, both rails and the two bars");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 4.0, sink, NULL), "the open frame is drawn");
    check(draws == 5 + 4, "five skin draws and one text draw for each of A, B, ] and the caret");
    check(n64c_native_console_columns() > 0 && n64c_native_console_columns() < 200, "the row width is reported");
    check(!n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 5.0, refusing_sink, NULL),
          "a sink that refuses fails the frame");

    n64c_native_console_set(false, NULL);
    check(n64c_native_console_wanted(), "a closing console is still wanted while it slides away");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 5.5, sink, NULL) && draws > 5,
          "it keeps its text while it slides away");
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 20.0, sink, NULL), "the last frame of the slide");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 21.0, sink, NULL) && draws == 0 &&
              !n64c_native_console_wanted(),
          "closed and slid away it draws nothing and is no longer wanted");
    n64c_native_console_close(console);

    if (failures)
        return EXIT_FAILURE;
    puts("native console ok");
    return EXIT_SUCCESS;
}
