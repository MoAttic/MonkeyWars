/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_team_select.c
 * @brief The TEAMS page: two people against bots, the notice of one team for everyone, a list longer than the page and more
 *        teams than the page keeps pictures of, and the parts the match options show.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "ui_test_pack.h"
#include "../archive_art.h"
#include "../screens/match_ids.h"
#include "../screens/team_select.h"
#include "../ui_scene.h"
#include "../ui_screen.h"

enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512 };
/** The most quads of one frame the checks read. */
enum { MAX_QUADS = 4096 };

static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static const UI_Font *s_menu_font; /* the font of the assets, over copies of s_font */
static MoTechQuad s_quads[MAX_QUADS];
static int s_count, s_glyphs, s_red;
static TeamSelectView s_game;
static MwuiAction s_action;
static UI_Assets *s_assets;

/* ---- the game behind the page ------------------------------------------------------------------------------------- */

void G_TeamSelectSnapshot(TeamSelectView *view) {
    *view = s_game;
}

int Setup_Prepare(void) {
    return MOTECH_OK;
}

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

/* ---- the renderer ------------------------------------------------------------------------------------------------- */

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
    s_glyphs += glyph;
    s_red += glyph && quad->color.r == 255 && quad->color.g == 0x43 && quad->color.b == 0x22 && quad->color.a == 255;
    if (!glyph) {
        Test_Check(s_count < MAX_QUADS, "a frame of the page has room");
        s_quads[s_count++] = *quad;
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
        Test_Check(snprintf(key, sizeof key, "%04d", i) == 4, "a key has four digits");
        pictures[i] = (MoTechImage){PICTURE, PICTURE, s_pictures[i]};
        Test_Check(UI_AssetsAddImage(assets, key, &pictures[i]) == MOTECH_OK, "one set holds the whole archive");
    }
    s_menu_font = UI_AssetsFont(assets);
    return assets;
}

/* ---- helpers ------------------------------------------------------------------------------------------------------ */

/** Sets the game to a match: people first, then bots, fighter n in the team the callback of the case gives. */
static void game_of(uint32_t people, uint32_t bots, uint32_t teams, uint32_t first, uint32_t cursor,
                    uint32_t (*team_of)(uint32_t place)) {
    s_game = (TeamSelectView){.fighters = people + bots, .teams = teams, .first = first, .cursor = cursor, .mode = "LAST STAND"};
    for (uint32_t at = 0; at < TEAM_SELECT_ROWS && first + at < s_game.fighters; at++) {
        const uint32_t place = first + at;
        s_game.row[at] = (TeamSelectRow){.bot = place >= people, .number = (place < people ? place : place - people) + 1,
                                         .portrait = 20 + (int)at, .team = team_of(place)};
    }
}

static uint32_t people_first(uint32_t place) {
    return place < 2 ? 0 : 1;
}
static uint32_t all_one(uint32_t place) {
    (void)place;
    return 0;
}
static uint32_t each_own(uint32_t place) {
    return place;
}

/** Draws the page at every size of the matrix and last at 1920 by 1080, which the checks that follow read. */
static void draw_page(void) {
    static const float odd[][2] = {{1, 1}, {96, 96}, {3440, 1440}, {1080, 1920}, {1920, 1080}};
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT + sizeof odd / sizeof odd[0]; i++) {
        const bool table = i < TEST_MATRIX_SIZE_COUNT;
        const float w = table ? (float)test_matrix_sizes[i].width : odd[i - TEST_MATRIX_SIZE_COUNT][0];
        const float h = table ? (float)test_matrix_sizes[i].height : odd[i - TEST_MATRIX_SIZE_COUNT][1];
        s_count = 0;
        s_glyphs = 0;
        s_red = 0;
        Test_Check(UI_SceneEmit(s_assets, &k_api, w, h) == MOTECH_OK, "the page draws at every size");
    }
}

static void open_page(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(TeamSelect_HoldPage(&s_game) == MOTECH_OK && UI_ScreenOpen(TEAM_SELECT_OWNER) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    draw_page();
}

/** Finds the row of an id the cursor can stand on. */
static bool row_of(int id, UI_SceneRow *out) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id && rows[i].focusable) {
            *out = rows[i];
            return true;
        }
    }
    return false;
}

/** The quads that drew a picture, and the last one of them. */
static int drawn(const char *key, MoTechQuad *last) {
    const MoTechImage *image = UI_AssetsImage(s_assets, key);
    int count = 0;
    for (int i = 0; image && i < s_count; i++) {
        if (s_quads[i].image && s_quads[i].image->rgba == image->rgba) {
            *last = s_quads[i];
            count++;
        }
    }
    return count;
}

/** Checks that a quad stands on a box of the page, to two pixels. */
static void check_at(const MoTechQuad *quad, float x, float y, float w, float h, const char *what) {
    if (fabsf(quad->dst.x - x) > 2.0f || fabsf(quad->dst.y - y) > 2.0f || fabsf(quad->dst.w - w) > 2.0f ||
        fabsf(quad->dst.h - h) > 2.0f) {
        (void)fprintf(stderr, "%s: %g %g %g %g\n", what, (double)quad->dst.x, (double)quad->dst.y, (double)quad->dst.w,
                      (double)quad->dst.h);
        Test_Check(false, "the page keeps the places of its drawing");
    }
}

