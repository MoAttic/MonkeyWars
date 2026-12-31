/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the four maps of the Trials show the arena and name what is under the cursor: the mission tree and the map of a run,
 * each for one fighter and for two. The tree of one keeps the arena in the lower bay of its console. The other three float one and the
 * same box over the map, and the map of a run for one has dark glass in the bay the arena left. The real page is built and laid out.
 * The registry and the game are faked.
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
#include "ui/screens/console_page.h"
#include "ui/screens/trial_box.h"
#include "ui/ui_screen.h"

/** The four maps. */
static const struct Map {
    const char *name;
    bool run;
    int fighters;
    bool boxed; /* the arena is in the box over the map */
} k_maps[] = {{"the mission tree of one", false, 1, false},
              {"the mission tree of two", false, 2, true},
              {"the run of one", true, 1, true},
              {"the run of two", true, 2, true}};
enum { MAPS = sizeof k_maps / sizeof k_maps[0], RUN_OF_ONE = 2 };

/** The shapes of window: 4:3, slim, 16:10, 16:9, 21:9 and an odd one. */
static const float k_windows[][2] = {{640, 480}, {1080, 1920}, {1920, 1200}, {1920, 1080}, {2560, 1080}, {3344, 2074}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], BOX_PARTS = 24 };

/** A page laid out in a window. */
typedef struct Page {
    const MwuiNode *root;
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count;
} Page;

/** Where the parts of the box over a map and its two lines of words lie. */
typedef struct Hover {
    MwuiRect part[BOX_PARTS], name, goal;
    int parts;
} Hover;

static const UI_ScreenDef *s_page;
static TrialsCatalog s_catalog;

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
const char *G_TrialsName(void) { return "PROVING GROUNDS"; }
const char *G_TrialsMode(void) { return "BLOODLUST"; }
const char *G_TrialsHeading(void) { return "THE NETHERSCAPE"; }
const char *G_TrialsGoal(void) { return "ACQUIRE 5 FRAGS"; }

/* ---- the helpers --------------------------------------------------------------------------------------------------------- */

/** Tells whether two boxes are the same pixel for pixel. */
static bool same(MwuiRect a, MwuiRect b) { return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1; }

/** Tells whether two boxes share a part of the page. */
static bool meet(MwuiRect a, MwuiRect b) {
    const bool across = a.x0 < b.x1 - 0.5f && b.x0 < a.x1 - 0.5f;
    return across && a.y0 < b.y1 - 0.5f && b.y0 < a.y1 - 0.5f;
}

/** Builds the page of a map with the box at one end and lays it out. */
static void lay_out(Page *page, const struct Map *map, TrialBoxSide side, const float window[2]) {
    int focus = 0;
    s_catalog = (TrialsCatalog){.map = map->run ? fake_run_map() : nullptr, .fighters = map->fighters,
                                .loadout = {{.badge = {205, 206}, .badges = 2}, {.badge = {207}, .badges = 1}}};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        s_catalog.stage[i] = TRIAL_STAGE_PENDING;
        s_catalog.next[i] = (TrialNeighbours){-1, -1, -1, -1};
    }
    TrialBox_Open(map->run);
    TrialBox_Point(side == TRIAL_BOX_FOOT ? 0.0f : (float)MWUI_PAGE_ROWS);
    (void)TrialBox_Follow();
    page->root = s_page->build(s_page->state, &focus);
    Test_Check(page->root != nullptr, map->name);
    page->count = mwui_layout(page->root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]}, window[1] / 240.0f,
                              page->boxes, MWUI_HIT_MAX_BOXES);
    Test_Check(page->count > 0, "the page solves");
}

/** Finds the window of an id, or nullptr. */
static const MwuiBox *view_of(const Page *page, int id) {
    for (int i = 0; i < page->count; i++) {
        if (page->boxes[i].node->kind == MWUI_VIEWPORT && page->boxes[i].node->id == id) {
            return &page->boxes[i];
        }
    }
    return nullptr;
}

/** Counts the labels of a key and gives the box of the last one. */
static int words_of(const Page *page, const char *key, MwuiRect *at) {
    int count = 0;
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        if (node->kind == MWUI_LABEL && node->text_key != nullptr && strcmp(node->text_key, key) == 0) {
            *at = page->boxes[i].rect;
            count++;
        }
    }
    return count;
}

/** Reads the box over the map, which is the last page of the root. */
static Hover hover_of(const Page *page) {
    const MwuiNode *box = &page->root->children[page->root->child_count - 1];
    Hover hover = {0};
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        if (node >= box->children && node < box->children + box->child_count) {
            Test_Check(hover.parts < BOX_PARTS, "the test has room for the box");
            hover.part[hover.parts++] = page->boxes[i].rect;
        }
    }
    Test_Check(hover.parts == box->child_count, "every part of the box is laid out");
    (void)words_of(page, "trials.name", &hover.name);
    (void)words_of(page, "trials.goal", &hover.goal);
    return hover;
}

