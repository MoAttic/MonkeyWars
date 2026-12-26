/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_and_boot_edges.c
 * @brief Edges of the select pages, the expansions page, the boot overlay and the button icons: selections outside their
 *        tables, navigation at the ends of a page, empty mod and pack lists, odd window sizes and missing arguments.
 */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_check.h"
#include "test_matrix.h"
#include "ui/button_icons.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/select_state.h"
#include "ui/steel_caps.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_boot.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { CELL_W = 9, CELL_H = 16, RECORDS = 201, TEXT_MAX = 4096, ROWS_MAX = 64 };
/** The rows of the expansions page, as its actions name them. */
enum { EXP_MOD = 1, EXP_ADD_ROM, EXP_REFRESH, EXP_BACK };

typedef struct Drawn {
    int quads;
    size_t length;
    char text[TEXT_MAX]; /* every inked letter in draw order, shadows left out */
} Drawn;

static Drawn s_drawn;
static uint8_t s_font[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
static UI_SelectState s_game;
static MwuiAction s_action;
static int s_actions;
static ExpansionsStatus s_status;
static struct {
    int cycles, delta, roms, refreshes;
} s_hooked;

void G_SelectSnapshot(int owner, UI_SelectState *state)
{
    (void)owner;
    *state = s_game;
}

int G_MenuAction(int owner, const MwuiAction *action)
{
    s_action = *action;
    ++s_actions;
    return owner == EXPANSIONS_SCREEN_OWNER ? Expansions_Action(action) : MOTECH_OK;
}

void G_MenuOpened(int owner)
{
    (void)owner;
}

void G_MenuClosed(int owner)
{
    (void)owner;
}

/* ---- the renderer ------------------------------------------------------------------------------------------------ */

static int record_quad(void *self, const MoTechQuad *quad)
{
    Drawn *drawn = self;
    ++drawn->quads;
    const bool lit = quad->color.r != 0 || quad->color.g != 0 || quad->color.b != 0;
    /* A page of glass draws from an ink copy of the font, which has the size of the font and pixels of its own. */
    const bool font = quad->image && quad->image->width == UI_FONT_COLUMNS * CELL_W && quad->image->height == UI_FONT_ROWS * CELL_H;
    if (font && lit && drawn->length + 1 < TEXT_MAX) {
        const unsigned column = (unsigned)quad->src.x / CELL_W, row = (unsigned)quad->src.y / CELL_H;
        const char letter = (char)(UI_FONT_FIRST + row * UI_FONT_COLUMNS + column);
        if (letter != ' ')
            drawn->text[drawn->length++] = letter;
    }
    return MOTECH_OK;
}

static int ok_begin(void *self, uint32_t width, uint32_t height)
{
    (void)self, (void)width, (void)height;
    return MOTECH_OK;
}

static int ok_clear(void *self, MoTechColor color)
{
    (void)self, (void)color;
    return MOTECH_OK;
}

static int ok_view(void *self, MoTechViewport viewport)
{
    (void)self, (void)viewport;
    return MOTECH_OK;
}

static int ok_camera(void *self, const MoTechCamera *camera)
{
    (void)self, (void)camera;
    return MOTECH_OK;
}

static int ok_slice(void *self, const MoTech9Slice *slice)
{
    (void)self, (void)slice;
    return MOTECH_OK;
}

static int ok_mesh(void *self, const MoTechMesh *mesh)
{
    (void)self, (void)mesh;
    return MOTECH_OK;
}

static int ok_end(void *self)
{
    (void)self;
    return MOTECH_OK;
}

static int ok_read(void *self, uint8_t *out, size_t capacity, uint32_t *width, uint32_t *height)
{
    (void)self, (void)out, (void)capacity, (void)width, (void)height;
    return MOTECH_OK;
}

static const MoTechRendererApi k_api = {&s_drawn, ok_begin, ok_clear, ok_view, ok_camera, record_quad,
                                        ok_slice, ok_mesh,  ok_end,   ok_read, ok_end};

/** Draws the open scenes into a cleared record. */
static void draw(const UI_Assets *assets, float width, float height, const char *what)
{
    s_drawn = (Drawn){0};
    Test_Check(UI_SceneEmit(assets, &k_api, width, height) == MOTECH_OK, what);
}

/** Opens a screen alone, runs its opening to the end and draws it once. */
static int quiet(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

static void open_screen(const UI_Assets *assets, int owner)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    /* The doors slide open first, and the page draws its words once they stand still. */
    for (int i = 0; i < 40; i++)
        Test_Check(UI_ScreenTick(quiet) == MOTECH_OK, "the screen settles");
    draw(assets, 640.0f, 480.0f, "the screen draws");
}

/** True when the last draw spelled the words, spaces aside. */
static bool spelled(const char *words)
{
    return strstr(s_drawn.text, words) != nullptr;
}

/** True when the open menu scene lists a focusable row with the id. */
static bool row_focusable(int id)
{
    UI_SceneRow rows[ROWS_MAX];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, ROWS_MAX);
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id && rows[i].focusable)
            return true;
    }
    return false;
}

