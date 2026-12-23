/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The pause slice screens as UI_Scene trees: the pause bay root, the pause tabs page, the compact options page, the match menu,
 * the rule toggles, the match start notice and the two confirmations. The test registers the eight screens against a
 * capturing registry and a fake game snapshot, then checks each tree the build returns: the rows the game state drops or
 * greys, the focus a screen starts on, that every text key resolves, that every id is unique, and that each tree solves
 * inside the box budget of a scene at the sizes of a handheld and a wide window.
 */
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include <math.h>

#include "../test_check.h"
#include "../test_matrix.h"
#include "ui/prompt_line.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16, MAX_IDS = 32 };

static UI_ScreenDef s_defs[MAX_DEFS];
static int s_def_count;
static PauseView s_view;

/**
 * Captures a registration instead of keeping a registry.
 * @param def The screen definition.
 * @return MOTECH_ERR_EXISTS for a second definition of one owner, else MOTECH_OK.
 */
int UI_ScreenRegister(const UI_ScreenDef *def) {
    for (int i = 0; i < s_def_count; i++) {
        if (s_defs[i].owner == def->owner) {
            return MOTECH_ERR_EXISTS;
        }
    }
    if (s_def_count >= MAX_DEFS) {
        return MOTECH_ERR_INVALID;
    }
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

/**
 * The fake game snapshot every tree reads.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view) {
    *view = s_view;
}

static const char *s_input = "'F5' KEY";
static int s_input_status = MOTECH_OK;

/**
 * The fake confirm line: the screen asks it at every read, and the test turns the input and the status between reads.
 * @param out Receives the line.
 * @param capacity Size of out.
 * @return The status the test set.
 */
int prompt_press_confirm(char *out, size_t capacity) {
    (void)snprintf(out, capacity, "%s%s", s_input_status == MOTECH_OK ? "PRESS THE " : "", s_input);
    return s_input_status;
}

/**
 * Finds the captured definition of a screen.
 * @param owner The screen owner id.
 * @return The definition, which the test requires to exist.
 */
static const UI_ScreenDef *def_of(int owner) {
    for (int i = 0; i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            return &s_defs[i];
        }
    }
    Test_Check(false, "screen is registered");
    return nullptr;
}

/**
 * Builds a screen from the current fake snapshot.
 * @param owner The screen owner id.
 * @param focus Receives the focus row.
 * @return The root, which the test requires to exist.
 */
static const MwuiNode *build(int owner, int *focus) {
    const UI_ScreenDef *def = def_of(owner);
    const MwuiNode *root = def->build(def->state, focus);
    Test_Check(root != nullptr, "screen builds a tree");
    return root;
}

/**
 * Finds a node by id in a tree.
 * @param node The subtree.
 * @param id The id to find.
 * @return The node or nullptr.
 */
static const MwuiNode *find(const MwuiNode *node, int id) {
    if (node->id == id) {
        return node;
    }
    for (int i = 0; i < node->child_count; i++) {
        const MwuiNode *hit = find(&node->children[i], id);
        if (hit) {
            return hit;
        }
    }
    return nullptr;
}

/**
 * Finds the first panel of a tree: the root of a flat page, or the backing panel inside the placement of a zoomed screen.
 * @param node The subtree.
 * @return The panel, or nullptr.
 */
static const MwuiNode *panel_of(const MwuiNode *node) {
    if (node->kind == MWUI_PANEL) {
        return node;
    }
    for (int i = 0; i < node->child_count; i++) {
        const MwuiNode *hit = panel_of(&node->children[i]);
        if (hit) {
            return hit;
        }
    }
    return nullptr;
}

/**
 * Collects the ids of a tree and fails on a repeat.
 * @param node The subtree.
 * @param ids The ids so far.
 * @param count The count so far, updated.
 */
static void collect_ids(const MwuiNode *node, int ids[MAX_IDS], int *count) {
    if (node->id != 0) {
        for (int i = 0; i < *count; i++) {
            Test_Check(ids[i] != node->id, "ids are unique inside one tree");
        }
        Test_Check(*count < MAX_IDS, "id table holds the tree");
        ids[(*count)++] = node->id;
    }
    for (int i = 0; i < node->child_count; i++) {
        collect_ids(&node->children[i], ids, count);
    }
}

/**
 * Requires every text and value key of a tree to resolve to words.
 * @param def The screen.
 * @param node The subtree.
 */
