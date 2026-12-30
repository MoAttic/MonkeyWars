/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arena_page.c
 * @brief The map page: every map of a mode in two columns under the heads, a long list of pack arenas in pages, the name of the mode
 *        between its arrows, and glass in the lower bay until the plan is there.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/tests/in_test_support.h"
#include "motech/engine.h"
#include "ui_test_pack.h"
#include "../archive_art.h"
#include "../screens/match_ids.h"
#include "../ui_scene.h"
#include "../screens/console_page.h"
#include "../screens/match_heads.h"
#include "../screens/mode_words.h"
#include "../screens/steel_square.h"
#include "../ui_screen.h"

enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512 };

static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static const UI_Font *s_menu_font; /* the font of the assets, over copies of s_font */
static uint8_t s_plan[PICTURE * PICTURE * 4];
static int s_plan_quads;
static bool s_bar_drawn;
/* The veiled totems of the last frame in draw order, and whether one came after the bar. */
static const uint8_t *s_totem_rgba;
static int s_totems, s_totem_alphas[PAGE_TOTEMS];
static MoTechRect s_totem_boxes[PAGE_TOTEMS];
static bool s_totem_misplaced;
/* The sides of the glyphs drawn in the row of the name of the mode, and how many there are. */
static float s_mode_left, s_mode_right;
static int s_mode_glyphs;

int Setup_Prepare(void) {
    return MOTECH_OK;
}

static MwuiAction s_action; /* the last action of the page */

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    s_action = *action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

/* The rows of the name of the mode, and the column the left console ends before, in cells of the page. */
static constexpr float MODE_TOP = 60.0f, MODE_END = 82.0f, CONSOLE_END = 90.0f;
/* The height of every frame here. Drawing a scene begins no frame, so the renderer never hears it. */
static constexpr float FRAME_H = 1080.0f;
static float s_page_left; /* where the page starts in the window, which has bars beside it past 16:9 */

static int r_begin(void *self, uint32_t w, uint32_t h) {
    (void)self, (void)w, (void)h;
    return MOTECH_OK;
}
static int r_clear(void *self, MoTechColor color) {
    (void)self, (void)color;
    return MOTECH_OK;
}
static int r_viewport(void *self, MoTechViewport viewport) {
    (void)self, (void)viewport;
    return MOTECH_OK;
}
static int r_camera(void *self, const MoTechCamera *camera) {
    (void)self, (void)camera;
    return MOTECH_OK;
}
static int r_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    const bool glyph = ui_test_is_bank(quad->image, s_menu_font);
    const float cell = FRAME_H / 222.0f;
    s_plan_quads += quad->image && quad->image->rgba == s_plan;
    if (glyph && quad->dst.y >= MODE_TOP * cell && quad->dst.y < MODE_END * cell && quad->dst.x > s_page_left + CONSOLE_END * cell) {
        s_mode_left = fminf(s_mode_left, quad->dst.x);
        s_mode_right = fmaxf(s_mode_right, quad->dst.x + quad->dst.w);
        s_mode_glyphs++;
    }
    s_bar_drawn = s_bar_drawn || (quad->image && quad->image->rgba == s_pictures[strtol(UI_ART_CONSOLE_BAR, nullptr, 10)]);
    if (quad->image && quad->image->rgba == s_totem_rgba) {
        s_totem_misplaced = s_totem_misplaced || s_bar_drawn || s_totems >= PAGE_TOTEMS;
        if (s_totems < PAGE_TOTEMS) {
            s_totem_boxes[s_totems] = quad->dst;
            s_totem_alphas[s_totems] = quad->color.a;
        }
        s_totems++;
    }
    return MOTECH_OK;
}
static int r_slice(void *self, const MoTech9Slice *slice) {
    (void)self, (void)slice;
    return MOTECH_OK;
}
static int r_mesh(void *self, const MoTechMesh *mesh) {
    (void)self, (void)mesh;
    return MOTECH_OK;
}
static int r_end(void *self) {
    (void)self;
    return MOTECH_OK;
}
static int r_read(void *self, uint8_t *out, size_t capacity, uint32_t *w, uint32_t *h) {
    (void)self, (void)out, (void)capacity, (void)w, (void)h;
    return MOTECH_OK;
}

