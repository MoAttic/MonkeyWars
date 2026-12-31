/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The pause slice screens as UI_Scene trees: the pause bay root, the match menu,
 * the rule toggles, the match start notice and the two confirmations. The test registers the six screens against a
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
#include "ui/screens/pause_ids.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

enum { MAX_DEFS = 16, MAX_IDS = 32 };

static UI_ScreenDef s_defs[MAX_DEFS];
static int s_def_count;
static PauseView s_view;
static const char *s_place = "WATER TEMPLE"; /* the arena of every match */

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
    Com_Text(view->place, sizeof view->place, "%s", s_place);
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
 * Finds the first panel of a tree: the root of a flat page, or the backing panel inside the placement of a pause screen.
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
    if (node->text_key && node->text_key[0] != MWUI_LITERAL_PREFIX) {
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
 * Registers the six screens into the capturing registry once.
 */
static void registered(void) {
    if (s_def_count == 0) {
        UI_ScreensPause();
    }
}

/** The six screens register once each, with a valid descriptor and no second definition. */
static void registry(void) {
    static const int owners[] = {1, 14, 23, 25, 31, 32};
    registered();
    Test_Check(s_def_count == 6, "six screens register");
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
        char why[96];
        const UI_ScreenDef *def = def_of(owners[i]);
        Test_Check(UI_ScreenCheck(def, why, sizeof why) == MOTECH_OK, why);
        Test_Check(UI_ScreenRegister(def) == MOTECH_ERR_EXISTS, "a second definition of an owner is refused");
    }
    Test_Check(def_of(25)->layer == UI_LAYER_MENU, "the start notice is a screen of the menu layer");
    Test_Check(def_of(31)->layer == UI_LAYER_MENU && def_of(32)->layer == UI_LAYER_MENU,
               "the confirmations sit on the menu layer of the pause bay");
    Test_Check(def_of(1)->backdrop == UI_BACKDROP_PAUSE && def_of(31)->backdrop == UI_BACKDROP_PAUSE &&
                   def_of(32)->backdrop == UI_BACKDROP_PAUSE,
               "the pause root and confirmations wear the pause tint");
    Test_Check(def_of(1)->type == &UI_SCREEN_PAUSE && def_of(31)->type == &UI_SCREEN_PAUSE_DIALOG,
               "the pause panel and its questions are of the types that stand at once in silence");
    Test_Check(def_of(25)->backdrop == UI_BACKDROP_ROCK, "the start notice stands on the rock, which hides the menu under it");
    Test_Check(def_of(14)->backdrop == UI_BACKDROP_LIVE, "the match menu shows the live match");
    Test_Check(def_of(23)->backdrop == UI_BACKDROP_LIVE, "the rules show the live match");
}

/** The root and confirmations wear the backing, and every pause row keeps the theme row height. */
static void panel_rows(void) {
    static const int backed[] = {1, 31, 32};
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    s_view.skip_row = PAUSE_SKIP_MAP;
    for (size_t i = 0; i < sizeof backed / sizeof backed[0]; i++) {
        const MwuiNode *panel = panel_of(build(backed[i], &focus));
        Test_Check(panel && panel->skin == MWUI_SKIN_PAUSE_BACKING, "a pause panel wears the backing and no frame");
        for (int c = 0; panel && c < panel->child_count; c++) {
            Test_Check(panel->children[c].min_h == 0.0f, "a pause row keeps the theme row height");
            Test_Check(panel->children[c].skin == MWUI_SKIN_NONE && panel->children[c].plain == 0,
                       "a pause row names no skin and is not plain");
        }
    }
    const MwuiNode *match = build(14, &focus);
    for (int c = 0; c < match->child_count; c++) {
        Test_Check(match->children[c].kind == MWUI_SPACER || match->children[c].min_h == 0.0f, "an options page keeps the theme row height");
    }
}

