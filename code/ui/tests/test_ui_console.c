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
    int slices, text, plain;
    MoTechRect fill; /* the last flat quad, which is the caret */
    MoTechColor caret, words; /* the colors of the last flat and the last text quad */
    MoTechRect src[8]; /* the font cells of the first text quads */
    MoTechRect bar[2]; /* the first two flat quads: the track and the thumb of the scroll bar */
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
    if (q->image && q->src.w == (float)CELL_W) {
        if (c->text < 8)
            c->src[c->text] = q->src;
        ++c->text;
        c->words = q->color;
    }
    if (!q->image) {
        if (c->plain < 2)
            c->bar[c->plain] = q->dst;
        ++c->plain;
        c->fill = q->dst;
        c->caret = q->color;
    }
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
 * Draws the console at 640 by 480 after fitting it and answers what was drawn.
 * @param assets the assets
 * @param api the renderer table over count
 * @param console the console
 * @param count the counters of the table
 * @return what one frame drew
 */
static Count draw(const UI_Assets *assets, const MoTechRendererApi *api, MoTechConsole *console, Count *count)
{
    *count = (Count){0};
    Test_Check(UI_ConsoleFit(assets, console, 640, 480, 240) == MOTECH_OK, "the console fits its view");
    Test_Check(UI_ConsoleEmit(assets, api, console, 640, 480, 240) == MOTECH_OK, "the console draws");
    return *count;
}

/**
 * The caret stands at the cursor and stays in the drawer.
 * @param assets the assets
 * @param api the renderer table over count
 * @param console an open console with an empty log and line
 * @param count the counters of the table
 */
static void check_caret(const UI_Assets *assets, const MoTechRendererApi *api, MoTechConsole *console, Count *count)
{
    const float empty = draw(assets, api, console, count).fill.x;
    motech_console_input_text(console, "ABCD");
    const float end = draw(assets, api, console, count).fill.x;
    motech_console_input_move(console, MOTECH_CONSOLE_MOVE_LEFT);
    const Count between = draw(assets, api, console, count);
    const float left = between.fill.x;
    Test_Check(memcmp(&between.caret, &between.words, sizeof between.caret) != 0,
               "between two letters the caret has a color of its own");
    motech_console_input_move(console, MOTECH_CONSOLE_MOVE_HOME);
    Test_Check(empty < left && left < end && draw(assets, api, console, count).fill.x == empty,
               "the caret moves with the cursor");
    for (int i = 0; i < 100; ++i)
        motech_console_input_text(console, "WW");
    const Count home = draw(assets, api, console, count);
    motech_console_input_move(console, MOTECH_CONSOLE_MOVE_END);
    const Count tail = draw(assets, api, console, count);
    Test_Check(home.fill.x < 640.0f && tail.fill.x < 640.0f && tail.fill.x > end && tail.plain == 1,
               "a line wider than the drawer keeps its caret in sight at both ends");
    motech_console_set_open(console, false);
    motech_console_set_open(console, true);
}

/**
 * The scroll bar comes with a log longer than the drawer, its thumb follows the scrollback, and a page stops at the oldest
 * line.
 * @param assets the assets
 * @param api the renderer table over count
 * @param console an open console with an empty log and line
 * @param count the counters of the table
 */
