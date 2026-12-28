/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The results slice as UI_Scene trees: the score table of screen 17 for one to eight players at every size of the test
 * matrix, its portraits, words, columns, their gold lines and one line height, team badges for every goal and new medals, the
 * level name under the panel, the row of SAVE, CONTINUE and QUIT, the
 * opening sweep, the arena page that follows, and the proof that no countdown symbol remains in the slice sources.
 */
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/menu_motion.h"
#include "motech/gamemode.h"
#include "motech/status.h"
#include "split_combos.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"
#include "../source_tree.h"

#ifdef RESULTS_GAME_SNAPSHOT
#include "TYPES.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "game/src/FRONTEND/RESULTS/RESULTS_ACTION.h"
#endif

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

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

#ifdef RESULTS_GAME_SNAPSHOT
/* The state the real snapshot and match record read, and the calls they make. */
Shared_World g_world;
struct Shared_Game g_gameSettings;
LevelGoal g_currentResultMode;
struct Profile g_localPlayerProfiles[4];
struct PlayerSettingsOptionRow g_characterPortraitRecords[4];
int g_playerHitCounts[COM_SEAT_MAX];
int g_playerCountedShots[28];
int g_resultAchievementBadgeImages[52];
s32 g_selectedLevelId;

static const char *s_easy = "EASY", *s_medium = "MEDIUM", *s_hard = "HARD";
void *g_resultsRankTexts[] = {(void *)&s_easy, (void *)&s_medium, (void *)&s_hard};

/** How often the match record added the kills and deaths, counted a win and gave medals. */
static int s_totals, s_wins, s_awards;

int Menu_IsQuickmatchMatch(void) {
    return 0;
}

s32 Frontend_GetMatchEndReason(void) {
    return MATCH_END_TIME_UP;
}

s32 Key_FindKeyIndex(s32 character) {
    return character;
}

/** What the finished trial gave, as the recorder says it. */
static TrialOutcome s_outcome = {.reward = -1, .badge = -1, .unlocked = -1};

const TrialOutcome *Achieve_TrialOutcome(void) {
    return &s_outcome;
}

char *Match_GetResultText(s32 result) {
    static char words[] = "ACQUIRED INFLATOR";
    return result == 5005 ? words : nullptr;
}

static const char *s_character_name = "Fireseed";
struct ResultsHeadingCharacter g_resultCharacterHeadings[] = {{.name = (void *)&s_character_name}};

char *Match_UpdateRankText(s32 index) {
    static char rank[] = "NOVICE";
    (void)index;
    return rank;
}

const char *Achieve_SaveText(void) {
    return "";
}

bool Achieve_CanSavePlayers(void) {
    return false;
}

void Frontend_AccumulatePlayerStatistics(void) {
    s_totals++;
}

void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex) {
    (void)counterIndex;
    Test_Check(playerIndex < 4, "a win is counted only in a profile");
    s_wins++;
}

void Frontend_AwardResultAchievements(s32 awarded[][2]) {
    (void)awarded;
    s_awards++;
}
#else
/**
 * The fake game snapshot screen 17 reads.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view) {
    *view = s_view;
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}
#endif

/**
 * The fake catalogue preparation of the scenario screen.
 * @return MOTECH_OK.
 */
int Setup_Prepare(void) {
    return MOTECH_OK;
}

/** What the fake confirm input answers. */
static int s_input_status = MOTECH_OK;

/**
 * The input Player 1 confirms with, as the arena page asks for it. A failed query writes nothing.
 * @param out Receives the keycap and its noun, or the plain words for no bound key.
 * @param capacity Room in out.
 * @return The status the test set.
 */