/** The pause menus open on their first row: no invented header label sits above it. */
static void no_header(void) {
    static const int menus[] = {1, 14, 23};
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
 * Solves a pause screen in a window the way the scene does and finds its backing panel and its rows.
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
static int solve_panel(int owner, unsigned width, unsigned height, MwuiBox *boxes, float *scale, const MwuiBox **panel,
                       const MwuiBox **first, const MwuiBox **last) {
    const MwuiTheme *theme = mwui_theme_shared();
    int focus = 0;
    const MwuiNode *root = build(owner, &focus);
    *scale = fminf((float)width / theme->design_w, (float)height / theme->design_h);
    const int count = mwui_layout(root, theme, (MwuiRect){0, 0, (float)width, (float)height}, *scale, boxes, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the pause screen solves at this size");
    *panel = *first = *last = nullptr;
    for (int b = 0; b < count; b++) {
        if (boxes[b].node->kind == MWUI_PANEL) {
            *panel = &boxes[b];
        } else if (*panel && boxes[b].depth == (*panel)->depth + 1) {
            *first = *first ? *first : &boxes[b];
            *last = &boxes[b];
        }
    }
    Test_Check(*panel && *first && *last, "the pause screen has a backing panel and rows");
    return count;
}

/**
 * The place and the backing at the sizes of the matrix: the panel sits in the middle of the window, the backing
 * is the rows box plus 9.0 by 5.4 design units, a row has the height of every other menu row and the whole thing stays inside
 * the window, at every size including 20000x10984, 1337x777 and 419x1999.
 */
static void panel_centred(void) {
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
            (void)solve_panel(owners[o], w, h, boxes, &scale, &panel, &first, &last);
            const float tol = 2e-5f * (float)(w > h ? w : h) + 0.05f;
            Test_Check(fabsf(panel->rect.x0 + panel->rect.x1 - (float)w) <= 2.0f * tol, "the panel is centred across");
            Test_Check(fabsf(panel->rect.y0 + panel->rect.y1 - (float)h) <= 2.0f * tol, "the panel is centred down");
            Test_Check(fabsf((panel->rect.x1 - panel->rect.x0) - 120.0f * scale) <= tol, "the panel is 120 design units wide");
            const MwuiSkinPad pad = theme->skin_pad[MWUI_SKIN_PAUSE_BACKING];
            Test_Check(fabsf((first->rect.x0 - panel->rect.x0) - pad.x * scale) <= tol &&
                           fabsf((panel->rect.x1 - first->rect.x1) - pad.x * scale) <= tol,
                       "the backing is the rows box plus 9.0 design units across");
            Test_Check(fabsf((first->rect.y0 - panel->rect.y0) - pad.y * scale) <= tol &&
                           fabsf((panel->rect.y1 - last->rect.y1) - pad.y * scale) <= tol,
                       "the backing is the rows box plus 5.4 design units down");
            Test_Check(fabsf((first->rect.y1 - first->rect.y0) - theme->spacing.row_h * scale) <= tol,
                       "a row is as tall as the theme row");
            Test_Check(panel->rect.x0 >= 0.0f && panel->rect.y0 >= 0.0f && panel->rect.x1 <= (float)w &&
                           panel->rect.y1 <= (float)h,
                       "the panel stays inside the window");
        }
    }
}

/** The skip row is dropped, or shown as SKIP MAP. */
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
               "a match with the row shows Skip Map");
    const UI_ScreenDef *def = def_of(1);
    Test_Check(strcmp(def->text(def->state, find(root, PAUSE_ROW_SKIP)->text_key), "SKIP MAP") == 0,
               "the row reads SKIP MAP");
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
    s_view.skip_row = PAUSE_SKIP_MAP;
    const MwuiNode *skip = build(32, &focus);
    Test_Check(focus == PAUSE_ROW_NO && find(skip, PAUSE_ROW_YES), "the skip confirmation starts on No");
    Test_Check(strcmp(panel_of(skip)->children[0].text_key, "confirm.skip") == 0,
               "the skip question is the cartridge's SKIP MAP?");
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
    Test_Check(root->child_count == 8 && root->children[5].kind == MWUI_SPACER,
               "the match menu holds the four limits and the count, then start and back apart from them, no rules or seating");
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
    focus = 0;
    const MwuiNode *root = build(23, &focus);
    Test_Check(focus == PAUSE_ROW_CHEAT2, "focus starts on the first open cheat");
    Test_Check(find(root, PAUSE_ROW_CHEAT0)->disabled == 1 && find(root, PAUSE_ROW_CHEAT2)->disabled == 0,
               "a locked cheat is greyed");
    const UI_ScreenDef *def = def_of(23);
    Test_Check(strcmp(def->text(def->state, "value.cheat2"), "YES") == 0, "an open cheat that is on shows the cartridge's YES");
    Test_Check(strcmp(def->text(def->state, "value.cheat0"), "NO") == 0, "a locked cheat shows the cartridge's NO");
    Test_Check(find(root, PAUSE_ROW_RULES_BACK) != nullptr && root->child_count == PAUSE_CHEAT_COUNT + 2 &&
                   root->children[PAUSE_CHEAT_COUNT].kind == MWUI_SPACER,
               "the cheats page holds the four cheats and back apart from them, no code entry row");
}

