/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page of the four maps of the Trials with the drawer away, on its way and out: the mission tree and the map of a run, each for
 * one fighter and for two. One and the same drawer lies over every map. The real page is built and laid out in every shape of window. The
 * registry and the game are faked.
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

/** The shapes of window: 4:3, slim, 16:10, 16:9, 21:9 and an odd one. */
static const float k_windows[][2] = {{640, 480}, {1080, 1920}, {1920, 1200}, {1920, 1080}, {2560, 1080}, {3344, 2074}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], WINDOW_WIDER = 4, LINES_MOST = 8 };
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
static const char *s_name = "PROVING GROUNDS", *s_goal = "ACQUIRE 5 CREATURE TAGS";
const char *G_TrialsName(void) { return s_name; }
const char *G_TrialsMode(void) { return s_catalog.map != nullptr ? "BLOODLUST" : ""; }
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
                                .loadout = {{.badge = {205, 206}, .badges = 2}, {.badge = {207}, .badges = 1}}};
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

/** The lines the drawer says, from the top. */
typedef struct Said {
    const MwuiBox *line[LINES_MOST];
    int count;
} Said;

/** Reads the lines of the drawer: every literal label in its upper window but the dots of an arena that loads. */
static Said said_of(const Page *page) {
    Said said = {0};
    const MwuiRect window = cells_at(page, (MwuiCells)SIDE_WINDOW_RIGHT_UPPER_CELLS, MWUI_HOLD_RIGHT);
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const bool literal = node->kind == MWUI_LABEL && node->text_key != nullptr && node->text_key[0] == MWUI_LITERAL_PREFIX;
        if (literal && !node->waits && page->boxes[i].rect.x0 >= window.x0 && page->boxes[i].rect.y1 <= window.y1) {
            Test_Check(said.count < LINES_MOST, "the test has room for the lines");
            said.line[said.count++] = &page->boxes[i];
        }
    }
    return said;
}

/** Tells whether the drawer says these lines, the first ones in white and the rest in gold. */
static bool says(const Said *said, const char *const *lines, int count, int white) {
    bool alike = said->count == count;
    for (int i = 0; alike && i < count; i++) {
        const MwuiNode *node = said->line[i]->node;
        alike = strcmp(node->text_key + 1, lines[i]) == 0 && node->bank == (i < white ? UI_FONT_STYLE_THIN_WHITE : UI_FONT_STYLE_THIN_GOLD);
    }
    return alike;
}

/* ---- the checks ---------------------------------------------------------------------------------------------------------- */

/** With the drawer away the whole map is free: no arena, no word of a stage, no right console and nothing that takes the pointer. */
static void check_away(const Page *page, const struct Map *map) {
    int first = 0, last = 0;
    places_of(page, UI_ART_CONSOLE_RIGHT, &first, &last);
    Test_Check(first < 0 && arenas_of(page) == 0 && said_of(page).count == 0, "the drawer is not on the page");
    Test_Check(box_of(page, MWUI_BUTTON, TRIALS_ID_DRAWER) == nullptr, "nothing covers a stage");
    Test_Check((box_of(page, MWUI_BUTTON, TRIALS_ID_CONSOLE) != nullptr) == (TrialDrawer_Glide() > 0.0f), "but the left console while the map stands aside");
    const MwuiRect edge = cells_at(page, (MwuiCells){(float)TRIAL_DRAWER_REST, 2, 25, 217}, MWUI_HOLD_RIGHT);
    const MwuiBox *chosen = box_of(page, MWUI_BUTTON, page->focus);
    Test_Check(same(around(page, UI_ART_CONSOLE_REST), edge), "its edge closes the page");
    Test_Check(chosen != nullptr && chosen->rect.x1 <= edge.x0 + 1.0f, "and the chosen stage stands clear of it");
    Test_Check(page->root->square->extra == 0, "the bays beside every map are narrow");
    Test_Check((box_of(page, MWUI_VIEWPORT, TRIALS_ID_VIEW_LOWER) != nullptr) == (map->fighters == 2), "the lower window holds the second fighter alone");
}

/** On its way the drawer has its steel and its words, and its lower window is dark. */
static void check_way(const Page *page, bool wider) {
    const MwuiRect stands = cells_at(page, (MwuiCells){TRIAL_DRAWER_LEFT, 2, 100, 217}, MWUI_HOLD_RIGHT);
    const MwuiRect steel = around(page, UI_ART_CONSOLE_RIGHT), edge = cells_at(page, (MwuiCells){MWUI_PAGE_COLUMNS, 0, 1, 1}, MWUI_HOLD_RIGHT);
    Test_Check(fabsf(steel.x0 - stands.x0 - TrialDrawer_Shift() * page->cell) <= 1.0f && steel.x0 > stands.x0 + 1.0f, "the steel is on its way");
    Test_Check(steel.x1 <= edge.x0 + 1.0f, "and is cut at the edge of the page");
    Test_Check(arenas_of(page) == 0, "no window is on the arena yet");
    const Said said = said_of(page);
    for (int i = 0; i < said.count; i++) {
        Test_Check(!wider || said.line[i]->rect.x1 <= edge.x0 + 1.0f, "no word is seen beside the page of a wide window");
    }
}

