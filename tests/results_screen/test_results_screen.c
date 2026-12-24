/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The results slice as UI_Scene trees: the score table of screen 17 for one to eight players at every size of the test
 * matrix, its portraits, words, columns, team badges for every goal and new medals, the screen 20 banner alpha sequence and
 * overlay tree, the Controller Pak row of the trial path and its absence in a multiplayer match, the QUIT GAME row of a
 * Quickmatch, the opening sweep, and the proof that no countdown symbol remains in the slice sources.
 */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "split_combos.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16 };

static UI_ScreenDef s_defs[MAX_DEFS];
static int s_def_count;
static ResultsView s_view;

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
    Test_Check(s_def_count < MAX_DEFS, "the capture holds the registrations");
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

/**
 * The fake game snapshot screen 17 reads.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view) {
    *view = s_view;
}

/**
 * The fake catalogue preparation of the scenario screen.
 * @return MOTECH_OK.
 */
int Setup_Prepare(void) {
    return MOTECH_OK;
}

/**
 * The input Player 1 confirms with, as the arena page asks for it.
 * @param out Receives the keycap and its noun.
 * @param capacity Room in out.
 * @return MOTECH_OK.
 */
int prompt_confirm_input(char *out, size_t capacity) {
    (void)snprintf(out, capacity, "%s", MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY");
    return MOTECH_OK;
}

/**
 * Registers every screen of the slice once.
 */
static void registered(void) {
    if (s_def_count == 0) {
        UI_ScreensResults();
        UI_ScreensMatch();
    }
    Test_Check(s_def_count > 0, "the screens register");
}

/**
 * Finds the captured definition of a screen.
 * @param owner The screen owner id.
 * @return The definition.
 */
static const UI_ScreenDef *def_of(int owner) {
    registered();
    for (int i = 0; i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            return &s_defs[i];
        }
    }
    Test_Check(false, "screen is registered");
    return nullptr;
}

/**
 * Builds a screen.
 * @param owner The screen owner id.
 * @param focus Receives the focus row.
 * @return The root, which must exist.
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
 * Counts the nodes of a kind in a tree whose text key starts with a prefix.
 * @param node The subtree.
 * @param kind The kind to count.
 * @param prefix The key prefix, or nullptr for any.
 * @return The count.
 */
static int count_kind(const MwuiNode *node, MwuiKind kind, const char *prefix) {
    int total = node->kind == kind && (!prefix || (node->text_key && strncmp(node->text_key, prefix, strlen(prefix)) == 0)) ? 1 : 0;
    for (int i = 0; i < node->child_count; i++) {
        total += count_kind(&node->children[i], kind, prefix);
    }
    return total;
}

/**
 * Requires every non image text and value key of a tree to resolve to words.
 * @param def The screen definition.
 * @param node The subtree.
 */
static void keys_resolve(const UI_ScreenDef *def, const MwuiNode *node) {
    if (node->kind != MWUI_IMAGE) {
        if (node->text_key && node->text_key[0] != MWUI_LITERAL_PREFIX) {
            Test_Check(def->text(def->state, node->text_key) != nullptr, "every text key resolves");
        }
        if (node->value_key) {
            Test_Check(def->text(def->state, node->value_key) != nullptr, "every value key resolves");
        }
    }
    for (int i = 0; i < node->child_count; i++) {
        keys_resolve(def, &node->children[i]);
    }
}

/**
 * Seats players in the fake snapshot.
 * @param seats One to eight.
 * @param trial 1 for the trial path.
 */
