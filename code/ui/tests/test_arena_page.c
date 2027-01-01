/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arena_page.c
 * @brief The mode page, with the mode between arrows as wide as the glass, and the map page, a grid of arenas that scrolls once it
 *        has more rows than the glass holds, with the cursor and with the wheel. The words in the windows of the console keep clear
 *        of its steel in every window shape.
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
#include "../screens/map_preview.h"
#include "../screens/match_ids.h"
#include "../ui_scene.h"
#include "../screens/match_heads.h"
#include "../screens/bay_view.h"
#include "../screens/side_window.h"
#include "../screens/mode_words.h"
#include "../screens/steel_square.h"
#include "../archive_art.h"
#include "../ui_shade.h"
#include "../ui_screen.h"
#include "qcommon/com_format.h"

enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512 };

static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static const UI_Font *s_menu_font; /* the font of the assets, over copies of s_font */
static uint8_t s_plan[PICTURE * PICTURE * 4];
static int s_plan_quads;
/* The totem that stands for a mode with no model, the quads that draw it, their alpha and the box of the last. */
static const MoTechImage *s_totem;
static int s_totem_quads;
static float s_totem_alpha;
static MwuiRect s_totem_box;
/* The sides of the glyphs drawn in the row of the name of the mode, and how many there are. */
static float s_mode_left, s_mode_right;
static int s_mode_glyphs;
/* The boxes of the glyphs drawn on the glass between the head of the grid and its foot, which are those of the names of the arenas. */
enum { MAX_NAME_GLYPHS = 2048 };
static MwuiRect s_names[MAX_NAME_GLYPHS];
static int s_name_count;
/* The boxes of the glyphs drawn on the left console, but for those of its strap. */
enum { MAX_WINDOW_GLYPHS = 256 };
static MwuiRect s_window_words[MAX_WINDOW_GLYPHS];
static int s_window_count;
/* The glyphs drawn on the glass under the grid and left of GAUNTLET, where only the name of the map stands. */
static int s_foot_glyphs;
/* The boxes of the glyphs drawn right of the left console, where the ways off a page stand. */
static MwuiRect s_glass_words[MAX_NAME_GLYPHS];
static int s_glass_count;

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
static constexpr float MODE_TOP = 90.0f, MODE_END = 112.0f, CONSOLE_END = 90.0f;
/* The height of every frame here. Drawing a scene begins no frame, so the renderer never hears it. */
static constexpr float FRAME_H = 1080.0f;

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
    if (s_totem && quad->image == s_totem) {
        s_totem_quads++;
        s_totem_alpha = quad->color.a;
        s_totem_box = (MwuiRect){quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
    }
    if (glyph && quad->dst.y >= MODE_TOP * cell && quad->dst.y < MODE_END * cell && quad->dst.x > CONSOLE_END * cell) {
        s_mode_left = fminf(s_mode_left, quad->dst.x);
        s_mode_right = fmaxf(s_mode_right, quad->dst.x + quad->dst.w);
        s_mode_glyphs++;
    }
    if (glyph && quad->dst.x > CONSOLE_END * cell && s_glass_count < MAX_NAME_GLYPHS) {
        s_glass_words[s_glass_count++] = (MwuiRect){quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
    }
    s_foot_glyphs += glyph && quad->dst.y >= 185.0f * cell && quad->dst.x > CONSOLE_END * cell &&
                     quad->dst.x < 197.0f * cell;
    const bool strap = quad->dst.y > 97.0f * cell && quad->dst.y < 126.0f * cell;
    if (glyph && !strap && quad->dst.x < CONSOLE_END * cell && s_window_count < MAX_WINDOW_GLYPHS) {
        s_window_words[s_window_count++] = (MwuiRect){quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
    }
    if (glyph && quad->dst.y >= 19.0f * cell && quad->dst.y + quad->dst.h <= 184.0f * cell && quad->dst.x > CONSOLE_END * cell &&
        s_name_count < MAX_NAME_GLYPHS) {
        s_names[s_name_count++] = (MwuiRect){quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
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
        Com_Text(key, sizeof key, "%04d", i);
        pictures[i] = (MoTechImage){PICTURE, PICTURE, s_pictures[i]};
        Test_Check(UI_AssetsAddImage(assets, key, &pictures[i]) == MOTECH_OK, "one set holds the whole archive");
    }
    s_menu_font = UI_AssetsFont(assets);
    return assets;
}

/** The arenas of the cartridge, and the mode a fixture plays, which leaves its teams to the player. */
enum { CARTRIDGE = 36 };
const char *G_MatchArenaName(int place) {
    static const char *const names[] = {"GRIM RETREAT", "FALLOUT", "THE TREE OF WOE", "PROVING GROUNDS", "", "STRONGHOLD",
                                        "AMPHITHEATER", "BOTTLENECK", "THE PIT", "TIGHTROPE"};
    return names[place % (int)(sizeof names / sizeof names[0])];
}

static const MatchMode k_blood_lust = {.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"};

/** Sets the state to a mode with some arenas, on one of them. */
static void set_state(int arenas, int place) {
    *Match_StateGet() = (MatchState){.count = {1, 1}, .mode = k_blood_lust, .mode_count = 7, .arenas = arenas, .entry = MATCH_ENTRY_ARENA + place,
                                     .arena = "FALLOUT"};
}

/** Opens a page at a width, lets it stand and measures what is drawn in the row of the name of the mode. */
static void draw_page(const UI_Assets *assets, int owner, float w) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    Test_Check(UI_SceneEmit(assets, &k_api, w, FRAME_H) == MOTECH_OK && UI_ScreenRefresh(owner) == MOTECH_OK, "the page follows the window");
    s_plan_quads = 0;
    s_mode_left = 1e9f;
    s_mode_right = -1e9f;
    s_mode_glyphs = 0;
    s_window_count = 0;
    s_glass_count = 0;
    Test_Check(UI_SceneEmit(assets, &k_api, w, FRAME_H) == MOTECH_OK, "the page draws");
}

/** Finds the row of an id among rows read from the page, on a frame of a width, in pixels. */
static bool find_among(const UI_SceneRow *rows, int count, int id, float w, MwuiRect *box) {
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id && rows[i].focusable) {
            *box = (MwuiRect){rows[i].x0 * w, rows[i].y0 * FRAME_H, rows[i].x1 * w, rows[i].y1 * FRAME_H};
            return true;
        }
    }
    return false;
}

/** Finds the row of an id on the page as it stands now. A row that is not there fails unless the caller may miss it. */
static bool find_row(int id, float w, MwuiRect *box) {
    UI_SceneRow rows[MAX_IDS];
    return find_among(rows, UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS), id, w, box);
}

/** Tells whether the page has a node of an id, also one the cursor does not take. */
static bool has_node(int id) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    bool found = false;
    for (int i = 0; i < count; i++) {
        found = found || rows[i].id == id;
    }
    return found;
}

static MwuiRect row_box(int id, float w) {
    MwuiRect box = {0};
    Test_Check(find_row(id, w, &box), "the row is on the page");
    return box;
}