/** Out, the drawer is the mirror of the left console, over all the rest, with the arena where the game draws it. */
static void check_out(const Page *page, const struct Map *map) {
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
    Test_Check(map_first > 0 && map_last < left[0] && left[1] < edge[0] && edge[1] < right[0] && plate[0] > right[1],
               "from back to front: map, left console, edge, drawer with its plain plate");
    Test_Check(same(around(page, UI_ART_CONSOLE_RIGHT), cells_at(page, (MwuiCells){TRIAL_DRAWER_LEFT, 2, 100, 217}, MWUI_HOLD_RIGHT)), "the steel stands in its place");

    MwuiRect game;
    const int view = map->run ? TRIALS_ID_VIEW_PREVIEW : TRIALS_ID_VIEW_DRAWER;
    const MwuiBox *arena = box_of(page, MWUI_VIEWPORT, view);
    Test_Check(arenas_of(page) == 1 && arena != nullptr && arena->node->floats, "the arena shows once, in the drawer");
    Test_Check(UI_ArenaViewportRect(view, true, page->w, page->h, &game) == MOTECH_OK && same(arena->rect, game), "on the pixels the game draws it on");

    static const char *const tree[] = {"PROVING", "GROUNDS", "ACQUIRE", "5 CREATURE", "TAGS"};
    static const char *const run[] = {"PROVING GROUNDS", "BLOODLUST", "ACQUIRE", "5 CREATURE TAGS"};
    const Said said = said_of(page);
    Test_Check(map->run ? says(&said, run, 4, 1) : says(&said, tree, 5, 2), "it says the name in white, and the mode of a room and the goal in gold");
    Test_Check(!map->run || said.line[0]->rect.y0 >= arena->rect.y1 - 1.0f, "on a run all of it stands under the flight");
    const MwuiRect room = cells_at(page, SideWindow_Room(SIDE_WINDOW_RIGHT_UPPER), MWUI_HOLD_RIGHT);
    for (int i = 0; i < said.count; i++) {
        Test_Check(within(said.line[i]->rect, room), "every line keeps its glass to the steel");
        Test_Check(i == 0 || said.line[i]->rect.y0 > said.line[i - 1]->rect.y0, "and stands under the one before");
    }
}

/** The chosen stage stands clear of the drawer and of the left console, and takes the pointer. The drawer and the left console take it from the
 * stages under them. */
static void check_reach(const Page *page, bool out) {
    const MwuiRect drawer = around(page, UI_ART_CONSOLE_RIGHT), console = around(page, UI_ART_CONSOLE_LEFT);
    const MwuiBox *chosen = box_of(page, MWUI_BUTTON, page->focus);
    Test_Check(chosen != nullptr, "the chosen stage has its row");
    const float x = 0.5f * (chosen->rect.x0 + chosen->rect.x1), y = 0.5f * (chosen->rect.y0 + chosen->rect.y1);
    Test_Check(mwui_hit(page->boxes, page->count, x, y) == page->focus && chosen->node->press == MWUI_PRESS_KEEPS, "a tap on it reaches the game at once");
    Test_Check(chosen->rect.x0 >= console.x1 - 1.0f, "it stands clear of the left console");
    Test_Check(!out || chosen->rect.x1 <= drawer.x0 - TRIAL_DRAWER_CLEAR * page->cell + 1.0f, "and of the drawer");
    for (int i = 0; out && i < page->count; i++) {
        const MwuiBox *row = &page->boxes[i];
        const float at = 0.5f * (row->rect.x0 + row->rect.x1), down = 0.5f * (row->rect.y0 + row->rect.y1);
        if (!row->focusable || row->node->id < TRIALS_ID_LEVEL_FIRST || row->rect.x1 <= row->rect.x0) {
            continue;
        }
        const int hit = mwui_hit(page->boxes, page->count, at, down);
        const bool runs = s_catalog.map != nullptr, takes = hit == TRIALS_ID_DRAWER || (runs && (hit == 0 || TrialDrawerPage_Lists(hit)));
        Test_Check(at < drawer.x0 || takes, "a tap on the drawer is one on the drawer");
        Test_Check(at > console.x1 || hit != row->node->id, "and no stage under the left console takes one");
    }
}

/** Finds what a tap on the middle of some cells of the drawer lands on. */
static int tap_at(const Page *page, MwuiCells cells) {
    const MwuiRect at = cells_at(page, cells, MWUI_HOLD_RIGHT);
    return mwui_hit(page->boxes, page->count, 0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1));
}

