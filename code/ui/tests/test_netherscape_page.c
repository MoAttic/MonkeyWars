/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The map of The Netherscape as a player sees it, for one fighter and for two in every shape of window: wide fighters with no rack,
 * no bar under the map, a strap that says LOADOUT or HIDE, and a drawer with the stage above and the list below that ends flush with the
 * steel. The real page is built and laid out, and read by its words and its pixels alone. The registry and the game are faked.
 *
 * Every fault is printed, so one run names all of them.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/fake_trials.h"
#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/award_slots.h"
#include "ui/screens/badge_grid.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/console_page.h"
#include "ui/screens/trial_drawer.h"
#include "ui/ui_screen.h"

/** The shapes of window: 4:3, slim, 16:10, 16:9, 21:9 and an odd one. */
static const float k_windows[][2] = {{1440, 1080}, {1080, 1920}, {1920, 1200}, {1920, 1080}, {2560, 1080}, {3344, 2074}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], BADGE_ROW = 1000 };
static constexpr double TICK = 1.0 / 60.0;

/** The page laid out in a window. */
static struct {
    const MwuiNode *root;
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count, focus;
    float w, h, cell;
} s_laid;

static const UI_ScreenDef *s_page;
static TrialsCatalog s_catalog;
static int s_faults;

/** Notes a check that fails. */
static void expect(bool holds, const char *what) {
    if (!holds) {
        (void)fprintf(stderr, "FAIL: %s (%.0f by %.0f, %d fighters)\n", what, (double)s_laid.w, (double)s_laid.h, s_catalog.fighters);
        s_faults++;
    }
}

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
const char *G_TrialsName(void) { return "FIRE TEMPLE"; }
const char *G_TrialsMode(void) { return "BLOODLUST"; }
const char *G_TrialsHeading(void) { return ""; }
const char *G_TrialsGoal(void) { return "ACQUIRE 6 FRAGS"; }

/* ---- the helpers --------------------------------------------------------------------------------------------------------- */

/** Builds the page with the cursor on a row and lays it out. */
static void lay_out(const float window[2], int fighters, int focus) {
    s_catalog = (TrialsCatalog){.map = fake_run_map(), .fighters = fighters,
                                .loadout = {{.badge = {205, 206}, .badges = 2}, {.badge = {207}, .badges = 1}}};
    s_laid.w = window[0];
    s_laid.h = window[1];
    s_laid.cell = fminf(window[0] / (float)MWUI_PAGE_COLUMNS, window[1] / (float)MWUI_PAGE_ROWS);
    s_laid.focus = focus;
    s_laid.root = s_page->build(s_page->state, &s_laid.focus);
    s_laid.count = s_laid.root == nullptr ? 0
                                          : mwui_layout(s_laid.root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]},
                                                        window[1] / 240.0f, s_laid.boxes, MWUI_HIT_MAX_BOXES);
    expect(s_laid.count > 0, "the page solves");
}

/** Lets the drawer and the map rest and lays the page out. */
static void rest(const float window[2], int fighters) {
    static const MwuiWiden every = {0};
    bool moved = true;
    lay_out(window, fighters, 0);
    for (int i = 0; moved && i < 300; i++) {
        moved = TrialDrawer_Step(TICK, mwui_square_columns(window[0], window[1], &every)).moved;
    }
    lay_out(window, fighters, 0);
}

/** Finds the pixels of some cells of the page held to a side. */
static MwuiRect cells_at(MwuiCells cells, MwuiHold hold) {
    return mwui_square_box((MwuiRect){0.0f, 0.0f, s_laid.w, s_laid.h}, s_laid.root->square, cells, hold);
}

/** Tells whether two boxes are the same to a pixel. */
static bool same(MwuiRect a, MwuiRect b) {
    return fabsf(a.x0 - b.x0) <= 1.0f && fabsf(a.y0 - b.y0) <= 1.0f && fabsf(a.x1 - b.x1) <= 1.0f && fabsf(a.y1 - b.y1) <= 1.0f;
}

/** Tells whether two boxes share pixels. */
static bool meets(MwuiRect a, MwuiRect b) {
    return a.x0 < b.x1 - 1.0f && a.x1 > b.x0 + 1.0f && a.y0 < b.y1 - 1.0f && a.y1 > b.y0 + 1.0f;
}

/** Tells whether the middle of a box lies in another. */
static bool stands_in(MwuiRect a, MwuiRect b) {
    const float x = 0.5f * (a.x0 + a.x1), y = 0.5f * (a.y0 + a.y1);
    return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1;
}

/** Tells whether a solved node draws a picture or a fill. */
static bool is_drawn(const MwuiBox *box) {
    const bool picture = box->node->kind == MWUI_IMAGE || box->node->kind == MWUI_FILL;
    return picture && box->rect.x1 > box->rect.x0 && box->rect.y1 > box->rect.y0;
}