/**
 * Finds the line of a tree that shows a text key.
 * @param node The subtree.
 * @param key The key.
 * @return The line, or nullptr.
 */
static const MwuiNode *line_of(const MwuiNode *node, const char *key) {
    if (node->text_key && strcmp(node->text_key, key) == 0) {
        return node;
    }
    for (int i = 0; i < node->child_count; i++) {
        const MwuiNode *hit = line_of(&node->children[i], key);
        if (hit) {
            return hit;
        }
    }
    return nullptr;
}

/**
 * Counts the lines of the notice in a tree.
 * @param node The subtree.
 * @return How many captions it holds.
 */
static int captions(const MwuiNode *node) {
    int count = node->caption != 0;
    for (int i = 0; i < node->child_count; i++) {
        count += captions(&node->children[i]);
    }
    return count;
}

/** Screen 25 names the place a match is entered at in one pane of glass: ENTERING, the lit name, a blank and the prompt of every
 * notice, with no Back row. */
static void match_entry(void) {
    int focus = 0;
    registered();
    memset(&s_view, 0, sizeof s_view);
    const MwuiNode *root = build(25, &focus);
    const UI_ScreenDef *def = def_of(25);
    Test_Check(mwui_node_is_glass(root), "the notice is one pane of glass");
    Test_Check(root->child_count == 5 && root->children[2].kind == MWUI_SPACER,
               "ENTERING, the place, a blank, the prompt and the continue line");
    for (int i = 0; i < root->child_count; i++) {
        Test_Check(root->children[i].caption == (i != 2) && mwui_node_skin(&root->children[i]) == MWUI_SKIN_NONE,
                   "every line is a caption of the notice, with no skin");
        Test_Check(root->children[i].lit == (i == 1), "the place alone is lit");
    }
    Test_Check(root->children[0].kind == MWUI_LABEL && strcmp(def->text(def->state, root->children[0].text_key), "ENTERING") == 0,
               "the first line reads ENTERING");
    Test_Check(root->children[1].kind == MWUI_LABEL && root->children[1].fits &&
                   strcmp(def->text(def->state, root->children[1].text_key), "WATER TEMPLE") == 0,
               "the second names the place, whatever its length");
    Test_Check(focus == PAUSE_ROW_NOTICE_START && root->children[3].id == PAUSE_ROW_NOTICE_START &&
                   root->children[3].kind == MWUI_BUTTON && root->children[3].anywhere &&
                   strcmp(root->children[3].text_key, "=PRESS ANY BUTTON") == 0,
               "the prompt asks for any button and takes the focus");
    Test_Check(root->children[4].kind == MWUI_LABEL && strcmp(root->children[4].text_key, "=TO CONTINUE") == 0,
               "the prompt reads on to TO CONTINUE");

    /* The steel console of a match set up by hand, of a Gauntlet and of a trial holds the same lines. */
    s_view.fighters = 1;
    for (s_view.notice = PAUSE_NOTICE_ARENA; s_view.notice <= PAUSE_NOTICE_TRIAL; s_view.notice++) {
        const MwuiNode *console = build(25, &focus);
        const MwuiNode *entering = line_of(console, root->children[0].text_key), *place = line_of(console, root->children[1].text_key);
        const MwuiNode *prompt = find(console, PAUSE_ROW_NOTICE_START);
        Test_Check(captions(console) == 4 && entering && place && prompt, "a console holds the four lines and no other");
        Test_Check(!entering->lit && place->lit && place->fits && !prompt->lit, "and lights the place alone");
        Test_Check(entering->cells.y == 65.0f && place->cells.y == 78.0f && prompt->cells.y == 156.0f, "each on its own row of cells");
    }

    s_place = "";
    for (s_view.notice = PAUSE_NOTICE_BOX; s_view.notice <= PAUSE_NOTICE_TRIAL; s_view.notice++) {
        Test_Check(def->build(def->state, &focus) == nullptr, "a match with no place to name is refused");
    }
    s_place = "WATER TEMPLE";
}

