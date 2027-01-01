/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_players_options.c
 * @brief A device page draws every row word at one text size for the keyboard and for a gamepad: a label never
 *        shrinks to fit its row and no row leaves the picture, at any window shape. On the bindings page a bound keycap under
 *        the cursor or the pointer stands on a yellow background with a soft light behind it, as NONE stands on that background.
 *        The names of the bindings are drawn in the ink of the glass over its soft shadow, as every other word of the page, and
 *        all of them at the full size of those words, whole in their column, at 16:9 and at 4:3.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../../input/in_control_labels.h"
#include "../../input/in_script.h"
#include "../archive_art.h"
#include "../screens/players_state.h"
#include "../ui_assets.h"
#include "ui_test_pack.h"
#include "../ui_scene.h"
#include "../ui_shade.h"
#include "../ui_text.h"

/* A cell of 24 by 24 with a glyph ink of 9, a letter spacing of 2 and a line height of 39 draws a glyph at 0.62 of the row
 * with an advance of about 0.28 of the row, the proportion the page width was sized for. */
enum { CELL_W = 24, CELL_H = 24, INK_W = 9, LINE_HEIGHT = 39, LETTER_SPACING = 2, MAX_QUADS = 4096 };

/* The font the names of the bindings are sized with. A glyph 16 wide with a spacing of 2 on a line as tall as its cell puts
 * PREVIOUS WEAPON, the longest name, at 153 design units at the full height of a row. A capture of the game with the archive's
 * own font measured it at 135 to 151: it drew at 23 of 37 to 40 pixels in a column of 86 units at 16:9, and at 17 of 27 to 29
 * at 4:3. */
enum { NAME_INK_W = 16, NAMES_ALL = 28 };

typedef struct Recorder {
    int count;
    float glyph_h[MAX_QUADS];
    float level_h; /* the tallest glyph of the levels in the bars, 0 for none */
} Recorder;

static Recorder rec;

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
 * Records the height of every glyph quad of the font atlas. A level in a bar is the one line in plain white and black.
 * @param self the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    Recorder *r = self;
    const float height = ui_test_cell_height(q->dst.h, q->src.h, CELL_H);
    if (q->src.w != (float)INK_W || height < 0.0f)
        return MOTECH_OK;
    const bool level = q->color.r == q->color.b && (q->color.r == 0 || q->color.r == 255);
    if (level)
        r->level_h = fmaxf(r->level_h, height);
    else if (r->count < MAX_QUADS)
        r->glyph_h[r->count++] = height;
    return MOTECH_OK;
}

/** What a draw of the bindings page shows: the yellow background of a row, the soft light and the keycap, each where it was drawn last. */
typedef struct Lights {
    int backgrounds, glows, caps;
    int glow_at, cap_at; /* the order of the last of each */
    int draws;
    MoTechRect background, glow, cap;
} Lights;

static Lights s_lights;
static const UI_Assets *s_assets;

/** Takes a box into another. */
static void join(MoTechRect *all, MoTechRect one, bool first)
{
    if (first) {
        *all = one;
        return;
    }
    const float x1 = fmaxf(all->x + all->w, one.x + one.w), y1 = fmaxf(all->y + all->h, one.y + one.h);
    all->x = fminf(all->x, one.x);
    all->y = fminf(all->y, one.y);
    all->w = x1 - all->x;
    all->h = y1 - all->y;
}

/** Notes the soft light and the one keycap of the bindings page, whose picture is as high as a cell of the sheet of caps. */
static int lights_quad(void *self, const MoTechQuad *q)
{
    (void)self;
    Lights *seen = &s_lights;
    seen->draws++;
    if (q->image != nullptr && q->image == UI_AssetsImage(s_assets, UI_SHADE_GLOW)) {
        join(&seen->glow, q->dst, seen->glows++ == 0);
        seen->glow_at = seen->draws;
    } else if (q->image != nullptr && q->src.h == (float)(STEEL_CAP_H * STEEL_CAP_SHEET_SCALE) && q->image->width > 64) {
        seen->cap = q->dst;
        seen->cap_at = seen->draws;
        seen->caps++;
    }
    return MOTECH_OK;
}