/** Finds the words of a page that stand in a box. OPTIONS comes from the game, so its key is asked for. */
static const MwuiBox *words_in(const char *words, MwuiRect in) {
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiNode *node = s_laid.boxes[i].node;
        if (node->text_key == nullptr || node->kind == MWUI_IMAGE || !stands_in(s_laid.boxes[i].rect, in)) {
            continue;
        }
        const char *text = node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1 : s_page->text(s_page->state, node->text_key);
        if (text != nullptr && strcmp(text, words) == 0) {
            return &s_laid.boxes[i];
        }
    }
    return nullptr;
}

/** Finds the button the options input presses, or nullptr. */
static const MwuiBox *strap_of(void) {
    for (int i = 0; i < s_laid.count; i++) {
        if (s_laid.boxes[i].focusable && s_laid.boxes[i].node->strap) {
            return &s_laid.boxes[i];
        }
    }
    return nullptr;
}

/* ---- the checks ---------------------------------------------------------------------------------------------------------- */

/** Each fighter fills the whole window of the steel, has no picture of a weapon beside it, and its lower inner corner is free. */
static void check_fighters(int fighters) {
    static const MwuiCells windows[] = {{18, 15, 66, 79}, {18, 128, 66, 79}}, corners[] = {{71, 50, 13, 44}, {71, 163, 13, 44}};
    int views = 0;
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiBox *box = &s_laid.boxes[i];
        const bool left = box->rect.x1 < 0.5f * s_laid.w;
        if (box->node->kind == MWUI_VIEWPORT && left) {
            expect(views < fighters && same(box->rect, cells_at(windows[views], MWUI_HOLD_LEFT)), "a fighter fills the window of the steel");
            views++;
        }
        const char *key = box->node->kind == MWUI_IMAGE && box->node->text_key != nullptr ? box->node->text_key : "";
        expect(strcmp(key, "0205") != 0 && strcmp(key, "0206") != 0 && strcmp(key, "0207") != 0, "no weapon stands beside a fighter");
        for (int f = 0; f < fighters && views > f; f++) { /* what comes after the window in the tree is drawn over it */
            const bool over = is_drawn(box) && meets(box->rect, cells_at(corners[f], MWUI_HOLD_LEFT));
            expect(!over, "the corner for the boosts is free");
        }
    }
    expect(views == fighters, "every fighter has a window");
}

/** Nothing takes a press or is drawn under the glass of the map, where the bar was. */
static void check_no_bar(void) {
    const float under = cells_at((MwuiCells){0, 202.6f, 1, 1}, MWUI_HOLD_LEFT).y0;
    const MwuiRect bar = {cells_at((MwuiCells){103, 0, 1, 1}, MWUI_HOLD_LEFT).x0, under, cells_at((MwuiCells){181, 0, 1, 1}, MWUI_HOLD_RIGHT).x0,
                          s_laid.h};
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiBox *box = &s_laid.boxes[i];
        expect(!meets(box->rect, bar) || (!is_drawn(box) && !box->focusable), "there is no bar under the map");
    }
}

/** The strap says what its next press does, beside the keycap, and its steel warms up under the pointer with no flat bar over it. */
static void check_strap(bool out) {
    const MwuiRect strap = cells_at((MwuiCells){7, 101, 73, 21}, MWUI_HOLD_LEFT);
    expect((words_in("LOADOUT", strap) != nullptr) == !out, "with the drawer away the strap says LOADOUT");
    expect((words_in("HIDE", strap) != nullptr) == out, "and with it out the strap says HIDE");
    expect(words_in("PLAYER", strap) == nullptr && words_in("PLAYERS", strap) == nullptr, "it says no player");
    const MwuiBox *press = strap_of();
    expect(press != nullptr && stands_in(press->rect, strap), "the options input presses it");
    if (press == nullptr) {
        return;
    }
    int warm = 0;
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiNode *node = s_laid.boxes[i].node;
        warm += node->kind == MWUI_IMAGE && node->id == press->node->id && node->lights == MWUI_LIGHTS_HIGHLIT;
    }
    expect(press->node->bar != MWUI_BAR_CURSOR && warm == 1, "its own steel lights up in place of a flat bar");
}

/** With the drawer away its edge is the right end of the page, and it is as wide as the one in the picture of the story: 130 pixels at 1080
 * lines with the black margin, and a pixel more or less for the whole texels it is cut on. */
