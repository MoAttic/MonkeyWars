/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sideways grid of the awards: the ring never ends left and right, up and down stop at the edges, and a shift slides without a
 * jump. Awards fill the last row beside the medals and stand in columns of their own after them. They come from behind the right
 * steel and go back there, and every badge turns once with them. */
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "ui/screens/award_slots.h"
#include "ui/screens/award_turn.h"
#include "ui/screens/badge_grid.h"

enum { MEDALS = AWARD_SLOTS_MEDALS };

/**
 * Finds the item on a place.
 * @param grid The grid.
 * @param column The column.
 * @param row The row.
 * @return The item, or BADGE_GRID_NONE.
 */
static int item_at(const BadgeGrid *grid, int column, int row) {
    return BadgeGrid_At(grid, column, row);
}

/** The classic page has the 50 sockets of the cartridge. Beside the awards the last two medals stand at the left end of their row, the
 * awards fill the rest of it and the columns after it, and no award takes the place of a medal. */
static void slots(void) {
    static BadgeGrid grid;
    AwardSlots_FillClassic(&grid);
    Test_Check(grid.columns == 6 && item_at(&grid, 0, 0) == 0 && item_at(&grid, 5, 7) == 47 && item_at(&grid, 2, 8) == 48 &&
                   item_at(&grid, 3, 8) == 49 && item_at(&grid, 0, 8) == BADGE_GRID_NONE && item_at(&grid, 4, 8) == BADGE_GRID_NONE,
               "the 50 sockets stand as on the cartridge");
    AwardSlots_FillAll(&grid, 3);
    Test_Check(grid.columns == 6 && item_at(&grid, 0, 8) == 48 && item_at(&grid, 1, 8) == 49 && item_at(&grid, 2, 8) == MEDALS &&
                   item_at(&grid, 4, 8) == MEDALS + 2 && item_at(&grid, 5, 8) == BADGE_GRID_NONE,
               "the first awards stand beside the last medals");
    AwardSlots_FillAll(&grid, 14);
    for (int medal = 0; medal < MEDALS; medal++) {
        const AwardSlot at = AwardSlots_Medal(medal);
        Test_Check(item_at(&grid, at.column, at.row) == medal && at.row == AwardSlots_Own(medal).row, "a medal keeps its row");
    }
    Test_Check(grid.columns == 8 && item_at(&grid, 5, 8) == MEDALS + 3 && item_at(&grid, 6, 0) == MEDALS + 4 &&
                   item_at(&grid, 6, 8) == MEDALS + 12 && item_at(&grid, 7, 0) == MEDALS + 13 && item_at(&grid, 7, 1) == BADGE_GRID_NONE,
               "the others make columns of nine rows");
    AwardSlots_FillAll(&grid, AWARD_SLOTS_AWARDS + 5);
    Test_Check(grid.columns == BADGE_GRID_COLUMNS && item_at(&grid, BADGE_GRID_COLUMNS - 1, 8) == MEDALS + AWARD_SLOTS_AWARDS - 1,
               "the last place holds the last award");
    Test_Check(AwardSlots_Nearest((AwardSlot){6, 2}) == 17 && AwardSlots_Nearest((AwardSlot){9, 8}) == 47 &&
                   AwardSlots_Nearest((AwardSlot){2, 8}) == 44,
               "every award has a medal beside it or above it");
}

/** The cursor goes round left and right and stops at the top and the bottom. */
static void moves(void) {
    static BadgeGrid grid;
    AwardSlots_FillClassic(&grid);
    BadgeGrid_Fit(&grid, 6);
    Test_Check(BadgeGrid_Under(&grid) == 0 && !BadgeGrid_Scrolls(&grid), "the grid fits and opens on its first place");
    Test_Check(!BadgeGrid_Move(&grid, 0, -1) && BadgeGrid_Under(&grid) == 0, "up stops at the top edge");
    Test_Check(BadgeGrid_Move(&grid, -1, 0) && BadgeGrid_Under(&grid) == 5, "left of the first column is the last one");
    Test_Check(BadgeGrid_Move(&grid, 1, 0) && BadgeGrid_Under(&grid) == 0, "and right leads back");
    for (int i = 0; i < 7; i++) {
        Test_Check(BadgeGrid_Move(&grid, 0, 1), "down goes on");
    }
    Test_Check(BadgeGrid_Under(&grid) == 42 && !BadgeGrid_Move(&grid, 0, 1) && BadgeGrid_Under(&grid) == 42, "down stops at the foot");
    Test_Check(BadgeGrid_Select(&grid, 48) && BadgeGrid_Move(&grid, -1, 0) && BadgeGrid_Under(&grid) == 43,
               "beside the two places of the last row the cursor takes the nearest one");
    Test_Check(!BadgeGrid_Select(&grid, 999) && !BadgeGrid_Select(&grid, BADGE_GRID_NONE) && BadgeGrid_Under(&grid) == 43,
               "an item that is not there leaves the cursor");
    Test_Check(!BadgeGrid_Page(&grid, 1), "a grid that fits does not shift");

    static BadgeGrid empty;
    BadgeGrid_Clear(&empty);
    BadgeGrid_Fit(&empty, 4);
    Test_Check(BadgeGrid_Under(&empty) == BADGE_GRID_NONE && !BadgeGrid_Move(&empty, 1, 0) && !BadgeGrid_Move(&empty, 0, 1) &&
                   !BadgeGrid_Page(&empty, 1),
               "an empty grid has no cursor");
}