/** Sends one input of a seat and returns how many actions it raised. */
static int press(MwuiInput input, int seat)
{
    const int before = s_actions;
    Test_Check(UI_ScreenInput(input, seat, 0.0f, 0.0f) == MOTECH_OK, "the screen takes the input");
    return s_actions - before;
}

/* ---- the select pages -------------------------------------------------------------------------------------------- */

static void check_select_ids(void)
{
    bool used[UI_SELECT_EQUIP_ROWS * UI_SELECT_PLAYERS] = {false};
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        for (int row = 0; row < UI_SELECT_EQUIP_ROWS; row++) {
            const int at = UI_SelectEquipRow(player, row) - UI_SELECT_ID_EQUIP_ROW;
            Test_Check(at >= 0 && at < UI_SELECT_EQUIP_ROWS * UI_SELECT_PLAYERS && !used[at], "every rack slot has one id");
            used[at] = true;
        }
    }
    Test_Check(UI_SelectEquipRow(UI_SELECT_PLAYERS - 1, UI_SELECT_EQUIP_COLUMNS) < UI_SELECT_ID_EQUIP_VIEW,
               "the rack ids end below the 3D boxes");
    Test_Check(UI_SelectStateGet() != nullptr && UI_SelectStateGet() == UI_SelectStateGet(), "one shared state");
}

static void check_select_viewports(void)
{
    static const int views[] = {UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_ID_EQUIP_VIEW, UI_SELECT_ID_EQUIP_ITEM_VIEW};
    static const int strangers[] = {INT_MIN,
                                    -1,
                                    0,
                                    UI_SELECT_ID_CHARACTER_VIEW - 1,
                                    UI_SELECT_ID_CHARACTER_VIEW + UI_SELECT_PLAYERS,
                                    UI_SELECT_ID_EQUIP_VIEW - 1,
                                    UI_SELECT_ID_EQUIP_VIEW + UI_SELECT_PLAYERS,
                                    UI_SELECT_ID_EQUIP_ITEM_VIEW + UI_SELECT_PLAYERS,
                                    INT_MAX};
    MwuiRect rect = {1.0f, 2.0f, 3.0f, 4.0f};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++)
        Test_Check(UI_SelectViewportRect(strangers[i], 640.0f, 480.0f, &rect) == MOTECH_ERR_NOT_FOUND,
                   "an id that is no 3D box is not found");
    static const float bad[] = {0.0f, -0.0f, -1.0f, NAN, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Test_Check(UI_SelectViewportRect(views[0], bad[i], 480.0f, &rect) == MOTECH_ERR_INVALID &&
                       UI_SelectViewportRect(views[0], 640.0f, bad[i], &rect) == MOTECH_ERR_INVALID,
                   "a target with no size is refused");
    }
    Test_Check(rect.x0 == 1.0f && rect.y0 == 2.0f && rect.x1 == 3.0f && rect.y1 == 4.0f, "a refusal writes nothing");
    Test_Check(UI_SelectViewportRect(views[0], 640.0f, 480.0f, nullptr) == MOTECH_ERR_INVALID, "no output is refused");

    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        for (size_t v = 0; v < sizeof views / sizeof views[0]; v++) {
            for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
                Test_Check(UI_SelectViewportRect(views[v] + player, w, h, &rect) == MOTECH_OK && rect.x0 >= 0.0f &&
                               rect.y0 >= 0.0f && rect.x1 <= w && rect.y1 <= h && rect.x1 > rect.x0 && rect.y1 > rect.y0,
                           test_matrix_sizes[s].label);
            }
        }
    }
}