static void seat(int seats, int trial) {
    memset(&s_view, 0, sizeof s_view);
    s_view.seats = seats;
    s_view.trial = trial;
    s_view.winner = seats > 1 ? 0 : -1;
    (void)snprintf(s_view.level, sizeof s_view.level, "Lost Valley");
    s_view.goal = RESULTS_GOAL_DEATHMATCH;
    for (int i = 0; i < seats; i++) {
        (void)snprintf(s_view.seat[i].name, sizeof s_view.seat[i].name, "Player%d", i + 1);
        (void)snprintf(s_view.seat[i].title, sizeof s_view.seat[i].title, "%s", i ? "HARD" : "NOVICE");
        s_view.seat[i].portrait = RESULTS_PORTRAIT_FIRST + i;
        s_view.seat[i].team = i % RESULTS_TEAM_COUNT;
        s_view.seat[i].frags = 20 - i;
        s_view.seat[i].deaths = 3 + i;
        s_view.seat[i].hit_percent = 40 + i;
        s_view.seat[i].objective = 70 + i;
    }
}

/**
 * Solves screen 17 at a window size, the way the scene scales the 426 by 240 design to the window.
 * @param size The window size.
 * @param root The tree.
 * @param boxes Receives the boxes.
 * @return The box count.
 */
static int solve(const TestMatrixSize *size, const MwuiNode *root, MwuiBox *boxes) {
    const MwuiTheme *theme = mwui_theme_shared();
    const float scale = fminf((float)size->width / theme->design_w, (float)size->height / theme->design_h);
    const MwuiRect view = {0.0f, 0.0f, theme->design_w * scale, theme->design_h * scale};
    const int count = mwui_layout(root, theme, view, scale, boxes, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the tree solves inside the box budget");
    return count;
}

/** The cells of a table row, left to right. */
enum { PORTRAIT, PLAYER, FRAGS, DEATHS, FIRST, SECOND, CELLS };

/**
 * The words a node shows.
 * @param node A label or button.
 * @return The literal words of the node, or the words of its key.
 */
static const char *words_of(const MwuiNode *node) {
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    Test_Check(node->text_key != nullptr, "the node has words");
    return node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1 : def->text(def->state, node->text_key);
}

/**
 * Requires a node to be a label of some words.
 * @param node The node.
 * @param words The words.
 */
static void shows(const MwuiNode *node, const char *words) {
    Test_Check(node->kind == MWUI_LABEL && strcmp(words_of(node), words) == 0, words);
}

/**
 * Requires a node to be a picture of the menu archive.
 * @param node The node.
 * @param key The record in four digits.
 */
static void pictures(const MwuiNode *node, const char *key) {
    Test_Check(node->kind == MWUI_IMAGE && node->fit == MWUI_FIT_CONTAIN && strcmp(node->text_key, key) == 0, key);
}

/** The page holds the level, the headings, one row per player and CONTINUE, and its columns line up at every size. */
static void seats_matrix(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        for (int seats = 1; seats <= RESULTS_MAX_SEATS; seats++) {
            int focus = 0;
            seat(seats, 0);
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = solve(&test_matrix_sizes[s], root, boxes);
            Test_Check(root->child_count == seats + 3, "the level, the headings, one row per player and CONTINUE");
            Test_Check(focus == RESULTS_ROW_CONTINUE, "the focus starts on CONTINUE");
            keys_resolve(def, root);
            Test_Check(strcmp(def->text(def->state, "results.level"), "LOST VALLEY") == 0, "the level name is upper cased");
            Test_Check(count_kind(root, MWUI_BUTTON, nullptr) == 1, "one multiplayer button");
            Test_Check(count_kind(root, MWUI_VIEWPORT, nullptr) == 0, "no box waits for a model nothing draws");
            float left[CELLS] = {0};
            int cells = 0;
            for (int i = 0; i < count; i++) {
                const MwuiBox *box = &boxes[i];
                if (box->depth != 2) {
                    continue;
                }
                const int column = cells++ % CELLS;
                Test_Check(box->rect.x1 > box->rect.x0 && box->rect.y1 > box->rect.y0, "every cell has room");
                if (cells <= CELLS) {
                    left[column] = box->rect.x0;
                }
                Test_Check(fabsf(box->rect.x0 - left[column]) <= 0.001f * (float)test_matrix_sizes[s].width,
                           "every cell stands under its heading");
            }
            Test_Check(cells == CELLS * (seats + 1), "six cells a row");
        }
    }
}

