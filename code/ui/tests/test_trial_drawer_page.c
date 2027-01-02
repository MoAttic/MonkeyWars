/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page of the four maps of the Trials: the mission tree and the map of a run, each for one fighter and for two. The preview of the
 * chosen stage stands in the left console beside one fighter. Two have a window each, and the drawer shows the preview with the match. The
 * drawer of a run has its list. It is away, on its way and out. The real page is built and laid out in every shape of window. The registry and the game are faked.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/fake_trials.h"
#include "../../../tests/test_check.h"
#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/bay_view.h"
#include "../screens/map_preview.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trial_drawer_page.h"
#include "ui/ui_screen.h"

/** The four maps. */
static const struct Map {
    const char *name;
    bool run;
    int fighters;
} k_maps[] = {{"the mission tree of one", false, 1}, {"the mission tree of two", false, 2}, {"the run of one", true, 1}, {"the run of two", true, 2}};
enum { MAPS = sizeof k_maps / sizeof k_maps[0] };

/** The shapes of window: 4:3, slim, 16:10, 16:9, 21:9, an odd one and 20:9. */
static const float k_windows[][2] = {{640, 480}, {1080, 1920}, {1920, 1200}, {1920, 1080}, {2560, 1080}, {3344, 2074}, {2400, 1080}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], LINES_MOST = 8 };
static constexpr double TICK = 1.0 / 60.0;

/** A page laid out in a window. */
typedef struct Page {
    const MwuiNode *root;
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count, focus;
    float w, h, cell;
} Page;

static const UI_ScreenDef *s_page;
static TrialsCatalog s_catalog;
static int s_focus = 19; /* the stage under the cursor, in the last column */

/* ---- the seams ---------------------------------------------------------------------------------------------------------- */

int UI_ScreenRegister(const UI_ScreenDef *def) {
    s_page = def->owner == TRIALS_OWNER_CATALOG ? def : s_page;
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) { return (void)layer, TRIALS_OWNER_CATALOG; }
int UI_ScreenRefresh(int owner) { return (void)owner, MOTECH_OK; }
bool UI_SceneSettled(int layer) { return (void)layer, true; }
int prompt_strap(const char *text, char *out, size_t capacity) {
    return snprintf(out, capacity, "%s", text) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
int G_TrialsCatalog(TrialsCatalog *catalog) { return *catalog = s_catalog, MOTECH_OK; }
static const char *s_name = "PROVING GROUNDS", *s_mode = "TEAM BLOOD LUST", *s_goal = "ACQUIRE 5 CREATURE TAGS";
const char *G_TrialsName(void) { return s_name; }
const char *G_TrialsMode(void) { return s_mode; }
const char *G_TrialsHeading(void) { return s_catalog.map != nullptr ? "" : "TRIAL OF BASTILLE"; }
const char *G_TrialsGoal(void) { return s_goal; }

/* ---- the helpers --------------------------------------------------------------------------------------------------------- */

/** Tells whether two boxes are the same to a pixel. */
static bool same(MwuiRect a, MwuiRect b) {
    return fabsf(a.x0 - b.x0) <= 1.0f && fabsf(a.y0 - b.y0) <= 1.0f && fabsf(a.x1 - b.x1) <= 1.0f && fabsf(a.y1 - b.y1) <= 1.0f;
}

/** Tells whether one box is in another, to a pixel. */
static bool within(MwuiRect a, MwuiRect b) { return a.x0 >= b.x0 - 1.0f && a.y0 >= b.y0 - 1.0f && a.x1 <= b.x1 + 1.0f && a.y1 <= b.y1 + 1.0f; }

/** Finds the pixels of some cells of the page held to a side. */
static MwuiRect cells_at(const Page *page, MwuiCells cells, MwuiHold hold) {
    return mwui_square_box((MwuiRect){0.0f, 0.0f, page->w, page->h}, page->root->square, cells, hold);
}

/** Builds the page of a map as it is now and lays it out. */
static void lay_out(Page *page, const struct Map *map, const float window[2]) {
    s_catalog = (TrialsCatalog){.map = map->run ? fake_run_map() : nullptr, .focus = s_focus, .fighters = map->fighters,
                                .loadout = {.badge = {205, 206}, .badges = 2}};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        s_catalog.stage[i] = TRIAL_STAGE_PENDING;
        s_catalog.next[i] = (TrialNeighbours){-1, -1, -1, -1};
    }
    page->w = window[0];
    page->h = window[1];
    page->cell = fminf(window[0] / (float)MWUI_PAGE_COLUMNS, window[1] / (float)MWUI_PAGE_ROWS);
    page->focus = 0;
    page->root = s_page->build(s_page->state, &page->focus);
    Test_Check(page->root != nullptr && page->focus != 0, map->name);
    page->count = mwui_layout(page->root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]}, window[1] / 240.0f,
                              page->boxes, MWUI_HIT_MAX_BOXES);
    Test_Check(page->count > 0, "the page solves");
}