/** Both arrows of a row that turns stand in the middle of its height. */
static void check_arrows_centred(int id) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (rows[i].id != id || !rows[i].focusable) {
            continue;
        }
        const float middle = rows[i].y0 + rows[i].y1;
        Test_Check(rows[i].back.y1 > rows[i].back.y0 && fabsf(rows[i].back.y0 + rows[i].back.y1 - middle) < 2e-3f &&
                       rows[i].on.y1 > rows[i].on.y0 && fabsf(rows[i].on.y0 + rows[i].on.y1 - middle) < 2e-3f,
                   "an arrow stands in the middle of the height of its row");
        found++;
    }
    Test_Check(found == 1, "the row that turns is on the page");
}

/** The pixels of a cell on a frame 1080 lines high. */
static constexpr float CELL = 1080.0f / 222.0f;
static const float k_widths[] = {1440.0f, 1920.0f, 2400.0f, 2520.0f};
enum { WIDTHS = sizeof k_widths / sizeof k_widths[0] };

/** Presses one direction on the open page and gives the row the cursor goes to. */
static int step_to(MwuiInput way) {
    s_action = (MwuiAction){0};
    Test_Check(UI_ScreenInput(way, 0, 0.0f, 0.0f) == MOTECH_OK, "the page takes a direction");
    return s_action.id;
}

/** Counts the letters of a line, which each draw a glyph. */
static int letters(const char *words) {
    int count = 0;
    for (; *words != '\0'; words++)
        count += *words != ' ';
    return count;
}

/** Every mode has its name whole in the middle of the glass, and the row that turns it goes from the console to the bar. */
static void check_mode_names(const UI_Assets *assets) {
    static const char *const titles[] = {"mode_blood_lust", "mode_frag_tag", "mode_capture_the_flag"};
    for (size_t m = 0; m < sizeof titles / sizeof titles[0]; m++) {
        for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
            set_state(CARTRIDGE, 0);
            Match_StateGet()->mode.title = titles[m];
            Match_StateGet()->mode.model = (int)m;
            draw_page(assets, MATCH_SCREEN_MODE, k_widths[i]);
            const float columns = k_widths[i] / CELL, middle = (183.5f + 0.5f * (columns - 284.0f)) * CELL;
            Test_Check(s_mode_glyphs >= letters(ModeWords(titles[m])), "the name of the mode is drawn whole");
            Test_Check(fabsf(0.5f * (s_mode_left + s_mode_right) - middle) < 6.0f * CELL, "in the middle of the glass");
            const MwuiRect box = row_box(MATCH_ROW_MODE, k_widths[i]);
            Test_Check(box.x0 <= 104.0f * CELL && box.x1 >= (columns - 284.0f + 264.0f) * CELL,
                       "its row is as wide as the glass");
            check_arrows_centred(MATCH_ROW_MODE);
            check_arrows_centred(MATCH_ROW_SIDES);
        }
    }
}

/** The directions walk the mode, its teams, CONTINUE and GO BACK, left and right turn, and a mode played one way has no row to turn. */
static void check_mode_steps(const UI_Assets *assets) {
    MwuiRect box;
    set_state(CARTRIDGE, 0);
    draw_page(assets, MATCH_SCREEN_MODE, 1920.0f);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_MODE, "the page opens on the mode");
    Test_Check(step_to(MWUI_IN_LEFT) == MATCH_ROW_MODE && s_action.kind == MWUI_ACT_ADJUST && s_action.delta < 0 &&
                   step_to(MWUI_IN_RIGHT) == MATCH_ROW_MODE && s_action.kind == MWUI_ACT_ADJUST && s_action.delta > 0,
               "left and right turn it");
    Test_Check(step_to(MWUI_IN_DOWN) == MATCH_ROW_SIDES && step_to(MWUI_IN_RIGHT) == MATCH_ROW_SIDES && s_action.kind == MWUI_ACT_ADJUST,
               "under it are its teams, which turn too");
    Test_Check(step_to(MWUI_IN_DOWN) == MATCH_ROW_CONTINUE && step_to(MWUI_IN_LEFT) == MATCH_ROW_STRAP &&
                   step_to(MWUI_IN_RIGHT) == MATCH_ROW_CONTINUE && step_to(MWUI_IN_DOWN) == MATCH_ROW_BACK && step_to(MWUI_IN_UP) == MATCH_ROW_CONTINUE,
               "then CONTINUE, with the strap beside it, and GO BACK");
    const MwuiRect on = row_box(MATCH_ROW_CONTINUE, 1920.0f), back = row_box(MATCH_ROW_BACK, 1920.0f);
    Test_Check(on.y0 >= row_box(MATCH_ROW_SIDES, 1920.0f).y1, "CONTINUE stands clear of the teams");
    Test_Check(fabsf(0.5f * (on.y0 + on.y1) - STEEL_CONTINUE) <= 1.0f && fabsf(0.5f * (back.y0 + back.y1) - STEEL_GO_BACK) <= 1.0f &&
                   fabsf(on.y1 - back.y0) <= 1.0f,
               "the two stand where every page has them");
    Match_StateGet()->mode.fixed = true;
    draw_page(assets, MATCH_SCREEN_MODE, 1920.0f);
    Test_Check(!find_row(MATCH_ROW_SIDES, 1920.0f, &box), "a mode that is played one way alone has nothing to turn");
    Test_Check(step_to(MWUI_IN_DOWN) == MATCH_ROW_CONTINUE && step_to(MWUI_IN_UP) == MATCH_ROW_MODE, "so the mode leads to CONTINUE");
}

/** The glyphs around one height of the glass: how many there are, their least and most height and how far they reach. */
typedef struct Line {
    int glyphs;
    float low, high, left, right;
} Line;

static Line line_at(float middle) {
    Line line = {.low = 1e9f, .left = 1e9f, .right = -1e9f};
    for (int i = 0; i < s_glass_count; i++) {
        const MwuiRect *at = &s_glass_words[i];
        if (fabsf(0.5f * (at->y0 + at->y1) - middle) <= 3.0f * CELL) {
            line.glyphs++;
            line.low = fminf(line.low, at->y1 - at->y0);
            line.high = fmaxf(line.high, at->y1 - at->y0);
            line.left = fminf(line.left, at->x0);
            line.right = fmaxf(line.right, at->x1);
        }
    }
    return line;
}

/** CONTINUE and GO BACK are as large as the line of the teams of the mode is at most, on the mode page and the options, in every window
 * shape. Their words are whole and keep to their bar, and the ink of the two, the middle six of the nine rows of a line, does not meet. */