static int r_slice(void *self, const MoTech9Slice *slice)
{
    (void)self;
    if (s_assets != nullptr && slice->image == UI_AssetsSkin(s_assets, MWUI_SKIN_BUTTON_FOCUS)) {
        s_lights.background = slice->dst;
        s_lights.backgrounds++;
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
 * Gives the words of the page, with a fixed level for every value so the test needs no cvar, and the longest name a controller
 * shows.
 * @param user the screen state
 * @param key the text key
 * @return the words
 */
static const char *words(void *user, const char *key)
{
    if (strncmp(key, "device.value.", 13) == 0)
        return "100";
    if (strcmp(key, "pad.name") == 0)
        return "WIRELESS GAMEPAD DONGLES 8";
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

/**
 * Draws a page as it stands at every window shape and checks its text size and its width.
 * @param assets the assets
 * @param theme the theme
 * @param width the width the page asks for in design units
 */
static void check_page(const UI_Assets *assets, const MwuiTheme *theme, float width)
{
    int focus = 0;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root != nullptr, "the device tree builds");
    const UI_Scene scene = {.root = root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = focus, .text = words, .level = level_half, .user = g_def->state};
    const MoTechRendererApi api = {&rec,    r_begin, r_clear, r_viewport, r_camera, r_quad,
                                   r_slice, r_mesh,  r_end,   r_read,     r_reload};
    static const float sizes[][2] = {{1920, 1080}, {2560, 1080}, {1280, 720},   {1024, 768},
                                     {3840, 2160}, {1337, 777},  {419, 1999},  {20000, 10984}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        UI_SceneClearAll();
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the page sets");
        for (int i = 0; i < STEPS_IN; ++i)
            UI_SceneStep(MENU_STEP, nullptr);
        rec.count = 0;
        rec.level_h = 0.0f;
        Test_Check(UI_SceneEmit(assets, &api, tw, th) == MOTECH_OK, "the page draws");
        Test_Check(rec.count > 0, "the page draws words");
        float lo = rec.glyph_h[0], hi = rec.glyph_h[0];
        for (int i = 1; i < rec.count; ++i) {
            lo = fminf(lo, rec.glyph_h[i]);
            hi = fmaxf(hi, rec.glyph_h[i]);
        }
        /* Both edges of a glyph round to a pixel, so two rows of one size part by one pixel at most. */
        Test_Check(hi - lo <= fmaxf(1.0f, 0.01f * hi) + 0.01f, "every word of the page draws at one text size");
        Test_Check(rec.level_h <= lo, "a level in a bar is no larger than the words of its row");
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        UI_SceneRow rows[20];
        const int n = UI_SceneRows(UI_LAYER_MENU, rows, 20);
        Test_Check(n > 0, "the rows are listed");
        for (int i = 1; i < n; ++i)
            Test_Check(rows[i].y0 >= rows[i - 1].y1 && rows[i].y1 <= 1.0f, "the rows stand under each other inside the picture");
        /* A row fills the inside of the panel, so the page is as wide as it asks when a row is its width less both borders. */
        const float border = theme->spacing.pad;
        Test_Check((rows[0].x1 - rows[0].x0) * tw / scale >= width - 2.0f * border - 0.05f,
                   "the page is as wide as its longest slider label asks");
    }
}

/** Gives the words of the bindings page with W bound in the first cell and nothing in any other, so the test needs no config. */
static const char *bound_words(void *user, const char *key)
{
    if (strcmp(key, "bind.cell.0") == 0)
        return MWUI_CAP_MARK "cap/=W" MWUI_CAP_MARK;
    return strncmp(key, "bind.cell.", 10) == 0 ? "NONE" : g_def->text(user, key);
}

/** Finds a row of the page in pixels. */
static MoTechRect row_at(int id, float w, float h)
{
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; ++i)
        if (rows[i].id == id)
            return (MoTechRect){rows[i].x0 * w, rows[i].y0 * h, (rows[i].x1 - rows[i].x0) * w, (rows[i].y1 - rows[i].y0) * h};
    Test_Check(false, "the cell is listed");
    return (MoTechRect){0};
}

/** Tells whether the one yellow background of the last draw is that of a row. */
static bool stands_on(MoTechRect row)
{
    const MoTechRect at = s_lights.background;
    return s_lights.backgrounds == 1 && fabsf(at.x - row.x) < 0.6f && fabsf(at.y - row.y) < 0.6f && fabsf(at.w - row.w) < 1.2f &&
           fabsf(at.h - row.h) < 1.2f;
}

/**
 * Checks the cells of the bindings page under the cursor of a pad and under the pointer. W and NONE stand on the same yellow background,
 * and W, whose keycap has no words to light, has a soft light round its keycap too. The light lies behind the keycap and reaches past it.
 * @param assets the assets
 * @param theme the theme
 */
static void check_bindings(const UI_Assets *assets, const MwuiTheme *theme)
{
    enum { BOUND = PLAYERS_ID_ROW_FIRST, NONE, BELOW_BOUND, BELOW_NONE };
    const float w = 1920.0f, h = 1080.0f;
    static uint64_t serial = 1;
    const MoTechRendererApi api = {&s_lights, r_begin, r_clear, r_viewport, r_camera, lights_quad,
                                   r_slice,   r_mesh,  r_end,   r_read,     r_reload};
    int focus = PLAYERS_ID_BACK;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root != nullptr, "the bindings page builds");
    s_assets = assets;
    for (int pointer = 0; pointer < 2; ++pointer) {
        static const int cells[] = {BOUND, NONE, BELOW_NONE};
        for (size_t i = 0; i < sizeof cells / sizeof cells[0]; ++i) {
            const UI_Scene scene = {.root = root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                    .design_h = theme->design_h, .focus_id = pointer ? PLAYERS_ID_BACK : cells[i], .text = bound_words,
                                    .level = level_half, .user = g_def->state};
            UI_SceneClearAll();
            Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the bindings page sets");
            for (int step = 0; step < STEPS_IN; ++step)
                UI_SceneStep(MENU_STEP, nullptr);
            const MoTechRect row = row_at(cells[i], w, h);
            if (pointer) {
                MwuiAction action;
                const MoTechPointerEvent move = {.serial = ++serial, .kind = MOTECH_POINTER_MOVE, .point = {row.x + 0.5f * row.w, row.y + 0.5f * row.h}};
                Test_Check(UI_ScenePointer(&move, w, h, &action) == MOTECH_OK, "the pointer moves to a cell");
            }
            s_lights = (Lights){0};
            Test_Check(UI_SceneEmit(assets, &api, w, h) == MOTECH_OK, "the bindings page draws");
            Test_Check(stands_on(row), "the cell alone stands on the yellow background, bound or not");
            Test_Check(s_lights.caps == 1, "the one bound key shows its keycap");
            const MoTechRect cap = s_lights.cap, glow = s_lights.glow;
            if (cells[i] != BOUND) {
                Test_Check(s_lights.glows == 0, "and its keycap does not glow while another cell is chosen");
                continue;
            }
            Test_Check(s_lights.glows > 0 && s_lights.glow_at < s_lights.cap_at, "a chosen keycap has a soft light behind it");
            Test_Check(glow.x < cap.x - 4.0f && glow.y < cap.y - 4.0f && glow.x + glow.w > cap.x + cap.w + 4.0f &&
                           glow.y + glow.h > cap.y + cap.h + 4.0f,
                       "which shows on every side of it");
        }
    }
    UI_SceneClearAll();
    s_assets = nullptr;
}