static void check_words(const UI_ScreenDef *def, const MwuiNode *node) {
    if (node->text_key) {
        Test_Check(def->text(def->state, node->text_key) != nullptr, "every text key resolves");
    }
    if (node->value_key) {
        Test_Check(def->text(def->state, node->value_key) != nullptr, "every value key resolves");
    }
    for (int i = 0; i < node->child_count; i++) {
        check_words(def, &node->children[i]);
    }
}

/**
 * Registers the eight screens into the capturing registry once.
 */
static void registered(void) {
    if (s_def_count == 0) {
        UI_ScreensPause();
    }
}

/** The eight screens register once each, with a valid descriptor and no second definition. */
static void registry(void) {
    static const int owners[] = {1, 11, 14, 22, 23, 25, 31, 32};
    registered();
    Test_Check(s_def_count == 8, "eight screens register");
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
        char why[96];
        const UI_ScreenDef *def = def_of(owners[i]);
        Test_Check(UI_ScreenCheck(def, why, sizeof why) == MOTECH_OK, why);
        Test_Check(UI_ScreenRegister(def) == MOTECH_ERR_EXISTS, "a second definition of an owner is refused");
    }
    Test_Check(def_of(25)->layer == UI_LAYER_NOTICE, "the start notice sits on the notice layer");
    Test_Check(def_of(31)->layer == UI_LAYER_MENU && def_of(32)->layer == UI_LAYER_MENU,
               "the confirmations sit on the menu layer of the pause bay");
    Test_Check(def_of(1)->backdrop == UI_BACKDROP_PAUSE && def_of(25)->backdrop == UI_BACKDROP_PAUSE &&
                   def_of(31)->backdrop == UI_BACKDROP_PAUSE && def_of(32)->backdrop == UI_BACKDROP_PAUSE,
               "the pause root, start notice and confirmations wear the pause tint");
    Test_Check(def_of(14)->backdrop == UI_BACKDROP_LIVE, "the match menu shows the live match");
    Test_Check(def_of(11)->backdrop == UI_BACKDROP_LIVE && def_of(22)->backdrop == UI_BACKDROP_LIVE &&
                   def_of(23)->backdrop == UI_BACKDROP_LIVE,
               "the compact options, pause tabs page and rules show the live match");
}

/** The root, confirmations and start notice draw 1.75 times larger rows, the options pages keep the theme row. */
static void panel_zoom(void) {
    static const int zoomed[] = {1, 25, 31, 32};
    const MwuiTheme *theme = mwui_theme_shared();
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.skip_row = PAUSE_SKIP_MAP;
    for (size_t i = 0; i < sizeof zoomed / sizeof zoomed[0]; i++) {
        const MwuiNode *panel = panel_of(build(zoomed[i], &focus));
        Test_Check(panel && panel->skin == MWUI_SKIN_PAUSE_BACKING, "a zoomed screen's panel wears the backing and no frame");
        for (int c = 0; panel && c < panel->child_count; c++) {
            Test_Check(panel->children[c].min_h == 1.75f * theme->spacing.row_h,
                       "a zoomed screen holds rows of 1.75 times the theme row");
            Test_Check(panel->children[c].skin == MWUI_SKIN_NONE && panel->children[c].plain == 0,
                       "a pause row names no skin and is not plain");
        }
    }
    const MwuiNode *compact = build(11, &focus);
    for (int c = 0; c < compact->child_count; c++) {
        Test_Check(compact->children[c].min_h == 0.0f, "an options page keeps the theme row height");
    }
}

/** The pause menus open on their first row: no invented header label sits above it. */
static void no_header(void) {
    static const int menus[] = {1, 11, 14, 23};
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.skip_row = PAUSE_SKIP_MAP;
    for (size_t i = 0; i < sizeof menus / sizeof menus[0]; i++) {
        const MwuiNode *panel = panel_of(build(menus[i], &focus));
        Test_Check(panel && panel->child_count > 0 && panel->children[0].kind != MWUI_LABEL,
                   "a pause menu has no header label");
    }
}

/**
 * Solves a zoomed screen in a window the way the scene does and finds its backing panel and its rows.
 * @param owner The screen.
 * @param width The window width in pixels.
 * @param height The window height in pixels.
 * @param boxes Receives the boxes.
 * @param scale Receives the pixels per design unit.
 * @param panel Receives the backing panel box.
 * @param first Receives the first row box.
 * @param last Receives the last row box.
 * @return The box count.
 */