/** The previous and the next page shift by a column for ever, and the cursor keeps its place on the glass. */
static void pages(void) {
    static BadgeGrid grid;
    AwardSlots_FillAll(&grid, 16); /* eight columns */
    BadgeGrid_Fit(&grid, 5);
    Test_Check(BadgeGrid_Scrolls(&grid) && BadgeGrid_Page(&grid, 1) && BadgeGrid_Under(&grid) == 1, "the next page brings the next column");
    const float started = grid_shift_at(&grid.shift);
    Test_Check(started == 0.0f && BadgeGrid_Step(&grid, GRID_SHIFT_SECONDS / 2) && grid_shift_at(&grid.shift) > 0.8f &&
                   grid_shift_at(&grid.shift) < 1.0f,
               "a shift starts where it stands, fast");
    const float before = grid_shift_at(&grid.shift);
    Test_Check(BadgeGrid_Page(&grid, 1) && fabsf(grid_shift_at(&grid.shift) - before) < 1e-5f, "a second shift does not jump");
    (void)BadgeGrid_Step(&grid, 1.0);
    Test_Check(grid_shift_at(&grid.shift) == 2.0f && !BadgeGrid_Step(&grid, 1.0), "and lands two columns on");
    for (int i = 0; i < 6; i++) {
        Test_Check(BadgeGrid_Page(&grid, 1), "the ring goes on");
    }
    Test_Check(BadgeGrid_Under(&grid) == 0, "eight shifts are one round");
    Test_Check(BadgeGrid_Page(&grid, -1) && BadgeGrid_Under(&grid) == MEDALS + 13, "the previous page goes past the seam");

    /* At the edge of the glass a direction shifts by one column. */
    AwardSlots_FillAll(&grid, 16);
    grid.column = grid.row = 0;
    grid.shift = grid_shift_rest();
    BadgeGrid_Fit(&grid, 5);
    for (int i = 0; i < 4; i++) {
        (void)BadgeGrid_Move(&grid, 1, 0);
    }
    Test_Check(grid.shift.to == 0.0f && BadgeGrid_Move(&grid, 1, 0) && grid.shift.to == 1.0f, "the sixth column slides in");
    (void)BadgeGrid_Fit(&grid, 3);
    Test_Check(grid.shift.to == 3.0f && !grid_shift_take_sound(&grid.shift), "a narrower glass keeps the cursor in view, unheard");
    Test_Check(BadgeGrid_WayTo(&grid, 3) == 0 && BadgeGrid_WayTo(&grid, MEDALS + 4) == 1 && BadgeGrid_WayTo(&grid, 1) == -1 &&
                   BadgeGrid_WayTo(&grid, 999) == 0 && BadgeGrid_WayTo(&grid, BADGE_GRID_NONE) == 0,
               "an item out of view lies on the side of the shorter way");
    Test_Check(BadgeGrid_Point(&grid, 1) && BadgeGrid_Under(&grid) == 1 && grid.shift.to == 3.0f && !BadgeGrid_Point(&grid, 999) &&
                   BadgeGrid_Under(&grid) == 1,
               "the cursor can be put out of view with no shift");
}

/**
 * Draws an item as one box.
 * @param user Unused.
 * @param item The item.
 * @param at The box around the badge.
 * @param out Receives the nodes.
 * @return One node.
 */
