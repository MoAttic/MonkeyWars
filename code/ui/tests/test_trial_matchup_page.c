/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The matchup of a Trial in every shape of window: two consoles with the fighters of each side, and between them the arena over
 * ENTER MATCH and not one other word. The real page is built and laid out. The registry and the game are faked.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/trial_matchup.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The shapes of window: the two of the signed pictures, slimmer and wider ones, and odd ones. */
static const float k_windows[][2] = {{1440, 1080}, {1920, 1080}, {640, 480}, {1280, 1024}, {1080, 1920}, {1920, 1200}, {2560, 1080}, {3344, 2074}, {2400, 1080}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

/** The page laid out in a window. */
typedef struct Page {
    const MwuiNode *root;
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count, focus;
    float w, h, cell;
} Page;

static const UI_ScreenDef *s_def;
static TrialMatchup s_matchup;
static int s_status = MOTECH_OK;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    s_def = def;
    return MOTECH_OK;
}
int G_TrialMatchup(TrialMatchup *matchup) {
    *matchup = s_matchup;
    return s_status;
}

/** Fills the sides with so many fighters, the first two of the own side with a number. */
static void meet(int own, int rivals) {
    static const char *const names[MATCHUP_SIDES][MATCHUP_SIDE_MOST] = {
        {"TUROK", "MANTID DRONE", "GUARDIAN", "ADON", "FIREBORN", "BIO", "TEK"},
        {"JUGGERNAUT", "LORD OF THE DEAD", "ELITE GUARD", "WARCLUB", "PUR-LIN", "SCOUT", "RAPTOR"}};
    const int counts[MATCHUP_SIDES] = {own, rivals};
    s_matchup = (TrialMatchup){0};
    for (int side = 0; side < MATCHUP_SIDES; side++) {
        s_matchup.side[side].count = counts[side];
        for (int i = 0; i < MATCHUP_SIDE_MOST; i++) {
            MatchupFighter *fighter = &s_matchup.side[side].fighter[i];
            *fighter = (MatchupFighter){.portrait = 20 + 10 * side + i, .number = side == MATCHUP_OWN && i < 2 ? i + 1 : 0, .bust = true};
            Test_Text(fighter->name, sizeof fighter->name, "%s", names[side][i]);
        }
    }
}

/** Builds the page and lays it out. */
static void lay_out(Page *page, const float window[2]) {
    page->w = window[0];
    page->h = window[1];
    page->focus = 0;
    page->root = s_def->build(s_def->state, &page->focus);
    Test_Check(page->root != nullptr && page->focus == MATCHUP_ID_ENTER, "the page builds with the focus on ENTER MATCH");
    page->cell = mwui_square_cell(page->w, page->h, page->root->square);
    page->count = mwui_layout(page->root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]}, window[1] / 240.0f, page->boxes, MWUI_HIT_MAX_BOXES);
    Test_Check(page->count > 0, "and solves");
}

/** Finds the box of a kind and an id, or nullptr. */
static const MwuiBox *box_of(const Page *page, MwuiKind kind, int id) {
    for (int i = 0; i < page->count; i++) {
        if (page->boxes[i].node->kind == kind && page->boxes[i].node->id == id) {
            return &page->boxes[i];
        }
    }
    return nullptr;
}

/** Finds the box of a label or a picture by its key, or nullptr. */
static const MwuiBox *keyed(const Page *page, MwuiKind kind, const char *key) {
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        if (node->kind == kind && node->text_key != nullptr && strcmp(node->text_key, key) == 0) {
            return &page->boxes[i];
        }
    }
    return nullptr;
}

/** Finds the box around every piece of a picture. */
static MwuiRect around(const Page *page, const char *key) {
    MwuiRect box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < page->count; i++) {
        const MwuiNode *node = page->boxes[i].node;
        const MwuiRect at = page->boxes[i].rect;
        if (node->kind == MWUI_IMAGE && node->text_key != nullptr && strcmp(node->text_key, key) == 0) {
            box = (MwuiRect){fminf(box.x0, at.x0), fminf(box.y0, at.y0), fmaxf(box.x1, at.x1), fmaxf(box.y1, at.y1)};
        }
    }
    return box;
}

static float wide(MwuiRect box) { return box.x1 - box.x0; }
static float high(MwuiRect box) { return box.y1 - box.y0; }

/** Tells whether one box is in another, to a pixel. */
static bool within(MwuiRect a, MwuiRect b) { return a.x0 >= b.x0 - 1.0f && a.y0 >= b.y0 - 1.0f && a.x1 <= b.x1 + 1.0f && a.y1 <= b.y1 + 1.0f; }