/** Steps the drawer some ticks, or until it and the map rest, and lays the page out. The page names its chosen stage before the first step. */
static void step(Page *page, const struct Map *map, const float window[2], int ticks) {
    static const MwuiWiden every = {0};
    bool moved = true;
    lay_out(page, map, window);
    for (int i = 0; ticks == 0 ? moved : i < ticks; i++) {
        moved = TrialDrawer_Step(TICK, mwui_square_columns(window[0], window[1], &every)).moved;
        Test_Check(i < 300, "a slide and a glide end");
    }
    lay_out(page, map, window);
}

/** Finds the box of an id and a kind, or nullptr. */
static const MwuiBox *box_of(const Page *page, MwuiKind kind, int id) {
    for (int i = 0; i < page->count; i++) {
        if (page->boxes[i].node->kind == kind && page->boxes[i].node->id == id) {
            return &page->boxes[i];
        }
    }
    return nullptr;
}

/** Counts the windows on the arena. */
static int arenas_of(const Page *page) {
    int count = 0;
    for (int i = 0; i < page->count; i++) {
        count += page->boxes[i].node->kind == MWUI_VIEWPORT && page->boxes[i].node->window == MWUI_WINDOW_ARENA;
    }
    return count;
}

/** Finds the first and the last place in the tree of a picture, -1 for one that is not on the page. */
static void places_of(const Page *page, const char *key, int *first, int *last) {
    *first = *last = -1;
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        if (node->kind == MWUI_IMAGE && node->text_key != nullptr && strcmp(node->text_key, key) == 0) {
            *first = *first < 0 ? i : *first;
            *last = i;
        }
    }
}

/** Finds the box around every piece of a picture. */
static MwuiRect around(const Page *page, const char *key) {
    MwuiRect box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const MwuiRect at = page->boxes[i].rect;
        if (node->kind == MWUI_IMAGE && node->text_key != nullptr && strcmp(node->text_key, key) == 0 && at.x1 > at.x0) {
            box = (MwuiRect){fminf(box.x0, at.x0), fminf(box.y0, at.y0), fmaxf(box.x1, at.x1), fmaxf(box.y1, at.y1)};
        }
    }
    return box;
}

/** The lines the preview says, from the top. */
typedef struct Said {
    const MwuiBox *line[LINES_MOST];
    int count;
} Said;

/** Reads the lines of the preview: every literal label under the flight in a lower window. */
static Said said_of(const Page *page, bool right) {
    Said said = {0};
    const MwuiRect window = right ? cells_at(page, (MwuiCells){200, 172, 66, 35}, MWUI_HOLD_RIGHT) : cells_at(page, (MwuiCells){18, 172, 66, 35}, MWUI_HOLD_LEFT);
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const bool literal = node->kind == MWUI_LABEL && node->text_key != nullptr && node->text_key[0] == MWUI_LITERAL_PREFIX;
        if (literal && !node->waits && within(page->boxes[i].rect, window)) {
            Test_Check(said.count < LINES_MOST, "the test has room for the lines");
            said.line[said.count++] = &page->boxes[i];
        }
    }
    return said;
}

/** Tells whether the preview says these lines, the first ones in white and the rest in gold. */
static bool says(const Said *said, const char *const *lines, int count, int white) {
    bool alike = said->count == count;
    for (int i = 0; alike && i < count; i++) {
        const MwuiNode *node = said->line[i]->node;
        alike = strcmp(node->text_key + 1, lines[i]) == 0 && node->bank == (i < white ? UI_FONT_STYLE_THIN_WHITE : UI_FONT_STYLE_THIN_GOLD);
    }
    return alike;
}