/** A Quickmatch of one human and three bots shows four full rows under FRAGS, DEATHS, HIT% and TAGS. */
static void score_table(void) {
    static const char *const headings[CELLS] = {[FRAGS] = "FRAGS", [DEATHS] = "DEATHS", [FIRST] = "HIT%", [SECOND] = "TAGS"};
    static const char *const rows[4][7] = {
        {"0020", "Player1", "NOVICE", "20", "3", "40%", "70"},
        {"0021", "Player2", "HARD", "19", "4", "41%", "71"},
        {"0022", "Player3", "HARD", "18", "5", "42%", "72"},
        {"0023", "Player4", "HARD", "17", "6", "43%", "73"},
    };
    int focus = 0;
    seat(4, 0);
    const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
    for (int c = 0; c < CELLS; c++) {
        const MwuiNode *cell = &root->children[1].children[c];
        if (headings[c]) {
            shows(cell, headings[c]);
        } else {
            Test_Check(cell->kind == MWUI_SPACER, "the portrait and the name have no heading");
        }
    }
    for (int i = 0; i < 4; i++) {
        const MwuiNode *row = &root->children[2 + i];
        Test_Check(row->kind == MWUI_HBOX && row->child_count == CELLS, "a row holds six cells");
        pictures(&row->children[PORTRAIT], rows[i][0]);
        Test_Check(row->children[PORTRAIT].alpha == 150, "a portrait draws at alpha 150");
        const MwuiNode *player = &row->children[PLAYER];
        Test_Check(player->kind == MWUI_VBOX && player->child_count == 2, "the name stands over the title");
        shows(&player->children[0], rows[i][1]);
        shows(&player->children[1], rows[i][2]);
        Test_Check(player->children[0].alpha == 175 && player->children[1].alpha == 115, "the name and title alphas");
        for (int c = FRAGS; c < CELLS; c++) {
            shows(&row->children[c], rows[i][c + 1]);
            Test_Check(row->children[c].alpha == 175, "a value draws at alpha 175");
        }
    }
}

/** Each goal picks the last two columns: a team badge stands in for HIT% with flags and for TAGS with team frags. */
static void goal_columns(void) {
    static const struct {
        const char *first, *second;
        ResultsGoal goal;
        int badge;
    } goals[] = {
        {"TEAM", "FLAGS", RESULTS_GOAL_FLAGS, FIRST},
        {"HIT%", "TAGS", RESULTS_GOAL_FRAG_TAG, 0},
        {"HIT%", "TAGS", RESULTS_GOAL_DEATHMATCH, 0},
        {"HIT%", "TEAM", RESULTS_GOAL_TEAM_FRAGS, SECOND},
    };
    static const char *const badges[RESULTS_TEAM_COUNT] = {"0099", "0098", "0097", "0095", "0096"};
    for (size_t g = 0; g < sizeof goals / sizeof goals[0]; g++) {
        int focus = 0;
        seat(RESULTS_MAX_SEATS, 0);
        s_view.goal = goals[g].goal;
        s_view.seat[RESULTS_MAX_SEATS - 1].team = RESULTS_TEAM_NONE;
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        shows(&root->children[1].children[FIRST], goals[g].first);
        shows(&root->children[1].children[SECOND], goals[g].second);
        for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
            const MwuiNode *cells = root->children[2 + i].children;
            for (int c = FIRST; c < CELLS; c++) {
                if (c != goals[g].badge) {
                    Test_Check(cells[c].kind == MWUI_LABEL, "a value column shows a number");
                } else if (i == RESULTS_MAX_SEATS - 1) {
                    Test_Check(cells[c].kind == MWUI_SPACER, "a player of no team shows no badge");
                } else {
                    pictures(&cells[c], badges[i % RESULTS_TEAM_COUNT]);
                    Test_Check(cells[c].alpha == 0x96, "a badge draws at alpha 0x96");
                }
            }
        }
    }
}

