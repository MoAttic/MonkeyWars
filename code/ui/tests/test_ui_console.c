/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_console.c
 * @brief The console view over a real MoTech console and a recording renderer table.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../ui_assets.h"
#include "../ui_console.h"
#include "ui_test_pack.h"

enum { CELL_W = 4, CELL_H = 8 };

/**
 * Defines a renderer callback that has no effect and succeeds.
 * The parameter types follow the callback; they are unnamed.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

typedef struct Count {
    int slices, text;
} Count;

OK_CALLBACK(ok_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(ok_clear, void *, MoTechColor);
OK_CALLBACK(ok_view, void *, MoTechViewport);
OK_CALLBACK(ok_cam, void *, const MoTechCamera *);
/**
 * Counts a text quad when its source is one font cell.
 * @param s the s
 * @param q the q
 * @return the value
 */
static int count_quad(void *s, const MoTechQuad *q)
{
    Count *c = s;
    if (q->src.w == (float)CELL_W)
        ++c->text;
    return MOTECH_OK;
}
/**
 * Counts one 9 slice draw.
 * @param s the s
 * @param q the q
 * @return the value
 */
static int count_slice(void *s, const MoTech9Slice *q)
{
    (void)q;
    ++((Count *)s)->slices;
    return MOTECH_OK;
}
OK_CALLBACK(ok_mesh, void *, const MoTechMesh *);
OK_CALLBACK(ok_end, void *);
OK_CALLBACK(ok_reload, void *);
/**
 * Answers a readback with success.
 * @param s the s
 * @param o the o
 * @param c the c
 * @param w the w
 * @param h the h
 * @return the value
 */
static int ok_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)s; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/**
 * Runs the console view checks over a real MoTech console.
 * @return MOTECH_OK or a negative MoTechStatus
 */
int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px[i]};
    }
    static uint8_t rock_px[4], inset_px[4];
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, rock_px}, {1, 1, inset_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");

    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    Count count = {0, 0};
    const MoTechRendererApi api = {&count, ok_begin, ok_clear, ok_view, ok_cam, count_quad, count_slice, ok_mesh, ok_end,
                                   ok_read, ok_reload};
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 240) == MOTECH_OK && count.slices == 0 && count.text == 0,
               "a closed console draws nothing");
    motech_console_set_open(console, true);
    motech_console_print(console, "HELLO");
    motech_console_input_text(console, "ECHO");
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 240) == MOTECH_OK, "an open console draws");
    Test_Check(count.slices == 1, "the drawer is one 9 slice");
    /* the prompt "> ECHO_" has 6 visible glyphs besides blanks and the log line HELLO has 5 */
    Test_Check(count.text >= 5 + 6, "the log line and the prompt are drawn from the atlas");
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 0) == MOTECH_ERR_INVALID,
               "a console needs its design height");

    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    count = (Count){0, 0};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(UI_ConsoleEmit(assets, &api, console, bad[i], 480, 240) == MOTECH_ERR_INVALID &&
                       UI_ConsoleEmit(assets, &api, console, 640, bad[i], 240) == MOTECH_ERR_INVALID &&
                       UI_ConsoleEmit(assets, &api, console, 640, 480, bad[i]) == MOTECH_ERR_INVALID,
                   "a size that is no finite number above zero is refused");
    Test_Check(count.slices == 0 && count.text == 0, "a refused console draws nothing");

    /* Every matrix size draws the drawer, and the same words the same way twice. */
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        count = (Count){0, 0};
        Test_Check(UI_ConsoleEmit(assets, &api, console, w, h, 240) == MOTECH_OK && count.slices == 1,
                   test_matrix_sizes[i].label);
        const int text = count.text;
        count = (Count){0, 0};
        Test_Check(UI_ConsoleEmit(assets, &api, console, w, h, 240) == MOTECH_OK && count.text == text,
                   test_matrix_sizes[i].label);
    }
    count = (Count){0, 0};
    Test_Check(UI_ConsoleEmit(assets, &api, console, 4, 2000, 240) == MOTECH_OK && count.slices == 1 && count.text == 0,
               "a window with no room between the drawer's sides shows the drawer alone");

    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(px[i]);
    return 0;
}
