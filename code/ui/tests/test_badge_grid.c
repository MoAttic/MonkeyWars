/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sideways grid of the awards: the ring never ends left and right, up and down stop at the edges, a shift slides without a jump,
 * and awards fill the sockets of the medals that are not earned as pack characters fill character select. */
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "ui/screens/award_slots.h"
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

/** Every medal has its own socket, awards take the free ones in order, and the rest makes new columns. */
static void slots(void) {
    static BadgeGrid grid;
    bool held[MEDALS] = {false};
    AwardSlots_Fill(&grid, held, 0);
    Test_Check(grid.columns == 6 && item_at(&grid, 0, 0) == 0 && item_at(&grid, 5, 7) == 47 && item_at(&grid, 2, 8) == 48 &&
                   item_at(&grid, 3, 8) == 49 && item_at(&grid, 0, 8) == BADGE_GRID_NONE,
               "the 50 sockets stand as on the cartridge");
    AwardSlots_Fill(&grid, held, 3);
    Test_Check(item_at(&grid, 0, 0) == MEDALS && item_at(&grid, 1, 0) == MEDALS + 1 && item_at(&grid, 2, 0) == MEDALS + 2 &&
                   item_at(&grid, 3, 0) == 3,
               "awards fill from the top left");
    held[0] = held[2] = true;
    AwardSlots_Fill(&grid, held, 3);
    Test_Check(item_at(&grid, 0, 0) == 0 && item_at(&grid, 1, 0) == MEDALS && item_at(&grid, 2, 0) == 2 &&
                   item_at(&grid, 3, 0) == MEDALS + 1 && item_at(&grid, 4, 0) == MEDALS + 2 && item_at(&grid, 5, 0) == 5,
               "an earned medal takes its own place and the awards move on in order");
    memset(held, true, sizeof held);
    AwardSlots_Fill(&grid, held, 9);
    Test_Check(grid.columns == 8 && item_at(&grid, 5, 0) == 5 && item_at(&grid, 6, 0) == MEDALS && item_at(&grid, 6, 7) == MEDALS + 7 &&
                   item_at(&grid, 7, 0) == MEDALS + 8 && item_at(&grid, 7, 1) == BADGE_GRID_NONE,
               "with every medal earned the awards make columns of their own");
    AwardSlots_Fill(&grid, held, AWARD_SLOTS_AWARDS + 5);
    Test_Check(grid.columns == BADGE_GRID_COLUMNS && item_at(&grid, BADGE_GRID_COLUMNS - 1, 7) == MEDALS + AWARD_SLOTS_AWARDS - 1,
               "the last place holds the last award");
}

/** The cursor goes round left and right and stops at the top and the bottom. */
static void moves(void) {
    static BadgeGrid grid;
    const bool held[MEDALS] = {false};
    AwardSlots_Fill(&grid, held, 0);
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
    bool held[MEDALS];
    memset(held, true, sizeof held);
    AwardSlots_Fill(&grid, held, 16); /* eight columns */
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
    Test_Check(BadgeGrid_Page(&grid, -1) && BadgeGrid_Under(&grid) == MEDALS + 8, "the previous page goes past the seam");

    /* At the edge of the glass a direction shifts by one column. */
    AwardSlots_Fill(&grid, held, 16);
    grid.column = grid.row = 0;
    grid.shift = grid_shift_rest();
    BadgeGrid_Fit(&grid, 5);
    for (int i = 0; i < 4; i++) {
        (void)BadgeGrid_Move(&grid, 1, 0);
    }
    Test_Check(grid.shift.to == 0.0f && BadgeGrid_Move(&grid, 1, 0) && grid.shift.to == 1.0f, "the sixth column slides in");
    (void)BadgeGrid_Fit(&grid, 3);
    Test_Check(grid.shift.to == 3.0f && !grid_shift_take_sound(&grid.shift), "a narrower glass keeps the cursor in view, unheard");
    Test_Check(BadgeGrid_WayTo(&grid, 3) == 0 && BadgeGrid_WayTo(&grid, MEDALS) == 1 && BadgeGrid_WayTo(&grid, 1) == -1 &&
                   BadgeGrid_WayTo(&grid, 999) == 0 && BadgeGrid_WayTo(&grid, BADGE_GRID_NONE) == 0,
               "an item out of view lies on the side of the shorter way");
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
    static const BadgeGridLook look = {.y = 20, .pitch_x = 30, .pitch_y = 20, .side = 19, .rows = 9};
    static const BadgeGridIds ids = {.first = 1000, .left = 6, .right = 7, .up = 8, .down = 9};
    static BadgeGrid grid;
    bool held[MEDALS];
    memset(held, true, sizeof held);
    AwardSlots_Fill(&grid, held, 16);
    Test_Check(BadgeGrid_Room(&look, 169) == 6 && BadgeGrid_Room(&look, 168) == 5 && BadgeGrid_Room(&look, 1) == 1,
               "the room counts whole columns");
    BadgeGrid_Fit(&grid, 5);
    (void)BadgeGrid_Page(&grid, 1);
    (void)BadgeGrid_Step(&grid, GRID_SHIFT_SECONDS / 3);
    const MwuiNode page = BadgeGrid_Build(&grid, &look, &ids, 100, 150, draw_one, nullptr);
    int seen[200] = {0}, ways = 0, gold = 0, drawn = 0;
    for (int i = 0; i < page.child_count; i++) {
        const MwuiNode *node = &page.children[i];
        gold += node->gold;
        drawn += node->kind == MWUI_FILL && !node->gold;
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
    Test_Check(badges == 6 * 8 + 2 && ways == 4 && gold == 8, "six columns are in view while the grid slides, with one cursor");
    Test_Check(drawn > badges && drawn <= badges + 2 * 9, "the next column on each side is drawn and has no buttons");
    Test_Check(page.child_count < BADGE_GRID_NODES, "the nodes have room");

    BadgeGrid_Fit(&grid, grid.columns);
    const MwuiNode whole = BadgeGrid_Build(&grid, &look, &ids, 100, 300, draw_one, nullptr);
    int pictures = 0, buttons = 0;
    for (int i = 0; i < whole.child_count; i++) {
        pictures += whole.children[i].kind == MWUI_FILL && !whole.children[i].gold;
        buttons += whole.children[i].kind == MWUI_BUTTON && whole.children[i].id >= 1000;
        Test_Check(whole.children[i].cut == 0, "a grid that fits is not cut");
    }
    Test_Check(pictures == MEDALS + 16 && buttons == pictures, "and shows every badge once");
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
    return 0;
}