static void check_way_words(const UI_Assets *assets) {
    static const struct {
        int page, row;
        float middle;
        const char *words;
    } ways[] = {{MATCH_SCREEN_MODE, MATCH_ROW_CONTINUE, STEEL_CONTINUE, "CONTINUE"},
                {MATCH_SCREEN_MODE, MATCH_ROW_BACK, STEEL_GO_BACK, "GO BACK"},
                {MATCH_SCREEN_OPTIONS, MATCH_ROW_START, STEEL_CONTINUE, "START GAME"},
                {MATCH_SCREEN_OPTIONS, MATCH_ROW_BACK, STEEL_GO_BACK, "GO BACK"}};
    for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
        const float full = STEEL_WAY_HIGH * CELL * (float)GLYPH_CELL / (float)FONT_LINE;
        for (size_t w = 0; w < sizeof ways / sizeof ways[0]; w++) {
            set_state(CARTRIDGE, 0);
            draw_page(assets, ways[w].page, k_widths[i]);
            const Line way = line_at(ways[w].middle);
            const MwuiRect bar = row_box(ways[w].row, k_widths[i]);
            if (fabsf(way.high - full) > 1.0f) {
                (void)fprintf(stderr, "%.0f wide, %s: %.1f high, not %.1f\n", (double)k_widths[i], ways[w].words, (double)way.high,
                              (double)full);
            }
            Test_Check(way.glyphs == letters(ways[w].words), "a way off is drawn whole");
            Test_Check(fabsf(way.low - full) <= 1.0f && fabsf(way.high - full) <= 1.0f, "as large as the line of the teams");
            Test_Check(way.left >= bar.x0 && way.right <= bar.x1, "within its bar");
            Test_Check(way.high * (float)FONT_LINE / (float)GLYPH_CELL * 6.0f / 9.0f < STEEL_GO_BACK - STEEL_CONTINUE,
                       "with room between the ink of the two");
        }
    }
}

/** Checks that some words stand in each window and that every glyph of the console keeps to the room of its window. The thin font of the
 * cartridge has ink in the middle six of the nine rows of its line, and the cell of the fixture is two rows higher than its line. */
static void check_window_words(const char *page, bool lower_words) {
    int found[SIDE_WINDOWS] = {0};
    Test_Check(s_window_count > 0 && s_window_count < MAX_WINDOW_GLYPHS, "the console has words");
    for (int i = 0; i < s_window_count; i++) {
        const MwuiRect *at = &s_window_words[i];
        const SideWindow window = at->y0 > 0.5f * FRAME_H ? SIDE_WINDOW_LOWER : SIDE_WINDOW_UPPER;
        const MwuiCells room = SideWindow_Room(window);
        const bool across = at->x0 >= room.x * CELL - 1.0f && at->x1 <= (room.x + room.w) * CELL + 1.0f;
        const float line = (at->y1 - at->y0) * (float)FONT_LINE / (float)GLYPH_CELL;
        const bool down = at->y0 + line / 6.0f >= room.y * CELL - 1.0f && at->y0 + line * 5.0f / 6.0f <= (room.y + room.h) * CELL + 1.0f;
        if (!across || !down) {
            (void)fprintf(stderr, "%s: a glyph at %.0f to %.0f, %.0f to %.0f\n", page, (double)at->x0, (double)at->x1, (double)at->y0, (double)at->y1);
        }
        Test_Check(across && down, "a word keeps clear of the steel on every side");
        found[window]++;
    }
    Test_Check(found[SIDE_WINDOW_UPPER] > 0 && (found[SIDE_WINDOW_LOWER] > 0) == lower_words, "in the windows that have words");
}

/** The words of both windows keep their padding in 4:3, 16:9 and wider, on the mode page, the map page and the options, for every mode.
 * The first mode is seen at each width, and the others share them out. */
static void check_windows(const UI_Assets *assets) {
    static const char *const titles[] = {"mode_blood_lust", "mode_team_blood_lust", "mode_frag_tag", "mode_capture_the_flag"};
    static const float widths[] = {1440.0f, 1920.0f, 2400.0f, 2520.0f};
    for (size_t m = 0; m < sizeof titles / sizeof titles[0]; m++) {
        for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
            if (m > 0 && i != m % (sizeof widths / sizeof widths[0])) {
                continue;
            }
            set_state(CARTRIDGE, 0);
            MatchState *match = Match_StateGet();
            match->mode.title = match->mode.goal = match->options.mode = titles[m];
            match->record = (MatchRecord){UINT32_MAX, UINT32_MAX, 120, 88};
            draw_page(assets, MATCH_SCREEN_MODE, widths[i]);
            check_window_words("mode page", true);
            match->entry = MATCH_ENTRY_RANDOM;
            draw_page(assets, MATCH_SCREEN_MAPS, widths[i]);
            check_window_words("map page", true);
            draw_page(assets, MATCH_SCREEN_OPTIONS, widths[i]);
            check_window_words("match options", true);
            match->entry = MATCH_ENTRY_ARENA;
            draw_page(assets, MATCH_SCREEN_MAPS, widths[i]);
            check_window_words("map page on an arena", true);
        }
    }
}

/** The row the glass ends at, the column the left console ends at and the one the grid of arenas may reach, all at 4:3. */
static constexpr float GLASS_FOOT = 202.0f, GLASS_LEFT = 102.0f, GLASS_RIGHT = 268.0f;

/** Checks that the ink of every word on the glass stands inside it with the padding of a window under it, the name of the map among
 * them. */
static void check_glass_words(const char *page, float w, const char *name) {
    const float spare = w / CELL - (float)MWUI_PAGE_COLUMNS;
    const float left = GLASS_LEFT * CELL, right = (GLASS_RIGHT + spare) * CELL;
    const float low = (GLASS_FOOT - SIDE_WINDOW_PAD) * CELL;
    Test_Check(s_glass_count >= letters(name) && s_glass_count < MAX_NAME_GLYPHS, "the glass has the name of the map");
    for (int i = 0; i < s_glass_count; i++) {
        const MwuiRect *at = &s_glass_words[i];
        const float line = (at->y1 - at->y0) * (float)FONT_LINE / (float)GLYPH_CELL;
        const float foot = at->y0 + line * 5.0f / 6.0f;
        const bool inside = at->x0 > left && at->x1 < right && foot < low;
        if (!inside) {
            (void)fprintf(stderr, "%s %s %.0f wide: a glyph at %.0f to %.0f, foot %.0f of %.0f\n", page, name, (double)w, (double)at->x0,
                          (double)at->x1, (double)foot, (double)low);
        }
        Test_Check(inside, "a word on the glass keeps clear of its edges");
    }
}

/** The name of the map keeps an inner margin on the options and on the map page, in 4:3, 16:9, 20:9 and 21:9. */
static void check_map_name(const UI_Assets *assets) {
    static const char *const names[] = {"GAUNTLET", "GRIM RETREAT", "FALLOUT"};
    for (size_t n = 0; n < sizeof names / sizeof names[0]; n++) {
        for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
            set_state(CARTRIDGE, 0);
            MatchState *match = Match_StateGet();
            match->entry = n == 0 ? MATCH_ENTRY_GAUNTLET : MATCH_ENTRY_ARENA;
            match->options.mode = match->mode.title;
            Com_Text(match->arena, sizeof match->arena, "%s", names[n]);
            draw_page(assets, MATCH_SCREEN_OPTIONS, k_widths[i]);
            check_glass_words("match options", k_widths[i], names[n]);
            draw_page(assets, MATCH_SCREEN_MAPS, k_widths[i]);
            check_glass_words("map page", k_widths[i], names[n]);
        }
    }
}