/* ---- the checks --------------------------------------------------------------------------------------------------- */

/** The palette, against the reference values of its drawing. */
static void check_looks(void) {
    static const struct {
        uint32_t team, fill;
        int pattern;
    } k_looks[] = {{0, 0xEB3C1E, 0},    {1, 0x3C82FF, 0},      {11, 0xF000E1, 0},     {12, 0xFBAC05, 1},
                   {13, 0x9665E5, 1},   {14, 0x09CA87, 1},     {15, 0xFEC8C4, 1},     {31, 0xCE4DA3, 2},
                   {63, 0xC3D8FF, 1},   {100, 0x0EAAC6, 0},    {255, 0x8AF57C, 1},    {1000, 0xA978FA, 3},
                   {65535, 0xACDFFE, 1}, {1000000, 0x8A86FF, 1}, {4294967294u, 0x0FC1CB, 1}};
    for (size_t i = 0; i < sizeof k_looks / sizeof k_looks[0]; i++) {
        const TeamLook look = Team_Look(k_looks[i].team);
        const uint32_t fill = (uint32_t)look.fill[0] * 0x10000u + (uint32_t)look.fill[1] * 0x100u + look.fill[2];
        Test_Check(fill == k_looks[i].fill && look.pattern == k_looks[i].pattern, "a team has the look of the palette");
        Test_Check(look.outline[0] == 12 && look.outline[1] == 10 && look.outline[2] == 10, "every team has the dark edge");
    }
}

/** Two people against two bots, at the places of the drawing. */
static void check_two_against_bots(void) {
    MoTechQuad quad = {0};
    UI_SceneRow row;
    game_of(2, 2, 2, 0, 1, people_first);
    open_page();
    for (int i = 0; i < 4; i++)
        Test_Check(row_of(TEAM_SELECT_ID_ROW + i, &row), "each person and each bot has a row");
    Test_Check(!row_of(TEAM_SELECT_ID_ROW + 4, &row), "and nobody else has");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == TEAM_SELECT_ID_ROW + 1, "the cursor stands on the second person");
    Test_Check(drawn("team/0", &quad) == 4, "both people wear team 1 on their frame and their swatch");
    check_at(&quad, 1290, 128 + 92 + 7, 60, 60, "the swatch of the second row");
    Test_Check(drawn("team/1", &quad) == 4, "both bots wear team 2");
    check_at(&quad, 1290, 128 + 3 * 92 + 7, 60, 60, "the swatch of the fourth row");
    Test_Check(drawn("0020", &quad) == 1, "a row has the portrait of its fighter");
    check_at(&quad, 726, 134, 62, 62, "the first portrait");
    Test_Check(drawn(UI_ART_ARROW_LEFT, &quad) == 1, "the row under the cursor has its arrows alone");
    check_at(&quad, 1256, 128 + 92 + 21, 17, 32, "the left arrow");
    Test_Check(drawn("team/up", &quad) == 0 && drawn("team/down", &quad) == 0, "a list that fits has no scroll mark");
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 1, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST &&
                   s_action.id == TEAM_SELECT_ID_ROW + 1 && s_action.delta == 1,
               "right turns the team of the fighter, from any pad");
    Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                   s_action.id == TEAM_SELECT_ID_DEAL,
               "the strap deals again");
    const MoTechImage *red = UI_AssetsImage(s_assets, "team/0");
    const uint8_t *middle = red ? &red->rgba[((size_t)red->width * 60 + 60) * 4] : nullptr;
    Test_Check(middle && middle[0] == 0xEB && middle[1] == 0x3C && middle[2] == 0x1E && red->rgba[0] == 12,
               "the swatch has the colour of the team inside its dark edge");
}

/** The notice comes and goes with its cause, and adds its twenty letters. */
static void check_notice(void) {
    game_of(2, 2, 2, 0, 3, all_one);
    open_page();
    const int without = s_glyphs;
    s_game.one_holds_all = true;
    Test_Check(UI_ScreenRefresh(TEAM_SELECT_OWNER) == MOTECH_OK, "the page refreshes");
    draw_page();
    Test_Check(s_glyphs == without + 20 && s_red == 20, "the page says in red that one team holds everyone");
    s_game.one_holds_all = false;
    Test_Check(UI_ScreenRefresh(TEAM_SELECT_OWNER) == MOTECH_OK, "the page refreshes");
    draw_page();
    Test_Check(s_glyphs == without && s_red == 0, "the notice goes with its cause, and nothing else is red");
}