/** Walks every direction from the row under each cursor and checks that a move always lands on a row of the page. */
static void walk_page(int seats)
{
    static const MwuiInput ways[] = {MWUI_IN_UP, MWUI_IN_DOWN, MWUI_IN_LEFT, MWUI_IN_RIGHT};
    for (int seat = 0; seat < seats; seat++) {
        for (size_t i = 0; i < sizeof ways / sizeof ways[0]; i++) {
            if (press(ways[i], seat) == 0)
                continue;
            Test_Check(s_action.seat == seat, "the action carries its seat");
            Test_Check(s_action.kind == MWUI_ACT_ADJUST ? s_action.delta == -1 || s_action.delta == 1
                                                        : s_action.kind == MWUI_ACT_FOCUS && row_focusable(s_action.id),
                       "a move turns a row or lands on one");
        }
    }
}

static void check_character_page(const UI_Assets *assets)
{
    /* No character unlocked and nobody seated: only the question mark and the strap can be pointed at. */
    s_game = (UI_SelectState){0};
    open_screen(assets, UI_SELECT_OWNER_CHARACTER);
    Test_Check(row_focusable(UI_SELECT_ID_CHARACTER_RANDOM) && row_focusable(UI_SELECT_ID_CHARACTER_COSTUME) &&
                   !row_focusable(UI_SELECT_ID_CHARACTER_CELL),
               "an empty roster offers no portrait");
    static const int strangers[] = {0, 3, UI_SELECT_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++)
        Test_Check(press(MWUI_IN_ACCEPT, strangers[i]) == 0, "a seat with no player does nothing");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0.0f, 0.0f) == MOTECH_ERR_INVALID, "a negative seat is refused");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, NAN, 0.0f) == MOTECH_ERR_INVALID, "a pointer that is no number is refused");

    /* Cells and costume counts outside their tables still draw, and the cursors still land on rows of the page. */
    static const int cells[] = {-1, UI_SELECT_ROSTER, 99};
    static const int costumes[] = {INT_MIN, 0, INT_MAX};
    for (size_t c = 0; c < sizeof cells / sizeof cells[0]; c++) {
        s_game = (UI_SelectState){0};
        for (int i = 0; i < UI_SELECT_ROSTER; i++)
            s_game.open[i] = true;
        for (int i = 0; i < UI_SELECT_PLAYERS; i++)
            s_game.seat[i] = (UI_SelectSeat){true, true, cells[c], costumes[c], costumes[c]};
        open_screen(assets, UI_SELECT_OWNER_CHARACTER);
        walk_page(UI_SELECT_PLAYERS);
    }

    /* A full table walks every row. */
    for (int i = 0; i < UI_SELECT_PLAYERS; i++)
        s_game.seat[i] = (UI_SelectSeat){true, true, i == 0 ? 0 : UI_SELECT_ROSTER - 1, 0, UI_SELECT_COSTUMES};
    open_screen(assets, UI_SELECT_OWNER_CHARACTER);
    walk_page(UI_SELECT_PLAYERS);
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++)
        draw(assets, (float)test_matrix_sizes[s].width, (float)test_matrix_sizes[s].height, test_matrix_sizes[s].label);
}

static void check_equipment_page(const UI_Assets *assets)
{
    static const int columns[] = {-1, 0, UI_SELECT_EQUIP_COLUMNS, UI_SELECT_EQUIP_ROWS, 99};
    for (size_t c = 0; c < sizeof columns / sizeof columns[0]; c++) {
        s_game = (UI_SelectState){0};
        for (int i = 0; i < UI_SELECT_PLAYERS; i++)
            s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .column = columns[c]};
        open_screen(assets, UI_SELECT_OWNER_EQUIPMENT);
        walk_page(UI_SELECT_PLAYERS);
    }
    /* A character that keeps its own weapons has one row, which every direction leaves alone. */
    s_game = (UI_SelectState){0};
    s_game.loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true, .fixed = true, .column = 2};
    open_screen(assets, UI_SELECT_OWNER_EQUIPMENT);
    Test_Check(row_focusable(UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS)) && !row_focusable(UI_SelectEquipRow(0, 0)),
               "a fixed rack offers OK alone");
    Test_Check(press(MWUI_IN_UP, 0) == 0 && press(MWUI_IN_DOWN, 0) == 0, "the one row does not move");
    Test_Check(press(MWUI_IN_ACCEPT, 0) == 1 && s_action.id == UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS),
               "and accepts");
}