/* ---- the checks ---------------------------------------------------------------------------------------------------------- */

/** The fighters fill their windows: one of a run the upper one, and two both. */
static void check_fighters(const Page *page, const struct Map *map) {
    static const int ids[] = {TRIALS_ID_VIEW_UPPER, TRIALS_ID_VIEW_SECOND};
    static const MwuiCells windows[] = {{18, 15, 66, 79}, {18, 128, 66, 79}};
    for (int i = 0; i < 2; i++) {
        const MwuiBox *view = box_of(page, MWUI_VIEWPORT, ids[i]);
        Test_Check((view != nullptr) == (i < map->fighters), "every fighter has a window");
        const bool racked = map->fighters == 1 && !map->run;
        Test_Check(view == nullptr || racked || same(view->rect, cells_at(page, windows[i], MWUI_HOLD_LEFT)), "and fills it where no rack stands");
    }
}

/** The preview of the chosen stage is beside one fighter at all times, and beside two in the drawer that asks about a match: the flight where the game
 * draws it, and under it the name in white and the mode and the goal in gold, one line under the other and all of them whole inside the glass. */
static void check_preview(const Page *page, const struct Map *map) {
    static const char *const lines[] = {"PROVING GROUNDS", "TEAM BLOOD LUST", "ACQUIRE", "5 CREATURE TAGS"};
    const bool right = map->fighters == 2;
    const int id = right ? MAP_PREVIEW_DRAWER_VIEW : MAP_PREVIEW_VIEW;
    const MwuiBox *arena = box_of(page, MWUI_VIEWPORT, id);
    MwuiRect game;
    check_fighters(page, map);
    if (right && !TrialDrawer_ShowsArena()) {
        Test_Check(arenas_of(page) == 0, "the arena of two waits for the drawer");
        return;
    }
    Test_Check(arenas_of(page) == 1 && arena != nullptr && arena->node->floats, "the arena of the stage shows once");
    Test_Check(UI_ArenaViewportRect(id, true, page->w, page->h, &game) == MOTECH_OK && same(arena->rect, game), "on the pixels the game draws it on");
    const Said said = said_of(page, right);
    const MwuiRect glass = right ? cells_at(page, (MwuiCells)SIDE_WINDOW_RIGHT_LOWER_CELLS, MWUI_HOLD_RIGHT) : cells_at(page, (MwuiCells)SIDE_WINDOW_LOWER_CELLS, MWUI_HOLD_LEFT);
    Test_Check(says(&said, lines, 4, 1), "the preview says the name, the mode and the goal");
    const float foot = cells_at(page, (MwuiCells){18, 128, 66, CONSOLE_LOWER_FOOT - 128}, MWUI_HOLD_LEFT).y1;
    for (int i = 0; i < said.count; i++) {
        const float middle = 0.5f * (said.line[i]->rect.y0 + said.line[i]->rect.y1);
        Test_Check(said.line[i]->rect.y1 < foot, "every line ends over the foot of the opening in the steel");
        Test_Check(within(said.line[i]->rect, glass) && middle > arena->rect.y1, "every line stands under the flight and is whole inside the glass");
        Test_Check(i == 0 || middle - 0.5f * (said.line[i - 1]->rect.y0 + said.line[i - 1]->rect.y1) >= 7.5f * page->cell - 1.0f, "with room to the one before");
    }
}

/** With no drawer the whole map is free: no right console and nothing that takes the pointer. */
static void check_away(const Page *page) {
    int first = 0, last = 0;
    places_of(page, UI_ART_CONSOLE_RIGHT, &first, &last);
    Test_Check(first < 0 && box_of(page, MWUI_BUTTON, TRIALS_ID_INVENTORY) == nullptr && box_of(page, MWUI_BUTTON, TRIALS_ID_ENTER) == nullptr, "the drawer is not on the page");
    Test_Check((box_of(page, MWUI_BUTTON, TRIALS_ID_CONSOLE) != nullptr) == (TrialDrawer_Glide() > 0.0f), "nothing covers a stage but the left console while the map stands aside");
    const MwuiRect edge = cells_at(page, (MwuiCells){(float)TRIAL_DRAWER_REST, 2, 25, 217}, MWUI_HOLD_RIGHT);
    const MwuiBox *chosen = box_of(page, MWUI_BUTTON, page->focus);
    Test_Check(same(around(page, UI_ART_CONSOLE_REST), edge), "its edge closes the page");
    Test_Check(around(page, UI_ART_CONSOLE_LEFT).x0 <= 2.0f * page->cell + 1.0f && edge.x1 >= page->w - 2.0f * page->cell - 1.0f,
               "and the steel stands at both edges of the window");
    Test_Check(chosen != nullptr && chosen->rect.x1 <= edge.x0 + 1.0f, "and the chosen stage stands clear of it");
    Test_Check(page->root->square->extra == 0, "the bays beside every map are narrow");
}