static int draw_one(void *user, int item, MwuiCells at, MwuiNode *out) {
    (void)user;
    (void)item;
    out[0] = (MwuiNode){.kind = MWUI_FILL, .cells = at};
    return 1;
}

/** The nodes: one button for each badge in view, each once, and the four ways off a badge with no area. */
static void nodes(void) {
    static const BadgeGridLook look = {.y = 20, .pitch_x = 30, .pitch_y = 20, .side = 19, .glow = 24, .rows = 9};
    static const BadgeGridIds ids = {.first = 1000, .left = 6, .right = 7, .up = 8, .down = 9};
    static BadgeGrid grid;
    AwardSlots_FillAll(&grid, 16);
    Test_Check(BadgeGrid_Room(&look, 169) == 6 && BadgeGrid_Room(&look, 168) == 5 && BadgeGrid_Room(&look, 1) == 1,
               "the room counts whole columns");
    BadgeGrid_Fit(&grid, 5);
    (void)BadgeGrid_Page(&grid, 1);
    (void)BadgeGrid_Step(&grid, GRID_SHIFT_SECONDS / 3);
    const MwuiNode page = BadgeGrid_Build(&grid, &look, &ids, 100, 150, nullptr, draw_one, nullptr);
    int seen[200] = {0}, ways = 0, lights = 0, lines = 0, drawn = 0;
    for (int i = 0; i < page.child_count; i++) {
        const MwuiNode *node = &page.children[i];
        lines += node->gold;
        const bool round = node->kind == MWUI_IMAGE && node->text_key != nullptr && strcmp(node->text_key, "shade/glow/round") == 0;
        const MwuiCells light = node->cells;
        if (round) {
            const MwuiCells badge = page.children[i + 1].cells;
            Test_Check(light.w == look.glow && light.h == look.glow && node->cut == 1 && node->lights == MWUI_LIGHTS_ALWAYS, "the light has the side the page gives it");
            Test_Check(light.x + 0.5f * light.w == badge.x + 0.5f * badge.w && light.y + 0.5f * light.h == badge.y + 0.5f * badge.h, "and one middle with its badge");
        }
        lights += round;
        Test_Check(!(node->glow > 0.0f), "no light is a box with corners");
        drawn += node->kind == MWUI_FILL && !(node->glow > 0.0f);
        Test_Check(node->kind != MWUI_FILL || node->cut == 1, "a grid that scrolls is cut at the edges of the page");
        if (node->kind == MWUI_BUTTON && node->id >= 1000) {
            seen[node->id - 1000]++;
            Test_Check(node->step != nullptr && node->step->left == 6 && node->step->down == 9, "a badge knows its ways");
        } else if (node->kind == MWUI_BUTTON) {
            ways += node->cells.w == 0.0f && node->cells.h == 0.0f;
        }
    }
    int badges = 0;
    for (size_t i = 0; i < sizeof seen / sizeof seen[0]; i++) {
        Test_Check(seen[i] <= 1, "no badge stands twice");
        badges += seen[i];
    }
    Test_Check(badges == 6 * 9 && ways == 4, "six columns are in view while the grid slides");
    Test_Check(lights == 1 && lines == 0, "the badge under the cursor has a round light behind it and no line round it");
    Test_Check(drawn > badges && drawn <= badges + 2 * 9, "the next column on each side is drawn and has no buttons");
    Test_Check(page.child_count < BADGE_GRID_NODES, "the nodes have room");

    BadgeGrid_Fit(&grid, grid.columns);
    const MwuiNode whole = BadgeGrid_Build(&grid, &look, &ids, 100, 300, nullptr, draw_one, nullptr);
    int pictures = 0, buttons = 0;
    for (int i = 0; i < whole.child_count; i++) {
        pictures += whole.children[i].kind == MWUI_FILL && !(whole.children[i].glow > 0.0f);
        buttons += whole.children[i].kind == MWUI_BUTTON && whole.children[i].id >= 1000;
        Test_Check(whole.children[i].cut == 0, "a grid that fits is not cut");
    }
    Test_Check(pictures == MEDALS + 16 && buttons == pictures, "and shows every badge once");
}

/** The layout of the page and the glass of a 16:9 and of a 4:3 window, between steel that is seen from 8 cells past each end. */
static const BadgeGridLook k_page = {.y = 19, .pitch_x = 28.5f, .pitch_y = 20, .side = 19, .rows = 9};
static const BadgeGridIds k_page_ids = {.first = 1000, .left = 6, .right = 7, .up = 8, .down = 9};
static constexpr float GLASS_LEFT = 100.0f, GLASS_WIDE = 272.0f, GLASS_NARROW = 174.0f, SEEN_STEEL = 8.0f;