int prompt_strap(const char *words, char *out, size_t capacity) {
    return snprintf(out, capacity, "%s", words) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
int prompt_confirm_input(char *out, size_t capacity) {
    if (s_input_status == MOTECH_OK) {
        (void)snprintf(out, capacity, "%s", MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY");
    } else if (s_input_status == MOTECH_ERR_NOT_FOUND) {
        (void)snprintf(out, capacity, "%s", "NO KEY BOUND");
    }
    return s_input_status;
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
 */
static void seat(int seats) {
    memset(&s_view, 0, sizeof s_view);
    s_view.seats = seats;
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

/** The cells of a table row, and the children of the page before the first row. */
enum { PORTRAIT, NAME, TITLE, FRAGS, DEATHS, FIRST, SECOND, MEDALS, CELLS };
enum { GLASS, HEADINGS, ROWS };
enum { HEADING_COUNT = MEDALS - FRAGS };

/**
 * Finds the solved box of a node.
 * @param boxes The boxes.
 * @param count The box count.
 * @param node The node.
 * @return Its rectangle.
 */
static const MwuiRect *box_of(const MwuiBox *boxes, int count, const MwuiNode *node) {
    for (int i = 0; i < count; i++) {
        if (boxes[i].node == node) {
            return &boxes[i].rect;
        }
    }
    Test_Check(false, "the node is solved");
    return nullptr;
}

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

/** The page holds the level, the headings, one row per player and the actions, and its columns line up at every size. */
static void seats_matrix(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        for (int seats = 1; seats <= RESULTS_MAX_SEATS; seats++) {
            int focus = 0;
            seat(seats);
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = solve(&test_matrix_sizes[s], root, boxes);
            Test_Check(root->kind == MWUI_PAGE && root->child_count == seats + 5,
                       "the glass, the headings, one row per player, the lines, the level and the actions");
            Test_Check(focus == RESULTS_ROW_CONTINUE, "the focus starts on CONTINUE");
            keys_resolve(def, root);
            Test_Check(strcmp(def->text(def->state, "results.level"), "LOST VALLEY") == 0, "the level name is upper cased");
            Test_Check(count_kind(root, MWUI_BUTTON, nullptr) == 3, "three actions");
            Test_Check(count_kind(root, MWUI_VIEWPORT, nullptr) == 0, "no box waits for a model nothing draws");
            for (int i = 0; i < seats; i++) {
                const MwuiNode *row = &root->children[ROWS + i];
                Test_Check(row->child_count == CELLS, "every row holds every cell");
                for (int c = 0; c < CELLS; c++) {
                    const MwuiRect *at = box_of(boxes, count, &row->children[c]);
                    Test_Check(at->x1 > at->x0 && at->y1 > at->y0, "every cell has room");
                    if (c >= FRAGS && c < MEDALS) {
                        const MwuiRect *heading = box_of(boxes, count, &root->children[HEADINGS].children[c - FRAGS]);
                        Test_Check(at->x0 == heading->x0 && at->x1 == heading->x1 && at->y0 >= heading->y1,
                                   "every value stands under its heading");
                    }
                }
            }
        }
    }
}

/**
 * Every name and value of the table has a box of one height, whatever its digits and the height of its row, and none is as
 * tall as the portrait beside it. All of them read the large font, the headings and titles the small one.
 */
static void uniform_height(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        for (int seats = 1; seats <= RESULTS_MAX_SEATS; seats++) {
            int focus = 0;
            seat(seats);
            s_view.seat[0].frags = 7;
            s_view.seat[0].deaths = 0;
            s_view.seat[0].hit_percent = 100;
            s_view.seat[0].objective = 1;
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = solve(&test_matrix_sizes[s], root, boxes);
            float low = INFINITY, high = 0.0f;
            for (int i = 0; i < seats; i++) {
                const MwuiNode *cells = root->children[ROWS + i].children;
                const MwuiRect *portrait = box_of(boxes, count, &cells[PORTRAIT]);
                Test_Check(cells[TITLE].bare && cells[TITLE].thin, "a title reads the small font");
                for (int c = NAME; c < MEDALS; c++) {
                    if (c == TITLE) {
                        continue;
                    }
                    const MwuiRect *at = box_of(boxes, count, &cells[c]);
                    const float height = at->y1 - at->y0;
                    Test_Check(cells[c].kind == MWUI_LABEL && cells[c].bare && !cells[c].thin, "a value reads the large font");
                    Test_Check(height < 0.75f * (portrait->y1 - portrait->y0), "a line is lower than its row");
                    low = fminf(low, height);
                    high = fmaxf(high, height);
                }
            }
            /* The edges of a box stand on whole pixels, so two boxes of one height differ by one pixel at most. */
            Test_Check(high - low <= 1.0f, "every name and value of the table has one height");
        }
    }
}

/** Four gold lines run down the table: right of FRAGS, DEATHS and both columns of the goal, each clear of its neighbours. */
static void column_lines(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        for (int seats = 1; seats <= RESULTS_MAX_SEATS; seats++) {
            int focus = 0;
            seat(seats);
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = solve(&test_matrix_sizes[s], root, boxes);
            const MwuiNode *lines = &root->children[ROWS + seats];
            Test_Check(lines->kind == MWUI_PAGE && lines->child_count == 2 * HEADING_COUNT, "a line of two halves for each column");
            for (int c = 0; c < HEADING_COUNT; c++) {
                const MwuiNode *half = &lines->children[(size_t)c * 2u];
                const MwuiRect *upper = box_of(boxes, count, &half[0]), *lower = box_of(boxes, count, &half[1]);
                Test_Check(half[0].kind == MWUI_FILL && half[0].gold && half[0].fade_down == -1 && half[1].kind == MWUI_FILL &&
                               half[1].gold && half[1].fade_down == 1,
                           "a line is gold and clears to both ends");
                Test_Check(upper->x0 == lower->x0 && upper->x1 == lower->x1 && upper->y1 == lower->y0, "the halves are one line");
                Test_Check(upper->y0 >= box_of(boxes, count, &root->children[HEADINGS].children[c])->y1,
                           "a line starts under its heading");
                for (int i = 0; i < seats; i++) {
                    const MwuiNode *value = &root->children[ROWS + i].children[FRAGS + c];
                    Test_Check(half[0].cells.x - (value->cells.x + value->cells.w) >= 1.0f &&
                                   value[1].cells.x - (half[0].cells.x + half[0].cells.w) >= 1.0f,
                               "a line keeps a cell clear of the columns on both sides");
                    Test_Check(box_of(boxes, count, value)->x1 <= upper->x0 && box_of(boxes, count, value + 1)->x0 >= upper->x1,
                               "a line stands between two columns at every size");
                }
            }
        }
    }
}

/**
 * The glass is a plain rectangle of rock, shade and scanlines with square ends, as wide as the 4:3 picture of the cartridge
 * and never cut by the window. The portraits, the headings and the actions keep clear of its edges.
 */
static void plain_glass(void) {
    enum { LAYERS = 3 };
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int focus = 0;
    seat(4);
    const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
    const MwuiNode *layers = root->children[GLASS].children;
    Test_Check(def_of(RESULTS_OWNER_RESULTS)->backdrop == UI_BACKDROP_BLACK, "black surrounds the glass");
    Test_Check(root->children[GLASS].child_count == LAYERS && layers[0].rock && layers[1].fade_down == 1 &&
                   layers[2].fit == MWUI_FIT_TILE_DOWN,
               "the glass is the rock, the shade and the scanlines, with no glow of a console");
    const MwuiNode *actions = &root->children[root->child_count - 1];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const MwuiTheme *theme = mwui_theme_shared();
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        const float unit = fminf(w / 4.0f, h / 3.0f);
        const int count = mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, w, h}, 3.0f * unit / theme->design_h, boxes,
                                      UI_SCENE_MAX_BOXES);
        Test_Check(count > 0, "the page solves over the whole window");
        const MwuiRect *glass = box_of(boxes, count, &layers[0]);
        for (int i = 0; i < LAYERS; i++) {
            const MwuiRect *layer = box_of(boxes, count, &layers[i]);
            Test_Check(layers[i].soft.rows == 0.0f && layer->x0 == glass->x0 && layer->x1 == glass->x1 &&
                           layer->y0 == glass->y0 && layer->y1 == glass->y1,
                       "every layer fills one rectangle with square ends");
        }
        Test_Check(glass->x0 >= 0.0f && glass->x1 <= w && fabsf(glass->x1 - glass->x0 - 4.0f * unit) <= 1.0f,
                   "the glass is as wide as a 4:3 picture in the window");
        const float edge = 4.0f * unit / (float)MWUI_PAGE_COLUMNS;
        Test_Check(box_of(boxes, count, &root->children[ROWS].children[PORTRAIT])->x0 >= glass->x0 + 4.0f * edge,
                   "the portraits keep clear of the left edge");
        Test_Check(box_of(boxes, count, &root->children[HEADINGS].children[0])->y0 >= glass->y0 + 4.0f * edge,
                   "the headings keep clear of the top edge");
        Test_Check(box_of(boxes, count, actions)->y1 <= glass->y1 - 2.0f * edge, "the actions keep clear of the bottom edge");
    }
}