static const MoTechRendererApi k_api = {nullptr, r_begin, r_clear, r_viewport, r_camera, r_quad,
                                        r_slice, r_mesh,  r_end,   r_read,     r_end};

/** Builds assets that hold every archive picture under its key. */
static UI_Assets *fixture_assets(void) {
    static uint8_t art_px[2][16 * 16 * 4];
    static MoTechImage skins[MWUI_SKIN_COUNT];
    static MoTechImage atlas = {UI_FONT_COLUMNS * GLYPH_CELL, UI_FONT_ROWS * GLYPH_CELL, s_font};
    static MoTechImage pictures[RECORDS];
    const MoTechImage *banks[FONT_BANKS];
    const MoTechImage art[UI_ART_COUNT] = {{16, 16, art_px[0]}, {16, 16, art_px[1]}};
    UI_FontMetrics metrics;
    UI_Assets *assets = nullptr;

    memset(s_font, 255, sizeof s_font);
    ui_test_metrics_fill(&metrics, GLYPH_W, FONT_LINE);
    metrics.letter_spacing = -2;
    metrics.bank_count = FONT_BANKS;
    for (int i = 0; i < FONT_BANKS; i++)
        banks[i] = &atlas;
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        uint8_t *pixels = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(pixels != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, pixels};
    }
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "the assets wrap the fixture");
    for (int i = 0; i < RECORDS; i++) {
        char key[8];
        (void)snprintf(key, sizeof key, "%04d", i);
        pictures[i] = (MoTechImage){PICTURE, PICTURE, s_pictures[i]};
        Test_Check(UI_AssetsAddImage(assets, key, &pictures[i]) == MOTECH_OK, "one set holds the whole archive");
    }
    s_menu_font = UI_AssetsFont(assets);
    return assets;
}

/** Lists the maps of the state as the game does: a mode of its own maps has its Gauntlet first, and pack arenas come in pages. */
static void list_maps(void) {
    static const int entries[MATCH_CATEGORY_COUNT] = {17, 11, 7, 5};
    MatchState *match = Match_StateGet();
    const bool pack = match->category == MATCH_CATEGORY_PACK;
    const int start = pack || match->extra.title ? 1 : 0;
    const int chosen = match->selection > start ? match->selection - start : 0;
    match->map_first = start + chosen / MATCH_MAPS_SHOWN * MATCH_MAPS_SHOWN;
    match->map_end = pack ? match->packs + 1 : entries[match->category];
    match->map_count = 0;
    for (int entry = match->map_first; entry < match->map_end && match->map_count < MATCH_MAPS_SHOWN; entry++) {
        (void)snprintf(match->map[match->map_count++], sizeof match->map[0], "%s", entry == 0 ? "GAUNTLET" : "PROVING GROUNDS");
    }
}

/** Opens the map page on the state of the case and draws it once. */
static void draw_page(const UI_Assets *assets) {
    list_maps();
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_SCENARIO) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    s_plan_quads = 0;
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
}

/** Checks that the pack rows are first to first + count - 1 and no other, and that the cursor reaches every row. */
static void check_rows(int first, int count) {
    UI_SceneRow rows[MAX_IDS];
    const int total_rows = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    MwuiBox boxes[MAX_IDS];
    static MwuiNode nodes[MAX_IDS];
    int queue[MAX_IDS], length = 1, total = 0, packs = 0;
    for (int i = 0; i < total_rows; i++) {
        if (rows[i].id >= MATCH_ROW_PACK && rows[i].focusable) {
            packs++;
            Test_Check(rows[i].id >= MATCH_ROW_PACK + first && rows[i].id < MATCH_ROW_PACK + first + count,
                       "the list shows the page of the chosen arena and the arenas beside it");
        }
        if (!rows[i].focusable || rows[i].x1 <= rows[i].x0)
            continue; /* a step off the page has a button with no area */
        nodes[total] = (MwuiNode){.kind = MWUI_BUTTON, .id = rows[i].id};
        boxes[total] = (MwuiBox){.node = &nodes[total], .focusable = 1,
                                 .rect = {rows[i].x0 * 1920.0f, rows[i].y0 * 1080.0f, rows[i].x1 * 1920.0f, rows[i].y1 * 1080.0f}};
        total++;
    }
    Test_Check(packs == count, "every arena of them is a row");
    queue[0] = MATCH_ROW_MODE;
    for (int at = 0; at < length; at++) {
        for (int dir = MWUI_DIR_UP; dir <= MWUI_DIR_RIGHT; dir++) {
            const int next = mwui_focus_step(boxes, total, queue[at], (MwuiDir)dir);
            bool known = false;
            for (int i = 0; i < length; i++)
                known = known || queue[i] == next;
            if (!known)
                queue[length++] = next;
        }
    }
    Test_Check(length == total, "the four directions reach every row of the page");
}