/** Counts the nodes of a kind and a picture that stand on some cells held to the right. */
static int count_on(const Page *page, MwuiKind kind, const char *key, MwuiCells cells) {
    const MwuiRect at = cells_at(page, cells, MWUI_HOLD_RIGHT);
    int count = 0;
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const bool keyed = key == nullptr || (node->text_key != nullptr && strcmp(node->text_key, key) == 0);
        count += node->kind == kind && keyed && same(page->boxes[i].rect, at);
    }
    return count;
}

/** While the drawer slides it is the only console at the right: no edge lies under it, and the outer trim and the black margin stand still
 * over it. */
static void check_one_console(const Page *page) {
    int first = 0, last = 0;
    places_of(page, UI_ART_CONSOLE_REST, &first, &last);
    Test_Check(first < 0, "no tucked edge lies under the drawer");
    Test_Check(count_on(page, MWUI_IMAGE, UI_ART_CONSOLE_PLAIN_RIGHT, (MwuiCells){272, 2, 10, 217}) == 1, "the outer trim stands still");
    Test_Check(count_on(page, MWUI_FILL, nullptr, (MwuiCells){282, 2, 2, 217}) == 1, "and the margin stays black");
}

/** A slide begins with the drawer's rail where the edge had it, so the edge turns into the drawer with no jump. */
static void check_start(const Page *page) {
    const MwuiRect edge = cells_at(page, (MwuiCells){(float)TRIAL_DRAWER_REST, 2, 25, 217}, MWUI_HOLD_RIGHT);
    Test_Check(fabsf(around(page, UI_ART_CONSOLE_RIGHT).x0 - edge.x0) <= 1.0f, "the drawer starts on the edge");
    check_one_console(page);
}

/** On its way the drawer has its steel, and the page under it ends where the window does, so nothing of it shows past the page. */
static void check_way(const Page *page) {
    check_one_console(page);
    const MwuiRect stands = cells_at(page, (MwuiCells){TRIAL_DRAWER_LEFT, 2, 100, 217}, MWUI_HOLD_RIGHT);
    const MwuiRect steel = around(page, UI_ART_CONSOLE_RIGHT), edge = cells_at(page, (MwuiCells){MWUI_PAGE_COLUMNS, 0, 1, 1}, MWUI_HOLD_RIGHT);
    Test_Check(fabsf(steel.x0 - stands.x0 - TrialDrawer_Shift() * page->cell) <= 1.0f && steel.x0 > stands.x0 + 1.0f, "the steel is on its way");
    Test_Check(fabsf(edge.x0 - page->w) <= 1.0f, "and leaves over the edge of the window");
}