static void check_join_page(const UI_Assets *assets)
{
    /* Bots with no words still have their rows. */
    s_game = (UI_SelectState){.bots = UI_SELECT_BOTS};
    open_screen(assets, UI_SELECT_OWNER_JOIN);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_JOIN_ROW, "the cursor starts on the first bot");
    Test_Check(press(MWUI_IN_UP, 0) == 0, "up from the first row does not wrap");
    Test_Check(press(MWUI_IN_LEFT, 0) == 1 && s_action.kind == MWUI_ACT_ADJUST && s_action.delta == -1,
               "left turns the character back");
    Test_Check(press(MWUI_IN_RIGHT, 0) == 1 && s_action.kind == MWUI_ACT_ADJUST && s_action.delta == 1,
               "right turns the character on");
    for (int bot = 1; bot < UI_SELECT_BOTS; bot++)
        Test_Check(press(MWUI_IN_DOWN, 0) == 1 && s_action.id == UI_SELECT_ID_JOIN_ROW + bot, "down steps one bot");
    Test_Check(press(MWUI_IN_DOWN, 0) == 0, "down from the last row does not wrap");

    (void)snprintf(s_game.join[0].name, sizeof s_game.join[0].name, "ADON");
    (void)snprintf(s_game.join[0].tier, sizeof s_game.join[0].tier, "EASY");
    (void)snprintf(s_game.join[1].name, sizeof s_game.join[1].name, "CAMPAIGNER");
    open_screen(assets, UI_SELECT_OWNER_JOIN);
    Test_Check(spelled("ADON") && spelled("EASY") && spelled("CAMPAIGNER"), "the values show");
}

/* ---- the expansions page ----------------------------------------------------------------------------------------- */

static void exp_query(void *ctx, ExpansionsStatus *out)
{
    (void)ctx;
    *out = s_status;
}

static int exp_add_rom(void *ctx)
{
    (void)ctx;
    ++s_hooked.roms;
    return MOTECH_ERR_NOT_FOUND;
}

static int exp_cycle(void *ctx, int delta)
{
    (void)ctx;
    ++s_hooked.cycles;
    s_hooked.delta = delta;
    return MOTECH_ERR_NOT_FOUND;
}

static int exp_refresh(void *ctx)
{
    (void)ctx;
    ++s_hooked.refreshes;
    return MOTECH_ERR_NOT_FOUND;
}

static void check_expansions_lists(const UI_Assets *assets)
{
    Expansions_Bind(nullptr);
    open_screen(assets, EXPANSIONS_SCREEN_OWNER);
    Test_Check(spelled("PACKS:NONE") && spelled("OVERRIDES:0FILES") && spelled("VANILLA"), "no hooks reads as nothing");

    const ExpansionsHooks hooks = {.query = exp_query};
    Expansions_Bind(&hooks);
    s_status = (ExpansionsStatus){.extra_pk3_count = 1, .override_files = 1};
    (void)snprintf(s_status.active_mod, sizeof s_status.active_mod, "unlabelled");
    open_screen(assets, EXPANSIONS_SCREEN_OWNER);
    Test_Check(spelled("PACKS:+1PACK") && !spelled("+1PACKS"), "one extra pack is singular");
    Test_Check(spelled("OVERRIDES:1FILE") && !spelled("1FILES"), "one override is singular");
    Test_Check(spelled("VANILLA"), "a mod with no label reads as vanilla");

    s_status = (ExpansionsStatus){.has_us_rev1 = true, .has_eu = true, .extra_pk3_count = 2};
    (void)snprintf(s_status.active_mod_label, sizeof s_status.active_mod_label, "DINO MOD");
    (void)snprintf(s_status.notice, sizeof s_status.notice, "RELOADED");
    open_screen(assets, EXPANSIONS_SCREEN_OWNER);
    Test_Check(spelled("PACKS:US1.1,EU,+2PACKS"), "editions and packs are listed in order");
    Test_Check(spelled("DINOMOD") && spelled("RELOADED") && !spelled("VANILLA"), "the label and the notice show");
}