/** The lower bay of the mode page has the numbers of the player in the mode and no window on an arena. */
static void check_record(const UI_Assets *assets) {
    set_state(CARTRIDGE, 0);
    Match_StateGet()->record = (MatchRecord){.matches = UINT32_MAX, .wins = 7, .kills = 120, .deaths = 88};
    for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
        draw_page(assets, MATCH_SCREEN_MODE, k_widths[i]);
        Test_Check(!has_node(MAP_PREVIEW_VIEW), "the mode page shows no arena");
        draw_page(assets, MATCH_SCREEN_MAPS, k_widths[i]);
        Test_Check(has_node(MAP_PREVIEW_VIEW), "which the map page does");
    }
}

/** The game draws the model of the mode in the middle of the row at every window shape, and the one of the options in the upper bay. */
static void check_models(const UI_Assets *assets) {
    MwuiRect picture;
    for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
        set_state(CARTRIDGE, 0);
        draw_page(assets, MATCH_SCREEN_MODE, k_widths[i]);
        const MwuiRect on = row_box(MATCH_ROW_CONTINUE, k_widths[i]);
        Test_Check(UI_MatchHeadPicture(k_widths[i], FRAME_H, &picture) == MOTECH_OK &&
                       fabsf(0.5f * (picture.x0 + picture.x1) - 0.5f * (on.x0 + on.x1)) <= 1.5f &&
                       fabsf((picture.x1 - picture.x0) * 3.0f - (picture.y1 - picture.y0) * 4.0f) <= 4.0f,
                   "the picture of the model is 4:3 over the middle of the page");
    }
    Test_Check(UI_MatchBayHeadPicture(1920.0f, FRAME_H, &picture) == MOTECH_OK && fabsf(0.5f * (picture.x0 + picture.x1) - 51.0f * CELL) <= 1.0f &&
                   picture.y0 > 0.0f,
               "the model of the options stands in the middle of the upper bay");
    Test_Check(UI_MatchHeadPicture(0.0f, FRAME_H, &picture) == MOTECH_ERR_INVALID && UI_MatchHeadPicture(1920.0f, FRAME_H, nullptr) == MOTECH_ERR_INVALID &&
                   UI_MatchBayHeadPicture(1920.0f, 0.0f, &picture) == MOTECH_ERR_INVALID && UI_MatchBayHeadPicture(1920.0f, FRAME_H, nullptr) == MOTECH_ERR_INVALID,
               "a picture needs a target and a box");
}

/** The serial of the last pointer event. A page takes each one once and in order. */
static uint64_t s_serial;

/** Clicks the middle of a row, which takes the cursor there. */
static void click_row(int id) {
    const MwuiRect box = row_box(id, 1920.0f);
    static const MoTechPointerEventKind kinds[] = {MOTECH_POINTER_PRESS, MOTECH_POINTER_RELEASE};
    for (int i = 0; i < 2; i++) {
        const MoTechPointerEvent event = {.serial = ++s_serial, .kind = kinds[i], .button = MOTECH_POINTER_PRIMARY,
                                          .point = {0.5f * (box.x0 + box.x1), 0.5f * (box.y0 + box.y1)}};
        Test_Check(UI_ScreenPointer(&event, 1920.0f, FRAME_H) == MOTECH_OK, "the pointer is taken");
    }
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == id, "a click takes the cursor to a row");
}

/** The letters of the lines of a window, from the top. */
typedef struct Rows {
    float y[16];
    int letters[16];
    int count;
} Rows;

/** Counts the letters of each line of a window. A letter drawn twice at one place counts once. */
static Rows rows_of(bool lower) {
    Rows rows = {0};
    for (int i = 0; i < s_window_count; i++) {
        const MwuiRect *at = &s_window_words[i];
        if ((at->y0 > 0.5f * FRAME_H) != lower) {
            continue;
        }
        bool again = false;
        for (int k = 0; k < i; k++) {
            again = again || (fabsf(s_window_words[k].x0 - at->x0) < 0.5f * CELL && fabsf(s_window_words[k].y0 - at->y0) < 0.5f * CELL);
        }
        if (again) {
            continue;
        }
        int row = 0;
        while (row < rows.count && fabsf(rows.y[row] - at->y0) > 2.0f * CELL) {
            row++;
        }
        Test_Check(row < 16, "the test has room for the lines");
        rows.y[row] = row == rows.count ? at->y0 : rows.y[row];
        rows.count += row == rows.count;
        rows.letters[row]++;
    }
    return rows;
}

/** Tells whether a window says lines of so many letters, and shows what it says when it does not. */
static bool window_says(bool lower, const char *const *lines, int count) {
    const Rows rows = rows_of(lower);
    bool alike = rows.count == count;
    for (int i = 0; alike && i < count; i++) {
        alike = rows.letters[i] == letters(lines[i]);
    }
    for (int i = 0; !alike && i < rows.count; i++) {
        (void)fprintf(stderr, "%s window: %d letters at row %.0f\n", lower ? "lower" : "upper", rows.letters[i], (double)rows.y[i]);
    }
    return alike;
}

/** Moves the pointer onto the middle of a row of a page 16:9. */
static void point_at(int id) {
    const MwuiRect box = row_box(id, 1920.0f);
    const MoTechPointerEvent event = {.serial = ++s_serial, .kind = MOTECH_POINTER_MOVE,
                                      .point = {0.5f * (box.x0 + box.x1), 0.5f * (box.y0 + box.y1)}};
    s_action = (MwuiAction){0};
    Test_Check(UI_ScreenPointer(&event, 1920.0f, FRAME_H) == MOTECH_OK, "the pointer is taken");
}

/** Tells whether the window on the flight lies on the pixels the game draws it on. */
static bool flight_in_place(float w) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    MwuiRect game;
    Test_Check(UI_ArenaViewportRect(MAP_PREVIEW_VIEW, false, w, FRAME_H, &game) == MOTECH_OK, "the preview has its square");
    for (int i = 0; i < count; i++) {
        if (rows[i].id == MAP_PREVIEW_VIEW) {
            return fabsf(rows[i].x0 * w - game.x0) <= 1.0f && fabsf(rows[i].x1 * w - game.x1) <= 1.0f &&
                   fabsf(rows[i].y0 * FRAME_H - game.y0) <= 1.0f && fabsf(rows[i].y1 * FRAME_H - game.y1) <= 1.0f;
        }
    }
    return false;
}

/** The pointer brings the cursor to an arena, whose name, mode and teams stand under its flight, with how to win over them and no name at the
 * foot of the glass. */