static int solve_zoomed(int owner, unsigned width, unsigned height, MwuiBox *boxes, float *scale, const MwuiBox **panel,
                        const MwuiBox **first, const MwuiBox **last) {
    const MwuiTheme *theme = mwui_theme_shared();
    int focus = 0;
    const MwuiNode *root = build(owner, &focus);
    *scale = fminf((float)width / theme->design_w, (float)height / theme->design_h);
    const int count = mwui_layout(root, theme, (MwuiRect){0, 0, (float)width, (float)height}, *scale, boxes, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the zoomed screen solves at this size");
    *panel = *first = *last = nullptr;
    for (int b = 0; b < count; b++) {
        if (boxes[b].node->kind == MWUI_PANEL) {
            *panel = &boxes[b];
        } else if (*panel && boxes[b].depth == (*panel)->depth + 1) {
            *first = *first ? *first : &boxes[b];
            *last = &boxes[b];
        }
    }
    Test_Check(*panel && *first && *last, "the zoomed screen has a backing panel and rows");
    return count;
}

/**
 * The origin and the backing at the sizes of the matrix: the panel's corner lands 98 / 284 and 69 / 222 into the fitted 4:3
 * picture, the backing is the rows box plus 9.0 by 5.4 design units, no row is smaller than 1.75 times the theme row and the
 * whole thing stays inside the window, at every size including 20000x10984, 1337x777 and 419x1999.
 */
static void zoomed_origin(void) {
    static const int owners[] = {1, 31, 32};
    const MwuiTheme *theme = mwui_theme_shared();
    registered();
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const unsigned w = test_matrix_sizes[s].width, h = test_matrix_sizes[s].height;
        for (size_t o = 0; o < sizeof owners / sizeof owners[0]; o++) {
            MwuiBox boxes[UI_SCENE_MAX_BOXES];
            const MwuiBox *panel, *first, *last;
            float scale;
            memset(&s_view, 0, sizeof s_view);
            s_view.skip_row = PAUSE_SKIP_MAP;
            (void)solve_zoomed(owners[o], w, h, boxes, &scale, &panel, &first, &last);
            const float tol = 2e-5f * (float)(w > h ? w : h) + 0.05f;
            const float picture_h = theme->design_h * scale, picture_w = picture_h * 4.0f / 3.0f;
            const float picture_x = ((float)w - picture_w) * 0.5f, picture_y = ((float)h - picture_h) * 0.5f;
            Test_Check(fabsf(panel->rect.x0 - (picture_x + picture_w * 98.0f / 284.0f)) <= tol,
                       "the panel starts 98 / 284 into the fitted picture across");
            Test_Check(fabsf(panel->rect.y0 - (picture_y + picture_h * 69.0f / 222.0f)) <= tol,
                       "the panel starts 69 / 222 into the fitted picture down");
            const MwuiSkinPad pad = theme->skin_pad[MWUI_SKIN_PAUSE_BACKING];
            Test_Check(fabsf((first->rect.x0 - panel->rect.x0) - pad.x * scale) <= tol &&
                           fabsf((panel->rect.x1 - first->rect.x1) - pad.x * scale) <= tol,
                       "the backing is the rows box plus 9.0 design units across");
            Test_Check(fabsf((first->rect.y0 - panel->rect.y0) - pad.y * scale) <= tol &&
                           fabsf((panel->rect.y1 - last->rect.y1) - pad.y * scale) <= tol,
                       "the backing is the rows box plus 5.4 design units down");
            Test_Check(fabsf((first->rect.y1 - first->rect.y0) - 1.75f * theme->spacing.row_h * scale) <= tol,
                       "a row is 1.75 times the theme row tall");
            Test_Check(panel->rect.x0 >= 0.0f && panel->rect.y0 >= 0.0f && panel->rect.x1 <= (float)w &&
                           panel->rect.y1 <= (float)h,
                       "the panel stays inside the window");
        }
    }
}