/** The pixels the owner signed, at both shapes: the arena, the words of ENTER MATCH and the box of its yellow background in cells. */
static void check_signed_sizes(void) {
    static Page page;
    static const struct {
        float arena_w, arena_h, words_w, row_w, row_h, row_y;
    } want[] = {{474, 316, 431, 99, 18, 137}, {780, 520, 581, 132, 21, 159}};
    meet(2, 2);
    for (int i = 0; i < 2; i++) {
        lay_out(&page, k_windows[i]);
        const MwuiBox *arena = box_of(&page, MWUI_VIEWPORT, TRIALS_ID_VIEW_MATCHUP), *row = box_of(&page, MWUI_BUTTON, MATCHUP_ID_ENTER);
        const MwuiBox *words = keyed(&page, MWUI_LABEL, "=ENTER MATCH");
        Test_Check(arena != nullptr && fabsf(wide(arena->rect) - want[i].arena_w) <= 1.0f && fabsf(high(arena->rect) - want[i].arena_h) <= 1.0f, "the arena has its signed size");
        Test_Check(row != nullptr && fabsf(wide(row->rect) / page.cell - want[i].row_w) <= 0.3f && fabsf(high(row->rect) / page.cell - want[i].row_h) <= 0.3f &&
                       fabsf(row->rect.y0 / page.cell - want[i].row_y) <= 0.3f,
                   "the background of ENTER MATCH has its signed box");
        /* Words that ask for larger letters than fit are as wide as their box less a pixel. */
        Test_Check(words != nullptr && words->node->fits && words->node->letters >= 4.0f && fabsf(wide(words->rect) - 1.0f - want[i].words_w) <= 1.0f, "and its words their signed width");
    }
}

/** The middle has the arena over ENTER MATCH and GO BACK and no other word, and none lies over the steel or runs past it. */
static void check_middle(const Page *page) {
    const float middle = 0.5f * page->w, rail = 8.0f * page->cell; /* the steel is so much slimmer beside the middle */
    const MwuiRect left = around(page, UI_ART_CONSOLE_LEFT), right = around(page, UI_ART_CONSOLE_RIGHT);
    const MwuiBox *arena = box_of(page, MWUI_VIEWPORT, TRIALS_ID_VIEW_MATCHUP), *row = box_of(page, MWUI_BUTTON, MATCHUP_ID_ENTER);
    const MwuiBox *back = box_of(page, MWUI_BUTTON, MATCHUP_ID_GO_BACK), *says = keyed(page, MWUI_LABEL, "=GO BACK");
    MwuiRect game;
    int words = 0, rows = 0;
    Test_Check(fabsf(wide(left) - 100.0f * page->cell) <= 1.5f && fabsf(wide(right) - 100.0f * page->cell) <= 1.5f && fabsf(left.x0 + right.x1 - page->w) <= 2.0f,
               "two whole consoles face each other");
    Test_Check(left.x0 <= 2.0f * page->cell + 1.0f, "at the two edges of the window");
    Test_Check(UI_ArenaViewportRect(TRIALS_ID_VIEW_MATCHUP, true, page->w, page->h, &game) == MOTECH_OK && within(arena->rect, game) && within(game, arena->rect),
               "the arena is where the game draws it");
    Test_Check(arena->node->window == MWUI_WINDOW_ARENA && arena->node->floats, "and nothing behind it is drawn over it");
    Test_Check(back != nullptr && back->focusable && says != nullptr && within(says->rect, back->rect), "GO BACK is a row with its words inside");
    const MwuiRect all[] = {arena->rect, row->rect, back->rect};
    for (int i = 0; i < 3; i++) {
        Test_Check(fabsf(all[i].x0 + all[i].x1 - 2.0f * middle) <= 2.0f, "all stand in the middle");
        Test_Check(all[i].x0 >= left.x1 - rail && all[i].x1 <= right.x0 + rail, "clear of the steel, which is slimmer there");
    }
    Test_Check(row->rect.y0 > arena->rect.y1 && row->rect.y1 < left.y1, "ENTER MATCH stands under the arena and on the page");
    Test_Check(back->rect.y0 >= row->rect.y1 && back->rect.y1 <= (float)MWUI_PAGE_ROWS * page->cell + 0.5f * (page->h - (float)MWUI_PAGE_ROWS * page->cell) - 20.0f * page->cell + 1.0f,
               "and GO BACK under it, on the glass");
    Test_Check(back->node->bar == MWUI_BAR_CURSOR && back->node->bare && !back->node->anywhere, "with the same highlight");
    Test_Check(row->node->bar == MWUI_BAR_CURSOR && row->node->bare && !row->node->round && !row->node->anywhere, "its highlight is the yellow background, and only a press on it counts");
    for (int i = 0; i < page->count; i++) {
        const MwuiBox *box = &page->boxes[i];
        rows += box->focusable;
        const bool between = box->rect.x0 > left.x1 - rail && box->rect.x1 < right.x0 + rail;
        words += box->node->kind == MWUI_LABEL && between && !box->node->waits;
    }
    Test_Check(rows == 2 && words == 2, "no mode and no goal: ENTER MATCH and GO BACK are the only words and the only rows");
}