enum { AWARDS = 40, STEPS = 20 };

/** Where the badges of a build stand, and how often each is drawn. */
typedef struct Noted {
    float x[MEDALS + AWARDS]; /* of the first picture of an item, which is the one that stays */
    int count[MEDALS + AWARDS];
    float last_x[MEDALS + AWARDS]; /* of its last picture */
    int buttons;                   /* of the awards */
} Noted;

/** Notes where an item stands. */
static int draw_noted(void *user, int item, MwuiCells at, MwuiNode *out) {
    Noted *noted = user;
    if (noted->count[item]++ == 0) {
        noted->x[item] = at.x;
    }
    noted->last_x[item] = at.x;
    out[0] = (MwuiNode){.kind = MWUI_FILL, .cells = at};
    return 1;
}

/** The two grids of a page on a glass. */
typedef struct Fixture {
    BadgeGrid alone, all;
    float width;
} Fixture;

/** Lays out the page with some awards. */
static void lay(Fixture *page, float width, int awards) {
    *page = (Fixture){.width = width, .alone.shift = grid_shift_rest(), .all.shift = grid_shift_rest()};
    AwardSlots_FillClassic(&page->alone);
    AwardSlots_FillAll(&page->all, awards);
    BadgeGrid_Fit(&page->alone, BadgeGrid_Room(&k_page, width));
    BadgeGrid_Fit(&page->all, BadgeGrid_Room(&k_page, width));
}

/** Builds the page as far open as this. */
static Noted build_fold(const Fixture *page, float open) {
    const BadgeGridFold fold = {.alone = &page->alone, .open = open};
    bool pressed[MEDALS + AWARDS] = {false};
    Noted noted = {0};
    const MwuiNode built = BadgeGrid_Build(&page->all, &k_page, &k_page_ids, GLASS_LEFT, page->width, &fold, draw_noted, &noted);
    for (int i = 0; i < built.child_count; i++) {
        const MwuiNode *node = &built.children[i];
        Test_Check(node->kind != MWUI_FILL || node->cut == (open < 1.0f || BadgeGrid_Scrolls(&page->all)), "what slides is cut at the edges");
        if (node->kind == MWUI_BUTTON && node->id >= 1000) {
            Test_Check(!pressed[node->id - 1000], "a badge has one button");
            pressed[node->id - 1000] = true;
            noted.buttons += node->id >= 1000 + MEDALS;
        }
    }
    return noted;
}

/** Finds where a medal stands on the classic page. */
static float classic_x(float width, int medal) {
    return GLASS_LEFT + 0.5f * (width - 6.0f * 28.5f + 9.5f) + 28.5f * (float)AwardSlots_Own(medal).column;
}

/** On both glasses the medals go from the middle to the left end, the last two of them along their row, and every award comes from
 * behind the right steel. No step jumps, and the way back is the same one. */
static void folds(void) {
    static const float widths[] = {GLASS_WIDE, GLASS_NARROW};
    static const int awards[] = {3, 4, 22};
    static Fixture page;
    for (int test = 0; test < 6; test++) {
        const float width = widths[test % 2], right = GLASS_LEFT + width;
        const int count = awards[test / 2];
        lay(&page, width, count);
        Noted before = build_fold(&page, 0.0f);
        Test_Check(before.buttons == 0, "shut, no award takes a press");
        for (int item = 0; item < MEDALS + count; item++) {
            const bool medal = item < MEDALS;
            Test_Check(!medal || fabsf(before.x[item] - classic_x(width, item)) < 0.01f, "shut, the medals stand as they do alone");
            Test_Check(medal || before.count[item] == 0 || before.x[item] >= right + SEEN_STEEL, "and every award is all behind the right steel");
        }
        for (int step = 1; step <= STEPS; step++) {
            const Noted now = build_fold(&page, (float)step / (float)STEPS);
            for (int item = 0; item < MEDALS + count; item++) {
                const float moved = before.x[item] - now.x[item], most = (width + 4.0f * 28.5f) / (float)STEPS;
                Test_Check(before.count[item] == 0 || now.count[item] == 0 || (moved > -0.001f && moved <= most), "all go left bit by bit");
                Test_Check(item < MEDALS || step == STEPS || now.count[item] == 0 || now.x[item] > GLASS_LEFT + 28.5f,
                           "no award comes from the left");
            }
            for (int item = MEDALS + 1; item < MEDALS + 4 && item < MEDALS + count; item++) {
                Test_Check(fabsf(now.x[item] - now.x[item - 1] - 28.5f) < 0.01f, "the awards of a row keep their distance");
            }
            before = now;
        }
        for (int item = 0; item < MEDALS + count; item++) {
            const AwardSlot at = item < MEDALS ? AwardSlots_Medal(item) : AwardSlots_Award(item - MEDALS);
            Test_Check(at.column > 6 || before.count[item] == 0 || fabsf(before.x[item] - GLASS_LEFT - 28.5f * (float)at.column) < 0.01f,
                       "open, the first column stands at the left end of the glass");
        }
        Test_Check(before.count[0] == 1 && before.count[49] == 1 && before.count[MEDALS] == 1 && before.buttons >= (count < 4 ? count : 4),
                   "with the awards of the last row in view");
    }
}