static void check_expansions_actions(const UI_Assets *assets)
{
    /* Hooks that are all missing are skipped, and the page stays. */
    Expansions_Bind(&(const ExpansionsHooks){0});
    open_screen(assets, EXPANSIONS_SCREEN_OWNER);
    for (int id = EXP_MOD; id <= EXP_REFRESH; id++) {
        const MwuiAction go = {.kind = MWUI_ACT_ACTIVATE, .id = id};
        Test_Check(Expansions_Action(&go) == MOTECH_OK, "a row with no hook is harmless");
    }

    const ExpansionsHooks hooks = {.add_rom = exp_add_rom, .cycle_mod = exp_cycle, .refresh = exp_refresh};
    Expansions_Bind(&hooks);
    s_hooked = (typeof(s_hooked)){0};
    open_screen(assets, EXPANSIONS_SCREEN_OWNER);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == EXP_ADD_ROM, "the cursor starts on the ROM picker");
    Test_Check(press(MWUI_IN_UP, 0) == 1 && s_action.id == EXP_MOD, "up reaches the mod");
    Test_Check(press(MWUI_IN_UP, 0) == 0, "up from the first row does not wrap");
    Test_Check(press(MWUI_IN_LEFT, 0) == 1 && s_hooked.cycles == 1 && s_hooked.delta == -1, "left cycles back");
    /* The other two turns go straight to the page, so they do not lean on where a rebuild leaves the cursor. */
    const MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = EXP_MOD, .delta = 1};
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = EXP_MOD};
    Test_Check(Expansions_Action(&turn) == MOTECH_OK && s_hooked.cycles == 2 && s_hooked.delta == 1, "a turn cycles on");
    Test_Check(Expansions_Action(&accept) == MOTECH_OK && s_hooked.cycles == 3 && s_hooked.delta == 1,
               "accept cycles on");

    static const MwuiAction idle[] = {
        {.kind = MWUI_ACT_NONE, .id = EXP_ADD_ROM},  {.kind = MWUI_ACT_FOCUS, .id = EXP_ADD_ROM},
        {.kind = MWUI_ACT_LEVEL, .id = EXP_MOD},     {.kind = MWUI_ACT_ADJUST, .id = EXP_ADD_ROM, .delta = 1},
        {.kind = MWUI_ACT_ACTIVATE, .id = 0},        {.kind = MWUI_ACT_ACTIVATE, .id = INT_MAX},
        {.kind = MWUI_ACT_ACTIVATE, .id = INT_MIN},
    };
    for (size_t i = 0; i < sizeof idle / sizeof idle[0]; i++)
        Test_Check(Expansions_Action(&idle[i]) == MOTECH_OK, "an action for no row is ignored");
    Test_Check(s_hooked.cycles == 3 && s_hooked.roms == 0 && s_hooked.refreshes == 0, "and calls no hook");

    const MwuiAction back = {.kind = MWUI_ACT_ACTIVATE, .id = EXP_BACK};
    Test_Check(Expansions_Action(&back) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1, "back closes the page");
    Test_Check(Expansions_Action(&back) == MOTECH_ERR_NOT_FOUND, "a closed page does not close again");
}

/* ---- the boot overlay -------------------------------------------------------------------------------------------- */

/** Draws one frame with no console and returns its quad count. */
static int frame_quads(const UI_Assets *assets, float width, float height)
{
    s_drawn = (Drawn){0};
    Test_Check(UI_FrameEmit(assets, &k_api, nullptr, width, height, 0.0f) == MOTECH_OK, "the frame draws");
    return s_drawn.quads;
}