/** The skip row is dropped, or shown as SKIP MAP for an Arcade match and NEXT MATCH for a Quickmatch match. */
static void root_skip(void) {
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.skip_row = PAUSE_SKIP_HIDDEN;
    const MwuiNode *root = build(1, &focus);
    Test_Check(find(root, PAUSE_ROW_SKIP) == nullptr, "a trial match has no skip row");
    Test_Check(find(root, PAUSE_ROW_RESUME) && find(root, PAUSE_ROW_OPTIONS) && find(root, PAUSE_ROW_QUIT),
               "resume, options and quit stay");
    Test_Check(focus == PAUSE_ROW_RESUME, "focus starts on resume");
    s_view.skip_row = PAUSE_SKIP_MAP;
    root = build(1, &focus);
    Test_Check(find(root, PAUSE_ROW_SKIP) && strcmp(find(root, PAUSE_ROW_SKIP)->text_key, "pause.skip") == 0,
               "an Arcade match shows Skip Map");
    s_view.skip_row = PAUSE_SKIP_SHUFFLE;
    root = build(1, &focus);
    const UI_ScreenDef *def = def_of(1);
    Test_Check(strcmp(def->text(def->state, find(root, PAUSE_ROW_SKIP)->text_key), "NEXT MATCH") == 0,
               "a Quickmatch match shows NEXT MATCH");
}

/** Both confirmations list NO above YES and start on No: a stray accept keeps the match, down then accept is YES. */
static void confirm_focus(void) {
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    const MwuiNode *quit = build(31, &focus);
    Test_Check(focus == PAUSE_ROW_NO && find(quit, PAUSE_ROW_YES) && find(quit, PAUSE_ROW_NO), "quit starts on No");
    for (int owner = 31; owner <= 32; owner++) {
        MwuiBox boxes[UI_SCENE_MAX_BOXES];
        const MwuiNode *root = build(owner, &focus);
        const int count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1920, 1080}, 4.5f, boxes,
                                      UI_SCENE_MAX_BOXES);
        Test_Check(count > 0 && mwui_focus_step(boxes, count, focus, MWUI_DIR_DOWN) == PAUSE_ROW_YES,
                   "down from the start of a confirmation is YES");
    }
    s_view.skip_row = PAUSE_SKIP_SHUFFLE;
    const MwuiNode *skip = build(32, &focus);
    Test_Check(focus == PAUSE_ROW_NO && find(skip, PAUSE_ROW_YES), "shuffle starts on No");
    Test_Check(strcmp(panel_of(skip)->children[0].text_key, "confirm.skip") == 0,
               "the shuffle question is the cartridge's SKIP MAP?");
    s_view.skip_row = PAUSE_SKIP_MAP;
    skip = build(32, &focus);
    Test_Check(strcmp(panel_of(skip)->children[0].text_key, "confirm.skip") == 0, "the skip question names a skip");
}