/** The level name is a white line of the small font outside the panel, under its bottom right corner. */
static void level_name(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int focus = 0;
    seat(4);
    const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
    const MwuiNode *level = &root->children[root->child_count - 2];
    shows(level, "LOST VALLEY");
    Test_Check(level->thin && level->bank == UI_FONT_STYLE_THIN_WHITE && level->alpha == 0 && level->align == MWUI_ALIGN_RIGHT,
               "the level name is white and ends at the right");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const int count = solve(&test_matrix_sizes[s], root, boxes);
        const MwuiRect *name = box_of(boxes, count, level), *glass = box_of(boxes, count, &root->children[GLASS].children[0]);
        Test_Check(name->y0 > glass->y1 && name->y1 <= boxes[0].rect.y1,
                   "the level name stands under the panel with a gap, on the page");
        Test_Check(name->x1 <= glass->x1 && name->x1 > glass->x1 - 0.1f * (glass->x1 - glass->x0), "it ends at the right corner");
    }
}

/** A Quickmatch of one human and three bots shows four full rows under FRAGS, DEATHS, HIT% and TAGS. */
static void score_table(void) {
    static const char *const headings[HEADING_COUNT] = {"FRAGS", "DEATHS", "HIT%", "TAGS"};
    static const char *const rows[4][MEDALS] = {
        {"0020", "Player1", "NOVICE", "20", "3", "40%", "70"},
        {"0021", "Player2", "HARD", "19", "4", "41%", "71"},
        {"0022", "Player3", "HARD", "18", "5", "42%", "72"},
        {"0023", "Player4", "HARD", "17", "6", "43%", "73"},
    };
    int focus = 0;
    seat(4);
    const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
    Test_Check(root->children[HEADINGS].child_count == HEADING_COUNT, "the portrait, the name and the medals have no heading");
    for (int c = 0; c < HEADING_COUNT; c++) {
        const MwuiNode *heading = &root->children[HEADINGS].children[c];
        shows(heading, headings[c]);
        Test_Check(heading->thin && heading->bank == UI_FONT_STYLE_THIN_WHITE, "a heading is white in the small font");
    }
    for (int i = 0; i < 4; i++) {
        const MwuiNode *row = &root->children[ROWS + i];
        Test_Check(row->kind == MWUI_PAGE && row->child_count == CELLS, "a row holds its cells on the grid of the page");
        pictures(&row->children[PORTRAIT], rows[i][PORTRAIT]);
        Test_Check(row->children[PORTRAIT].alpha == 150, "a portrait draws at alpha 150");
        Test_Check(row->children[TITLE].cells.y + 0.01f >= row->children[NAME].cells.y + row->children[NAME].cells.h,
                   "the name stands over the title");
        for (int c = NAME; c < MEDALS; c++) {
            shows(&row->children[c], rows[i][c]);
            Test_Check(row->children[c].alpha == (c == TITLE ? 115 : 175), "a title draws at alpha 115, a name and a value at 175");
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
        seat(RESULTS_MAX_SEATS);
        s_view.goal = goals[g].goal;
        s_view.seat[RESULTS_MAX_SEATS - 1].team = RESULTS_TEAM_NONE;
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        shows(&root->children[HEADINGS].children[FIRST - FRAGS], goals[g].first);
        shows(&root->children[HEADINGS].children[SECOND - FRAGS], goals[g].second);
        for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
            const MwuiNode *cells = root->children[ROWS + i].children;
            for (int c = FIRST; c < MEDALS; c++) {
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

/** The medals of a player stand in the last column, right of the last line, at every size. */
static void medals(void) {
    enum { SEATS = 3 };
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        int focus = 0;
        seat(SEATS);
        s_view.seat[0].medals = 2;
        s_view.seat[0].medal[0] = RESULTS_MEDAL_FIRST;
        s_view.seat[0].medal[1] = RESULTS_MEDAL_LAST;
        s_view.seat[2].medals = 1;
        s_view.seat[2].medal[0] = 113;
        const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
        const MwuiNode *rows = &root->children[ROWS];
        const MwuiNode *two = &rows[0].children[MEDALS], *one = &rows[2].children[MEDALS];
        Test_Check(two->kind == MWUI_VBOX && two->child_count == 2 && one->kind == MWUI_VBOX && one->child_count == 1,
                   "a cell holds each new medal");
        pictures(&two->children[0], "0102");
        pictures(&two->children[1], "0151");
        pictures(&one->children[0], "0113");
        Test_Check(two->children[0].alpha == 150 && two->children[1].alpha == 150 && one->children[0].alpha == 150,
                   "a medal draws at alpha 150");
        Test_Check(rows[1].children[MEDALS].kind == MWUI_SPACER, "a player without a new medal shows none");

        const int count = solve(&test_matrix_sizes[s], root, boxes);
        const MwuiNode *lines = &root->children[ROWS + SEATS];
        const MwuiRect *last = box_of(boxes, count, &lines->children[lines->child_count - 1]);
        const MwuiRect *glass = box_of(boxes, count, &root->children[GLASS].children[0]);
        const MwuiNode *const shown[] = {&two->children[0], &two->children[1], &one->children[0]};
        for (size_t i = 0; i < sizeof shown / sizeof shown[0]; i++) {
            const MwuiRect *at = box_of(boxes, count, shown[i]);
            Test_Check(at->x1 > at->x0 && at->y1 > at->y0 && at->x0 >= last->x1 && at->x1 <= glass->x1,
                       "every medal has room between the last line and the edge of the panel");
        }
    }
}

/**
 * The panel and its actions stand in the middle of the whole frame after a match of every split combo, on 16:9, on 4:3 and
 * on the extreme and uneven frames, within a cell of the menu grid. The page is laid as the scene lays it, over the whole
 * frame.
 */
static void split_combos_centred(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const size_t dynamic = sizeof split_dynamic_frames / sizeof split_dynamic_frames[0];
    for (size_t f = 0; f < SPLIT_FRAME_COUNT + dynamic; f++) {
        const SplitFrame *frame = f < SPLIT_FRAME_COUNT ? &split_frames[f] : &split_dynamic_frames[f - SPLIT_FRAME_COUNT];
        const float w = frame->width, h = frame->height;
        const float unit = fminf(w / 4.0f, h / 3.0f), scale = 3.0f * unit / theme->design_h;
        const float cell = 4.0f * unit / (float)MWUI_PAGE_COLUMNS;
        for (size_t c = 0; c < SPLIT_COMBO_COUNT; c++) {
            int focus = 0;
            seat(split_combos[c].views);
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, w, h}, scale, boxes, UI_SCENE_MAX_BOXES);
            Test_Check(root->kind == MWUI_PAGE && count > 0, "the page solves");
            for (int i = 0; i < count; i++) {
                const MwuiRect *box = &boxes[i].rect;
                Test_Check(box->x0 >= 0.0f && box->y0 >= 0.0f && box->x1 <= w + 0.05f && box->y1 <= h + 0.05f,
                           "every box of the page stays in the frame");
            }
            const MwuiNode *const middle[] = {&root->children[GLASS].children[0], &root->children[root->child_count - 1]};
            for (size_t i = 0; i < sizeof middle / sizeof middle[0]; i++) {
                const MwuiRect *box = box_of(boxes, count, middle[i]);
                Test_Check(fabsf((box->x0 + box->x1 - w) * 0.5f) <= cell + 1.0f, "the panel and the actions stand in the middle");
            }
        }
    }
}

/** The foot of the panel: SAVE, CONTINUE and QUIT in three equal slots, the same after every match and at every size. */
static void action_row(void) {
    static const int full[] = {RESULTS_ROW_SAVE, RESULTS_ROW_CONTINUE, RESULTS_ROW_QUIT};
    static const char *const words[] = {"SAVE", "CONTINUE", "QUIT"};
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    for (int seats = 1; seats <= RESULTS_MAX_SEATS; seats++) {
        for (int quick = 0; quick < 2; quick++) {
            for (int card = 0; card < 2; card++) {
                int focus = 0;
                seat(seats);
                s_view.quick = quick;
                s_view.can_save = card;
                const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
                const MwuiNode *row = &root->children[root->child_count - 1];
                Test_Check(row->kind == MWUI_HBOX && row->child_count == 3 && count_kind(root, MWUI_BUTTON, nullptr) == 3,
                           "the three actions stand on one row");
                for (int i = 0; i < row->child_count; i++) {
                    const MwuiNode *action = &row->children[i];
                    Test_Check(action->id == full[i] && strcmp(words_of(action), words[i]) == 0,
                               "the actions have the words and the order of the cartridge");
                    Test_Check(!!action->disabled == (action->id == RESULTS_ROW_SAVE && (quick || !card)),
                               "SAVE is greyed after a Quickmatch and with no player of a card");
                }
                Test_Check(focus == (card && !quick ? RESULTS_ROW_SAVE : RESULTS_ROW_CONTINUE),
                           "the cursor starts on SAVE when it works, else on CONTINUE");
                for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
                    const int count = solve(&test_matrix_sizes[s], root, boxes);
                    const MwuiRect *panel = box_of(boxes, count, &root->children[GLASS].children[0]);
                    const MwuiRect *last = nullptr;
                    int found = 0;
                    for (int i = 0; i < count; i++) {
                        if (boxes[i].node->kind != MWUI_BUTTON) {
                            continue;
                        }
                        const MwuiRect *at = &boxes[i].rect;
                        Test_Check(at->x1 > at->x0 && at->y1 > at->y0 && at->x0 >= panel->x0 - 0.05f &&
                                       at->x1 <= panel->x1 + 0.05f && at->y1 <= panel->y1 + 0.05f,
                                   "every action has room inside the panel");
                        Test_Check(!last || (at->x0 >= last->x1 - 0.05f && fabsf(at->y0 - last->y0) < 0.05f &&
                                             fabsf((at->x1 - at->x0) - (last->x1 - last->x0)) < 0.05f),
                                   "the actions stand side by side in equal slots");
                        last = at;
                        found++;
                    }
                    Test_Check(found == 3, "every action solves");
                }
            }
        }
    }
    int kept = RESULTS_ROW_QUIT;
    seat(2);
    s_view.can_save = 1;
    (void)build(RESULTS_OWNER_RESULTS, &kept);
    Test_Check(kept == RESULTS_ROW_QUIT, "a refresh leaves the cursor on its action");
}

