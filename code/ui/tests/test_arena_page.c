/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arena_page.c
 * @brief The arena page with pack arenas: the fifth chain shows ten links around the chosen one, the cursor reaches every row,
 *        and the lower bay holds glass until the plan is there.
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
#include "../screens/team_select.h"
#include "../ui_screen.h"

enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512 };

static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static const UI_Font *s_menu_font; /* the font of the assets, over copies of s_font */
static uint8_t s_plan[PICTURE * PICTURE * 4];
static int s_plan_quads, s_link_quads;
/* What the last frame drew of each ghost chain, known by its alpha: the links, their centre and the top upright. */
static int s_ghost_links[PAGE_GHOSTS];
static float s_ghost_centre[PAGE_GHOSTS], s_ghost_first_link, s_ghost_first_upright;
/* The alpha of a live chain link, as the screen draws it. */
enum { LIVE_ALPHA = 65 };
static bool s_bar_drawn, s_ghost_over_bar;
/* The veiled totems of the last frame in draw order, and whether one came before a ghost link or after the bar. */
static const uint8_t *s_totem_rgba;
static int s_totems, s_totem_alphas[PAGE_TOTEMS];
static MoTechRect s_totem_boxes[PAGE_TOTEMS];
static bool s_totem_misplaced;
/* The sides of the glyphs drawn under the glass, where the name of the arena stands. */
static float s_name_left, s_name_right;
/* The sides of the glyphs drawn over the glass, where the name of the mode stands, and how many there are. */
static float s_mode_left, s_mode_right, s_mode_bottom;
static int s_mode_glyphs;