static void check_hover(const UI_Assets *assets) {
    static const char *const goal[] = {"KILL YOUR", "RIVALS TO", "REACH THE", "FRAG LIMIT"};
    static const char *const words[] = {"FALLOUT", "BLOOD LUST", "FREE FOR ALL"};
    static const float widths[] = {1440.0f, 1920.0f};
    enum { HOVERED = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + 5 };

    set_state(CARTRIDGE, 0);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    point_at(HOVERED);
    Test_Check(s_action.kind == MWUI_ACT_FOCUS && s_action.id == HOVERED && s_action.hovers && UI_SceneFocus(UI_LAYER_MENU) == HOVERED,
               "the pointer brings the cursor to the arena it comes onto");
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
        set_state(CARTRIDGE, 1);
        s_foot_glyphs = 0;
        draw_page(assets, MATCH_SCREEN_MAPS, widths[i]);
        Test_Check(window_says(true, words, 3), "under the flight stand the name, the mode and the teams");
        Test_Check(window_says(false, goal, 4), "over them stands how to win");
        Test_Check(s_foot_glyphs == 0, "the name stands nowhere else");
        Test_Check(flight_in_place(widths[i]), "the flight is where the game draws it");
    }
}

/** Checks that the four directions lead from the row under the cursor to every row of the open page. */
static void check_reach(int from) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    int queue[MAX_IDS] = {from}, length = 1, wanted = 0;
    for (int at = 0; at < length; at++) {
        for (int way = MWUI_IN_UP; way <= MWUI_IN_RIGHT; way++) {
            click_row(queue[at]);
            const int next = step_to((MwuiInput)way);
            bool known = next == 0 || s_action.kind != MWUI_ACT_FOCUS;
            for (int i = 0; i < length; i++)
                known = known || queue[i] == next;
            if (!known && length < MAX_IDS)
                queue[length++] = next;
        }
    }
    for (int i = 0; i < count; i++) {
        bool found = !rows[i].focusable;
        for (int k = 0; k < length; k++)
            found = found || queue[k] == rows[i].id;
        wanted += !found;
        if (!found)
            (void)fprintf(stderr, "no direction leads to row %d\n", rows[i].id);
    }
    Test_Check(wanted == 0, "the four directions reach every row of the page");
}

/** The arenas stand in rows of four on the glass at every window shape, clear of each other and of the words under them. */
static void check_grid(const UI_Assets *assets) {
    static const int counts[] = {1, 2, 4, 5, 7, 12, CARTRIDGE, CARTRIDGE + 3, 100};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        for (int at = 0; at < WIDTHS; at++) {
            const int place = at * (counts[c] - 1) / (WIDTHS - 1);
            const float w = k_widths[at];
            const float columns = w / CELL;
            set_state(counts[c], place);
            draw_page(assets, MATCH_SCREEN_MAPS, w);
            const MwuiRect chosen = row_box(MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + place, w), words = row_box(MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET, w);
            UI_SceneRow rows[MAX_IDS]; /* the page stands still, so one read serves every arena */
            const int listed = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
            Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + place && chosen.x1 > chosen.x0,
                       "the cursor stands on the arena chosen, in view");
            int shown = 0;
            for (int i = 0; i < counts[c]; i++) {
                MwuiRect box, next;
                if (!find_among(rows, listed, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + i, w, &box) || !(box.x1 > box.x0)) {
                    continue;
                }
                shown++;
                Test_Check(box.x0 >= 102.0f * CELL && box.x1 <= (columns - 284.0f + 268.0f) * CELL && box.y1 <= words.y0,
                           "an arena stands on the glass, over the words");
                if (i % 4 < 3 && find_among(rows, listed, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + i + 1, w, &next) && next.x1 > next.x0) {
                    Test_Check(next.x0 > box.x1 && fabsf(next.y0 - box.y0) <= 1.0f, "clear of the one beside it, in one line");
                }
            }
            Test_Check(shown >= (counts[c] < 16 ? counts[c] : 12), "four rows show at once");
        }
    }
}

/** While the doors move no ring rides on them. The grid is there with the glass once they have shut. */
static void check_doors(const UI_Assets *assets) {
    s_totem = UI_AssetsImage(assets, UI_ART_LINK_RING);
    Test_Check(s_totem != nullptr, "the assets hold the ring");
    set_state(CARTRIDGE, 0);
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_MAPS) == MOTECH_OK, "the page opens");
    int parted = 0;
    for (int step = 1; step <= STEPS_DOORS_IN; step++) {
        UI_SceneStep(MENU_STEP, nullptr);
        s_totem_quads = 0;
        const bool shut = UI_SceneDoorShift(UI_LAYER_MENU, 1920.0f, FRAME_H) == 0.0f;
        parted += !shut;
        Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, FRAME_H) == MOTECH_OK, "the page draws");
        Test_Check((s_totem_quads > 0) == shut, "the rings come with the glass and not with a door");
    }
    Test_Check(parted > 1 && s_totem_quads > 0, "the doors were seen on their way and shut");
    s_totem = nullptr;
}

/** The arenas stand close together in the middle of the glass: a wide window spreads them no further than names need. */
static void check_spacing(const UI_Assets *assets) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA };
    for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
        const float w = k_widths[i], columns = w / CELL;
        set_state(CARTRIDGE, 0);
        draw_page(assets, MATCH_SCREEN_MAPS, w);
        const MwuiRect one = row_box(FIRST, w), two = row_box(FIRST + 1, w), under = row_box(FIRST + 4, w), last = row_box(FIRST + 3, w);
        const float across = (two.x0 - one.x0) / CELL, down = (under.y0 - one.y0) / CELL;
        Test_Check(across >= 34.0f && across <= 48.5f && down >= 36.0f && down <= 40.0f, "an arena is near the next one both ways");
        const float middle = (185.0f + 0.5f * (columns - 284.0f)) * CELL;
        Test_Check(fabsf(0.5f * (one.x0 + last.x1) - middle) <= CELL, "and the grid stands in the middle of the glass");
    }
}