/** The trial results say how the trial ended and what it gave, in the cartridge's words. */
static void trial_lines(void) {
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_PREVIEW);
    int focus = 0;
    seat(1);
    const int bare = build(RESULTS_OWNER_PREVIEW, &focus)->child_count;
    s_view.notice = RESULTS_NOTICE_FAILED;
    (void)snprintf(s_view.reward, sizeof s_view.reward, "ACQUIRED INFLATOR");
    Test_Check(build(RESULTS_OWNER_PREVIEW, &focus)->child_count == bare + 2, "a notice and a reward are a line each");
    Test_Check(strcmp(def->text(def->state, "results.notice"), "MISSION FAILED") == 0 &&
                   strcmp(def->text(def->state, "results.reward"), "ACQUIRED INFLATOR") == 0,
               "both are worded");
    s_view.notice = RESULTS_NOTICE_UNLOCKED;
    s_view.repeated = 1;
    (void)snprintf(s_view.unlocked, sizeof s_view.unlocked, "FIRESEED");
    (void)build(RESULTS_OWNER_PREVIEW, &focus);
    Test_Check(strcmp(def->text(def->state, "results.notice"), "YOU HAVE UNLOCKED FIRESEED") == 0 &&
                   strcmp(def->text(def->state, "results.reward"), "ITEM PREVIOUSLY ACQUIRED") == 0,
               "an unlock and a reward taken before");
    s_view.notice = RESULTS_NOTICE_COUNT;
    Test_Check(def->build(def->state, &focus) == nullptr, "an unknown notice refuses the page");
    seat(1);
    memset(s_view.reward, 'A', sizeof s_view.reward);
    Test_Check(def->build(def->state, &focus) == nullptr, "a reward that does not end refuses the page");

    MwuiRect picture;
    Test_Check(UI_ResultsModelPicture(1920.0f, 1080.0f, &picture) == MOTECH_OK, "the reward has a picture");
    Test_Check(fabsf((picture.x0 + picture.x1) / 2.0f - 960.0f) <= 1.0f &&
                   fabsf((picture.y0 + picture.y1) / 2.0f - 540.0f) <= 1.0f &&
                   fabsf(picture.y1 - picture.y0 - 1080.0f / 1.889f) <= 1.0f,
               "in the middle of the page, as much smaller as the lens of the match shows it");
    Test_Check(UI_ResultsModelPicture(0.0f, 1080.0f, &picture) == MOTECH_ERR_INVALID &&
                   UI_ResultsModelPicture(1920.0f, 1080.0f, nullptr) == MOTECH_ERR_INVALID,
               "no pixel and no box are refused");
}