/** The pause tabs page shows the rows of the tab the selector is on, in one panel of at least 300 design units. */
static void tab_pages(void) {
    static const int expected[PAUSE_TAB_COUNT][2] = {{PAUSE_ROW_TAB_MUSIC, PAUSE_ROW_TAB_SOUND_FX},
                                                     {PAUSE_ROW_PAGE_BINDINGS, PAUSE_ROW_PAGE_PLAYER},
                                                     {PAUSE_ROW_BLOOD, PAUSE_ROW_LAYOUT},
                                                     {PAUSE_ROW_PAGE_VIDEO, PAUSE_ROW_TAB_GAMMA}};
    static const MwuiKind expected_kind[PAUSE_TAB_COUNT][2] = {{MWUI_SLIDER, MWUI_SLIDER},
                                                               {MWUI_BUTTON, MWUI_BUTTON},
                                                               {MWUI_CHOICE, MWUI_CHOICE},
                                                               {MWUI_BUTTON, MWUI_SLIDER}};
    int focus = 0;
    registered();
    const UI_ScreenDef *def = def_of(22);
    for (int tab = 0; tab < PAUSE_TAB_COUNT; tab++) {
        memset(&s_view, 0, sizeof s_view);
        s_view.tab = tab;
        const MwuiNode *root = build(22, &focus);
        Test_Check(root->kind == MWUI_PANEL && root->skin == MWUI_SKIN_PANEL && root->min_w == 300.0f,
                   "the tabs page is one menu panel of 300 design units");
        const MwuiNode *tabs = find(root, PAUSE_ROW_TABS);
        Test_Check(tabs && tabs->kind == MWUI_TABS, "the tab selector is a tabs node");
        Test_Check(root->child_count == 4 && root->children[0].id == PAUSE_ROW_TABS &&
                       root->children[3].id == PAUSE_ROW_TAB_BACK,
                   "the page holds a selector, two rows and back, and no viewport");
        const MwuiNode *page = &root->children[1];
        for (int r = 0; r < 2 && root->child_count == 4; r++) {
            Test_Check(page[r].id == expected[tab][r] && page[r].kind == expected_kind[tab][r] && page[r].child_count == 0,
                       "the tab shows its own rows in order");
            Test_Check(strcmp(def->text(def->state, page[r].text_key), def->text(def->state, tabs->text_key)) != 0,
                       "no row repeats the words of the tab selector");
        }
        if (root->child_count == 4) {
            Test_Check(strcmp(page[0].text_key, page[1].text_key) != 0, "no two rows of a page share a text key");
            Test_Check(strcmp(def->text(def->state, page[0].text_key), def->text(def->state, page[1].text_key)) != 0,
                       "no two rows of a page share their words");
        }
        Test_Check((find(root, PAUSE_ROW_TAB_GAMMA) != nullptr) == (tab == PAUSE_TAB_VIDEO), "gamma sits on the video tab only");
        Test_Check(focus == PAUSE_ROW_TABS, "focus starts on the selector");
    }
    /* The four tab names are four different words. */
    for (int a = 0; a < PAUSE_TAB_COUNT; a++) {
        for (int b = a + 1; b < PAUSE_TAB_COUNT; b++) {
            static const char *const names[PAUSE_TAB_COUNT] = {"tab.sound", "tab.controls", "tab.game", "tab.video"};
            Test_Check(strcmp(def->text(def->state, names[a]), def->text(def->state, names[b])) != 0, "each tab has its own name");
        }
    }
    memset(&s_view, 0, sizeof s_view);
    s_view.music = PAUSE_VOLUME_MAX;
    (void)build(22, &focus);
    Test_Check(def->level(def->state, PAUSE_ROW_TAB_MUSIC) == 1.0f && def->level(def->state, PAUSE_ROW_TAB_SOUND_FX) == 0.0f,
               "the volume sliders follow the snapshot");
    Test_Check(strcmp(def->text(def->state, "value.music"), "100") == 0, "a full volume reads 100");
    memset(&s_view, 0, sizeof s_view);
    s_view.tab = PAUSE_TAB_COUNT;
    int unused = 0;
    Test_Check(def->build(def->state, &unused) == nullptr, "a tab out of range builds no tree");
}

/** The gamma level follows the snapshot on the compact page and the video tab. */
static void gamma_level(void) {
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.gamma = PAUSE_GAMMA_MAX;
    int focus = 0;
    (void)build(11, &focus);
    const UI_ScreenDef *def = def_of(11);
    Test_Check(def->level(def->state, PAUSE_ROW_GAMMA) == 1.0f, "full gamma is a full bar");
    s_view.gamma = 0;
    (void)build(11, &focus);
    Test_Check(def->level(def->state, PAUSE_ROW_GAMMA) == 0.0f, "no gamma is an empty bar");
    Test_Check(def->level(def->state, PAUSE_ROW_BLOOD) == 0.0f, "a row that is not a slider has no level");
}

/** The match menu greys the numeric rows the match kind does not use and keeps their place. */
static void match_rows(void) {
    static const int ids[4] = {PAUSE_ROW_LAPS, PAUSE_ROW_PLAYERS, PAUSE_ROW_OTHER, PAUSE_ROW_SCORE};
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.match_row_off[1] = 1;
    s_view.match_row_off[3] = 1;
    const MwuiNode *root = build(14, &focus);
    for (int i = 0; i < 4; i++) {
        Test_Check(find(root, ids[i]) && find(root, ids[i])->disabled == s_view.match_row_off[i], "row is greyed by the match kind");
    }
    Test_Check(find(root, PAUSE_ROW_COUNT) != nullptr, "the player count row stays");
    Test_Check(root->child_count == 7, "the match menu holds the four limits, the count, start and back, no rules or seating");
    Test_Check(focus == PAUSE_ROW_MATCH_START, "focus starts on start");
}