/** A match that gave a medal adds one column of pictures, and the cells still stand under their headings at every size. */
static void medals(void) {
    enum { SEATS = 3, MEDALS = CELLS, COLUMNS = CELLS + 1 };
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        int focus = 0;
        seat(SEATS, 0);
        s_view.seat[0].medals = 2;
        s_view.seat[0].medal[0] = RESULTS_MEDAL_FIRST;
        s_view.seat[0].medal[1] = RESULTS_MEDAL_LAST;
        s_view.seat[2].medals = 1;
        s_view.seat[2].medal[0] = 113;
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        const MwuiNode *rows = &root->children[1];
        for (int i = 0; i <= SEATS; i++) {
            Test_Check(rows[i].child_count == COLUMNS, "every row holds the medal cell");
        }
        Test_Check(rows[0].children[MEDALS].kind == MWUI_SPACER, "the medals have no heading");
        const MwuiNode *two = &rows[1].children[MEDALS], *one = &rows[3].children[MEDALS];
        Test_Check(two->kind == MWUI_VBOX && two->child_count == 2 && one->kind == MWUI_VBOX && one->child_count == 1,
                   "a cell holds each new medal");
        pictures(&two->children[0], "0102");
        pictures(&two->children[1], "0151");
        pictures(&one->children[0], "0113");
        Test_Check(two->children[0].alpha == 150 && two->children[1].alpha == 150 && one->children[0].alpha == 150,
                   "a medal draws at alpha 150");
        Test_Check(rows[2].children[MEDALS].kind == MWUI_SPACER, "a player without a new medal shows none");

        const int count = solve(&test_matrix_sizes[s], root, boxes);
        float left[COLUMNS] = {0};
        int cells = 0, shown = 0;
        for (int i = 0; i < count; i++) {
            const MwuiBox *box = &boxes[i];
            if (box->depth == 2) {
                const int column = cells++ % COLUMNS;
                if (cells <= COLUMNS) {
                    left[column] = box->rect.x0;
                }
                Test_Check(fabsf(box->rect.x0 - left[column]) <= 0.001f * (float)test_matrix_sizes[s].width,
                           "every cell stands under its heading");
            } else if (box->depth == 3 && box->node->kind == MWUI_IMAGE) {
                Test_Check(box->rect.x1 > box->rect.x0 && box->rect.y1 > box->rect.y0, "every medal has room");
                shown++;
            }
        }
        Test_Check(cells == COLUMNS * (SEATS + 1) && shown == 3, "the table places its cells and its three medals");
    }
}

/**
 * The results page stands in the middle of the whole frame after a match of every split combo, on 16:9 and on 4:3, and the
 * score table stands in the middle of the page. The page is laid as the scene lays it, at its own size.
 */
static void split_combos_centred(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    for (size_t f = 0; f < SPLIT_FRAME_COUNT; f++) {
        const float w = split_frames[f].width, h = split_frames[f].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        for (size_t c = 0; c < SPLIT_COMBO_COUNT; c++) {
            int focus = 0;
            float page_w = 0.0f, page_h = 0.0f;
            seat(split_combos[c].views, 0);
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            Test_Check(root->kind == MWUI_PANEL && mwui_measure(root, theme, scale, &page_w, &page_h), "the page measures");
            page_w = mwui_panel_cross(root, theme, scale, page_w, w);
            page_h = fminf(page_h, h);
            const MwuiRect page = {(w - page_w) * 0.5f, (h - page_h) * 0.5f, (w + page_w) * 0.5f, (h + page_h) * 0.5f};
            const int count = mwui_layout(root, theme, page, scale, boxes, UI_SCENE_MAX_BOXES);
            Test_Check(count > 0, "the page solves");
            int centred = 0;
            for (int i = 0; i < count; i++) {
                const MwuiRect *box = &boxes[i].rect;
                Test_Check(box->x0 >= 0.0f && box->y0 >= 0.0f && box->x1 <= w + 0.05f && box->y1 <= h + 0.05f,
                           "every box of the page stays in the frame");
                if (boxes[i].depth <= 1) {
                    Test_Check(fabsf(box->x0 + box->x1 - w) <= 0.2f, "the page and its rows stand in the middle");
                    centred++;
                }
            }
            Test_Check(centred >= split_combos[c].views + 4, "the page, the level, the headings, every seat and CONTINUE were checked");
        }
    }
}