/** Both results pages gain one line once a player went back to a card, and none without one. */
static void save_line(void) {
    static const int pages[] = {RESULTS_OWNER_RESULTS, RESULTS_OWNER_PREVIEW};
    for (size_t p = 0; p < sizeof pages / sizeof pages[0]; p++) {
        int focus = 0;
        seat(1);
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

#ifdef RESULTS_GAME_SNAPSHOT
/** The seats of the demo: the first slot past the profiles, the fewest and the most bots, and the difficulty it gives them. */
enum { DEMO_FIRST_SLOT = 4, DEMO_BOTS_MIN = 2, DEMO_BOTS_MAX = 4, DEMO_HARD = 2 };

/**
 * Seats the demo as its game side does, with no human and every bot unlocked for its view, over cleared settings.
 * @param bots How many bots, seated from the first slot past the profiles. The first of them has the most frags.
 */
static void demo_match(int bots) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_currentResultMode.kind = RESULTS_GOAL_DEATHMATCH;
    for (int i = 0; i < bots; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[DEMO_FIRST_SLOT + i];
        record->enabled = 1;
        record->locked = 0;
        record->team = DEMO_HARD;
        record->character = (s8)i;
        record->rank = UINT8_MAX;
        record->score = (s16)(bots - i);
        (void)snprintf((char *)record->name, sizeof record->name, "Bot%d", i + 1);
    }
}

/**
 * The demo's match has no human seat. The real record counts no win for it and the real snapshot shows its bots in full
 * rows: each under its difficulty, no save line, SAVE greyed and the cursor on CONTINUE, at every size.
 */
static void bots_only(void) {
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    for (int i = 0; i < DEMO_BOTS_MAX; i++) {
        g_characterPortraitRecords[i].portrait = RESULTS_PORTRAIT_FIRST + i;
    }
    for (int bots = DEMO_BOTS_MIN; bots <= DEMO_BOTS_MAX; bots++) {
        demo_match(bots);
        s_wins = 0;
        s_awards = 0;
        G_ResultsRecordMatch();
        Test_Check(s_wins == 0 && s_awards == 1, "a bot in the first row takes no win and the match is still recorded");
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
            int focus = 0;
            const MwuiNode *root = build(RESULTS_OWNER_RESULTS, &focus);
            const int count = solve(&test_matrix_sizes[s], root, boxes);
            keys_resolve(def, root);
            Test_Check(root->child_count == bots + 5, "one row per bot and no save line");
            const MwuiNode *save = find(root, RESULTS_ROW_SAVE);
            Test_Check(save != nullptr && save->disabled && focus == RESULTS_ROW_CONTINUE,
                       "SAVE is greyed and the cursor starts on CONTINUE");
            for (int i = 0; i < bots; i++) {
                const MwuiNode *cells = root->children[ROWS + i].children;
                char name[RESULTS_NAME_CAPACITY];
                (void)snprintf(name, sizeof name, "BOT%d", i + 1);
                shows(&cells[NAME], name);
                shows(&cells[TITLE], "HARD");
                for (int c = 0; c < CELLS; c++) {
                    const MwuiRect *at = box_of(boxes, count, &cells[c]);
                    Test_Check(at->x1 > at->x0 && at->y1 > at->y0, "every cell of a bot has room");
                }
            }
        }
    }
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].score = DEMO_BOTS_MAX + 1;
    G_ResultsRecordMatch();
    Test_Check(s_wins == 1, "a human in the first row takes the win");

    enum { PACK_ARENA_LEVEL = 64 };
    g_selectedLevelId = PACK_ARENA_LEVEL;
    s_totals = 0;
    s_wins = 0;
    s_awards = 0;
    G_ResultsRecordMatch();
    Test_Check(s_totals == 0 && s_wins == 0 && s_awards == 0, "a match on a pack arena writes nothing to a profile");
    g_selectedLevelId = 0;
}
#endif