/** The list of a run stands in the lower window in every window, and a tap takes the row it is on. One on the stage above goes to the stage,
 * and one on the steel or between two rows does nothing. */
static void check_list(const Page *page) {
    static const int ids[] = {TRIALS_ID_INVENTORY, TRIALS_ID_LOADOUT, TRIALS_ID_OPTIONS};
    const MwuiRect window = cells_at(page, (MwuiCells)SIDE_WINDOW_RIGHT_LOWER_CELLS, MWUI_HOLD_RIGHT);
    float above = window.y0;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiBox *row = box_of(page, MWUI_BUTTON, ids[i]);
        Test_Check(row != nullptr && row->focusable && TrialDrawerPage_Lists(ids[i]), "the list has its three rows");
        Test_Check(within(row->rect, window) && row->rect.y0 > above, "one under the other in the lower window");
        Test_Check(row->node->round && row->node->bar == MWUI_BAR_CURSOR && row->node->press == MWUI_PRESS_KEEPS, "with the round bar, and a press leaves the cursor");
        Test_Check(row->node->say == MWUI_SAY_STRAP, "and sounds as the strap");
        Test_Check(mwui_hit(page->boxes, page->count, 0.5f * (row->rect.x0 + row->rect.x1), 0.5f * (row->rect.y0 + row->rect.y1)) == ids[i], "a tap takes it");
        above = row->rect.y1;
    }
    Test_Check(!TrialDrawerPage_Lists(TRIALS_ID_DRAWER) && !TrialDrawerPage_Lists(0), "and nothing else is in it");
    Test_Check(tap_at(page, (MwuiCells){200, 15, 66, 79}) == TRIALS_ID_DRAWER, "a tap on the stage is one on the stage");
    Test_Check(tap_at(page, (MwuiCells){200, 100, 66, 20}) == 0 && tap_at(page, (MwuiCells){202, 156, 62, 3}) == 0, "and one on the steel or between two rows is none");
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

/** Every stage of the mission tree can be chosen with the drawer out, at both shapes a television has. */
static void check_every_stage(void) {
    static Page page;
    static const int windows[] = {0, 3};
    for (int i = 0; i < 2 * TRIALS_LEVEL_COUNT; i++) {
        const float *window = k_windows[windows[i / TRIALS_LEVEL_COUNT]];
        s_focus = i % TRIALS_LEVEL_COUNT;
        TrialDrawer_Show();
        step(&page, &k_maps[1], window, 0);
        check_reach(&page, true);
    }
    s_focus = 19;
}

/** Words of every length fit the drawer: a short name, one long word, a goal of one word and none. */
static void check_words(void) {
    static Page page;
    static const struct {
        const char *name, *goal;
        const char *line[5];
        int lines, white;
    } cases[] = {{"DEFCON 5", "ACQUIRE 6 TEAM FRAGS", {"DEFCON 5", "ACQUIRE", "6 TEAM FRAGS"}, 3, 1},
                 {"GRIM RETREAT", "", {"GRIM", "RETREAT"}, 2, 2},
                 {"SUPERCALIFRAGILISTIC", "SURVIVE", {"SUPERCALIFRAGILISTIC", "SURVIVE"}, 2, 1},
                 {"THE LONG YARD OF THE FIXTURE PACK, NO 1", "TAG 12", {"THE LONG YARD OF THE", "FIXTURE PACK, NO 1", "TAG 12"}, 3, 2}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        s_name = cases[i].name;
        s_goal = cases[i].goal;
        step(&page, &k_maps[0], k_windows[0], 0);
        const Said said = said_of(&page);
        Test_Check(says(&said, cases[i].line, cases[i].lines, cases[i].white), cases[i].name);
    }
    s_name = "PROVING GROUNDS";
    s_goal = nullptr;
    int focus = 0;
    Test_Check(s_page->build(s_page->state, &focus) == nullptr, "a trial with no preset has no page");
    s_goal = "ACQUIRE 5 CREATURE TAGS";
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
        check_away(&page, map);
        check_reach(&page, false);
        TrialDrawer_Show();
        step(&page, map, window, 4);
        check_way(&page, i / MAPS == WINDOW_WIDER);
        step(&page, map, window, 0);
        check_out(&page, map);
        check_reach(&page, true);
        check_heading(&page);
        if (map->run) {
            check_list(&page);
        }
        TrialDrawer_Hide();
        lay_out(&page, map, window);
        const MwuiBox *press = box_of(&page, MWUI_BUTTON, TRIALS_ID_DRAWER);
        Test_Check(arenas_of(&page) == 0 && press != nullptr && !press->focusable, "back shuts its window at once, and it takes no more taps");
        step(&page, map, window, 0);
        check_away(&page, map);
    }
    check_every_stage();
    check_words();
    puts("trial_drawer_page: ok");
    return 0;
}