/** The banner alpha reads 255 at tick 26, then 225, 195 down to 0 at tick 35, derived from the step and the first frames. */
static void banner_alpha(void) {
    Test_Check(Match_BannerAlpha(MATCH_RESULTS_BANNER_FRAME - 1) == 0, "the banner is hidden before its frame");
    Test_Check(Match_BannerAlpha(MATCH_RESULTS_BANNER_FRAME) == 255, "the banner shows on its frame");
    Test_Check(Match_BannerAlpha(26) == 255, "255 at tick 26");
    Test_Check(Match_BannerAlpha(27) == 225, "225 at tick 27");
    Test_Check(Match_BannerAlpha(28) == 195, "195 at tick 28");
    for (int tick = MATCH_RESULTS_FADE_FRAME; tick < 40; tick++) {
        int expected = 255 - MATCH_RESULTS_FADE_STEP * (tick - MATCH_RESULTS_FADE_FRAME);
        expected = expected < 0 ? 0 : expected;
        Test_Check(Match_BannerAlpha(tick) == expected, "the fade runs 30 alpha a frame");
    }
    Test_Check(Match_BannerAlpha(34) == 15, "15 at tick 34");
    Test_Check(Match_BannerAlpha(35) == 0, "0 at tick 35");
    Test_Check(Match_BannerAlpha(36) == 0, "0 stays 0");
}

/** The overlay holds four viewports at alpha 210, the tie label or the banner, and QUIT GAME. */
static void overlay_tree(void) {
    const UI_ScreenDef *def = def_of(MATCH_SCREEN_SCENARIO);
    int focus = 0;
    Match_ResultsOverlayBegin(2, "Ana");
    Test_Check(Match_ResultsOverlayActive() == 1, "the overlay is active");
    for (int tick = 1; tick <= 40; tick++) {
        const unsigned steps = (unsigned)Match_ResultsOverlayStep();
        const bool voice = (steps & (unsigned)MATCH_RESULTS_STEP_VOICE) != 0U;
        const bool refresh = (steps & (unsigned)MATCH_RESULTS_STEP_REFRESH) != 0U;
        Test_Check(voice == (tick == MATCH_RESULTS_BANNER_FRAME), "the winner voice plays on frame 20 only");
        Test_Check(refresh == (tick == MATCH_RESULTS_BANNER_FRAME || tick == 35), "the tree rebuilds when the banner appears or ends");
        Test_Check(Match_ResultsOverlayBannerAlpha() == Match_BannerAlpha(tick), "the overlay reads the banner alpha");
        const MwuiNode *root = build(MATCH_SCREEN_SCENARIO, &focus);
        Test_Check(focus == MATCH_ROW_RESULTS_QUIT, "the focus starts on QUIT GAME");
        for (int i = 0; i < MATCH_RESULTS_PANELS; i++) {
            const MwuiNode *panel = find(root, MATCH_VIEW_RESULTS_1 + i);
            Test_Check(panel != nullptr && panel->kind == MWUI_VIEWPORT, "four model panels");
        }
        Test_Check(find(root, MATCH_ROW_RESULTS_QUIT) != nullptr, "the quit row stays");
        const int banner = count_kind(root, MWUI_LABEL, "match.results.banner");
        Test_Check(banner == (tick >= MATCH_RESULTS_BANNER_FRAME && tick < 35 ? 1 : 0), "the banner shows from frame 20 until its alpha is 0");
        Test_Check(count_kind(root, MWUI_LABEL, "match.results.tie") == 0, "no tie label with a winner");
        keys_resolve(def, root);
    }
    Test_Check(strcmp(def->text(def->state, "match.results.banner"), "Ana WINS") == 0, "the banner names the winner");
    Match_ResultsOverlayEnd();
    Test_Check(Match_ResultsOverlayActive() == 0, "the overlay ends");
    Match_ResultsOverlayBegin(-1, nullptr);
    for (int tick = 1; tick <= 40; tick++) {
        Test_Check(((unsigned)Match_ResultsOverlayStep() & (unsigned)MATCH_RESULTS_STEP_VOICE) == 0U, "a tie plays no winner voice");
    }
    const MwuiNode *tie = build(MATCH_SCREEN_SCENARIO, &focus);
    Test_Check(count_kind(tie, MWUI_LABEL, "match.results.tie") == 1, "a tie shows the tie label");
    Test_Check(count_kind(tie, MWUI_LABEL, "match.results.banner") == 0, "a tie shows no banner");
    Match_ResultsOverlayEnd();
    const MwuiNode *setup = build(MATCH_SCREEN_SCENARIO, &focus);
    Test_Check(find(setup, MATCH_ROW_ENTRY) != nullptr, "the plain setup page shows again after the overlay");
}