/** A long list shows eight rows and the fighter before and after them, and every step stays on the list. */
static void check_long_list(void) {
    MoTechQuad quad = {0};
    UI_SceneRow row;
    game_of(2, 98, 100, 18, 21, each_own);
    open_page();
    Test_Check(drawn("team/up", &quad) == 1 && drawn("team/down", &quad) == 1, "a mark shows on each side with more fighters");
    for (int place = 0; place < 100; place++)
        Test_Check(row_of(TEAM_SELECT_ID_ROW + place, &row) == (place >= 17 && place <= 26),
                   "the page has the eight rows and one more on each side");
    game_of(2, 98, 100, 18, 25, each_own);
    open_page();
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS &&
                   s_action.id == TEAM_SELECT_ID_ROW + 26,
               "down from the last row goes on to the next fighter");
    game_of(2, 98, 100, 18, 18, each_own);
    open_page();
    Test_Check(UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.id == TEAM_SELECT_ID_ROW + 17,
               "up from the first row goes back to the one before");
    /* Far more teams than the page keeps pictures of, one screen change a step. */
    for (uint32_t first = 0; first + TEAM_SELECT_ROWS <= 100; first += 3) {
        char key[24];
        game_of(2, 98, 100, first, first, each_own);
        Test_Check(TeamSelect_HoldPage(&s_game) == MOTECH_OK && UI_ScreenRefresh(TEAM_SELECT_OWNER) == MOTECH_OK,
                   "the page scrolls through any number of teams");
        s_count = 0;
        Test_Check(UI_SceneEmit(s_assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "and draws each of them");
        Test_Check(snprintf(key, sizeof key, "team/%u", first + 7) < (int)sizeof key, "a key fits");
        Test_Check(drawn(key, &quad) == 2, "in the look of its own");
    }
}

/** The lower bay follows the match, and a view the page cannot show opens no page. */
static void check_bay_and_refusals(void) {
    MatchState *match = Match_StateGet();
    UI_SceneRow rows[MAX_IDS];
    game_of(1, 1, 2, 0, 0, each_own);
    for (match->selection = 0; match->selection < 2; match->selection++) {
        open_page();
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
        int views = 0;
        for (int i = 0; i < count; i++)
            views += rows[i].id == TEAM_SELECT_ID_ARENA && rows[i].kind == MWUI_VIEWPORT;
        Test_Check(views == match->selection, "an arena has its view and a Gauntlet has none");
    }
    MoTechQuad quad = {0};
    match->category = MATCH_CATEGORY_PACK;
    memcpy(match->plan, "0150", sizeof "0150");
    open_page();
    Test_Check(drawn("0150", &quad) == 1, "a pack arena shows its plan");
    *match = (MatchState){.count = {1, 1}};

    static const TeamSelectView k_bad[] = {{.fighters = 4, .teams = 0},
                                           {.fighters = 4, .teams = 2, .cursor = 4},
                                           {.fighters = 20, .teams = 2, .cursor = 8, .first = 0},
                                           {.fighters = 20, .teams = 2, .cursor = 2, .first = 3}};
    for (size_t i = 0; i < sizeof k_bad / sizeof k_bad[0]; i++) {
        s_game = k_bad[i];
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(TEAM_SELECT_OWNER) != MOTECH_OK, "a view with no such row opens no page");
    }
}

/** The value and the swatches of the TEAMS row of the match options. */
static void check_option_parts(void) {
    MwuiNode nodes[TEAM_SELECT_OPTION_SWATCHES];
    Test_Check(strcmp(TeamSelect_OptionValue(0), "OFF") == 0 && strcmp(TeamSelect_OptionValue(4294967295u), "4294967295") == 0,
               "the value is off or the number");
    Test_Check(TeamSelect_OptionSwatches(nodes, 0) == 0 && TeamSelect_OptionSwatches(nodes, 2) == 2, "each team has a swatch");
    Test_Check(TeamSelect_HoldOptions(2) == MOTECH_OK && UI_AssetsImage(s_assets, "team/0") && UI_AssetsImage(s_assets, "team/4"),
               "their pictures are held, and the first teams outlive a page of a hundred");
    Test_Check(strcmp(nodes[0].text_key, "team/0") == 0 && strcmp(nodes[1].text_key, "team/1") == 0 &&
                   nodes[1].cells.x > nodes[0].cells.x + nodes[0].cells.w,
               "the swatches stand side by side in the order of the teams");
    Test_Check(TeamSelect_OptionSwatches(nodes, 1000) == TEAM_SELECT_OPTION_SWATCHES &&
                   nodes[TEAM_SELECT_OPTION_SWATCHES - 1].cells.x + nodes[0].cells.w < 277,
               "as many as the glass has room for");
}

/** Runs the checks of the page. */
int main(void) {
    static int vfs;
    ui_test_pack_load();
    s_assets = fixture_assets();
    Test_Check(TeamSelect_HoldOptions(1) == MOTECH_ERR_INVALID, "no menu assets take no picture");
    Test_Check(UI_ScreenBind(s_assets, (MoTechVfs *)&vfs) == MOTECH_OK, "the assets are bound");
    UI_ScreensTeams();
    check_looks();
    check_two_against_bots();
    check_notice();
    check_long_list();
    check_bay_and_refusals();
    check_option_parts();
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the assets are let go");
    UI_AssetsFree(s_assets);
    return 0;
}