/** The rule toggles grey a cheat the achievements have not earned and focus the first one that is open. */
static void rules_locked(void) {
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        s_view.cheat_locked[i] = 1;
    }
    (void)build(23, &focus);
    Test_Check(focus == PAUSE_ROW_RULES_BACK, "with every cheat locked the focus starts on back");
    s_view.cheat_locked[2] = 0;
    s_view.cheat_on[2] = 1;
    const MwuiNode *root = build(23, &focus);
    Test_Check(focus == PAUSE_ROW_CHEAT2, "focus starts on the first open cheat");
    Test_Check(find(root, PAUSE_ROW_CHEAT0)->disabled == 1 && find(root, PAUSE_ROW_CHEAT2)->disabled == 0,
               "a locked cheat is greyed");
    const UI_ScreenDef *def = def_of(23);
    Test_Check(strcmp(def->text(def->state, "value.cheat2"), "YES") == 0, "an open cheat that is on shows the cartridge's YES");
    Test_Check(strcmp(def->text(def->state, "value.cheat0"), "NO") == 0, "a locked cheat shows the cartridge's NO");
    Test_Check(find(root, PAUSE_ROW_RULES_BACK) != nullptr && root->child_count == PAUSE_CHEAT_COUNT + 1,
               "the cheats page holds the four cheats and back, no code entry row");
}

/** Screen 25 is the cartridge's Rumble Pak notice: its five lines, its press the A button prompt and no Back row. */
static void rumble_notice(void) {
    static const char *const lines[] = {"THIS GAME IS RUMBLE", "PAK COMPATIBLE.", "PLEASE INSERT YOUR",
                                        "RUMBLE PAK NOW IF", "YOU WISH TO PLAY WITH IT."};
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    const MwuiNode *whole = build(25, &focus);
    const MwuiNode *root = panel_of(whole);
    const UI_ScreenDef *def = def_of(25);
    Test_Check(root->child_count == 7, "five lines, the prompt and the continue line");
    for (int i = 0; i < 5; i++) {
        Test_Check(root->children[i].kind == MWUI_LABEL && strcmp(def->text(def->state, root->children[i].text_key), lines[i]) == 0,
                   "a Rumble Pak line is the cartridge's own text");
    }
    Test_Check(focus == PAUSE_ROW_NOTICE_START && find(root, PAUSE_ROW_NOTICE_START)->kind == MWUI_BUTTON &&
                   strcmp(def->text(def->state, find(root, PAUSE_ROW_NOTICE_START)->text_key), "PRESS THE 'F5' KEY") == 0,
               "the prompt names the confirm input of Player 1 and takes the focus");
    const char *key = find(root, PAUSE_ROW_NOTICE_START)->text_key;
    s_input = "'START' BUTTON";
    Test_Check(strcmp(def->text(def->state, key), "PRESS THE 'START' BUTTON") == 0,
               "the same tree names a new input the next time it is drawn");
    s_input = "NO KEY BOUND TO CONFIRM";
    s_input_status = MOTECH_ERR_NOT_FOUND;
    Test_Check(strcmp(def->text(def->state, key), "NO KEY BOUND TO CONFIRM") == 0,
               "a keyboard with no confirm key says so");
    s_input_status = MOTECH_ERR_INVALID;
    Test_Check(def->text(def->state, key) == nullptr, "a failed read is a missing word, never a default");
    s_input = "'F5' KEY";
    s_input_status = MOTECH_OK;
    Test_Check(strcmp(def->text(def->state, root->children[6].text_key), "TO CONTINUE") == 0, "the prompt reads on to TO CONTINUE");
    Test_Check(def->text(def->state, "start.line0") == nullptr && def->text(def->state, "start.start") == nullptr,
               "the invented start notice words are gone");
}

/** No word of the pause slice is invented: the old placeholder keys are missing words, every other word is upper case. */
static void cartridge_words(void) {
    static const char *const gone[] = {"match.rule", "match.rank", "match.seat", "match.other", "match.score", "match.laps",
                                       "rules.cheat0", "rules.cheat1", "rules.cheat2", "rules.cheat3", "rules.code",
                                       "pause.shuffle", "confirm.shuffle", "tab.page.advanced", "start.back"};
    registered();
    memset(&s_view, 0, sizeof s_view);
    const UI_ScreenDef *def = def_of(14);
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++) {
        Test_Check(def->text(def->state, gone[i]) == nullptr, "an invented key resolves to no word");
    }
    static const char *const keys[] = {"match.flag", "match.players", "match.frag", "match.tag", "match.count", "match.start",
                                       "match.back", "pause.resume", "pause.options", "pause.next", "pause.skip", "pause.quit",
                                       "confirm.quit", "confirm.skip", "confirm.yes", "confirm.no", "rules.weapons",
                                       "rules.ammo", "rules.characters", "rules.modes", "compact.blood", "compact.layout"};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        const char *words = def->text(def->state, keys[i]);
        Test_Check(words != nullptr, "a cartridge key resolves");
        for (const char *c = words; words && *c; c++) {
            Test_Check(!(*c >= 'a' && *c <= 'z'), "cartridge words are drawn in capitals");
        }
    }
    Test_Check(strcmp(def->text(def->state, "match.start"), "START GAME") == 0, "start is the cartridge's START GAME");
    static const char *const root_words[][2] = {{"pause.resume", "RESUME"}, {"pause.options", "OPTIONS"},
                                                {"pause.next", "NEXT MATCH"}, {"pause.skip", "SKIP MAP"},
                                                {"pause.quit", "QUIT"}};
    for (size_t i = 0; i < sizeof root_words / sizeof root_words[0]; i++) {
        Test_Check(strcmp(def->text(def->state, root_words[i][0]), root_words[i][1]) == 0, "a pause root row shows its word");
    }
}