static void check_boot(const UI_Assets *assets)
{
    UI_Shutdown();
    UI_FadeReset();
    MoTechVfs *empty = motech_vfs_create();
    Test_Check(empty && UI_Reload(empty) != MOTECH_OK, "a reload from nothing is refused");
    Test_Check(UI_Draw(&k_api, nullptr, 640.0f, 480.0f, 240.0f) == MOTECH_ERR_CONTRACT, "and boots nothing");
    motech_vfs_destroy(empty);

    /* The veil, the track and the fill, then every glyph of the percentage and the caption with its shadow. */
    UI_ProgressOverlaySet(true, 0.5f, "AB");
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 3 + 2 * (3 + 2), "a half full bar with a caption");
    UI_ProgressOverlaySet(true, 0.5f, nullptr);
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 3 + 2 * (3 + 2), "an active bar keeps its caption");
    UI_ProgressOverlaySet(true, 0.5f, "");
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 3 + 2 * (3 + 2), "an empty caption keeps it too");
    UI_ProgressOverlaySet(false, 0.5f, nullptr);
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 0, "a hidden bar draws nothing");
    UI_ProgressOverlaySet(true, -1.0f, nullptr);
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 2 + 2 * 2, "hiding forgot the caption and below zero is 0%");
    UI_ProgressOverlaySet(true, -INFINITY, nullptr);
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 2 + 2 * 2, "minus infinity is an empty bar");
    UI_ProgressOverlaySet(false, 0.0f, "XY");
    UI_ProgressOverlaySet(true, 0.0f, nullptr);
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 2 + 2 * (2 + 2), "a caption set while hidden shows later");

    const float most = (float)MOTECH_RENDER_MAX_DIMENSION;
    Test_Check(frame_quads(assets, 1.0f, 1.0f) >= 1, "a one pixel target still takes the veil");
    Test_Check(frame_quads(assets, most, most) >= 1, "the largest target draws");
    Test_Check(UI_FrameEmit(assets, &k_api, nullptr, nextafterf(most, INFINITY), 480.0f, 240.0f) == MOTECH_ERR_INVALID &&
                   UI_FrameEmit(assets, &k_api, nullptr, 640.0f, -0.0f, 240.0f) == MOTECH_ERR_INVALID,
               "a side outside the renderer's range is refused");

    UI_Shutdown();
    Test_Check(frame_quads(assets, 640.0f, 480.0f) == 0, "shutdown takes the bar down");
}

/* ---- the button icons -------------------------------------------------------------------------------------------- */

static void check_icon_scales(void)
{
    static const struct {
        int asked, used;
    } scales[] = {{INT_MIN, 1}, {-1, 1}, {0, 1}, {1, 1}, {8, 8}, {9, 8}, {INT_MAX, 8}};
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        Test_Check(button_icon_width(scales[i].asked) == BTN_ICON_COLS * scales[i].used &&
                       button_icon_height(scales[i].asked) == BTN_ICON_ROWS * scales[i].used,
                   "a scale is held to its range");
        int w = 0, h = 0, unit_w = 0;
        button_icon_size(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, 1, &unit_w, nullptr);
        button_icon_size(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, scales[i].asked, &w, &h);
        Test_Check(unit_w > 0 && w == unit_w * scales[i].used && h == BTN_ICON_ROWS * scales[i].used,
                   "a cap size follows the same range");
    }
    button_icon_size(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, 1, nullptr, nullptr);
}

/** Reads a number at run time, as a damaged value would arrive. */
static int read_value(const char *text)
{
    return (int)strtol(text, nullptr, 10);
}