/** A grid that was scrolled shuts as one that was not: what is on the glass goes off to the right, each medal comes to its classic place,
 * and none passes another. */
static void scrolled(void) {
    static Fixture page;
    const float right = GLASS_LEFT + GLASS_NARROW;
    for (int shift = 1; shift < 10; shift++) {
        lay(&page, GLASS_NARROW, AWARDS); /* ten columns */
        (void)BadgeGrid_Page(&page.all, shift);
        BadgeGrid_Settle(&page.all);
        Noted rest = build_fold(&page, 1.0f), before = build_fold(&page, 0.999999f);
        for (int item = 0; item < MEDALS + AWARDS; item++) {
            const bool seen = rest.count[item] > 0 && rest.last_x[item] > GLASS_LEFT - 19.0f && rest.last_x[item] < right;
            Test_Check(!seen || fabsf(rest.last_x[item] - before.last_x[item]) < 0.01f, "nothing on the glass jumps as it leaves");
        }
        for (int step = STEPS - 1; step >= 0; step--) {
            const Noted now = build_fold(&page, (float)step / (float)STEPS);
            for (int item = 0; item < MEDALS + AWARDS; item++) {
                Test_Check(now.count[item] == before.count[item] && (now.count[item] == 0 || now.last_x[item] > before.last_x[item] - 0.001f),
                           "all go right");
                const int row = item < MEDALS ? 0 : AwardSlots_Award(item - MEDALS).row;
                const int beside = row == AWARD_SLOTS_FULL_ROWS ? MEDALS - 1 : AWARD_SLOTS_COLUMNS * (row + 1) - 1;
                Test_Check(item < MEDALS || now.count[item] == 0 || now.x[item] > now.x[beside], "no award passes the medals of its row");
            }
            before = now;
        }
        for (int item = 0; item < MEDALS + AWARDS; item++) {
            const bool medal = item < MEDALS;
            Test_Check(!medal || fabsf(before.x[item] - classic_x(GLASS_NARROW, item)) < 0.01f, "each medal ends in its classic place");
            Test_Check(before.count[item] < (medal ? 2 : 1) || before.last_x[item] >= right + SEEN_STEEL, "and all else behind the right steel");
        }
    }
}

/** A badge turns once, as far as the slide has come: flat at both ends, one way in and the same way back. */
static void turns(void) {
    GridShift fold = grid_shift_rest();
    float before = 0.0f;
    Test_Check(!award_turns(0.0f) && !award_turns(1.0f) && award_turn_angle(0.0f) == 0.0f && award_turn_angle(1.0f) == 0.0f,
               "a badge in its place is flat");
    grid_shift_slide(&fold, 1, AWARD_FOLD_SECONDS);
    for (int tick = 1; tick < 24; tick++) {
        (void)grid_shift_step(&fold, AWARD_FOLD_SECONDS / 24.0);
        const float angle = award_turn_angle(grid_shift_at(&fold));
        Test_Check(award_turns(grid_shift_at(&fold)) && angle > before && angle < 360.0f, "it turns one way for the whole slide");
        before = angle;
    }
    Test_Check(before > 359.0f, "all the way round");
    (void)grid_shift_step(&fold, AWARD_FOLD_SECONDS / 12.0);
    Test_Check(!award_turns(grid_shift_at(&fold)), "and stands when the slide does");
}

/**
 * Runs the cases.
 * @return 0.
 */
int main(void) {
    slots();
    moves();
    pages();
    nodes();
    folds();
    scrolled();
    turns();
    return 0;
}