/** One letter of the bindings page. */
typedef struct Letter {
    const MoTechImage *image;
    MoTechColor color;
    MoTechRect at;
} Letter;

static Letter s_letters[MAX_QUADS];
static int s_letter_count;

/** Keeps every letter, its shadows among them. */
static int letters_quad(void *self, const MoTechQuad *q)
{
    (void)self;
    if (q->src.w != (float)NAME_INK_W || q->src.h != (float)CELL_H)
        return MOTECH_OK;
    Test_Check(s_letter_count < MAX_QUADS, "the letters of the page fit the list");
    s_letters[s_letter_count++] = (Letter){q->image, q->color, q->dst};
    return MOTECH_OK;
}

/** Counts the letters a name draws. */
static int letters_of(const char *name)
{
    int count = 0;
    for (; *name; ++name)
        count += *name != ' ';
    return count;
}

/** Tells whether a letter stands on the line of a row. */
static bool on_row(const Letter *letter, MoTechRect row)
{
    const float middle = letter->at.y + 0.5f * letter->at.h;
    return middle >= row.y && middle <= row.y + row.h;
}

/**
 * Checks the names of one tab of the bindings page as it was drawn: each is the ink of the glass in its idle color over eight soft
 * copies, flush left under the others, as large as the words of GO BACK and whole between the edge of the panel and its first
 * keycap. None is drawn in the sprite font.
 * @param assets the assets
 * @param theme the theme
 * @param w the width of the picture
 * @param h its height
 * @return the number of names that are not
 */