/** The cartridge ids the screen audit added read the exact US Rev 1 strings, in capitals, and an unknown id has none. */
static void rom_ids_audit(void) {
    static const struct {
        int id;
        const char *words;
    } rom[] = {{ROM_TEXT_MULTIPLAYER, "MULTIPLAYER"}, {ROM_TEXT_PLAYER_STATS, "PLAYER STATS"},
               {ROM_TEXT_BACK, "BACK"},               {ROM_TEXT_COPY_PLAYERS, "COPY PLAYERS"},
               {ROM_TEXT_CREATE_PLAYERS, "CREATE PLAYERS"}, {ROM_TEXT_MANAGE_PAK, "MANAGE CONTROLLER PAK"},
               {ROM_TEXT_LOAD_PLAYERS, "LOAD PLAYERS"}, {ROM_TEXT_DELETE_PLAYERS, "DELETE PLAYERS"},
               {ROM_TEXT_CONTROLLER_PAK, "CONTROLLER PAK"}, {ROM_TEXT_CONTINUE, "CONTINUE"},
               {ROM_TEXT_PLAYER_1, "PLAYER 1"},       {ROM_TEXT_PLAYER_2, "PLAYER 2"},
               {ROM_TEXT_PLAYER_3, "PLAYER 3"},       {ROM_TEXT_PLAYER_4, "PLAYER 4"},
               {ROM_TEXT_OUT_OF_50, "/50"},           {ROM_TEXT_DEATHS, "DEATHS"},
               {ROM_TEXT_KILLS, "KILLS"},             {ROM_TEXT_MEDALS, "MEDALS"},
               {ROM_TEXT_WINS, "WINS"},               {ROM_TEXT_FLAG_LIMIT, "FLAG LIMIT:"},
               {ROM_TEXT_FRAG_LIMIT, "FRAG LIMIT:"},  {ROM_TEXT_TAG_LIMIT, "TAG LIMIT:"}};
    for (size_t i = 0; i < sizeof rom / sizeof rom[0]; i++) {
        const char *words = RomText(rom[i].id);
        Test_Check(words && strcmp(words, rom[i].words) == 0, "a cartridge id reads its US Rev 1 string");
    }
    Test_Check(RomText(0) == nullptr && RomText(99999) == nullptr, "an id the archive does not hold has no words");
}

/** Every key of every screen resolves, every id is unique, and an unknown key is a missing word, never a default. */
static void words_and_ids(void) {
    static const int owners[] = {1, 11, 14, 22, 23, 25, 31, 32};
    registered();
    for (int skip = PAUSE_SKIP_HIDDEN; skip <= PAUSE_SKIP_SHUFFLE; skip++) {
        for (int tab = 0; tab < PAUSE_TAB_COUNT; tab++) {
            memset(&s_view, 0, sizeof s_view);
            s_view.skip_row = skip;
            s_view.tab = tab;
            for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
                int focus = 0;
                int ids[MAX_IDS];
                int count = 0;
                const MwuiNode *root = build(owners[i], &focus);
                check_words(def_of(owners[i]), root);
                collect_ids(root, ids, &count);
                if (focus != 0) {
                    Test_Check(find(root, focus) != nullptr, "the focus row is in the tree");
                }
            }
        }
    }
    const UI_ScreenDef *def = def_of(1);
    Test_Check(def->text(def->state, "no.such.key") == nullptr, "an unknown key is a missing word");
    Test_Check(def->text(def->state, "value.no_such") == nullptr, "an unknown value key is a missing word");
    Test_Check(def->text(def->state, nullptr) == nullptr, "a null key is a missing word");
}