/** No word of the pause slice is invented: the old placeholder keys are missing words, every other word is upper case. */
static void cartridge_words(void) {
    static const char *const gone[] = {"match.rule", "match.rank", "match.seat", "match.other", "match.score", "match.laps",
                                       "rules.cheat0", "rules.cheat1", "rules.cheat2", "rules.cheat3", "rules.code",
                                       "pause.shuffle", "pause.next", "confirm.shuffle", "tab.sound", "tab.page.video", "start.back",
                                       "compact.blood", "compact.gamma"};
    registered();
    memset(&s_view, 0, sizeof s_view);
    const UI_ScreenDef *def = def_of(14);
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++) {
        Test_Check(def->text(def->state, gone[i]) == nullptr, "an invented key resolves to no word");
    }
    static const char *const keys[] = {"match.flag", "match.players", "match.frag", "match.tag", "match.count", "match.start",
                                       "match.back", "pause.resume", "pause.options", "pause.skip", "pause.quit",
                                       "confirm.quit", "confirm.skip", "confirm.yes", "confirm.no", "rules.weapons",
                                       "rules.ammo", "rules.characters", "rules.modes"};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        const char *words = def->text(def->state, keys[i]);
        Test_Check(words != nullptr, "a cartridge key resolves");
        for (const char *c = words; words && *c; c++) {
            Test_Check(!(*c >= 'a' && *c <= 'z'), "cartridge words are drawn in capitals");
        }
    }
    Test_Check(strcmp(def->text(def->state, "match.start"), "START GAME") == 0, "start is the cartridge's START GAME");
    static const char *const root_words[][2] = {{"pause.resume", "RESUME"}, {"pause.options", "OPTIONS"},
                                                {"pause.skip", "SKIP MAP"},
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
               {ROM_TEXT_COPY_PLAYERS, "COPY PLAYERS"},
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
    static const int owners[] = {1, 14, 23, 25, 31, 32};
    registered();
    for (int skip = PAUSE_SKIP_HIDDEN; skip <= PAUSE_SKIP_MAP; skip++) {
        memset(&s_view, 0, sizeof s_view);
        s_view.skip_row = skip;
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
    const UI_ScreenDef *def = def_of(1);
    Test_Check(def->text(def->state, "no.such.key") == nullptr, "an unknown key is a missing word");
    Test_Check(def->text(def->state, "value.no_such") == nullptr, "an unknown value key is a missing word");
    Test_Check(def->text(def->state, nullptr) == nullptr, "a null key is a missing word");
}

/** Each tree solves inside the scene box budget at a handheld and a wide window, with a focusable row. */
static void layout_fits(void) {
    static const int owners[] = {1, 14, 23, 25, 31, 32};
    static const MwuiRect views[] = {{0, 0, 854, 480}, {0, 0, 3840, 1080}};
    static const float scales[] = {2.0f, 4.5f};
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    registered();
    for (size_t v = 0; v < 2; v++) {
        for (size_t i = 0; i < sizeof owners / sizeof owners[0]; i++) {
            int focus = 0;
            memset(&s_view, 0, sizeof s_view);
            s_view.skip_row = PAUSE_SKIP_MAP;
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
    Test_Check(theme.color[MWUI_COLOR_PAUSE_TINT] == 0x63000000u, "the tint is black at the measured native alpha");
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
        {"registry", registry},       {"panel_rows", panel_rows}, {"no_header", no_header},{"root_skip", root_skip},     {"confirm_focus", confirm_focus},
        {"match_rows", match_rows},
        {"rules_locked", rules_locked}, {"words_and_ids", words_and_ids}, {"layout_fits", layout_fits},
        {"match_entry", match_entry}, {"cartridge_words", cartridge_words},
        {"rom_ids_audit", rom_ids_audit}, {"panel_centred", panel_centred}, {"pause_theme", pause_theme},
    };
    if (argc != 2) {
        (void)fprintf(stderr, "usage: test_pause_options <case>\n");
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return EXIT_SUCCESS;
        }
    }
    (void)fprintf(stderr, "unknown case %s\n", argv[1]);
    return EXIT_FAILURE;
}