/** The directions lead from an arena to the ones beside it, round its row, and from the last row to the words. */
static void check_grid_steps(const UI_Assets *assets) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA };
    set_state(CARTRIDGE, 0);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(step_to(MWUI_IN_RIGHT) == FIRST + 1 && step_to(MWUI_IN_DOWN) == FIRST + 5 && step_to(MWUI_IN_LEFT) == FIRST + 4 &&
                   step_to(MWUI_IN_LEFT) == FIRST + 7 && step_to(MWUI_IN_UP) == FIRST + 3 && step_to(MWUI_IN_RIGHT) == FIRST,
               "right, down and left lead to the arena there, and a row goes round");
    set_state(CARTRIDGE + 2, CARTRIDGE - 1);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(step_to(MWUI_IN_DOWN) == FIRST + CARTRIDGE + 1, "down to a short row leads to its last arena");
    Match_StateGet()->entry = MATCH_ENTRY_ARENA + CARTRIDGE + 1;
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(step_to(MWUI_IN_RIGHT) == FIRST + CARTRIDGE && step_to(MWUI_IN_DOWN) == MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET &&
                   step_to(MWUI_IN_LEFT) == MATCH_ROW_STRAP && step_to(MWUI_IN_RIGHT) == FIRST + CARTRIDGE + 1,
               "under the last row is GAUNTLET, beside it the strap, and from there it is one step back to the arena chosen");
    /* 36 arenas stand in nine rows, and the question mark in the middle of the fifth. */
    set_state(CARTRIDGE, 0);
    Match_StateGet()->entry = MATCH_ENTRY_RANDOM;
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    const MwuiRect mark = row_box(MATCH_ROW_ENTRY, 1920.0f), left = row_box(FIRST + 17, 1920.0f), right = row_box(FIRST + 18, 1920.0f);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_ENTRY && mark.x0 > left.x1 && mark.x1 < right.x0 &&
                   fabsf(mark.y0 + mark.y1 - left.y0 - left.y1) <= 2.0f && fabsf(0.5f * (mark.y0 + mark.y1) - 0.5f * FRAME_H) < 30.0f * CELL,
               "the page starts on the question mark, in the middle of the grid and of the glass");
    Test_Check(step_to(MWUI_IN_RIGHT) == FIRST + 18 && step_to(MWUI_IN_LEFT) == MATCH_ROW_ENTRY && step_to(MWUI_IN_LEFT) == FIRST + 17 &&
                   step_to(MWUI_IN_RIGHT) == MATCH_ROW_ENTRY && step_to(MWUI_IN_UP) == FIRST + 13,
               "with an arena on every side of it");
    /* One row and less, a full row and one more, a row one short, two full rows and one more, and three. */
    static const int shapes[] = {1, 2, 3, 4, 5, 7, 8, 9, 12};
    for (size_t n = 0; n < sizeof shapes / sizeof shapes[0]; n++) {
        const int arenas = shapes[n];
        set_state(arenas, 0);
        draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
        check_reach(FIRST);
    }
    set_state(CARTRIDGE, 0);
    Match_StateGet()->entry = MATCH_ENTRY_GAUNTLET;
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET, "a page set to the Gauntlet opens on it");
}

/** The names of the arenas are near one size, and none of them reaches the glow the cursor puts behind the question mark, in 4:3,
 * 16:9 and wider. The cartridge's count is seen at each width, and the smaller counts share them out. */
static void check_names(const UI_Assets *assets) {
    static const int counts[] = {2, 4, 7, 12, CARTRIDGE};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        for (size_t i = 0; i < sizeof k_widths / sizeof k_widths[0]; i++) {
            if (counts[c] != CARTRIDGE && i != c % (sizeof k_widths / sizeof k_widths[0])) {
                continue;
            }
            set_state(counts[c], 0);
            Match_StateGet()->entry = MATCH_ENTRY_RANDOM;
            draw_page(assets, MATCH_SCREEN_MAPS, k_widths[i]);
            s_name_count = 0;
            Test_Check(UI_SceneEmit(assets, &k_api, k_widths[i], FRAME_H) == MOTECH_OK, "the page draws");
            const MwuiRect mark = row_box(MATCH_ROW_ENTRY, k_widths[i]);
            const float reach = (float)UI_SHADE_GLOW_REACH * CELL;
            const MwuiRect held = {mark.x0 - reach, mark.y0 - reach, mark.x1 + reach, mark.y1 + reach};
            Test_Check(s_name_count > 0 && s_name_count < MAX_NAME_GLYPHS, "the names are drawn");
            float low = 1e9f, high = 0.0f;
            int inside = 0;
            for (int g = 0; g < s_name_count; g++) {
                const MwuiRect *at = &s_names[g];
                low = fminf(low, at->y1 - at->y0);
                high = fmaxf(high, at->y1 - at->y0);
                inside += at->x1 > held.x0 - CELL && at->x0 < held.x1 + CELL && at->y1 > held.y0 && at->y0 < held.y1;
            }
            Test_Check(inside == 0, "a cell or more stands between every name and the glow of the question mark");
            Test_Check(high > 0.0f && low >= 0.75f * high, "and no name is much smaller than the others");
        }
    }
}

/** GAUNTLET stands under the last row, whatever the page showed before: a mode of fewer or of more arenas. */
static void check_gauntlet_aim(const UI_Assets *assets) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA, GAUNTLET = MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET };
    static const int counts[] = {CARTRIDGE, 4, CARTRIDGE, 5, 100, 1, 12, CARTRIDGE};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        const int arenas = counts[c], last = arenas - 1;
        MwuiRect box = {0};
        set_state(arenas, 0);
        Match_StateGet()->entry = MATCH_ENTRY_GAUNTLET;
        draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
        Test_Check(UI_SceneFocus(UI_LAYER_MENU) == GAUNTLET && find_row(FIRST + last, 1920.0f, &box) && box.x1 > box.x0,
                   "the page opens with its last arena in view");
        Test_Check(arenas > 12 || (find_row(MATCH_ROW_ENTRY, 1920.0f, &box) && box.x1 > box.x0 && find_row(FIRST, 1920.0f, &box) && box.x1 > box.x0),
                   "and a grid of three rows or less whole");
        const int above = step_to(MWUI_IN_UP);
        Test_Check(above == FIRST + last && row_box(above, 1920.0f).x1 > row_box(above, 1920.0f).x0, "up leads into the grid");
        Test_Check(step_to(MWUI_IN_DOWN) == GAUNTLET, "and down leads back");
    }
}

/** The options input presses the strap of both pages and leaves the cursor where it stands. */
static void check_strap(const UI_Assets *assets) {
    static const int pages[] = {MATCH_SCREEN_MODE, MATCH_SCREEN_MAPS};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        set_state(CARTRIDGE, 0);
        draw_page(assets, pages[i], 1920.0f);
        const int focus = UI_SceneFocus(UI_LAYER_MENU);
        Test_Check(step_to(MWUI_IN_OPTIONS) == MATCH_ROW_STRAP && s_action.kind == MWUI_ACT_ACTIVATE &&
                       UI_SceneFocus(UI_LAYER_MENU) == focus,
                   "the options input presses the strap");
    }
}

/** The menu steps a glide over a few rows takes at most, two seconds. */
enum { STEPS_GLIDE = 60 };

/** A grid of more rows than the glass holds glides to the arena under the cursor in many small steps, and stands there. */
static void check_glide(const UI_Assets *assets) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA, MANY = 90, LAST = 60 };
    set_state(MANY, 0);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    int moves = 0;
    float before = row_box(FIRST, 1920.0f).y0;
    for (int place = 4; place <= LAST; place += 4) {
        Match_StateGet()->entry = MATCH_ENTRY_ARENA + place;
        Test_Check(step_to(MWUI_IN_DOWN) == FIRST + place && UI_ScreenRefresh(MATCH_SCREEN_MAPS) == MOTECH_OK, "down leads on past the glass");
        for (int i = 0; i < 6; i++) {
            Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "the grid glides");
            moves++;
        }
    }
    for (int i = 0; i < STEPS_GLIDE; i++)
        Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "and comes to stand");
    const MwuiRect box = row_box(FIRST + LAST, 1920.0f);
    Test_Check(moves > 0 && box.x1 > box.x0 && fabsf(box.y0 - before - 3.0f * 38.0f * CELL) <= 2.0f, "with the arena on the last row in view");
    before = box.y0;
    Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK && row_box(FIRST + LAST, 1920.0f).y0 == before, "a grid that stands does not move");
}