static int wrong_names(const UI_Assets *assets, const MwuiTheme *theme, float w, float h)
{
    const MoTechImage *const ink = UI_AssetsInkFont(assets)->banks[0];
    const uint32_t idle = theme->color[MWUI_COLOR_GLASS_TEXT];
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    const int listed = IN_CategoryRows(Players_Category(), rows);
    const MoTechRect back = row_at(PLAYERS_ID_BACK, w, h);
    float size = 0.0f, flush = -1.0f;
    for (int i = 0; i < s_letter_count; ++i)
        if (s_letters[i].image == ink && on_row(&s_letters[i], back))
            size = fmaxf(size, s_letters[i].at.h);
    Test_Check(size > 0.0f, "GO BACK is drawn in the ink of the glass");
    int wrong = 0;
    for (int row = 0; row < listed; ++row) {
        const MoTechRect cell = row_at(PLAYERS_ID_ROW_FIRST + row * PLAYERS_SLOTS, w, h);
        int faces = 0, shadows = 0, others = 0;
        float first = INFINITY, last = 0.0f, low = INFINITY, high = 0.0f;
        for (int i = 0; i < s_letter_count; ++i) {
            const Letter *letter = &s_letters[i];
            if (letter->at.x >= cell.x || !on_row(letter, cell))
                continue;
            const MoTechColor c = letter->color;
            const uint32_t argb = (uint32_t)c.a << 24u | (uint32_t)c.r << 16u | (uint32_t)c.g << 8u | (uint32_t)c.b;
            if (letter->image == ink && argb == idle) {
                ++faces;
                first = fminf(first, letter->at.x);
                last = fmaxf(last, letter->at.x + letter->at.w);
                low = fminf(low, letter->at.h);
                high = fmaxf(high, letter->at.h);
            } else if (letter->image == ink && (argb & 0xFFFFFFu) == 0u && c.a < 255) {
                ++shadows;
            } else {
                ++others;
            }
        }
        const char *const name = IN_BindRowLabel(rows[row]);
        const int letters = letters_of(name);
        flush = flush < 0.0f ? first : flush;
        const bool glass = faces == letters && shadows == 8 * letters && others == 0;
        /* Both edges of a glyph round to a pixel, so two rows of one size part by one pixel at most. */
        const bool full = fabsf(low - size) <= 1.01f && fabsf(high - size) <= 1.01f;
        const bool whole = first >= back.x && last <= cell.x;
        if (glass && fabsf(first - flush) <= 1.0f && full && whole)
            continue;
        (void)fprintf(stderr,
                      "%.0fx%.0f %s: %d letters, %d in ink, %d soft copies, %d in another font or color, %.0f high of %.0f, "
                      "from %.0f to %.0f in %.0f to %.0f\n",
                      (double)w, (double)h, name, letters, faces, shadows, others, (double)low, (double)size, (double)first,
                      (double)last, (double)back.x, (double)cell.x);
        ++wrong;
    }
    return wrong;
}

/**
 * Checks the names of the bindings on every tab, in a large and in a small picture.
 * @param assets the assets
 * @param theme the theme
 */