/** Finds the row of an id on the 1920 by 1080 frame, in pixels. */
static MwuiRect row_box(int id) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id && rows[i].focusable)
            return (MwuiRect){rows[i].x0 * 1920.0f, rows[i].y0 * 1080.0f, rows[i].x1 * 1920.0f, rows[i].y1 * 1080.0f};
    }
    Test_Check(false, "the row is on the page");
    return (MwuiRect){0};
}

/** The pixels of a cell on a frame 1080 lines high. */
static constexpr float CELL = 1080.0f / 222.0f;

/** Draws the page at a size, builds it again for that window as the game does, and counts the veiled totems it shows. */
static int totems_at(const UI_Assets *assets, float w, float h) {
    Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK && UI_ScreenRefresh(MATCH_SCREEN_SCENARIO) == MOTECH_OK,
               "the page follows the window");
    s_bar_drawn = false;
    s_totems = 0;
    s_totem_misplaced = false;
    Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws");
    Test_Check(!s_totem_misplaced, "a totem is drawn under the bar");
    return s_totems;
}

/**
 * Three veiled totems stand past the heads for the modes to come, fading 26, 16 and 9 in 100. Each stands whole or not at all. The
 * mark of the pack arenas takes the first place, and the totem of a mode in force is lit.
 */
static void check_totems(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 1}, .arena = "GAUNTLET"};
    draw_page(assets);
    static const float middles[PAGE_TOTEMS] = {274.0f, 310.0f, 346.0f};
    static const int alphas[PAGE_TOTEMS] = {66, 41, 23};
    Test_Check(totems_at(assets, 1920.0f, 1080.0f) == PAGE_TOTEMS, "three totems stand with no pack arena");
    for (int i = 0; i < PAGE_TOTEMS; i++) {
        const MoTechRect box = s_totem_boxes[i];
        Test_Check(s_totem_alphas[i] == alphas[i], "each totem is fainter than the one before it");
        Test_Check(fabsf(box.x + box.w * 0.5f - middles[i] * CELL) <= 1.5f && fabsf(box.w - box.h) <= 1.0f,
                   "each totem stands one pitch on and keeps its shape");
    }
    int before = 0;
    for (int width = 1420; width <= 1920; width += 7) {
        const int shown = totems_at(assets, (float)width, 1080.0f);
        Test_Check(shown >= before && shown <= PAGE_TOTEMS, "a wider window shows more of them");
        before = shown;
    }
    match->extra = (MatchKind){.type = 5, .title = "mode_last_stand"};
    match->selection = 1;
    draw_page(assets);
    Test_Check(totems_at(assets, 1920.0f, 1080.0f) == PAGE_TOTEMS && s_totem_alphas[0] == 66 && s_totem_alphas[1] > 200,
               "the totem of a mode past the four is lit while it is chosen");
    *match = (MatchState){.count = {1, 1}, .packs = 1};
    draw_page(assets);
    Test_Check(totems_at(assets, 1920.0f, 1080.0f) == 2 &&
                   fabsf(s_totem_boxes[0].x + s_totem_boxes[0].w * 0.5f - middles[1] * CELL) <= 1.5f,
               "the mark of the pack arenas takes the place of the first totem");
    *match = (MatchState){.count = {1, 1}};
}

/**
 * The heads stand one pitch apart at every window shape, the game draws each where its button is, the mark of the pack arenas is one
 * pitch on, and all five stay on the glass of a 4:3 window. The head of the options stands in the upper bay.
 */