/** Out, the drawer is the mirror of the left console and lies over all the rest. */
static void check_out(const Page *page) {
    int left[2], right[2], edge[2], plate[2], map_first = page->count, map_last = 0;
    places_of(page, UI_ART_CONSOLE_LEFT, &left[0], &left[1]);
    places_of(page, UI_ART_CONSOLE_RIGHT, &right[0], &right[1]);
    places_of(page, UI_ART_CONSOLE_REST, &edge[0], &edge[1]);
    places_of(page, UI_ART_CONSOLE_PLAIN_RIGHT, &plate[0], &plate[1]);
    for (int i = 0; i < page->count; i++) {
        if (page->boxes[i].node->kind == MWUI_MARK) {
            map_first = i < map_first ? i : map_first;
            map_last = i;
        }
    }
    Test_Check(map_first > 0 && map_last < left[0] && left[1] < right[0] && plate[0] > right[1],
               "from back to front: map, left console, drawer with its plain plate");
    Test_Check(edge[0] < 0, "one console at the right, with no tucked edge under it");
    const float margin = 2.0f * page->cell, end = cells_at(page, (MwuiCells){282, 0, 1, 1}, MWUI_HOLD_RIGHT).x0;
    Test_Check(fabsf(around(page, UI_ART_CONSOLE_RIGHT).x1 - end) <= 1.0f && fabsf(page->w - end - margin) <= 1.0f &&
                   fabsf(around(page, UI_ART_CONSOLE_LEFT).x0 - margin) <= 1.0f,
               "as far from its edge of the window as the left console from the other");
    Test_Check(same(around(page, UI_ART_CONSOLE_RIGHT), cells_at(page, (MwuiCells){TRIAL_DRAWER_LEFT, 2, 100, 217}, MWUI_HOLD_RIGHT)), "the steel stands in its place");
}

/** The chosen stage stands clear of the drawer and of the left console, and takes the pointer. The drawer and the left console take it from the
 * stages under them. */
static void check_reach(const Page *page, bool out) {
    const MwuiRect drawer = around(page, UI_ART_CONSOLE_RIGHT), console = around(page, UI_ART_CONSOLE_LEFT);
    const int stage = s_catalog.map != nullptr ? TRIALS_ID_ROOM_FIRST + s_catalog.map->focus : TRIALS_ID_LEVEL_FIRST + s_catalog.focus;
    const MwuiPress press = TrialDrawer_Asks() ? MWUI_PRESS_KEEPS : MWUI_PRESS_FOCUSES;
    const MwuiBox *chosen = box_of(page, MWUI_BUTTON, stage);
    Test_Check(chosen != nullptr, "the chosen stage has its row");
    const float x = 0.5f * (chosen->rect.x0 + chosen->rect.x1), y = 0.5f * (chosen->rect.y0 + chosen->rect.y1);
    Test_Check(mwui_hit(page->boxes, page->count, x, y) == stage && chosen->node->press == press, "the pointer takes it, and only marks it while the drawer asks");
    Test_Check(chosen->rect.x0 >= console.x1 - 1.0f, "it stands clear of the left console");
    Test_Check(!out || chosen->rect.x1 <= drawer.x0 - TRIAL_DRAWER_CLEAR * page->cell + 1.0f, "and of the drawer");
    for (int i = 0; out && i < page->count; i++) {
        const MwuiBox *row = &page->boxes[i];
        const float at = 0.5f * (row->rect.x0 + row->rect.x1), down = 0.5f * (row->rect.y0 + row->rect.y1);
        if (!row->focusable || row->node->id < TRIALS_ID_LEVEL_FIRST || row->rect.x1 <= row->rect.x0) {
            continue;
        }
        const int hit = mwui_hit(page->boxes, page->count, at, down);
        Test_Check(at < drawer.x0 || hit == 0 || TrialDrawerPage_Has(hit), "a tap on the drawer is one on its rows or none");
        Test_Check(at > console.x1 || hit != row->node->id, "and no stage under the left console takes one");
    }
}

/** Finds what a tap on the middle of some cells of the drawer lands on. */
static int tap_at(const Page *page, MwuiCells cells) {
    const MwuiRect at = cells_at(page, cells, MWUI_HOLD_RIGHT);
    return mwui_hit(page->boxes, page->count, 0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1));
}

/** The list of a run stands in the lower window in every window, and a tap takes the row it is on. One on the empty window above, on the steel or
 * between two rows does nothing. */