static void check_names(const UI_Assets *assets, const MwuiTheme *theme)
{
    /* Three pictures at 16:9 and three at 4:3. */
    static const float sizes[][2] = {{1920.0f, 1080.0f}, {1280.0f, 720.0f}, {3840.0f, 2160.0f},
                                     {1024.0f, 768.0f},  {1440.0f, 1080.0f}, {640.0f, 480.0f}};
    const MoTechRendererApi api = {&s_letters, r_begin, r_clear, r_viewport, r_camera, letters_quad,
                                   r_slice,    r_mesh,  r_end,   r_read,     r_reload};
    int wrong = 0, names = 0;
    for (int tab = 0; tab < IN_BIND_CATEGORY_COUNT; ++tab) {
        IN_BindRow rows[IN_BINDING_PAGE_ROWS];
        names += IN_CategoryRows(Players_Category(), rows);
        int focus = PLAYERS_ID_BACK;
        const MwuiNode *root = g_def->build(g_def->state, &focus);
        Test_Check(root != nullptr, "the bindings page builds");
        const UI_Scene scene = {.root = root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .focus_id = PLAYERS_ID_BACK, .text = bound_words, .level = level_half,
                                .user = g_def->state};
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
            UI_SceneClearAll();
            Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the bindings page sets");
            for (int step = 0; step < STEPS_IN; ++step)
                UI_SceneStep(MENU_STEP, nullptr);
            s_letter_count = 0;
            Test_Check(UI_SceneEmit(assets, &api, sizes[s][0], sizes[s][1]) == MOTECH_OK, "the bindings page draws");
            wrong += wrong_names(assets, theme, sizes[s][0], sizes[s][1]);
        }
        Players_CategoryTurn(1);
    }
    UI_SceneClearAll();
    Test_Check(names == NAMES_ALL, "the six tabs list every name");
    Test_Check(wrong == 0, "every name of a binding has the ink and the soft shadow of the glass at its full size, whole");
}

/**
 * Checks the steps of the cursor from the keys on every tab, at 16:9 and at 4:3: left from a primary key leads nowhere, although
 * the key stands right of the middle of the page, and up and down keep to its column, out to the tabs and to the reset.
 * @param theme the theme
 */
static void check_steps(const MwuiTheme *theme)
{
    static const float sizes[][2] = {{1920.0f, 1080.0f}, {1024.0f, 768.0f}};
    for (int tab = 0; tab < IN_BIND_CATEGORY_COUNT; ++tab) {
        IN_BindRow rows[IN_BINDING_PAGE_ROWS];
        const int listed = IN_CategoryRows(Players_Category(), rows);
        int focus = PLAYERS_ID_BACK;
        const MwuiNode *root = g_def->build(g_def->state, &focus);
        Test_Check(root != nullptr, "the bindings page builds");
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
            const float w = sizes[s][0], h = sizes[s][1];
            MwuiBox boxes[UI_SCENE_MAX_BOXES];
            const int count = mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, w, h},
                                          fminf(w / theme->design_w, h / theme->design_h), boxes, UI_SCENE_MAX_BOXES);
            Test_Check(count > 0, "the bindings page lays out");
            const int first = PLAYERS_ID_ROW_FIRST, last = first + (listed - 1) * PLAYERS_SLOTS;
            for (int key = first; key <= last; key += PLAYERS_SLOTS) {
                Test_Check(mwui_focus_step(boxes, count, key, MWUI_DIR_LEFT) == key, "left from a primary key leads nowhere");
                Test_Check(mwui_focus_step(boxes, count, key, MWUI_DIR_RIGHT) == key + 1, "right of it is the secondary key");
                Test_Check(mwui_focus_step(boxes, count, key + 1, MWUI_DIR_LEFT) == key, "and left leads back");
                Test_Check(mwui_focus_step(boxes, count, key, MWUI_DIR_UP) ==
                               (key == first ? PLAYERS_ID_TABS : key - PLAYERS_SLOTS),
                           "up goes to the key above, from the first row to the tabs");
                Test_Check(mwui_focus_step(boxes, count, key, MWUI_DIR_DOWN) ==
                               (key == last ? PLAYERS_ID_RESET : key + PLAYERS_SLOTS),
                           "down goes to the key below, from the last row to the reset");
            }
            Test_Check(mwui_focus_step(boxes, count, PLAYERS_ID_TABS, MWUI_DIR_DOWN) == first, "the tabs lead down to a primary key");
            Test_Check(mwui_focus_step(boxes, count, PLAYERS_ID_RESET, MWUI_DIR_UP) == last, "and the reset up to one");
        }
        Players_CategoryTurn(1);
    }
}