/** The Controller Pak row exists on the trial path and is absent in a multiplayer match. */
static void pak_row(void) {
    int focus = 0;
    seat(1, 1);
    const MwuiNode *trial = build(RESULTS_OWNER_RESULTS, &focus);
    Test_Check(find(trial, RESULTS_ROW_PAK) != nullptr, "the trial path offers the Controller Pak row");
    Test_Check(find(trial, RESULTS_ROW_CONTINUE) != nullptr, "the trial path offers CONTINUE");
    seat(2, 0);
    const MwuiNode *match = build(RESULTS_OWNER_RESULTS, &focus);
    Test_Check(find(match, RESULTS_ROW_PAK) == nullptr, "the multiplayer path has no Controller Pak row");
    Test_Check(find(match, RESULTS_ROW_CONTINUE) != nullptr, "the multiplayer path offers CONTINUE");

    /* Both results pages gain one line when a player went back to a card, and none without one. */
    static const int pages[] = {RESULTS_OWNER_RESULTS, RESULTS_OWNER_PREVIEW};
    for (size_t p = 0; p < sizeof pages / sizeof pages[0]; p++) {
        seat(1, 1);
        const int rows = build(pages[p], &focus)->child_count;
        (void)snprintf(s_view.save, sizeof s_view.save, "PLAYER SAVED");
        const MwuiNode *saved = build(pages[p], &focus);
        int lines = 0;
        for (int i = 0; i < saved->child_count; i++) {
            lines += saved->children[i].text_key && strcmp(saved->children[i].text_key, "results.save") == 0;
        }
        Test_Check(saved->child_count == rows + 1 && lines == 1, "a saved player adds one line to the results");
        for (int i = 0; i < s_def_count; i++) {
            Test_Check(s_defs[i].owner != pages[p] || strcmp(s_defs[i].text(nullptr, "results.save"), "PLAYER SAVED") == 0,
                       "the line says how the save went");
        }
    }
}