static void check_scrollback(const UI_Assets *assets, const MoTechRendererApi *api, MoTechConsole *console, Count *count)
{
    motech_console_print(console, "A");
    Test_Check(draw(assets, api, console, count).plain == 1, "a short log has a caret and no scroll bar");
    motech_console_scroll(console, 5);
    Test_Check(motech_console_scroll_offset(console) == 0, "and does not scroll");
    for (int i = 0; i < 60; ++i)
        motech_console_print(console, "B");
    const Count newest = draw(assets, api, console, count);
    Test_Check(newest.plain == 3, "a long log has a track, a thumb and the caret");
    const int rows = newest.text - 1; /* a B a row and the mark of the prompt */
    motech_console_scroll_pages(console, 1);
    Test_Check(motech_console_scroll_offset(console) == (size_t)rows - 1, "a page keeps one line in sight");
    const Count paged = draw(assets, api, console, count);
    Test_Check(paged.bar[1].y < newest.bar[1].y && paged.text > newest.text,
               "the thumb rises and the prompt row counts the newer lines");
    motech_console_scroll_pages(console, 100);
    const Count oldest = draw(assets, api, console, count);
    Test_Check(motech_console_scroll_offset(console) == (size_t)(61 - rows) && oldest.bar[1].y == oldest.bar[0].y,
               "at the oldest page the thumb is at the top");
    Test_Check(newest.bar[1].y + newest.bar[1].h <= newest.bar[0].y + newest.bar[0].h + 1.0f, "the thumb stays on its track");
    motech_console_input_text(console, "echo C");
    Test_Check(motech_console_submit(console) == MOTECH_OK && motech_console_scroll_offset(console) == 0,
               "a submit returns to the newest line");
    const Count back = draw(assets, api, console, count);
    Test_Check(back.plain == 3 && fabsf(back.bar[1].y + back.bar[1].h - back.bar[0].y - back.bar[0].h) <= 1.5f,
               "and the thumb to the foot of the track");
    motech_console_log_clear(console);

    /* Every character of a line wider than the drawer is drawn, in as many rows as it takes. */
    char wide[201];
    memset(wide, 'W', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    motech_console_print(console, wide);
    Test_Check(draw(assets, api, console, count).text == 200 + 1, "a wide line is wrapped and not cut");
    motech_console_log_clear(console);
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
        if (!px[i])
            abort();
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px[i]};
    }
    static uint8_t rock_px[4], inset_px[4];
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, rock_px}, {1, 1, inset_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    metrics.widths['|' - UI_FONT_FIRST] = metrics.widths['~' - UI_FONT_FIRST] = 0; /* no picture, as in the game's font */
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");

    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    Count count = {0};
    const MoTechRendererApi api = {&count, ok_begin, ok_clear, ok_view, ok_cam, count_quad, count_slice, ok_mesh, ok_end,
                                   ok_read, ok_reload};
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 240) == MOTECH_OK && count.slices == 0 && count.text == 0,
               "a closed console draws nothing");
    motech_console_set_open(console, true);
    motech_console_print(console, "HELLO");
    motech_console_input_text(console, "ECHO");
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 240) == MOTECH_OK, "an open console draws");
    Test_Check(count.slices == 1, "the drawer is one 9 slice");
    /* the prompt "> ECHO" has 5 visible glyphs besides blanks and the log line HELLO has 5 */
    Test_Check(count.text == 5 + 5 && count.plain == 1, "the log line and the prompt are drawn from the atlas, the caret flat");
    Test_Check(UI_ConsoleEmit(assets, &api, console, 640, 480, 0) == MOTECH_ERR_INVALID,
               "a console needs its design height");

    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    count = (Count){0};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(UI_ConsoleEmit(assets, &api, console, bad[i], 480, 240) == MOTECH_ERR_INVALID &&
                       UI_ConsoleEmit(assets, &api, console, 640, bad[i], 240) == MOTECH_ERR_INVALID &&
                       UI_ConsoleEmit(assets, &api, console, 640, 480, bad[i]) == MOTECH_ERR_INVALID,
                   "a size that is no finite number above zero is refused");
    Test_Check(count.slices == 0 && count.text == 0, "a refused console draws nothing");

    /* Every matrix size draws the drawer, and the same words the same way twice. */
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        count = (Count){0};
        Test_Check(UI_ConsoleEmit(assets, &api, console, w, h, 240) == MOTECH_OK && count.slices == 1,
                   test_matrix_sizes[i].label);
        const int text = count.text;
        count = (Count){0};
        Test_Check(UI_ConsoleEmit(assets, &api, console, w, h, 240) == MOTECH_OK && count.text == text,
                   test_matrix_sizes[i].label);
    }
    count = (Count){0};
    Test_Check(UI_ConsoleFit(assets, console, 4, 2000, 240) == MOTECH_OK, "a window with no room for words fits nothing");
    Test_Check(UI_ConsoleEmit(assets, &api, console, 4, 2000, 240) == MOTECH_OK && count.slices == 1 && count.text == 0,
               "a window with no room between the drawer's sides shows the drawer alone");
    Test_Check(UI_ConsoleFit(nullptr, console, 640, 480, 240) == MOTECH_ERR_INVALID &&
                   UI_ConsoleFit(assets, nullptr, 640, 480, 240) == MOTECH_ERR_INVALID &&
                   UI_ConsoleFit(assets, console, NAN, 480, 240) == MOTECH_ERR_INVALID,
               "a fit needs the assets, a console and a size");

    motech_console_log_clear(console);
    motech_console_set_open(console, false);
    Test_Check(UI_ConsoleFit(assets, console, 640, 480, 240) == MOTECH_OK, "a closed console fits");
    motech_console_set_open(console, true);
    motech_console_print(console, "/|?~");
    const Count signs = draw(assets, &api, console, &count);
    Test_Check(signs.text == 4 + 1 && signs.src[0].x == signs.src[1].x && signs.src[0].y == signs.src[1].y &&
                   signs.src[2].x == signs.src[3].x && signs.src[2].y == signs.src[3].y,
               "a bar with no picture is a slash and any other sign a question mark");
    motech_console_log_clear(console);
    check_caret(assets, &api, console, &count);
    check_scrollback(assets, &api, console, &count);

    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(px[i]);
    return 0;
}