static void check_layout(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    static const float widths[] = {1440.0f, 1920.0f, 2520.0f};
    *match = (MatchState){.count = {1, 1}, .arena = "GAUNTLET", .packs = 3};
    draw_page(assets);
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
        (void)totems_at(assets, widths[i], 1080.0f);
        const float to_window = widths[i] / 1920.0f; /* row_box answers on a frame 1920 wide */
        float last = 0.0f;
        for (int head = 0; head <= MATCH_CATEGORY_PACK; head++) {
            const MwuiRect box = row_box(MATCH_ROW_HEAD + head);
            const float middle = 0.5f * (box.x0 + box.x1) * to_window;
            MwuiRect picture;
            const int status = head == MATCH_CATEGORY_PACK ? UI_MatchMarkPicture(widths[i], 1080.0f, &picture)
                                                           : UI_MatchHeadPicture(head, widths[i], 1080.0f, &picture);
            Test_Check(status == MOTECH_OK && fabsf(0.5f * (picture.x0 + picture.x1) - middle) <= 1.0f &&
                           fabsf((picture.x1 - picture.x0) * 3.0f - (picture.y1 - picture.y0) * 4.0f) <= 4.0f,
                       "the picture of a head is 4:3 with its button in the middle");
            Test_Check(head == 0 || fabsf(middle - last - 36.0f * CELL) <= 1.0f, "the heads stand one pitch apart");
            last = middle;
        }
        Test_Check(i > 0 || row_box(MATCH_ROW_HEAD + MATCH_CATEGORY_PACK).x1 * to_window <= 277.0f * CELL,
                   "all five stand on the glass of a 4:3 window");
    }
    MwuiRect bay;
    Test_Check(UI_MatchBayHeadPicture(1920.0f, 1080.0f, &bay) == MOTECH_OK && fabsf(0.5f * (bay.x0 + bay.x1) - 51.0f * CELL) <= 1.0f &&
                   bay.y0 > 0.0f,
               "the head of the options stands in the middle of the upper bay, lower than on the map page");
    Test_Check(UI_MatchHeadPicture(0, 0.0f, 1080.0f, &bay) == MOTECH_ERR_INVALID &&
                   UI_MatchHeadPicture(0, 1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID &&
                   UI_MatchHeadPicture(-1, 1920.0f, 1080.0f, &bay) == MOTECH_ERR_INVALID &&
                   UI_MatchHeadPicture(MATCH_CATEGORY_COUNT, 1920.0f, 1080.0f, &bay) == MOTECH_ERR_INVALID &&
                   UI_MatchBayHeadPicture(1920.0f, 0.0f, &bay) == MOTECH_ERR_INVALID &&
                   UI_MatchBayHeadPicture(1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID &&
                   UI_MatchMarkPicture(1920.0f, 0.0f, &bay) == MOTECH_ERR_INVALID &&
                   UI_MatchMarkPicture(1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID,
               "a picture needs a head, a target and a box");
    *match = (MatchState){.count = {1, 1}};
}

/** Every map of Blood Lust and its Gauntlet stand on the page at once: nine down the first column and eight down the second. */
static void check_columns(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 1}, .arena = "GAUNTLET"};
    draw_page(assets);
    for (int entry = 0; entry < 17; entry++) {
        const MwuiRect box = row_box(MATCH_ROW_ENTRY + entry), head = row_box(MATCH_ROW_ENTRY + entry / 9 * 9);
        Test_Check(fabsf(box.x0 - head.x0) <= 1.0f && box.y1 <= 202.0f * CELL, "a map stands under the head of its column, on the glass");
        if (entry % 9 != 0)
            Test_Check(box.y0 >= row_box(MATCH_ROW_ENTRY + entry - 1).y1 - 1.0f, "and under the map before it");
    }
    Test_Check(row_box(MATCH_ROW_ENTRY).x1 <= row_box(MATCH_ROW_ENTRY + 9).x0, "the columns do not meet");
}

/** Presses one direction on the open page and gives the row the cursor goes to. */
static int step_to(MwuiInput way) {
    s_action = (MwuiAction){0};
    Test_Check(UI_ScreenInput(way, 0, 0.0f, 0.0f) == MOTECH_OK, "the page takes a direction");
    return s_action.id;
}