static void check_list(const Page *page) {
    static const int ids[] = {TRIALS_ID_INVENTORY, TRIALS_ID_LOADOUT, TRIALS_ID_OPTIONS};
    const MwuiRect window = cells_at(page, (MwuiCells)SIDE_WINDOW_RIGHT_LOWER_CELLS, MWUI_HOLD_RIGHT);
    float above = window.y0;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiBox *row = box_of(page, MWUI_BUTTON, ids[i]);
        Test_Check(row != nullptr && row->focusable && TrialDrawerPage_Has(ids[i]), "the list has its three rows");
        Test_Check(within(row->rect, window) && row->rect.y0 > above, "one under the other in the lower window");
        Test_Check(row->node->round && row->node->bar == MWUI_BAR_CURSOR && row->node->press == MWUI_PRESS_KEEPS, "with the round bar, and a press leaves the cursor");
        Test_Check(row->node->say == MWUI_SAY_STRAP, "and sounds as the strap");
        Test_Check(mwui_hit(page->boxes, page->count, 0.5f * (row->rect.x0 + row->rect.x1), 0.5f * (row->rect.y0 + row->rect.y1)) == ids[i], "a tap takes it");
        above = row->rect.y1;
    }
    Test_Check(!TrialDrawerPage_Has(TRIALS_ID_CONSOLE) && !TrialDrawerPage_Has(0) && !TrialDrawerPage_Has(TRIALS_ID_ENTER), "and nothing else is in it");
    Test_Check(tap_at(page, (MwuiCells){200, 15, 66, 79}) == 0, "a tap on the empty window is none");
    Test_Check(tap_at(page, (MwuiCells){200, 100, 66, 20}) == 0 && tap_at(page, (MwuiCells){202, 156, 62, 3}) == 0, "and one on the steel or between two rows is none");
}

/** The answers about a match stand in the upper window in every window, ENTER MATCH under the cursor and over GO BACK, and no step leads out of them. */
static void check_answers(const Page *page) {
    static const int ids[] = {TRIALS_ID_ENTER, TRIALS_ID_GO_BACK};
    static const char *const words[] = {"ENTER MATCH", "GO BACK"};
    const MwuiRect window = cells_at(page, (MwuiCells)SIDE_WINDOW_RIGHT_UPPER_CELLS, MWUI_HOLD_RIGHT);
    for (int i = 0; i < 2; i++) {
        const MwuiBox *row = box_of(page, MWUI_BUTTON, ids[i]);
        Test_Check(row != nullptr && row->focusable && TrialDrawerPage_Has(ids[i]) && within(row->rect, window), "the match has its two rows in the upper window");
        const char *key = row->node->text_key, *text = key[0] == MWUI_LITERAL_PREFIX ? key + 1 : s_page->text(s_page->state, key);
        Test_Check(strcmp(text, words[i]) == 0, "which say ENTER MATCH and GO BACK");
        Test_Check(mwui_hit(page->boxes, page->count, 0.5f * (row->rect.x0 + row->rect.x1), 0.5f * (row->rect.y0 + row->rect.y1)) == ids[i], "a tap takes each");
        const MwuiStep *step = row->node->step;
        Test_Check(step->left == 0 && step->right == 0 && step->up == (i == 1 ? ids[0] : 0) && step->down == (i == 0 ? ids[1] : 0), "and a step goes from one to the other alone");
    }
    Test_Check(page->focus == TRIALS_ID_ENTER && !TrialDrawerPage_Has(TRIALS_ID_LOADOUT) && box_of(page, MWUI_BUTTON, TRIALS_ID_LOADOUT) == nullptr, "the cursor is on ENTER MATCH, and no list is there");
    Test_Check(tap_at(page, (MwuiCells){200, 128, 66, 79}) == 0 && tap_at(page, (MwuiCells){200, 100, 66, 20}) == 0, "a tap on the preview or on the steel is none");
}

/** The heading ends short of the drawer, since words lie over every picture. */
static void check_heading(const Page *page) {
    const float drawer = cells_at(page, (MwuiCells){TRIAL_DRAWER_LEFT, 0, 1, 1}, MWUI_HOLD_RIGHT).x0;
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const bool heading = node->text_key != nullptr && strcmp(node->text_key, "trials.heading") == 0;
        Test_Check(!heading || (node->fits && page->boxes[i].rect.x1 < drawer && page->boxes[i].rect.x1 > page->boxes[i].rect.x0), "the heading is clear of it");
    }
}

/** Every stage of the mission tree of two can be chosen, at both shapes a television has, and stands clear of the drawer that asks about it. */
static void check_every_stage(void) {
    static Page page;
    static const int windows[] = {0, 3};
    for (int i = 0; i < 2 * TRIALS_LEVEL_COUNT; i++) {
        const float *window = k_windows[windows[i / TRIALS_LEVEL_COUNT]];
        s_focus = i % TRIALS_LEVEL_COUNT;
        TrialDrawer_Show(TRIAL_DRAWER_MATCH);
        step(&page, &k_maps[1], window, 0);
        check_out(&page);
        check_answers(&page);
        check_reach(&page, true);
    }
    TrialDrawer_Shut();
    s_focus = 19;
}