/** Tells whether two maps have one box: every part of it and both lines of its words on the same pixels. */
static bool one_box(const Hover *a, const Hover *b) {
    bool alike = a->parts == b->parts && same(a->name, b->name) && same(a->goal, b->goal);
    for (int i = 0; alike && i < a->parts; i++) {
        alike = same(a->part[i], b->part[i]);
    }
    return alike;
}

/* ---- the checks ---------------------------------------------------------------------------------------------------------- */

/** The arena shows in one window of each map, which is where the game draws it. */
static void check_arena(const Page *page, const struct Map *map, const float window[2]) {
    int arenas = 0;
    for (int i = 0; i < page->count; i++) {
        arenas += page->boxes[i].node->kind == MWUI_VIEWPORT && page->boxes[i].node->window == MWUI_WINDOW_ARENA;
    }
    Test_Check(arenas == 1, "the arena shows once");
    const int square = map->boxed ? TRIALS_ID_VIEW_BAR : TRIALS_ID_VIEW_LOWER;
    const MwuiBox *view = view_of(page, square);
    MwuiRect game;
    Test_Check(view != nullptr && view->node->window == MWUI_WINDOW_ARENA, "in the box, or in the lower bay of the tree of one");
    Test_Check(UI_ArenaViewportRect(square, map->boxed, window[0], window[1], &game) == MOTECH_OK && same(view->rect, game),
               "on the pixels the game draws it on");
    Test_Check((view_of(page, TRIALS_ID_VIEW_BAR) != nullptr) == map->boxed, "the tree of one has no box");
    Test_Check((view_of(page, TRIALS_ID_VIEW_LOWER) == nullptr) == (map->run && map->fighters == 1), "a run of one has no lower window");
    Test_Check((page->root->square->extra == 0) == map->boxed, "the box stands beside bays that never widen");
}

/** The name of what is under the cursor stands on the page once, in the box where there is one. The bar of a run says the mode. */
static void check_words(const Page *page, const struct Map *map) {
    MwuiRect name = {0}, goal = {0}, mode = {0};
    Test_Check(words_of(page, "trials.name", &name) == 1, "the name stands on the page once");
    Test_Check(words_of(page, "trials.goal", &goal) == map->boxed, "the box alone tells the goal");
    Test_Check(words_of(page, "trials.mode", &mode) == map->run, "the bar of a run says what the room plays");
    if (map->boxed) {
        const MwuiRect view = view_of(page, TRIALS_ID_VIEW_BAR)->rect;
        Test_Check(name.x0 > view.x1 && name.y0 >= view.y0 && goal.y0 >= name.y1 && goal.y1 <= view.y1, "both stand beside the arena");
        Test_Check(!map->run || name.y1 < mode.y0, "and none beside the bar");
    }
}

/** The bay the arena of a run of one left is a shade with scanlines and nothing else. */
static void check_dark_bay(const Page *page, const float window[2]) {
    const BayView view = BayView_Console((MwuiCells)CONSOLE_BAY_ARENA, true, true);
    MwuiRect bay;
    int shades = 0, lines = 0;
    Test_Check(BayView_Box(&view, window[0], window[1], &bay) == MOTECH_OK, "the bay has its place");
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const bool over = meet(page->boxes[i].rect, bay);
        const bool glass = over && same(page->boxes[i].rect, bay);
        shades += glass && node->kind == MWUI_FILL && node->alpha == PAGE_GLASS_ALPHA && !node->waits;
        lines += glass && node->kind == MWUI_IMAGE && strcmp(node->text_key, UI_ART_SCANLINE) == 0 && !node->waits;
        Test_Check(!over || (node->kind != MWUI_VIEWPORT && node->kind != MWUI_LABEL), "no window and no words lie on it");
    }
    Test_Check(shades == 1 && lines == 1, "it is dark glass");
}

/**
 * Runs the checks on the four maps in every window with the box at both ends.
 * @return 0 when every check passed
 */
int main(void) {
    static Page page;
    UI_ScreensTrials();
    Test_Check(s_page != nullptr, "the map page is registered");
    for (int i = 0; i < WINDOWS * 2; i++) {
        const float *window = k_windows[i / 2];
        const TrialBoxSide side = i % 2 != 0 ? TRIAL_BOX_FOOT : TRIAL_BOX_TOP;
        Hover hover[MAPS] = {0};
        for (int m = 0; m < MAPS; m++) {
            lay_out(&page, &k_maps[m], side, window);
            check_arena(&page, &k_maps[m], window);
            check_words(&page, &k_maps[m]);
            if (k_maps[m].boxed) {
                hover[m] = hover_of(&page);
            }
            if (m == RUN_OF_ONE) {
                check_dark_bay(&page, window);
            }
        }
        Test_Check(one_box(&hover[RUN_OF_ONE], &hover[RUN_OF_ONE + 1]), "a run has one box for one fighter and for two");
        /* At the foot the box of a run stands higher, over the steel bar. */
        Test_Check(side == TRIAL_BOX_FOOT || one_box(&hover[1], &hover[RUN_OF_ONE]), "which is the box of the mission tree of two");
    }
    puts("trial_hover: ok");
    return 0;
}