/** Tells how many faces a window shows, each whole inside it and clear of the others. */
static int faces_in(const Page *page, MwuiRect window, int first_portrait) {
    MwuiRect seen[MATCHUP_SIDE_MOST];
    int count = 0;
    for (int i = 0; i < MATCHUP_SIDE_MOST; i++) {
        char key[8];
        Test_Text(key, sizeof key, "%04d", first_portrait + i);
        const MwuiBox *face = keyed(page, MWUI_IMAGE, key);
        if (face == nullptr) {
            continue;
        }
        Test_Check(within(face->rect, window) && fabsf(wide(face->rect) - high(face->rect)) <= 1.0f, "a face is square and inside the window");
        for (int k = 0; k < count; k++) {
            const bool apart = face->rect.x0 >= seen[k].x1 || face->rect.x1 <= seen[k].x0 || face->rect.y0 >= seen[k].y1 || face->rect.y1 <= seen[k].y0;
            Test_Check(apart, "and lies over no other");
        }
        seen[count++] = face->rect;
    }
    return count;
}

/** Each side stands in its console: the first fighter above, a second one below, and three or more share the window below as faces. */
static void check_sides(const Page *page, int own, int rivals) {
    const int counts[MATCHUP_SIDES] = {own, rivals};
    for (int side = 0; side < MATCHUP_SIDES; side++) {
        const int count = counts[side];
        const MwuiHold hold = side == MATCHUP_OWN ? MWUI_HOLD_LEFT : MWUI_HOLD_RIGHT;
        const float column = side == MATCHUP_OWN ? 18.0f : 200.0f;
        for (int lower = 0; lower < 2; lower++) {
            const int corner = side + 2 * lower, shown = lower ? (count == 2 ? 1 : -1) : 0;
            const MwuiRect window = mwui_square_box((MwuiRect){0, 0, page->w, page->h}, page->root->square, (MwuiCells){column, lower ? 128 : 15, 66, 80}, hold);
            const MwuiBox *view = box_of(page, MWUI_VIEWPORT, MATCHUP_ID_FIGHTER + corner);
            Test_Check((view != nullptr) == (shown >= 0), "a fighter alone in a window has his body there");
            if (view != nullptr) {
                char key[48];
                MwuiRect game;
                const BayView bay = Matchup_FighterView(corner);
                Test_Text(key, sizeof key, "=%s", s_matchup.side[side].fighter[shown].name);
                const MwuiBox *name = keyed(page, MWUI_LABEL, key);
                Test_Check(BayView_Box(&bay, page->w, page->h, &game) == MOTECH_OK && within(view->rect, game) && within(game, view->rect), "where the game draws it");
                Test_Check(name != nullptr && name->node->fits && within(name->rect, window) && name->rect.y0 >= view->rect.y1 - 1.0f, "over his whole name");
            }
            const int faces = lower ? faces_in(page, window, 20 + 10 * side) : 0;
            Test_Check(!lower || faces == (count > 2 ? count - 1 : 0), "and everybody past two has a face below");
        }
    }
    Test_Check((keyed(page, MWUI_LABEL, "=1") != nullptr) && (keyed(page, MWUI_LABEL, "=2") != nullptr) == (own == 2), "the players have their numbers");
}

/** A fighter with no body of the game shows its portrait in the window. */
static void check_no_body(void) {
    static Page page;
    meet(1, 1);
    s_matchup.side[MATCHUP_RIVALS].fighter[0].bust = false;
    lay_out(&page, k_windows[1]);
    Test_Check(box_of(&page, MWUI_VIEWPORT, MATCHUP_ID_FIGHTER + 1) == nullptr && keyed(&page, MWUI_IMAGE, "0030") != nullptr && keyed(&page, MWUI_LABEL, "=JUGGERNAUT") != nullptr,
               "a rival with no body has a portrait and a name");
}

/** A side with nobody or with too many, and a game with no matchup, build no page. */
static void check_refusals(void) {
    static const int wrong[][2] = {{0, 2}, {2, 0}, {1, MATCHUP_SIDE_MOST + 1}, {-1, 1}};
    int focus = 0;
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        meet(wrong[i][0], wrong[i][1]);
        Test_Check(s_def->build(s_def->state, &focus) == nullptr, "a side that cannot be shown is refused");
    }
    meet(1, 1);
    s_status = MOTECH_ERR_NOT_FOUND;
    Test_Check(s_def->build(s_def->state, &focus) == nullptr, "and so is no matchup");
    s_status = MOTECH_OK;
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    static Page page;
    UI_ScreensMatchup();
    Test_Check(s_def != nullptr && s_def->owner == TRIALS_OWNER_MATCHUP, "the matchup registers");
    check_signed_sizes();
    for (int i = 0; i < WINDOWS; i++) {
        for (int own = 1; own <= 3; own++) {
            for (int rivals = 1; rivals <= MATCHUP_SIDE_MOST; rivals++) {
                meet(own, rivals);
                lay_out(&page, k_windows[i]);
                check_middle(&page);
                check_sides(&page, own, rivals);
            }
        }
    }
    check_no_body();
    check_refusals();
    puts("trial_matchup_page: ok");
    return 0;
}