static void check_icon_ranges(void)
{
    static const char *const strangers[] = {"-1", "1000"};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        const int value = read_value(strangers[i]);
        const InputFamily family = (InputFamily)value;
        const PromptGlyph glyph = (PromptGlyph)value;
        Test_Check(!input_family_name(family) && !button_icon_label(family, PROMPT_CONFIRM) &&
                       !button_icon_cap_name(family, PROMPT_CONFIRM),
                   "a family out of range has no name, label or cap");
        Test_Check(!button_icon_label(INPUT_FAMILY_XBOX, glyph) && !button_icon_cap_name(INPUT_FAMILY_XBOX, glyph),
                   "a glyph out of range has no label or cap");
    }
    Test_Check(!input_family_name(INPUT_FAMILY_COUNT) && !button_icon_label(INPUT_FAMILY_XBOX, PROMPT_COUNT),
               "the counts are out of range");
    Test_Check(input_family_detect(0, 0, 0, 0, nullptr) == MOTECH_ERR_INVALID &&
                   input_player_family(0, nullptr) == MOTECH_ERR_INVALID &&
                   input_menu_family(nullptr) == MOTECH_ERR_INVALID,
               "no output is refused");

    for (int f = 0; f < INPUT_FAMILY_COUNT; f++) {
        for (int g = 0; g < PROMPT_COUNT; g++) {
            const InputFamily family = (InputFamily)f;
            const PromptGlyph glyph = (PromptGlyph)g;
            Test_Check((button_icon_cap_name(family, glyph) == nullptr) == (family == INPUT_FAMILY_GENERIC),
                       "only the generic family has no pack art");
            static const MoTechSeatLayout layouts[] = {MOTECH_SEAT_SOUTH_CONFIRM, MOTECH_SEAT_EAST_CONFIRM};
            for (size_t l = 0; l < sizeof layouts / sizeof layouts[0]; l++) {
                const PromptGlyph shown = button_icon_glyph_for_layout(family, layouts[l], glyph);
                Test_Check(shown >= 0 && shown < PROMPT_COUNT, "a layout answers a glyph");
                Test_Check(glyph == PROMPT_CONFIRM || glyph == PROMPT_BACK || glyph == PROMPT_RESPAWN || shown == glyph,
                           "a layout swaps the face pair alone");
            }
        }
    }
    static const int targets[] = {INT_MIN, -1, INT_MAX};
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; i++)
        Test_Check(button_icon_glyph_for_target(targets[i]) == PROMPT_CONFIRM &&
                       button_icon_glyph_for_menu_target(targets[i]) == PROMPT_CONFIRM,
                   "an unknown target reads as confirm");
}

static void check_icon_nodes(void)
{
    MwuiNode node = {0};
    char key[STEEL_CAP_KEY_MAX] = "";
    Test_Check(button_icon_node(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, nullptr, key) == -1 &&
                   button_icon_node(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, &node, nullptr) == -1,
               "a missing argument is refused");
    const int stranger = read_value("1000");
    Test_Check(button_icon_node((InputFamily)stranger,PROMPT_CONFIRM, &node, key) == 0 && node.kind == MWUI_IMAGE &&
                   node.text_key == key && node.min_w > 0.0f,
               "a family out of range draws a blank cap");
}

/**
 * Builds assets that hold every archive picture under its key.
 * @return The assets, whose pixels live as long as the program.
 */
static UI_Assets *fixture_assets(void)
{
    static uint8_t pixel[4] = {200, 200, 200, 200};
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    static MoTechImage skins[MWUI_SKIN_COUNT];
    static const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, s_font};
    static const MoTechImage one = {1, 1, pixel};
    memset(s_font, 255, sizeof s_font);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    metrics.bank_count = UI_FONT_BANKS_MAX;
    const MoTechImage *banks[UI_FONT_BANKS_MAX];
    for (size_t i = 0; i < UI_FONT_BANKS_MAX; i++)
        banks[i] = &atlas;
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, pixel}, {1, 1, pixel}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets wrap the fixture");
    for (int i = 0; i < RECORDS; i++) {
        char key[8];
        (void)snprintf(key, sizeof key, "%04d", i);
        Test_Check(UI_AssetsAddImage(assets, key, &one) == MOTECH_OK, "a picture joins the set");
    }
    return assets;
}

int main(void)
{
    ui_test_pack_load();
    UI_Assets *assets = fixture_assets();
    UI_ScreensSelect();
    UI_ScreensExpansions();

    check_select_ids();
    check_select_viewports();
    check_character_page(assets);
    check_equipment_page(assets);
    check_join_page(assets);
    check_expansions_lists(assets);
    check_expansions_actions(assets);
    check_icon_scales();
    check_icon_ranges();
    check_icon_nodes();
    check_boot(assets); /* last: its shutdown unloads the steel cap pack */

    UI_AssetsFree(assets);
    return 0;
}