/** A Quickmatch page has QUIT GAME under CONTINUE, both whole inside the page at every size. No other page has it. */
static void quit_row(void) {
    enum { QUICK_SEATS = 4 };
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int focus = 0;
    seat(QUICK_SEATS, 0);
    Test_Check(find(build(RESULTS_OWNER_RESULTS, &focus), RESULTS_ROW_QUIT) == nullptr, "a match set up by hand has no quit row");
    seat(2, 1);
    Test_Check(find(build(RESULTS_OWNER_RESULTS, &focus), RESULTS_ROW_QUIT) == nullptr, "a trial has no quit row");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        seat(QUICK_SEATS, 0);
        s_view.quick = 1;
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        Test_Check(focus == RESULTS_ROW_CONTINUE, "the focus starts on CONTINUE");
        Test_Check(count_kind(root, MWUI_BUTTON, nullptr) == 2, "a Quickmatch offers two rows");
        const MwuiNode *quit = &root->children[root->child_count - 1];
        Test_Check(quit->id == RESULTS_ROW_QUIT && strcmp(words_of(quit), "QUIT GAME") == 0, "the last row is QUIT GAME");
        const int count = solve(&test_matrix_sizes[s], root, boxes);
        const MwuiRect *page = nullptr, *above = nullptr, *below = nullptr;
        for (int i = 0; i < count; i++) {
            if (boxes[i].depth == 0) {
                page = &boxes[i].rect;
            } else if (boxes[i].node->id == RESULTS_ROW_CONTINUE) {
                above = &boxes[i].rect;
            } else if (boxes[i].node->id == RESULTS_ROW_QUIT) {
                below = &boxes[i].rect;
            }
        }
        Test_Check(page && above && below, "the page and both rows solve");
        Test_Check(above->y1 > above->y0 && below->y0 >= above->y1 && below->y1 > below->y0 && below->y1 <= page->y1 + 0.05f,
                   "both rows have room, QUIT GAME under CONTINUE");
    }
}

/** The image 103 sweep covers the page one node a tick for 13 ticks, ends solid black, then the page shows. */
static void sweep(void) {
    int focus = 0;
    seat(2, 0);
    Test_Check(ResultsSweep_Active() == 0, "no sweep before the page opens");
    ResultsSweep_Start();
    Test_Check(RESULTS_SWEEP_FRAMES == 13, "the sweep runs 13 frames");
    for (int frame = 0; frame < RESULTS_SWEEP_FRAMES; frame++) {
        Test_Check(ResultsSweep_Active() == 1 && ResultsSweep_Frame() == frame, "the sweep shows its frame");
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        Test_Check(root->child_count == 1, "the sweep is one node");
        if (frame < RESULTS_SWEEP_FRAMES - 1) {
            const MwuiNode *image = &root->children[0];
            Test_Check(image->kind == MWUI_IMAGE && image->silhouette == 1, "the sweep frame is a silhouette");
            Test_Check(image->fit == MWUI_FIT_COVER, "the sweep covers the target");
            char name[16];
            (void)snprintf(name, sizeof name, "whoosh_%02d", frame);
            Test_Check(strcmp(image->text_key, name) == 0, "the sweep names its frame image");
        } else {
            Test_Check(root->children[0].kind == MWUI_FILL, "the sweep ends solid black");
        }
        Test_Check(focus == 0, "nothing focuses during the sweep");
        (void)ResultsSweep_Step();
    }
    Test_Check(ResultsSweep_Active() == 0, "the sweep ends after its last frame");
    const MwuiNode *page = build(RESULTS_OWNER_RESULTS, &focus);
    Test_Check(find(page, RESULTS_ROW_CONTINUE) != nullptr, "the page shows after the sweep");
}