/** Turns the wheel over a point of the page and answers it as the game does. */
static void turn_wheel(float x, float y, int notches) {
    const MoTechPointerEvent event = {.serial = ++s_serial, .kind = MOTECH_POINTER_WHEEL, .wheel = notches, .point = {x, y}};
    s_action = (MwuiAction){0};
    Test_Check(UI_ScreenPointer(&event, 1920.0f, FRAME_H) == MOTECH_OK, "the wheel is taken");
    Test_Check(s_action.kind == MWUI_ACT_PAGE && s_action.delta == (notches > 0 ? -1 : 1), "and answers the way it turned");
    UI_MatchMapScroll(s_action.delta);
}

/** Lets the grid come to stand. */
static void settle_grid(void) {
    for (int i = 0; i < STEPS_GLIDE; i++)
        Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "the grid comes to stand");
}

/** The wheel scrolls the grid over a ring, over a name and over bare glass, smoothly and no further than its ends. The arena chosen and the
 * cursor stay, and a direction leads back from an arena that is scrolled away to one that shows. */
static void check_wheel(const UI_Assets *assets) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA, ROWS = 9, SHOWN = 4 };
    static const int entries[] = {MATCH_ENTRY_ARENA, MATCH_ENTRY_RANDOM};
    MwuiRect box;
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; i++) {
        const int row = MATCH_ROW_ENTRY + entries[i];
        set_state(CARTRIDGE, 0);
        Match_StateGet()->entry = entries[i];
        draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
        for (int up = 0; up < ROWS; up++)
            UI_MatchMapScroll(-1);
        settle_grid();
        const MwuiRect ring = row_box(FIRST, 1920.0f);
        const float places[][2] = {{0.5f * (ring.x0 + ring.x1), 0.5f * (ring.y0 + ring.y1)}, {0.5f * (ring.x0 + ring.x1), ring.y1 + 14.0f * CELL},
                                   {1400.0f, 2.0f * CELL}, {40.0f * CELL, 60.0f * CELL}, {1200.0f, 500.0f}};
        float before = ring.y0;
        for (size_t p = 0; p < sizeof places / sizeof places[0]; p++) {
            (void)UI_SceneTakeSounds();
            turn_wheel(places[p][0], places[p][1], -1);
            UI_SceneStep(MENU_STEP, nullptr);
            const MenuSounds heard = UI_SceneTakeSounds();
            int shifts = 0;
            for (int s = 0; s < heard.count; s++)
                shifts += heard.sound[s] == MENU_SOUND_TURN;
            Test_Check(shifts == 1, "a grid that scrolls is heard once");
            const int seen = FIRST + 4 * ((int)p + 1);
            /* The glide is the grid's alone, whatever the cursor stands on, so it is watched with one of the two. */
            if (entries[i] == MATCH_ENTRY_ARENA) {
                int moves = 0;
                float at = row_box(seen, 1920.0f).y0; /* only the step moves it, so each is read once */
                for (int step = 0; step < STEPS_GLIDE; step++) {
                    Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "the grid glides");
                    const float now = row_box(seen, 1920.0f).y0;
                    Test_Check(now <= at + 1.0f, "one way");
                    moves += now < at;
                    at = now;
                }
                Test_Check(moves > 4, "in many small steps");
            } else {
                settle_grid();
            }
            Test_Check(fabsf(row_box(seen, 1920.0f).y0 - before) <= 2.0f, "by one row for a notch");
            Test_Check(UI_SceneFocus(UI_LAYER_MENU) == row && Match_StateGet()->entry == entries[i], "the cursor and its arena stay");
        }
        (void)UI_SceneTakeSounds();
        turn_wheel(1200.0f, 500.0f, -1);
        UI_SceneStep(MENU_STEP, nullptr);
        Test_Check(UI_SceneTakeSounds().count == 0, "the end of the grid is silent");
        settle_grid();
        Test_Check(find_row(FIRST + 4 * (ROWS - 1), 1920.0f, &box) && box.x1 > box.x0, "with the last row in view");
        if (entries[i] == MATCH_ENTRY_ARENA) {
            Test_Check(step_to(MWUI_IN_RIGHT) == FIRST + 4 * (ROWS - SHOWN) && row_box(s_action.id, 1920.0f).x1 > row_box(s_action.id, 1920.0f).x0,
                       "a direction leads from the arena that went to the nearest that shows");
        }
    }
    /* A click on an arena in view chooses it and leaves the grid where it is, and so does the pointer on its way to GAUNTLET. */
    set_state(CARTRIDGE, 0);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    turn_wheel(1200.0f, 500.0f, -1);
    settle_grid();
    static const int chosen[] = {MATCH_ENTRY_ARENA + 4, MATCH_ENTRY_ARENA + 19, MATCH_ENTRY_GAUNTLET, MATCH_ENTRY_ARENA + 9};
    for (size_t i = 0; i < sizeof chosen / sizeof chosen[0]; i++) {
        const float stands = row_box(FIRST + 4, 1920.0f).y0;
        click_row(MATCH_ROW_ENTRY + chosen[i]);
        Match_StateGet()->entry = chosen[i];
        Test_Check(UI_ScreenRefresh(MATCH_SCREEN_MAPS) == MOTECH_OK, "the click chooses it");
        settle_grid();
        Test_Check(row_box(FIRST + 4, 1920.0f).y0 == stands, "and nothing moves from under the pointer");
    }
    set_state(4, 0);
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    const float stood = row_box(FIRST, 1920.0f).y0;
    turn_wheel(1200.0f, 500.0f, -1);
    settle_grid();
    Test_Check(row_box(FIRST, 1920.0f).y0 == stood, "a grid that shows whole stays");
}

/** The plan of a pack arena shows in the lower bay once it is drawn. */
static void check_plan(UI_Assets *assets) {
    static const MoTechImage plan = {PICTURE, PICTURE, s_plan};
    set_state(CARTRIDGE + 8, CARTRIDGE);
    Match_StateGet()->packed = true;
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(s_plan_quads == 0, "the bay holds glass until the plan is drawn");

    static int vfs;
    MatchState *match = Match_StateGet();
    Test_Check(UI_ScreenImageAdd("plan/64", &plan) == MOTECH_ERR_INVALID, "no menu assets take no picture");
    Test_Check(UI_ScreenBind(assets, (MoTechVfs *)&vfs) == MOTECH_OK, "the assets are bound");
    Test_Check(UI_ScreenImageAdd("plan/64", &plan) == MOTECH_OK && UI_ScreenImageAdd("plan/64", &plan) == MOTECH_ERR_EXISTS,
               "a plan is added once");
    Com_Text(match->plan, sizeof match->plan, "plan/64");
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(s_plan_quads == 1, "the plan shows in the lower bay");
    match->plan[0] = '\0';
    draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
    Test_Check(UI_ScreenImageRemove("plan/64") == MOTECH_OK && UI_ScreenImageRemove("plan/64") == MOTECH_ERR_NOT_FOUND,
               "a plan that no page shows is taken back once");
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the assets are let go");
    Test_Check(UI_ScreenImageRemove("plan/64") == MOTECH_ERR_INVALID, "no menu assets give no picture back");
}