/** Words of every length fit the preview: a short name, one long word, a goal of one line, of one word and none, and no mode. */
static void check_words(void) {
    static Page page;
    static const struct {
        const char *name, *mode, *goal;
        const char *line[4];
        int lines;
    } cases[] = {{"DEFCON 5", "BLOOD LUST", "ACQUIRE 6 TEAM FRAGS", {"DEFCON 5", "BLOOD LUST", "ACQUIRE", "6 TEAM FRAGS"}, 4},
                 {"FALLOUT", "CAPTURE THE FLAG", "ACQUIRE 10 FRAGS", {"FALLOUT", "CAPTURE THE FLAG", "ACQUIRE 10 FRAGS"}, 3},
                 {"GRIM RETREAT", "MINI-BOSS", "", {"GRIM RETREAT", "MINI-BOSS"}, 2},
                 {"SUPERCALIFRAGILISTIC", "", "SURVIVE", {"SUPERCALIFRAGILISTIC", "SURVIVE"}, 2},
                 {"THE LONG YARD OF THE FIXTURE PACK, NO 1", "", "TAG 12", {"THE LONG YARD OF THE FIXTURE PACK, NO 1", "TAG 12"}, 2}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        s_name = cases[i].name;
        s_mode = cases[i].mode;
        s_goal = cases[i].goal;
        step(&page, &k_maps[0], k_windows[0], 0);
        const Said said = said_of(&page, false);
        Test_Check(says(&said, cases[i].line, cases[i].lines, 1), cases[i].name);
    }
    s_name = "PROVING GROUNDS";
    s_mode = "TEAM BLOOD LUST";
    s_goal = nullptr;
    int focus = 0;
    Test_Check(s_page->build(s_page->state, &focus) == nullptr, "a trial with no preset has no page");
    s_goal = "ACQUIRE 5 CREATURE TAGS";
}

/** The drawer on its way out, out and on its way in over a map in a window. */
static void check_slide(const struct Map *map, const float window[2], TrialDrawerHolds holds) {
    static Page page;
    const bool match = holds == TRIAL_DRAWER_MATCH;
    TrialDrawer_Shut();
    step(&page, map, window, 0);
    TrialDrawer_Show(holds);
    lay_out(&page, map, window);
    check_start(&page);
    step(&page, map, window, 4);
    check_preview(&page, map);
    check_way(&page);
    step(&page, map, window, 0);
    check_preview(&page, map);
    check_out(&page);
    check_reach(&page, true);
    check_heading(&page);
    if (match) {
        check_answers(&page);
    } else {
        check_list(&page);
    }
    TrialDrawer_Hide();
    lay_out(&page, map, window);
    const MwuiBox *press = box_of(&page, MWUI_BUTTON, match ? TRIALS_ID_GO_BACK : TRIALS_ID_LOADOUT);
    Test_Check(press != nullptr && !press->focusable && !TrialDrawerPage_Has(page.focus), "back takes the rows from the cursor at once");
    step(&page, map, window, 0);
    check_away(&page);
}

/**
 * Runs the checks on the four maps in every window.
 * @return 0 when every check passed
 */
int main(void) {
    static Page page;
    UI_ScreensTrials();
    Test_Check(s_page != nullptr, "the map page is registered");
    for (int i = 0; i < WINDOWS * MAPS; i++) {
        const float *window = k_windows[i / MAPS];
        const struct Map *map = &k_maps[i % MAPS];
        TrialDrawer_Shut();
        step(&page, map, window, 0);
        check_preview(&page, map);
        check_away(&page);
        check_reach(&page, false);
        check_heading(&page);
        if (map->run) {
            check_slide(map, window, TRIAL_DRAWER_LIST);
        }
        if (map->fighters == 2) {
            check_slide(map, window, TRIAL_DRAWER_MATCH);
        }
    }
    check_every_stage();
    check_words();
    puts("trial_drawer_page: ok");
    return 0;
}