/** Opens the page on an entry and steps once. */
static int step_from(const UI_Assets *assets, int selection, MwuiInput way) {
    Match_StateGet()->selection = selection;
    draw_page(assets);
    return step_to(way);
}

/** The directions walk the two columns, the name of the mode over them, the heads and the strap, and on past a page of arenas. */
static void check_steps(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 1}, .packs = 32};
    Test_Check(step_from(assets, 0, MWUI_IN_RIGHT) == MATCH_ROW_ENTRY + 9 && step_to(MWUI_IN_LEFT) == MATCH_ROW_ENTRY,
               "right leads to the map beside it and left back");
    Test_Check(step_from(assets, 8, MWUI_IN_RIGHT) == MATCH_ROW_ENTRY + 16, "a row with no map beside it leads to the last one");
    Test_Check(step_from(assets, 8, MWUI_IN_DOWN) == MATCH_ROW_ENTRY + 9, "the foot of the first column leads on to the second");
    Test_Check(step_from(assets, 0, MWUI_IN_LEFT) == MATCH_ROW_CONFIRM && step_to(MWUI_IN_RIGHT) == MATCH_ROW_ENTRY,
               "left of the maps is the strap");
    Test_Check(step_from(assets, 0, MWUI_IN_UP) == MATCH_ROW_MODE, "over the maps is the name of the mode");
    Test_Check(step_to(MWUI_IN_LEFT) == MATCH_ROW_MODE && s_action.kind == MWUI_ACT_ADJUST && s_action.delta < 0 &&
                   step_to(MWUI_IN_RIGHT) == MATCH_ROW_MODE && s_action.kind == MWUI_ACT_ADJUST && s_action.delta > 0,
               "which left and right turn");
    Test_Check(step_to(MWUI_IN_UP) == MATCH_ROW_HEAD && step_to(MWUI_IN_RIGHT) == MATCH_ROW_HEAD + 1 &&
                   step_to(MWUI_IN_DOWN) == MATCH_ROW_MODE,
               "over it are the heads");
    match->category = MATCH_CATEGORY_PACK;
    match->kind_count = 1;
    Test_Check(step_from(assets, 18, MWUI_IN_DOWN) == MATCH_ROW_PACK + 18, "down from the last arena on show is the next one");
    Test_Check(step_from(assets, 19, MWUI_IN_UP) == MATCH_ROW_PACK + 17, "and up from the first one on show the one before");
    Test_Check(step_from(assets, 1, MWUI_IN_UP) == MATCH_ROW_MODE, "up from the first arena of all is the mode");
    *match = (MatchState){.count = {1, 1}};
}

/** Opens a page, draws it once and measures the words in the row of the name of the mode. */
static void draw_over_glass(const UI_Assets *assets, int owner, float w) {
    list_maps();
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    s_mode_left = 1e9f;
    s_mode_right = -1e9f;
    s_mode_glyphs = 0;
    s_page_left = fmaxf(0.0f, 0.5f * (w - 1920.0f));
    Test_Check(UI_SceneEmit(assets, &k_api, w, 1080.0f) == MOTECH_OK, "the page draws");
}

/** Counts the letters of a line, which each draw a glyph. */
static int letters(const char *words) {
    int count = 0;
    for (; *words != '\0'; words++)
        count += *words != ' ';
    return count;
}