/** A team, portrait, medal, goal or seat count the table does not know refuses the page. */
static void refusals(void) {
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    int focus = 0;
    Test_Check(Results_BadgeRecord(-1) == -1 && Results_BadgeRecord(RESULTS_TEAM_COUNT) == -1, "no badge outside the teams");
    seat(2, 0);
    s_view.seat[1].team = RESULTS_TEAM_COUNT;
    Test_Check(def->build(def->state, &focus) == nullptr, "a team outside the badges refuses the page");
    seat(2, 0);
    s_view.seat[1].portrait = RESULTS_PORTRAIT_LAST + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a picture that is no portrait refuses the page");
    static const int strangers[] = {RESULTS_MEDAL_FIRST - 1, RESULTS_MEDAL_LAST + 1};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        seat(2, 0);
        s_view.seat[1].medals = 1;
        s_view.seat[1].medal[0] = strangers[i];
        Test_Check(def->build(def->state, &focus) == nullptr, "a picture that is no medal refuses the page");
    }
    seat(2, 0);
    s_view.seat[1].medals = RESULTS_MAX_MEDALS + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a seat with too many medals refuses the page");
    seat(2, 0);
    s_view.goal = RESULTS_GOAL_COUNT;
    Test_Check(def->build(def->state, &focus) == nullptr, "an unknown goal refuses the page");
    seat(0, 0);
    Test_Check(def->build(def->state, &focus) == nullptr, "a page with no seat refuses");
    seat(1, 0);
    s_view.seats = RESULTS_MAX_SEATS + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a page with too many seats refuses");
}

/**
 * Reads a source file of the slice whole.
 * @param relative Path under the source root.
 * @return A heap copy of the file, which the test requires to exist.
 */
static char *slurp(const char *relative) {
    char path[512];
    (void)snprintf(path, sizeof path, "%s/%s", RESULTS_SOURCE_ROOT, relative);
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "the slice source opens");
    Test_Check(fseek(file, 0, SEEK_END) == 0, "the slice source has an end");
    errno = 0;
    const long size = ftell(file);
    Test_Check(size > 0 && errno == 0, "the slice source has a size");
    Test_Check(fseek(file, 0, SEEK_SET) == 0, "the slice source starts over");
    char *text = calloc((size_t)size + 1, 1);
    Test_Check(text != nullptr && fread(text, 1, (size_t)size, file) == (size_t)size, "the slice source reads");
    Test_Check(fclose(file) == 0, "the slice source closes");
    return text;
}

/** No countdown symbol or port countdown words remain in any source of the slice. */
static void no_countdown(void) {
    static const char *const sources[] = {
        "code/ui/screens/results_screens.c",
        "code/ui/screens/results_screens.h",
        "code/ui/screens/match_screens.c",
        "code/ui/screens/match_ids.h",
        "code/game/src/FRONTEND/RESULTS/RESULTS_ACTION.c",
        "code/game/src/FRONTEND/RESULTS/RESULTS_ACTION.h",
        "code/game/src/FRONTEND/MATCH_REASON/MATCH_REASON.c",
        "code/game/src/FRONTEND/MATCH/MATCH.c",
        "code/game/src/FRONTEND/MATCH/MATCH_INTERNAL.h",
        "code/game/src/MENU/ROUTER/ROUTER.c",
    };
    /* Each needle is split so this file never holds the symbols it audits. */
    const char *const needles[] = {"Results" "Countdown", "results." "countdown", "Next " "Game", "Next " "game in",
                                   "results." "next", "RESULTS_CUE_" "MOVE", "RESULTS_CUE_" "CLICK"};
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        char *text = slurp(sources[i]);
        for (size_t n = 0; n < sizeof needles / sizeof needles[0]; n++) {
            Test_Check(strstr(text, needles[n]) == nullptr, "the slice holds no countdown symbol");
        }
        free(text);
    }
}

/**
 * Runs one case named on the command line.
 * @param argc Argument count.
 * @param argv Arguments: the case name.
 * @return EXIT_SUCCESS when the case passes.
 */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"seats_matrix", seats_matrix}, {"score_table", score_table},   {"goal_columns", goal_columns},
        {"banner_alpha", banner_alpha}, {"overlay_tree", overlay_tree}, {"pak_row", pak_row},
        {"sweep", sweep},               {"refusals", refusals},         {"no_countdown", no_countdown},
        {"split_combos", split_combos_centred}, {"quit_row", quit_row}, {"medals", medals},
    };
    if (argc != 2) {
        (void)fprintf(stderr, "usage: test_results_screen <case>\n");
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