/**
 * Checks that room stands between the last setting of a device page and its actions, which end in BACK.
 * @param actions The number of actions.
 */
static void check_margin(int actions)
{
    int focus = 0;
    const MwuiNode *root = g_def->build(g_def->state, &focus);
    Test_Check(root && root->child_count > actions + 1, "the device tree builds");
    const MwuiNode *back = &root->children[root->child_count - 1];
    const MwuiNode *gap = &root->children[root->child_count - 1 - actions];
    Test_Check(back->id == PLAYERS_ID_BACK && gap->kind == MWUI_SPACER && gap->min_h >= MWUI_ACTIONS_GAP,
               "a bottom margin stands above the actions");
}

/**
 * Wraps the borrowed pictures and a font record as assets, with the two arrows beside a tab row, which are pictures of the archive.
 * @param skins one picture per skin
 * @param banks the font atlases
 * @param metrics the font record
 * @param art one picture per wallpaper art
 * @return the assets
 */
static UI_Assets *borrow_assets(const MoTechImage skins[], const MoTechImage *const banks[], const UI_FontMetrics *metrics,
                                const MoTechImage art[])
{
    static uint8_t arrow_px[4 * 10 * 4];
    static const MoTechImage arrow = {4, 10, arrow_px};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, metrics, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    Test_Check(UI_AssetsAddImage(assets, UI_ART_ARROW_LEFT, &arrow) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_ARROW_RIGHT, &arrow) == MOTECH_OK,
               "the assets hold the two arrows");
    return assets;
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
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_Assets *assets = borrow_assets(skins, banks, &metrics, art);
    UI_FontMetrics name_metrics;
    ui_test_metrics_fill(&name_metrics, NAME_INK_W, CELL_H);
    name_metrics.letter_spacing = LETTER_SPACING;
    UI_Assets *name_assets = borrow_assets(skins, banks, &name_metrics, art);

    UI_ScreensPlayers();
    g_def = Players_ScreenDef(PLAYERS_SCREEN_KEYBOARD);
    Test_Check(g_def != nullptr, "the mouse and keyboard screen is registered");
    check_page(assets, theme, MWUI_SUBPAGE_W);
    Test_Check(Players_Device() == PLAYERS_DEVICE_KEYBOARD, "it shows the keyboard and mouse of the first player");
    check_margin(1);
    /* The Gamepad page has the slider, the longest labels and, with two controllers, the arrows around a name. */
    Test_Check(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK && IN_ScriptPad(2, 0, 0, 0) == MOTECH_OK, "two players have a pad");
    g_def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    Test_Check(g_def != nullptr, "the gamepad screen is registered");
    check_page(assets, theme, MWUI_SUBPAGE_W);
    Test_Check(Players_Device() == PLAYERS_DEVICE_PAD && Players_DeviceSeat() == 1, "the page shows the first connected controller");
    check_margin(2);
    /* The question of the reset confirmation is as tall as its two answers. */
    g_def = Players_ScreenDef(PLAYERS_SCREEN_RESET);
    Test_Check(g_def != nullptr, "the reset confirmation is registered");
    check_page(assets, theme, theme->spacing.panel_min_w);
    ui_test_pack_load();
    g_def = Players_ScreenDef(PLAYERS_SCREEN_BINDINGS);
    Test_Check(g_def != nullptr, "the bindings page is registered");
    check_bindings(assets, theme);
    check_names(name_assets, theme);
    check_steps(theme);
    SteelPack_Unload();
    UI_SceneClearAll();
    UI_AssetsFree(name_assets);
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}