int Setup_Prepare(void) {
    return MOTECH_OK;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

/** No page here opens TEAMS. */
void G_TeamSelectSnapshot(TeamSelectView *view) {
    memset(view, 0, sizeof *view);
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
    const bool glyph = ui_test_is_bank(quad->image, s_menu_font);
    s_plan_quads += quad->image && quad->image->rgba == s_plan;
    s_link_quads += quad->image && quad->image->rgba == s_pictures[link];
    const long upright = strtol(UI_ART_LINK_UPRIGHT, nullptr, 10);
    if (glyph && quad->dst.y >= 975.0f && quad->dst.y < 1040.0f) {
        s_name_left = fminf(s_name_left, quad->dst.x);
        s_name_right = fmaxf(s_name_right, quad->dst.x + quad->dst.w);
    }
    if (glyph && quad->dst.y < 88.0f) {
        s_mode_left = fminf(s_mode_left, quad->dst.x);
        s_mode_right = fmaxf(s_mode_right, quad->dst.x + quad->dst.w);
        s_mode_bottom = fmaxf(s_mode_bottom, quad->dst.y + quad->dst.h);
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
    for (int i = 0; i < PAGE_GHOSTS && quad->image; i++) {
        if (quad->color.a != PageGhostAlpha(i, LIVE_ALPHA))
            continue;
        s_ghost_over_bar = s_ghost_over_bar || (s_bar_drawn && quad->image->rgba == s_pictures[link]);
        if (quad->image->rgba == s_pictures[link]) {
            s_totem_misplaced = s_totem_misplaced || s_totems > 0;
            s_ghost_links[i]++;
            s_ghost_centre[i] = quad->dst.x + quad->dst.w * 8.0f / 7.0f; /* 8 of the 16 cells, the half being 7 */
            s_ghost_first_link = fminf(s_ghost_first_link, quad->dst.y);
        }
        if (quad->image->rgba == s_pictures[upright])
            s_ghost_first_upright = fminf(s_ghost_first_upright, quad->dst.y);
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

/** Opens the arena page on the state of the case and draws it once. */
static void draw_page(const UI_Assets *assets) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_SCENARIO) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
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

/** Draws the page at a size and counts the ghost chains it shows. */
static int ghosts_at(const UI_Assets *assets, float w, float h) {
    memset(s_ghost_links, 0, sizeof s_ghost_links);
    s_ghost_first_link = s_ghost_first_upright = 1e9f;
    s_bar_drawn = s_ghost_over_bar = false;
    s_totems = 0;
    s_totem_misplaced = false;
    s_name_left = 1e9f;
    s_name_right = -1e9f;
    Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws");
    int shown = 0;
    for (int i = 0; i < PAGE_GHOSTS; i++) {
        Test_Check(s_ghost_links[i] == 0 || s_ghost_links[i] == 10, "a ghost chain shows all ten links or none");
        shown += s_ghost_links[i] > 0;
    }
    return shown;
}

/**
 * With no pack arena three veiled totems stand over the first three ghost chains, fading 26, 16 and 9 in 100. Each comes and
 * goes with its chain, and a pack arena takes all of them away.
 */
static void check_totems(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 1}, .arena = "GAUNTLET"};
    draw_page(assets);
    static const float centres[PAGE_TOTEMS] = {1309.0f, 1474.0f, 1639.0f};
    static const int alphas[PAGE_TOTEMS] = {66, 41, 23};
    Test_Check(ghosts_at(assets, 1920.0f, 1080.0f) == PAGE_GHOSTS && s_totems == 3, "three totems stand with no pack arena");
    Test_Check(!s_totem_misplaced, "the totems are drawn over the ghost links and under the bar");
    for (int i = 0; i < PAGE_TOTEMS; i++) {
        const MoTechRect box = s_totem_boxes[i];
        Test_Check(s_totem_alphas[i] == alphas[i], "each totem is fainter than the one before it");
        Test_Check(fabsf(box.x + box.w * 0.5f - centres[i]) <= 1.5f, "each totem is centred on its ghost chain");
        Test_Check(fabsf(box.w - 190.0f) <= 1.0f && fabsf(box.h - 190.0f) <= 1.0f && fabsf(box.y - 90.0f) <= 1.0f,
                   "a totem is 190 pixels square with its top at 90");
    }
    for (int width = 1420; width <= 2560; width += 7) {
        const int chains = ghosts_at(assets, (float)width, 1080.0f);
        Test_Check(s_totems == (chains < PAGE_TOTEMS ? chains : PAGE_TOTEMS), "a totem comes and goes with its chain");
    }
    match->packs = 1;
    draw_page(assets);
    Test_Check(ghosts_at(assets, 1920.0f, 1080.0f) == 3 && s_totems == 0, "a pack arena hides the totems");
    *match = (MatchState){.count = {1, 1}};
}

/**
 * The layout at 1920 by 1080: the four chains stand 64 pixels from the lip of the console at 456, the name of the arena and
 * the heads move with them and four ghost chains carry on at the pitch of the chains. The chain of the pack arenas stands
 * one pitch past the fourth chain, under the question mark, and the ghost chains carry on past it.
 */
static void check_layout(const UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    *match = (MatchState){.count = {1, 1}, .arena = "GAUNTLET"};
    draw_page(assets);
    /* The side chain of the first category holds its entries 11 and up, left of entry 1. */
    const float left = row_box(MATCH_ROW_ENTRY + 11).x0;
    const float right = row_box(MATCH_ROW_ENTRY + 3 * MATCH_ENTRY_STRIDE + 1).x1;
    Test_Check(fabsf(left - 520.0f) <= 1.0f, "the first chain stands 64 pixels from the console");
    Test_Check(fabsf((left + right) * 0.5f - 850.0f) <= 2.0f, "the chains centre on 850");


    static const float centres[PAGE_GHOSTS] = {1307.0f, 1473.0f, 1638.0f, 1804.0f};
    Test_Check(PageGhostAlpha(0, LIVE_ALPHA) == 18 && PageGhostAlpha(1, LIVE_ALPHA) == 9 &&
                   PageGhostAlpha(2, LIVE_ALPHA) == 4 && PageGhostAlpha(3, LIVE_ALPHA) == 1 && PageGhostAlpha(3, 1) == 1,
               "the ghost chains keep 27.5, 14.5, 6.7 and 0.5 in 100 of a live link, as near as a whole alpha goes");
    Test_Check(ghosts_at(assets, 1920.0f, 1080.0f) == PAGE_GHOSTS, "a 16:9 window shows four ghost chains");
    Test_Check(fabsf((s_name_left + s_name_right) * 0.5f - 850.0f) <= 8.0f, "the name of the arena centres under the chains");
    for (int i = 0; i < PAGE_GHOSTS; i++)
        Test_Check(fabsf(s_ghost_centre[i] - centres[i]) <= 3.0f, "each ghost chain stands one pitch on");
    Test_Check(s_ghost_first_upright > s_ghost_first_link, "no upright stands above the first link of a ghost chain");
    Test_Check(s_bar_drawn && !s_ghost_over_bar, "the bar is drawn over the ghost chains");
    for (int width = 1440; width < 1920; width += 7)
        (void)ghosts_at(assets, (float)width, 1080.0f); /* whole chains at every width between */
    Test_Check(ghosts_at(assets, 1420.0f, 1110.0f) == 0, "the shape of the cartridge has no room for a ghost chain");

    MwuiRect head;
    Test_Check(UI_MatchHeadPicture(1920.0f, 1080.0f, &head) == MOTECH_OK && fabsf(head.x0 + 14.0f * 1080.0f / 222.0f) <= 1.0f,
               "the heads move with their chains");
    Test_Check(UI_MatchHeadPicture(0.0f, 1080.0f, &head) == MOTECH_ERR_INVALID &&
                   UI_MatchHeadPicture(1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID,
               "a head picture needs a target and a box");

    match->packs = 3;
    draw_page(assets);
    const float cell = 1080.0f / 222.0f;
    const float full = 222.0f * 16.0f / 9.0f; /* the cells of a 16:9 page */
    Test_Check(fabsf(row_box(MATCH_ROW_ENTRY + 11).x0 - 520.0f) <= 1.0f,
               "the four chains stand beside the console with pack arenas too");
    Test_Check(ghosts_at(assets, 1920.0f, 1080.0f) == 3, "three ghost chains have room past the chain of the pack arenas");
    for (int i = 0; i < 3; i++)
        Test_Check(fabsf(s_ghost_centre[i] - centres[i + 1]) <= 3.0f, "the ghost chains start past the chain of the pack arenas");
    for (int width = 1440; width < 1920; width += 7)
        (void)ghosts_at(assets, (float)width, 1080.0f);
    Test_Check(UI_MatchHeadPicture(1920.0f, 1080.0f, &head) == MOTECH_OK && fabsf(head.x0 + 14.0f * cell) <= 1.0f,
               "the heads stay over their chains");
    MwuiRect mark;
    Test_Check(UI_MatchMarkPicture(1920.0f, 0.0f, &mark) == MOTECH_ERR_INVALID &&
                   UI_MatchMarkPicture(1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID,
               "a picture of the mark needs a target and a box");
    /* The fifth chain stands in cell 261, one pitch past the fourth, on a 4:3 page and on a 16:9 one. A wider window leaves
     * half of its rest free left of the page. */
    const struct {
        float width, column; /* the target width, and the cells of the window left of the chain */
    } columns[] = {{1440.0f, 261.0f}, {1920.0f, 261.0f}, {2520.0f, 261.0f + (2520.0f / cell - full) * 0.5f}};
    for (size_t i = 0; i < sizeof columns / sizeof columns[0]; i++) {
        const float width = columns[i].width;
        const int chains = ghosts_at(assets, width, 1080.0f);
        const float to_window = width / 1920.0f; /* row_box answers on a frame 1920 wide */
        const float chain = row_box(MATCH_ROW_PACK).x0 * to_window;
        const float chain_end = row_box(MATCH_ROW_PACK).x1 * to_window;
        /* The box of the last head ends 9 cells before the fifth chain. */
        const float head_end = row_box(MATCH_ROW_ENTRY + 3 * MATCH_ENTRY_STRIDE).x1 * to_window;
        Test_Check(fabsf(chain - columns[i].column * cell) <= 1.0f, "the chain of the pack arenas stands in its column");
        Test_Check(fabsf(chain - head_end - 9.0f * cell) <= 1.0f, "the last head ends before the chain of the pack arenas");
        for (int ghost = 0; ghost < chains; ghost++)
            Test_Check(s_ghost_centre[ghost] - 8.0f * cell > chain_end, "no ghost chain reaches the chain of the pack arenas");
        Test_Check(UI_MatchMarkPicture(width, 1080.0f, &mark) == MOTECH_OK &&
                       fabsf((mark.x0 + mark.x1) * 0.5f - (chain + 8.0f * cell)) <= 1.0f &&
                       fabsf((mark.x1 - mark.x0) * 3.0f - (mark.y1 - mark.y0) * 4.0f) <= 4.0f,
                   "the picture of the mark is 4:3 with the middle of the fifth chain in its middle");
    }
    *match = (MatchState){.count = {1, 1}};
}

/** Opens a page, draws it once and measures the words over its glass. */
static void draw_over_glass(const UI_Assets *assets, int owner, float w) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    s_mode_left = 1e9f;
    s_mode_right = s_mode_bottom = -1e9f;
    s_mode_glyphs = 0;
    Test_Check(UI_SceneEmit(assets, &k_api, w, 1080.0f) == MOTECH_OK, "the page draws");
}

/** Counts the letters of a line, which each draw a glyph. */
static int letters(const char *words) {
    int count = 0;
    for (; *words != '\0'; words++)
        count += *words != ' ';
    return count;
}

/** The mode of the chosen column stands over the heads, centred on the chains and clear of the console and the heads. */
static void check_mode_names(const UI_Assets *assets) {
    static const char *const names[MATCH_CATEGORY_COUNT] = {"BLOOD LUST", "TEAM BLOOD LUST", "FRAG TAG", "CAPTURE THE FLAG"};
    MatchState *match = Match_StateGet();
    static const float widths[] = {1440.0f, 1920.0f, 2520.0f};
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        for (int entry = 0; entry < 2; entry++) {
            *match = (MatchState){.count = {1, 0}, .category = category, .selection = entry, .arena = "HOPELESS"};
            for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
                draw_over_glass(assets, MATCH_SCREEN_SCENARIO, widths[i]);
                Test_Check(s_mode_glyphs >= letters(names[category]), "the name of the mode is drawn whole");
                Test_Check(s_mode_bottom <= 21.0f * 1080.0f / 222.0f + 1.0f, "over the heads");
            }
            draw_over_glass(assets, MATCH_SCREEN_SCENARIO, 1920.0f);
            Test_Check(fabsf((s_mode_left + s_mode_right) * 0.5f - 850.0f) <= 8.0f && s_mode_left > 456.0f,
                       "centred on the chains and beside the console");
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
        Test_Check(s_mode_glyphs > 0, "Arena Select says how many modes the arena plays");
        for (match->kind_chosen = 0; match->kind_chosen < count; match->kind_chosen++) {
            draw_over_glass(assets, MATCH_SCREEN_MODES, match->kind_chosen % 2 == 0 ? 1440.0f : 1920.0f);
            UI_SceneRow rows[MAX_IDS];
            const int total = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
            int modes = 0, back = 0;
            for (int i = 0; i < total; i++) {
                modes += rows[i].focusable && rows[i].id >= MATCH_ROW_KIND && rows[i].id < MATCH_ROW_KIND + count;
                back += rows[i].focusable && rows[i].id == MATCH_ROW_BACK;
            }
            Test_Check(modes == count && back == 1, "each mode is a row over GO BACK");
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

/** Walks the states of the arena page. */
static void check_chain(UI_Assets *assets) {
    MatchState *match = Match_StateGet();
    static const MoTechImage plan = {PICTURE, PICTURE, s_plan};

    (void)snprintf(match->arena, sizeof match->arena, "GAUNTLET");
    draw_page(assets);
    check_rows(0, 0);
    Test_Check(s_link_quads == 36 + 10 * PAGE_GHOSTS, "with no pack arena the page has the 36 links of the cartridge and four ghost chains");

    match->packs = 3;
    draw_page(assets);
    check_rows(0, 3);

    match->packs = 32;
    draw_page(assets);
    check_rows(0, 10);
    Test_Check(s_link_quads == 46 + 10 * 3, "the chain shows ten links");

    match->category = MATCH_CATEGORY_PACK;
    match->kind_count = 5;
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
    const MoTechImage *totem = UI_AssetsImage(assets, UI_ASSETS_TOTEM_KEY);
    Test_Check(totem && totem->width == 256 && totem->height == 256, "every set holds the veiled totem");
    s_totem_rgba = totem->rgba;
    check_totems(assets);
    check_layout(assets);
    check_mode_names(assets);
    check_mode_page(assets);
    check_goals();
    check_chain(assets);
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    IN_Shutdown();
    return 0;
}
