/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arena_page.c
 * @brief The arena page with pack arenas: the fifth chain shows ten links around the chosen one, the cursor reaches every row,
 *        and the lower bay holds glass until the plan is there.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
#include "../ui_screen.h"

enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512 };

static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static uint8_t s_plan[PICTURE * PICTURE * 4];
static int s_plan_quads, s_link_quads;

int Setup_Prepare(void) {
    return MOTECH_OK;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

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
    const long link = strtol(UI_ART_LINK_LEFT, nullptr, 10);
    s_plan_quads += quad->image && quad->image->rgba == s_plan;
    s_link_quads += quad->image && quad->image->rgba == s_pictures[link];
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
    return assets;
}

/** Opens the arena page on the state of the case and draws it once. */
static void draw_page(const UI_Assets *assets) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_SCENARIO) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * MWUI_OPEN_TICKS; i++)
        UI_SceneTick(nullptr);
    s_plan_quads = 0;
    s_link_quads = 0;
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
                       "the chain shows the links around the chosen arena");
        }
        if (!rows[i].focusable)
            continue;
        nodes[total] = (MwuiNode){.kind = MWUI_BUTTON, .id = rows[i].id};
        boxes[total] = (MwuiBox){.node = &nodes[total], .focusable = 1,
                                 .rect = {rows[i].x0 * 1920.0f, rows[i].y0 * 1080.0f, rows[i].x1 * 1920.0f, rows[i].y1 * 1080.0f}};
        total++;
    }
    Test_Check(packs == count, "every shown link is a row");
    queue[0] = MATCH_ROW_ENTRY;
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

/** Walks the states of the arena page. */
static void check_chain(UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    static const MoTechImage plan = {PICTURE, PICTURE, s_plan};

    (void)snprintf(match->arena, sizeof match->arena, "GAUNTLET");
    draw_page(assets);
    check_rows(0, 0);
    Test_Check(s_link_quads == 36, "with no pack arena the page has the 36 links of the cartridge alone");

    match->packs = 3;
    draw_page(assets);
    check_rows(0, 3);

    match->packs = 32;
    draw_page(assets);
    check_rows(0, 10);
    Test_Check(s_link_quads == 46, "the chain shows ten links");

    match->category = MATCH_CATEGORY_PACK;
    static const int chosen[][2] = {{0, 0}, {5, 0}, {6, 1}, {20, 15}, {31, 22}};
    for (size_t i = 0; i < sizeof chosen / sizeof chosen[0]; i++) {
        match->selection = chosen[i][0] + 1;
        draw_page(assets);
        check_rows(chosen[i][1], 10);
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
    check_chain(assets);
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    IN_Shutdown();
    return 0;
}