/** Both setup pages solve the same way twice at every size of the matrix. */
static void setup_pages_at_every_size(void) {
    static const int owners[] = {MATCH_SCREEN_SCENARIO, MATCH_SCREEN_OPTIONS};
    static MwuiBox first[UI_SCENE_MAX_BOXES], again[UI_SCENE_MAX_BOXES];
    for (size_t o = 0; o < sizeof owners / sizeof owners[0]; o++) {
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
            int focus = 0;
            const int count = solve(&test_matrix_sizes[s], build(owners[o], &focus), first);
            const int kept = focus;
            Test_Check(solve(&test_matrix_sizes[s], build(owners[o], &focus), again) == count && focus == kept,
                       "a rebuild keeps the box count and the cursor");
            for (int i = 0; i < count; i++) {
                const MwuiRect *a = &first[i].rect, *b = &again[i].rect;
                Test_Check(a->x0 == b->x0 && a->y0 == b->y0 && a->x1 == b->x1 && a->y1 == b->y1, "a rebuild keeps every box");
                Test_Check(isfinite(a->x0) && isfinite(a->y0) && isfinite(a->x1) && isfinite(a->y1), "every box is finite");
            }
        }
    }
}

/** A category or entry outside the chains refuses the arena page, and every entry inside them builds. */
static void setup_state_bounds(void) {
    static const int entries[MATCH_CATEGORY_COUNT] = {17, 11, 7, 5};
    static const int bad_categories[] = {INT_MIN, -1, MATCH_CATEGORY_COUNT, INT_MAX};
    const UI_ScreenDef *def = def_of(MATCH_SCREEN_SCENARIO);
    MatchState *match = Match_StateGet();
    int focus = 0;
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        match->category = category;
        for (match->selection = 0; match->selection < entries[category]; match->selection++) {
            focus = 0;
            (void)build(MATCH_SCREEN_SCENARIO, &focus);
            Test_Check(focus == MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE + match->selection,
                       "the cursor stands on the chosen entry");
        }
        Test_Check(def->build(def->state, &focus) == nullptr, "an entry past the chain refuses the page");
        match->selection = -1;
        Test_Check(def->build(def->state, &focus) == nullptr, "a negative entry refuses the page");
    }
    match->selection = 0;
    for (size_t i = 0; i < sizeof bad_categories / sizeof bad_categories[0]; i++) {
        match->category = bad_categories[i];
        Test_Check(def->build(def->state, &focus) == nullptr, "an unknown category refuses the page");
    }
    match->category = 0;
}

/** The setup words show whole numbers at their extremes and refuse what names no value. */
static void setup_words_bounds(void) {
    const UI_ScreenDef *def = def_of(MATCH_SCREEN_OPTIONS);
    MatchState *match = Match_StateGet();
    match->options.limit[MATCH_LIMIT_FRAG] = INT_MIN;
    match->options.limit[MATCH_LIMIT_FLAG] = INT_MAX;
    match->options.bots = INT_MIN;
    match->count = (Headcount){INT_MIN, INT_MAX};
    Test_Check(strcmp(def->text(def->state, "match.options.value.0"), "-2147483648") == 0, "a limit is never cut");
    Test_Check(strcmp(def->text(def->state, "match.options.value.3"), "2147483647") == 0, "a limit is never cut");
    Test_Check(strcmp(def->text(def->state, "match.options.bots.value"), "-2147483648") == 0, "the bots are never cut");
    Test_Check(strcmp(def->text(def->state, "headcount.humans.value"), "-2147483648") == 0 &&
                   strcmp(def->text(def->state, "headcount.bots.value"), "2147483647") == 0,
               "the humans and bots are never cut");
    static const char *const strangers[] = {"match.options.value.4", "match.options.value.", "match.options.value.00",
                                            "match.options.", "match.nothing", "", "match.options.rule.0",
                                            "match.options.rule.4", "match.options.set.0", "match.options.mode"};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        Test_Check(def->text(def->state, strangers[i]) == nullptr, "a key that names no value has no words");
    }
    Test_Check(def->text(def->state, nullptr) == nullptr, "no key has no words");
    match->options.skill = MATCH_SKILL_COUNT;
    Test_Check(def->text(def->state, "match.options.skill.value") == nullptr, "a skill past the last has no words");
    match->options.skill = -1;
    Test_Check(def->text(def->state, "match.options.skill.value") == nullptr, "a negative skill has no words");
    match->options = (MatchOptions){.limit = {60, 570, 0}, .mode = "mode_golden_arrow",
                                    .rule = {"mode_rule_rounds", "mode_rule_hold_time", "mode_rule_match_time"},
                                    .rule_kind = {MOTECH_GAME_RULE_ROUNDS, MOTECH_GAME_RULE_HOLD_SECONDS, MOTECH_GAME_RULE_SECONDS}};
    static const char *const ruled[][2] = {{"match.options.mode", "GOLDEN ARROW"}, {"match.options.rule.0", "ROUNDS:"},
                                           {"match.options.rule.2", "TIME LIMIT:"}, {"match.options.set.0", "60"},
                                           {"match.options.set.1", "9:30"},         {"match.options.set.2", "OFF"}};
    for (size_t i = 0; i < sizeof ruled / sizeof ruled[0]; i++) {
        const char *words = def->text(def->state, ruled[i][0]);
        Test_Check(words && strcmp(words, ruled[i][1]) == 0, "a mode names its rules and shows a time in minutes and seconds");
    }
    Test_Check(def->text(def->state, "match.options.set.3") == nullptr, "a slot with no rule has no words");
    memset(match->arena, 'A', sizeof match->arena);
    Test_Check(def->text(def->state, "match.scenario.arena.value") == nullptr, "an arena name that does not end is refused");
    *match = (MatchState){0};
}