/** The name of the mode stands whole between its two arrows, in the middle of the glass, at every window shape. */
static void check_mode_names(const UI_Assets *assets) {
    static const struct {
        MatchState state;
        const char *name;
    } cases[] = {{{.category = 0}, "BLOOD LUST"},
                 {{.category = 1}, "TEAM BLOOD LUST"},
                 {{.category = 2}, "FRAG TAG"},
                 {{.category = 3}, "CAPTURE THE FLAG"},
                 {{.selection = 1, .extra = {.type = 7, .title = "mode_arsenal_of_war"}}, "ARSENAL OF WAR"},
                 {{.category = MATCH_CATEGORY_PACK, .selection = 1, .packs = 1, .kind_count = 1}, "PACK ARENAS"}};
    static const float widths[] = {1440.0f, 1920.0f, 2520.0f};
    MatchState *match = Match_StateGet();
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
            *match = cases[c].state;
            draw_over_glass(assets, MATCH_SCREEN_SCENARIO, widths[i]);
            Test_Check(s_mode_glyphs >= letters(cases[c].name), "the name of the mode is drawn whole");
            const float middle = 0.5f * widths[i]; /* the arrows keep their place beside the middle of the window */
            const bool between = s_mode_left >= middle + (102.0f - 142.0f) * CELL - 1.0f && s_mode_right <= middle + (268.0f - 142.0f) * CELL + 1.0f;
            if (!between) {
                (void)fprintf(stderr, "%s at %.0f wide goes from %.0f to %.0f\n", cases[c].name, (double)widths[i], (double)s_mode_left,
                              (double)s_mode_right);
            }
            Test_Check(between, "between its arrows");
        }
    }
    *match = (MatchState){.count = {1, 0}};
}

/** Gives the match a pack arena with a number of modes. */
static void set_kinds(int count) {
    static const char *const titles[] = {"mode_blood_lust",  "mode_team_blood_lust", "mode_frag_tag",      "mode_golden_arrow",
                                         "mode_last_stand", "mode_color_tag",       "mode_arsenal_of_war", "mode_capture_the_flag"};
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 0}, .category = MATCH_CATEGORY_PACK, .selection = 1, .packs = 1, .arena = "YARD",
                          .kind_count = count};
    for (int i = 0; i < count && i < MATCH_KINDS_MAX; i++)
        match->kind[i] = (MatchKind){.type = i, .title = titles[i % 8]};
}

/** The mode page: a row for each mode and the way back, the cursor on the chosen one, and a state it cannot show opens none. */
static void check_mode_page(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    for (int count = 1; count <= MATCH_KIND_ROWS; count++) {
        set_kinds(count);
        draw_over_glass(assets, MATCH_SCREEN_SCENARIO, 1920.0f);
        Test_Check(s_mode_glyphs > 0, "the map page names the list of the pack arenas");
        for (match->kind_chosen = 0; match->kind_chosen < count; match->kind_chosen++) {
            draw_over_glass(assets, MATCH_SCREEN_MODES, match->kind_chosen % 2 == 0 ? 1440.0f : 1920.0f);
            UI_SceneRow rows[MAX_IDS];
            const int total = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
            int modes = 0, back = 0;
            float last = 0.0f, way_back = 0.0f; /* the middles of the last mode and of GO BACK */
            for (int i = 0; i < total; i++) {
                modes += rows[i].focusable && rows[i].id >= MATCH_ROW_KIND && rows[i].id < MATCH_ROW_KIND + count;
                back += rows[i].focusable && rows[i].id == MATCH_ROW_BACK;
                const float middle = 540.0f * (rows[i].y0 + rows[i].y1);
                last = rows[i].id == MATCH_ROW_KIND + count - 1 ? middle : last;
                way_back = rows[i].id == MATCH_ROW_BACK ? middle : way_back;
            }
            Test_Check(modes == count && back == 1, "each mode is a row over GO BACK");
            Test_Check(fabsf(way_back - STEEL_GO_BACK) < 1.0f && way_back - last >= STEEL_ACTIONS_CLEAR,
                       "which stands where every page of the menu grid has it, clear of the last mode");
            Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_KIND + match->kind_chosen, "the cursor stands on the chosen mode");
        }
    }
    static const struct {
        int count, chosen;
    } bad[] = {{0, 0}, {MATCH_KIND_ROWS + 1, 0}, {3, 3}, {3, -1}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        set_kinds(bad[i].count);
        match->kind_chosen = bad[i].chosen;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(MATCH_SCREEN_MODES) != MOTECH_OK, "a state with no such mode opens no page");
    }
    *match = (MatchState){.count = {1, 0}};
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_MODES) != MOTECH_OK, "an arena of the cartridge has no mode page");
}