static void check_edge(void) {
    const float end = cells_at((MwuiCells){281, 0, 1, 1}, MWUI_HOLD_RIGHT).x1, middle = cells_at((MwuiCells){230, 0, 1, 1}, MWUI_HOLD_RIGHT).x0;
    float from = s_laid.w, to = 0.0f;
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiBox *box = &s_laid.boxes[i];
        const bool steel = is_drawn(box) && box->node->kind == MWUI_IMAGE && box->rect.y1 - box->rect.y0 > 200.0f * s_laid.cell;
        if (steel && box->rect.x0 > middle) {
            from = fminf(from, box->rect.x0);
            to = fmaxf(to, box->rect.x1);
        }
    }
    expect(fabsf(to - end) <= 1.0f, "the edge ends with the steel and leaves the margin of the left console");
    expect(fabsf(((to - from) / s_laid.cell + 2.0f) * 1080.0f / (float)MWUI_PAGE_ROWS - 130.0f) <= 2.0f, "it is the inner rail joined to the outer trim");
}

/** The drawer has the flight over the words of the stage in its upper window and the list in its lower one, and no light steel shows past it. */
static void check_drawer(void) {
    static const char *const list[] = {"INVENTORY", "LOADOUT", "OPTIONS"};
    const MwuiRect upper = cells_at((MwuiCells){200, 15, 66, 79}, MWUI_HOLD_RIGHT), lower = cells_at((MwuiCells){200, 128, 66, 79}, MWUI_HOLD_RIGHT);
    const float end = cells_at((MwuiCells){281, 0, 1, 1}, MWUI_HOLD_RIGHT).x1;
    const MwuiBox *name = words_in("FIRE TEMPLE", upper), *mode = words_in("BLOODLUST", upper), *goal = words_in("ACQUIRE 6 FRAGS", upper);
    const MwuiBox *flight = nullptr;
    for (int i = 0; i < s_laid.count; i++) {
        const MwuiBox *box = &s_laid.boxes[i];
        flight = box->node->kind == MWUI_VIEWPORT && box->node->window == MWUI_WINDOW_ARENA ? box : flight;
        expect(!is_drawn(box) || box->rect.x1 <= end + 1.0f, "no light steel shows past the drawer");
    }
    expect(flight != nullptr && stands_in(flight->rect, upper) && fabsf(flight->rect.y0 - upper.y0) <= 1.0f, "the flight is at the top of the upper window");
    expect(name != nullptr && mode != nullptr && goal != nullptr, "which says the name, the mode and the goal");
    if (flight != nullptr && name != nullptr && mode != nullptr && goal != nullptr) {
        expect(name->rect.y0 >= flight->rect.y1 - 1.0f && mode->rect.y0 > name->rect.y0 && goal->rect.y0 > mode->rect.y0, "under it, one after the other");
    }
    float above = lower.y0;
    for (size_t i = 0; i < sizeof list / sizeof list[0]; i++) {
        const MwuiBox *row = words_in(list[i], lower);
        expect(row != nullptr && row->focusable && row->rect.y0 >= above - 1.0f, list[i]);
        above = row != nullptr ? row->rect.y1 : above;
    }
}

/** Draws an item of a grid as one box. */
static int draw_one(void *user, int item, MwuiCells at, MwuiNode *out) {
    (void)user, (void)item;
    out[0] = (MwuiNode){.kind = MWUI_FILL, .cells = at};
    return 1;
}

/** The light behind the chosen badge is one round picture and no box in nine parts. */
static void check_round_light(void) {
    static const BadgeGridLook look = {.y = 19, .pitch_x = 28.5f, .pitch_y = 20, .side = 19, .glow = 24, .rows = BADGE_GRID_ROWS};
    static const BadgeGridIds ids = {.first = BADGE_ROW, .left = 6, .right = 7, .up = 8, .down = 9};
    static BadgeGrid grid;
    int round = 0, boxes = 0;
    AwardSlots_FillAll(&grid, 0);
    BadgeGrid_Fit(&grid, grid.columns);
    const MwuiNode page = BadgeGrid_Build(&grid, &look, &ids, 100, 300, nullptr, draw_one, nullptr);
    for (int i = 0; i < page.child_count; i++) {
        const MwuiNode *node = &page.children[i];
        boxes += node->glow > 0.0f;
        round += node->kind == MWUI_IMAGE && node->text_key != nullptr && strcmp(node->text_key, "shade/glow/round") == 0;
    }
    expect(round == 1 && boxes == 0, "the light behind a round badge follows its edge");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    UI_ScreensTrials();
    for (int i = 0; i < 2 * WINDOWS; i++) {
        const float *window = k_windows[i / 2];
        const int fighters = 1 + i % 2;
        TrialDrawer_Shut();
        rest(window, fighters);
        check_fighters(fighters);
        check_no_bar();
        check_strap(false);
        check_edge();
        TrialDrawer_Show();
        rest(window, fighters);
        check_fighters(fighters);
        check_no_bar();
        check_strap(true);
        check_drawer();
        TrialDrawer_Hide();
        rest(window, fighters);
        check_strap(false);
    }
    check_round_light();
    (void)fprintf(stderr, "netherscape_page: %d faults\n", s_faults);
    return s_faults == 0 ? 0 : 1;
}