/** The arena prompt follows the confirm input, and a failed query shows no words. */
static void setup_prompt(void) {
    const UI_ScreenDef *def = def_of(MATCH_SCREEN_SCENARIO);
    Test_Check(strcmp(def->text(def->state, "match.prompt.press"), "PRESS " MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK) == 0,
               "the first line holds the keycap");
    Test_Check(strcmp(def->text(def->state, "match.prompt.input"), "KEY") == 0, "the second line holds the noun");
    s_input_status = MOTECH_ERR_NOT_FOUND;
    Test_Check(strcmp(def->text(def->state, "match.prompt.press"), "NO KEY BOUND") == 0, "no bound key says so");
    Test_Check(strcmp(def->text(def->state, "match.prompt.input"), "") == 0, "and leaves the second line empty");
    s_input_status = MOTECH_ERR_IO;
    Test_Check(def->text(def->state, "match.prompt.press") == nullptr, "a failed query shows no first line");
    Test_Check(def->text(def->state, "match.prompt.input") == nullptr, "a failed query shows no second line");
    s_input_status = MOTECH_OK;
}

/** The arena page is the plain setup page, with nothing of a finished match on it. */
static void arena_page(void) {
    int focus = 0;
    const MwuiNode *setup = build(MATCH_SCREEN_SCENARIO, &focus);
    Test_Check(find(setup, MATCH_ROW_ENTRY) != nullptr && focus >= MATCH_ROW_ENTRY && count_kind(setup, MWUI_LABEL, "match.results") == 0,
               "the arena page opens on its arenas");
    setup_pages_at_every_size();
    setup_state_bounds();
    setup_words_bounds();
    setup_prompt();
}

/** The sweep steps on game ticks alone: any display rate shows the frame of the tick and ends after the same ticks. */
static void sweep_at_every_rate(void) {
    enum { TICKS_PER_SECOND = 60 };
    seat(2);
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; r++) {
        const unsigned hz = test_matrix_rates[r].hz;
        unsigned ticks = 0;
        ResultsSweep_Start();
        for (unsigned draw = 0; ResultsSweep_Active(); draw++) {
            while (ResultsSweep_Active() && ticks < draw * TICKS_PER_SECOND / hz) {
                (void)ResultsSweep_Step(1.0 / TICKS_PER_SECOND);
                ticks++;
            }
            if (ResultsSweep_Active()) {
                int focus = 0;
                (void)build(RESULTS_OWNER_WIPE, &focus);
                Test_Check(lround(ResultsSweep_Seconds() * TICKS_PER_SECOND) == (long)ticks, "a draw never moves the sweep");
            }
        }
        Test_Check(ticks == (unsigned)lround(menu_sweep_seconds(MENU_SWEEP_MATCH) * TICKS_PER_SECOND), "the sweep ends after the same ticks at every rate");
        Test_Check(ResultsSweep_Step(SWEEP_FRAME) == 0 && ResultsSweep_Seconds() == 0.0, "a step with no sweep does nothing");
    }
}

/** The image 103 sweep covers the finished match one node a built frame and stands solid black for half a second. */
static void sweep(void) {
    int focus = 0;
    seat(2);
    Test_Check(ResultsSweep_Active() == 0, "no sweep before the match ends");
    const UI_ScreenDef *wipe = def_of(RESULTS_OWNER_WIPE);
    Test_Check(wipe->backdrop == UI_BACKDROP_CLEAR && wipe->layer == UI_LAYER_COVER, "the sweep lies over the match");
    ResultsSweep_Start();
    Test_Check(SWEEP_STEPS(MENU_SWEEP_MATCH) == 26, "11 built frames darken and 15 stand black");
    for (int frame = 0; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); frame++) {
        Test_Check(ResultsSweep_Active() == 1 && lround(ResultsSweep_Seconds() * 30.0) == frame, "the sweep shows its frame");
        const MwuiNode *root = build(RESULTS_OWNER_WIPE, &focus);
        Test_Check(root->child_count == 1, "the sweep is one node");
        if (frame < 11) {
            const MwuiNode *image = &root->children[0];
            Test_Check(image->kind == MWUI_IMAGE && image->silhouette == 1, "the sweep frame is a silhouette");
            Test_Check(image->fit == MWUI_FIT_COVER, "the sweep covers the target");
            char name[16];
            (void)snprintf(name, sizeof name, "whoosh_%02d", menu_sweep_picture(MENU_SWEEP_MATCH, ResultsSweep_Seconds()));
            Test_Check(strcmp(image->text_key, name) == 0, "the sweep names its frame image");
        } else {
            Test_Check(root->children[0].kind == MWUI_FILL, "the sweep ends solid black");
        }
        Test_Check(focus == 0, "nothing focuses during the sweep");
        (void)ResultsSweep_Step(SWEEP_FRAME);
    }
    Test_Check(ResultsSweep_Active() == 0, "the sweep ends after its last frame");
    const MwuiNode *page = build(RESULTS_OWNER_RESULTS, &focus);
    Test_Check(find(page, RESULTS_ROW_CONTINUE) != nullptr, "the page holds its rows");
    sweep_at_every_rate();
}