/** Draws the open page once more and counts the quads of the totem. */
static void draw_totem(const UI_Assets *assets) {
    s_totem_quads = 0;
    s_totem_alpha = 0.0f;
    s_window_count = 0;
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, FRAME_H) == MOTECH_OK, "the page draws");
}

/** RANDOM and GAUNTLET fade the emblem of the mode into the lower window: the totem of a mode with no model, and no picture of the page for
 * one with a model, which the game draws. RANDOM has its name under it. An arena has none, and a return fades it in anew. */
static void check_emblem(const UI_Assets *assets) {
    s_totem = UI_AssetsImage(assets, UI_ASSETS_TOTEM_KEY);
    Test_Check(s_totem != nullptr, "the assets hold the totem");
    for (int turn = 0; turn < MATCH_ENTRY_ARENA * (MATCH_MODELS + 1); turn++) {
        const int entry = turn % MATCH_ENTRY_ARENA, model = turn / MATCH_ENTRY_ARENA - 1, totems = model < 0;
        set_state(CARTRIDGE, 0);
        Match_StateGet()->mode.model = model;
        Match_StateGet()->entry = entry;
        draw_page(assets, MATCH_SCREEN_MAPS, 1920.0f);
        draw_totem(assets);
        Test_Check(UI_MatchEmblemShare() == 0.0f && s_totem_quads == 0, "the bay opens on bare glass");
        Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "the emblem starts");
        draw_totem(assets);
        const float share = UI_MatchEmblemShare(), faint = s_totem_alpha;
        Test_Check(share > 0.0f && share < 1.0f && s_totem_quads == totems && (!totems || faint > 0.0f), "faint at first");
        for (int i = 0; i < 4 * STEPS_IN; i++)
            Test_Check(UI_MatchMapStep(MENU_STEP) == MOTECH_OK, "it comes in");
        draw_totem(assets);
        Test_Check(UI_MatchEmblemShare() == 1.0f && s_totem_quads == totems && (!totems || s_totem_alpha > faint), "and stands whole");
        Test_Check(!totems || (s_totem_box.x0 >= 18.0f * CELL - 1.0f && s_totem_box.x1 <= 84.0f * CELL + 1.0f &&
                               s_totem_box.y0 >= 128.0f * CELL - 1.0f && s_totem_box.y1 <= 207.0f * CELL + 1.0f),
                   "inside the lower bay");
        Test_Check(!has_node(MAP_PREVIEW_VIEW), "with no window on an arena beside it");
        int named = 0;
        for (int i = 0; i < s_window_count; i++) {
            named += s_window_words[i].y0 > 180.0f * CELL;
            Test_Check(!totems || s_window_words[i].y0 < 0.5f * FRAME_H || s_window_words[i].y0 >= s_totem_box.y1 - CELL, "and no word over it");
        }
        Test_Check((named > 0) == (entry == MATCH_ENTRY_RANDOM), "RANDOM has its name under the emblem");
        MwuiRect place;
        Test_Check(UI_MatchEmblemPicture(1920.0f, FRAME_H, &place) == MOTECH_OK && fabsf(0.5f * (place.x0 + place.x1) - 51.0f * CELL) <= 1.0f &&
                       place.y0 < 158.0f * CELL && place.y1 > 158.0f * CELL,
                   "the model stands over the middle of the window");
        Test_Check(UI_MatchEmblemPicture(0.0f, FRAME_H, &place) == MOTECH_ERR_INVALID && UI_MatchEmblemPicture(1920.0f, FRAME_H, nullptr) == MOTECH_ERR_INVALID,
                   "a picture needs a target and a box");
        Match_StateGet()->entry = MATCH_ENTRY_ARENA;
        Test_Check(UI_ScreenRefresh(MATCH_SCREEN_MAPS) == MOTECH_OK, "another entry is chosen");
        draw_totem(assets);
        Test_Check(UI_MatchEmblemShare() == 0.0f && s_totem_quads == 0 && has_node(MAP_PREVIEW_VIEW), "an arena has its window and no emblem");
    }
    s_totem = nullptr;
    MwuiRect box;
    Test_Check(UI_MatchEmblemPicture(1920.0f, FRAME_H, &box) == MOTECH_ERR_NOT_FOUND, "an arena has no emblem to place");
}

/** A state no match has opens neither page. */
static void check_bad_states(void) {
    for (int bad = 0; bad < 5; bad++) {
        set_state(CARTRIDGE, 0);
        MatchState *match = Match_StateGet();
        match->mode.title = bad == 0 ? nullptr : match->mode.title;
        match->mode.model = bad == 1 ? MATCH_MODELS : match->mode.model;
        match->entry = bad == 2 ? -1 : match->entry;
        match->entry = bad == 3 ? MATCH_ENTRY_ARENA + match->arenas : match->entry;
        match->arenas = bad == 4 ? 0 : match->arenas;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(MATCH_SCREEN_MODE) != MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_MAPS) != MOTECH_OK, "a state no match has opens no page");
    }
}

/** Every mode says how to win it, in lines that fit the upper bay. */
static void check_goals(void) {
    for (int type = 0; type < 4; type++)
        Test_Check(ModeTypeTitle(type) && ModeWords(ModeTypeTitle(type)) && ModeGoal(ModeTypeTitle(type), 0), "a type has its words");
    Test_Check(!ModeTypeTitle(-1) && !ModeTypeTitle(4), "and no other number has");
    Test_Check(!ModeGoal(nullptr, 0) && !ModeGoal("mode_nothing", 0) && !ModeGoal("mode_frag_tag", -1) &&
                   !ModeGoal("mode_frag_tag", MODE_GOAL_LINES),
               "a key or line that is not there has no words");
    static const char *const modes[] = {"mode_blood_lust", "mode_team_blood_lust", "mode_frag_tag", "mode_capture_the_flag"};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++)
        for (int line = 0; line < MODE_GOAL_LINES; line++)
            Test_Check(ModeGoal(modes[i], line) && strlen(ModeGoal(modes[i], line)) <= 12, "a line fits the bay");
}

/**
 * Runs the checks of the mode page and the map page.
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
    check_mode_names(assets);
    check_way_words(assets);
    check_mode_steps(assets);
    check_record(assets);
    check_map_name(assets);
    check_windows(assets);
    check_models(assets);
    check_grid(assets);
    check_doors(assets);
    check_spacing(assets);
    check_grid_steps(assets);
    check_names(assets);
    check_gauntlet_aim(assets);
    check_strap(assets);
    check_glide(assets);
    check_wheel(assets);
    check_hover(assets);
    check_plan(assets);
    check_emblem(assets);
    check_bad_states();
    check_goals();
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    IN_Shutdown();
    return 0;
}