/** Every mode says how to win it, in lines that fit the upper bay. */
static void check_goals(void) {
    for (int type = 0; type < 4; type++)
        Test_Check(ModeTypeTitle(type) && ModeWords(ModeTypeTitle(type)) && ModeGoal(ModeTypeTitle(type), 0), "a type has its words");
    Test_Check(!ModeTypeTitle(-1) && !ModeTypeTitle(4), "and no other number has");
    Test_Check(!ModeGoal(nullptr, 0) && !ModeGoal("mode_nothing", 0) && !ModeGoal("mode_frag_tag", -1) &&
                   !ModeGoal("mode_frag_tag", MODE_GOAL_LINES),
               "a key or line that is not there has no words");
    static const char *const modes[] = {"mode_blood_lust",   "mode_team_blood_lust", "mode_frag_tag",  "mode_capture_the_flag",
                                        "mode_golden_arrow", "mode_last_stand",      "mode_color_tag", "mode_arsenal_of_war"};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++)
        for (int line = 0; line < MODE_GOAL_LINES; line++)
            Test_Check(ModeGoal(modes[i], line) && strlen(ModeGoal(modes[i], line)) <= 12, "a line fits the bay");
}

/** Walks the lists of the map page. */
static void check_lists(UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    static const MoTechImage plan = {PICTURE, PICTURE, s_plan};

    *match = (MatchState){.count = {1, 0}, .arena = "GAUNTLET", .packs = 32};
    draw_page(assets);
    check_rows(0, 0);

    match->category = MATCH_CATEGORY_PACK;
    match->kind_count = 5;
    /* The arena, the first one with a row and how many have one: a page of eighteen, and the arena before and after it. */
    static const int chosen[][3] = {{0, 0, 19}, {17, 0, 19}, {18, 17, 15}, {31, 17, 15}};
    for (size_t i = 0; i < sizeof chosen / sizeof chosen[0]; i++) {
        match->selection = chosen[i][0] + 1;
        draw_page(assets);
        check_rows(chosen[i][1], chosen[i][2]);
        Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_PACK + chosen[i][0], "the cursor stands on the chosen arena");
    }
    Test_Check(s_plan_quads == 0, "the bay holds glass until the plan is drawn");

    static int vfs;
    Test_Check(UI_ScreenImageAdd("plan/64", &plan) == MOTECH_ERR_INVALID, "no menu assets take no picture");
    Test_Check(UI_ScreenBind(assets, (MoTechVfs *)&vfs) == MOTECH_OK, "the assets are bound");
    Test_Check(UI_ScreenImageAdd("plan/64", &plan) == MOTECH_OK && UI_ScreenImageAdd("plan/64", &plan) == MOTECH_ERR_EXISTS,
               "a plan is added once");
    (void)snprintf(match->plan, sizeof match->plan, "plan/64");
    draw_page(assets);
    Test_Check(s_plan_quads == 1, "the plan shows in the lower bay");
    match->plan[0] = '\0';
    draw_page(assets);
    Test_Check(UI_ScreenImageRemove("plan/64") == MOTECH_OK && UI_ScreenImageRemove("plan/64") == MOTECH_ERR_NOT_FOUND,
               "a plan that no page shows is taken back once");
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the assets are let go");
    Test_Check(UI_ScreenImageRemove("plan/64") == MOTECH_ERR_INVALID, "no menu assets give no picture back");
}

/**
 * Runs the checks of the arena page.
 * @return 0 when every check passed.
 */
int main(void) {
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the test engine builds before the plugin that reads it");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin registers");
    motech_config_unbind_all(IN_Config());
    Test_Check(IN_KeymapAssignMenu(IN_Config(), "enter", IN_MENU_CONFIRM) == MOTECH_OK, "Enter confirms");
    UI_Assets *assets = fixture_assets();
    UI_ScreensMatch();
    const MoTechImage *totem = UI_AssetsImage(assets, UI_ASSETS_TOTEM_KEY);
    Test_Check(totem && totem->width == 256 && totem->height == 256, "every set holds the veiled totem");
    s_totem_rgba = totem->rgba;
    check_totems(assets);
    check_layout(assets);
    check_mode_names(assets);
    check_mode_page(assets);
    check_goals();
    check_columns(assets);
    check_steps(assets);
    check_lists(assets);
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    IN_Shutdown();
    return 0;
}