/** Strings that do not end refuse the pages, no key or focus answers nothing, and extreme numbers show whole. */
static void hostile_snapshot(void) {
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    const UI_ScreenDef *preview = def_of(RESULTS_OWNER_PREVIEW);
    int focus = 0;
    seat(2);
    memset(s_view.seat[1].name, 'A', sizeof s_view.seat[1].name);
    Test_Check(def->build(def->state, &focus) == nullptr, "a name that does not end refuses the page");
    seat(2);
    memset(s_view.seat[1].title, 'A', sizeof s_view.seat[1].title);
    Test_Check(def->build(def->state, &focus) == nullptr, "a title that does not end refuses the page");
    seat(2);
    memset(s_view.level, 'A', sizeof s_view.level);
    Test_Check(def->build(def->state, &focus) == nullptr, "a level name that does not end refuses the page");
    seat(2);
    memset(s_view.save, 'A', sizeof s_view.save);
    Test_Check(def->build(def->state, &focus) == nullptr, "a save line that does not end refuses the page");
    Test_Check(strcmp(def->text(def->state, "results.save"), "") == 0, "and no draw reads it");
    Test_Check(preview->build(preview->state, &focus) == nullptr, "a save line that does not end refuses the preview");
    Test_Check(def->text(def->state, nullptr) == nullptr && def->text(def->state, "results.nothing") == nullptr,
               "no key and a stranger have no words");
    seat(1);
    Test_Check(def->build(def->state, nullptr) == nullptr, "a build with nowhere to put the cursor refuses");
    Test_Check(preview->build(preview->state, nullptr) == nullptr, "a trial page with nowhere to put the cursor refuses");

    s_view.seat[0].frags = INT_MIN;
    s_view.seat[0].deaths = INT_MAX;
    s_view.seat[0].hit_percent = INT_MAX;
    s_view.seat[0].objective = INT_MIN;
    const MwuiNode *cells = build(RESULTS_OWNER_RESULTS, &focus)->children[ROWS].children;
    shows(&cells[FRAGS], "-2147483648");
    shows(&cells[DEATHS], "2147483647");
    shows(&cells[FIRST], "2147483647%");
    shows(&cells[SECOND], "-2147483648");
}

/** A team, portrait, medal, goal or seat count the table does not know refuses the page. */
static void refusals(void) {
    const UI_ScreenDef *def = def_of(RESULTS_OWNER_RESULTS);
    int focus = 0;
    Test_Check(Results_BadgeRecord(-1) == -1 && Results_BadgeRecord(RESULTS_TEAM_COUNT) == -1, "no badge outside the teams");
    seat(2);
    s_view.seat[1].team = RESULTS_TEAM_COUNT;
    Test_Check(def->build(def->state, &focus) == nullptr, "a team outside the badges refuses the page");
    seat(2);
    s_view.seat[1].portrait = RESULTS_PORTRAIT_LAST + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a picture that is no portrait refuses the page");
    static const int strangers[] = {RESULTS_MEDAL_FIRST - 1, RESULTS_MEDAL_LAST + 1};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        seat(2);
        s_view.seat[1].medals = 1;
        s_view.seat[1].medal[0] = strangers[i];
        Test_Check(def->build(def->state, &focus) == nullptr, "a picture that is no medal refuses the page");
    }
    seat(2);
    s_view.seat[1].medals = RESULTS_MAX_MEDALS + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a seat with too many medals refuses the page");
    seat(2);
    s_view.goal = RESULTS_GOAL_COUNT;
    Test_Check(def->build(def->state, &focus) == nullptr, "an unknown goal refuses the page");
    seat(0);
    Test_Check(def->build(def->state, &focus) == nullptr, "a page with no seat refuses");
    seat(1);
    s_view.seats = RESULTS_MAX_SEATS + 1;
    Test_Check(def->build(def->state, &focus) == nullptr, "a page with too many seats refuses");
    hostile_snapshot();
}

/**
 * Reads a source file of the slice whole.
 * @param relative Path under the source root.
 * @return A heap copy of the file, which the test requires to exist.
 */
static char *slurp(const char *relative) {
    FILE *file = fopen(Test_SourcePath(relative), "rb");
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

#ifdef RESULTS_GAME_SNAPSHOT
/** The trial results show the one player of the trial, the boss badge as a medal, the reward and the line of its end. */
static void trial_snapshot(void) {
    static ResultsView view;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[1].locked = 1;
    g_currentResultMode.kind = RESULTS_GOAL_FLAGS;
    g_resultAchievementBadgeImages[45] = RESULTS_MEDAL_FIRST;

    s_outcome = (TrialOutcome){.reward = 5005, .badge = 45, .unlocked = -1};
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.seats == 1 && view.trial_flags && view.seat[0].team == RESULTS_TEAM_NONE, "one player, counting flags");
    Test_Check(view.seat[0].medals == 1 && view.seat[0].medal[0] == RESULTS_MEDAL_FIRST, "the new badge is its medal");
    Test_Check(view.notice == RESULTS_NOTICE_NONE && !view.repeated && strcmp(view.reward, "ACQUIRED INFLATOR") == 0,
               "the reward is named");

    s_outcome = (TrialOutcome){.failed = 1, .reward = -1, .badge = -1, .unlocked = -1};
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.notice == RESULTS_NOTICE_FAILED && view.reward[0] == '\0' && view.seat[0].medals == 0, "a lost trial");

    s_outcome = (TrialOutcome){.repeated = 1, .reward = -1, .badge = -1, .unlocked = 0};
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.notice == RESULTS_NOTICE_UNLOCKED && strcmp(view.unlocked, "FIRESEED") == 0 && view.repeated,
               "the unlocked character is named, and a reward taken before is said");

    s_outcome = (TrialOutcome){.reward = -1, .badge = -1, .unlocked = -1, .campaign_done = 1};
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.notice == RESULTS_NOTICE_FRAG_FEST_DONE, "the campaign ends");
    s_outcome = (TrialOutcome){.reward = -1, .badge = -1, .unlocked = -1, .ladder_done = 1};
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.notice == RESULTS_NOTICE_TIME_TRIAL_DONE, "the timed trials end");
}
#endif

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
        {"action_row", action_row},     {"save_line", save_line},       {"arena_page", arena_page},
        {"sweep", sweep},               {"refusals", refusals},         {"no_countdown", no_countdown},
        {"split_combos", split_combos_centred}, {"medals", medals},     {"uniform_height", uniform_height},
        {"column_lines", column_lines}, {"level_name", level_name},   {"plain_glass", plain_glass},
        {"trial_lines", trial_lines},
#ifdef RESULTS_GAME_SNAPSHOT
        {"bots_only", bots_only},
        {"trial_snapshot", trial_snapshot},
#endif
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