/** Each tree solves inside the scene box budget at a handheld and a wide window, with a focusable row. */
static void layout_fits(void) {
    static const int owners[] = {1, 11, 14, 22, 23, 25, 31, 32};
    static const MwuiRect views[] = {{0, 0, 854, 480}, {0, 0, 3840, 1080}};
    static const float scales[] = {2.0f, 4.5f};
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    registered();
    for (size_t v = 0; v < 2; v++) {
        for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
            int focus = 0;
            memset(&s_view, 0, sizeof s_view);
            s_view.skip_row = PAUSE_SKIP_MAP;
            s_view.tab = PAUSE_TAB_VIDEO;
            const MwuiNode *root = build(owners[i], &focus);
            const int count = mwui_layout(root, mwui_theme_shared(), views[v], scales[v], boxes, UI_SCENE_MAX_BOXES);
            Test_Check(count > 0, "the tree solves inside the box budget");
            Test_Check(mwui_focus_first(boxes, count) != 0, "the screen has a focusable row");
            for (int b = 0; b < count; b++) {
                Test_Check(boxes[b].rect.x1 >= boxes[b].rect.x0 && boxes[b].rect.y1 >= boxes[b].rect.y0,
                           "a box has a size");
            }
        }
    }
}

/** The pause constants of the shared theme: the measured tint, the backing skin and the audit that guards them. */
static void pause_theme(void) {
    MwuiTheme theme = *mwui_theme_shared();
    char report[256];
    Test_Check(mwui_theme_audit(&theme, report, sizeof report) == 0, report);
    Test_Check(theme.color[MWUI_COLOR_PAUSE_TINT] == 0x63000000u, "the tint is black at the measured v1.0.40 alpha");
    Test_Check(theme.color[MWUI_COLOR_PAUSE_FOCUS] == 0x15FFFFFFu, "the focus bar is white at alpha 0x15");
    const MwuiSkinSpec *backing = mwui_theme_skin(&theme, MWUI_SKIN_PAUSE_BACKING);
    Test_Check(backing && backing->width == 1 && backing->height == 2, "the backing skin is one texel by two");
    Test_Check(fabsf(theme.skin_pad[MWUI_SKIN_PAUSE_BACKING].x - 6.0f * theme.design_w / 284.0f) < 0.01f &&
                   fabsf(theme.skin_pad[MWUI_SKIN_PAUSE_BACKING].y - 5.0f * theme.design_h / 222.0f) < 0.1f,
               "the backing pad is 6 columns and 5 rows of the 284 by 222 grid in design units");
    theme.color[MWUI_COLOR_PAUSE_TINT] = 0xFF000000u;
    Test_Check(mwui_theme_audit(&theme, nullptr, 0) >= 1, "an opaque tint is a defect");
    theme.color[MWUI_COLOR_PAUSE_TINT] = 0x00000000u;
    Test_Check(mwui_theme_audit(&theme, nullptr, 0) >= 1, "a clear tint is a defect");
    theme = *mwui_theme_shared();
    theme.skin_pad[MWUI_SKIN_PAUSE_BACKING].y = -1.0f;
    Test_Check(mwui_theme_audit(&theme, nullptr, 0) >= 1, "a negative pad is a defect");
}

/**
 * Runs one named case.
 * @param argc The argument count.
 * @param argv The case name.
 * @return EXIT_SUCCESS, or EXIT_FAILURE for an unknown case.
 */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"registry", registry},       {"panel_zoom", panel_zoom}, {"no_header", no_header},{"root_skip", root_skip},     {"confirm_focus", confirm_focus},
        {"tab_pages", tab_pages},     {"gamma_level", gamma_level}, {"match_rows", match_rows},
        {"rules_locked", rules_locked}, {"words_and_ids", words_and_ids}, {"layout_fits", layout_fits},
        {"rumble_notice", rumble_notice}, {"cartridge_words", cartridge_words},
        {"rom_ids_audit", rom_ids_audit}, {"zoomed_origin", zoomed_origin}, {"pause_theme", pause_theme},
    };
    if (argc != 2) {
        fprintf(stderr, "usage: test_pause_options <case>\n");
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return EXIT_SUCCESS;
        }
    }
    fprintf(stderr, "unknown case %s\n", argv[1]);
    return EXIT_FAILURE;
}
