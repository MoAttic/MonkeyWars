/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sideways grid of the awards: the ring never ends left and right, up and down stop at the edges, a shift slides without a jump,
 * and awards stand in columns of their own after the medals. Those columns fold away and come back, and every badge turns once. */
#include <math.h>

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

/** Every medal has its own socket, and no award takes it: the awards make columns of their own. */
static void slots(void) {
    static BadgeGrid grid;
    AwardSlots_Fill(&grid, 0);
    Test_Check(grid.columns == 6 && item_at(&grid, 0, 0) == 0 && item_at(&grid, 5, 7) == 47 && item_at(&grid, 2, 8) == 48 &&
                   item_at(&grid, 3, 8) == 49 && item_at(&grid, 0, 8) == BADGE_GRID_NONE,
               "the 50 sockets stand as on the cartridge");
    AwardSlots_Fill(&grid, 9);
    for (int medal = 0; medal < MEDALS; medal++) {
        const AwardSlot own = AwardSlots_Own(medal);
        Test_Check(item_at(&grid, own.column, own.row) == medal, "no award stands in the place of a medal");
    }
    Test_Check(grid.columns == 8 && item_at(&grid, 6, 0) == MEDALS && item_at(&grid, 6, 7) == MEDALS + 7 &&
                   item_at(&grid, 6, 8) == BADGE_GRID_NONE && item_at(&grid, 7, 0) == MEDALS + 8 &&
                   item_at(&grid, 7, 1) == BADGE_GRID_NONE,
               "the awards make columns of their own");
    AwardSlots_Fill(&grid, AWARD_SLOTS_AWARDS + 5);
    Test_Check(grid.columns == BADGE_GRID_COLUMNS && item_at(&grid, BADGE_GRID_COLUMNS - 1, 7) == MEDALS + AWARD_SLOTS_AWARDS - 1,
               "the last place holds the last award");
}

/** The cursor goes round left and right and stops at the top and the bottom. */
static void moves(void) {
    static BadgeGrid grid;
    AwardSlots_Fill(&grid, 0);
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
    AwardSlots_Fill(&grid, 16); /* eight columns */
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
    AwardSlots_Fill(&grid, 16);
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
    static const BadgeGridLook look = {.y = 20, .pitch_x = 30, .pitch_y = 20, .side = 19, .glow = 3, .rows = 9};
    static const BadgeGridIds ids = {.first = 1000, .left = 6, .right = 7, .up = 8, .down = 9};
    static BadgeGrid grid;
    AwardSlots_Fill(&grid, 16);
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
        lights += node->glow > 0.0f && node->lights == MWUI_LIGHTS_ALWAYS && node->cells.w == look.side && page.children[i + 1].cells.x == node->cells.x;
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
    Test_Check(badges == 6 * 8 + 2 && ways == 4, "six columns are in view while the grid slides");
    Test_Check(lights == 1 && lines == 0, "the badge under the cursor has a soft light behind it and no line round it");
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

/** The layout of the page and a glass of a wide and of a 4:3 window. */
static const BadgeGridLook k_page = {.y = 19, .pitch_x = 28.5f, .pitch_y = 20, .side = 19, .rows = 9};
static const BadgeGridIds k_page_ids = {.first = 1000, .left = 6, .right = 7, .up = 8, .down = 9};
static constexpr float GLASS_LEFT = 100.0f, GLASS_WIDE = 272.0f, GLASS_NARROW = 174.0f;

/** Where the pictures of the page stand. */
static float s_x[MEDALS + 4];

/** Notes where an item stands, the one on the glass for an item that stands twice. */
static int draw_noted(void *user, int item, MwuiCells at, MwuiNode *out) {
    const float right = *(const float *)user;
    if (s_x[item] == 0.0f || (at.x >= GLASS_LEFT && at.x < right)) {
        s_x[item] = at.x;
    }
    out[0] = (MwuiNode){.kind = MWUI_FILL, .cells = at};
    return 1;
}

/** Builds the page as far open as this, and counts the buttons of the awards. */
static int build_fold(const BadgeGrid *grid, float width, float open) {
    const BadgeGridFold fold = {.kept = AWARD_SLOTS_COLUMNS, .open = open};
    float right = GLASS_LEFT + width;
    for (int i = 0; i < MEDALS + 4; i++) {
        s_x[i] = 0.0f;
    }
    const MwuiNode page = BadgeGrid_Build(grid, &k_page, &k_page_ids, GLASS_LEFT, width, &fold, draw_noted, &right);
    int buttons = 0;
    for (int i = 0; i < page.child_count; i++) {
        const MwuiNode *node = &page.children[i];
        buttons += node->kind == MWUI_BUTTON && node->id >= 1000 + MEDALS;
        Test_Check(node->kind != MWUI_FILL || node->cut == (open < 1.0f || BadgeGrid_Scrolls(grid)), "what slides is cut at the edges");
    }
    return buttons;
}

/** On a wide glass the medals start in the middle and move half a column to the left, and the awards come from behind the right
 * steel to the place beside them. No step jumps. */
static void folds(void) {
    static BadgeGrid grid;
    const float alone = GLASS_LEFT + 0.5f * (GLASS_WIDE - 6.0f * 28.5f + 9.5f);
    float before_medal = alone, before_award = GLASS_LEFT + GLASS_WIDE;
    AwardSlots_Fill(&grid, 4);
    BadgeGrid_Fit(&grid, BadgeGrid_Room(&k_page, GLASS_WIDE));
    Test_Check(!BadgeGrid_Scrolls(&grid) && !BadgeGrid_Bring(&grid, AWARD_SLOTS_COLUMNS, AWARD_FOLD_SECONDS), "seven columns fit");
    Test_Check(build_fold(&grid, GLASS_WIDE, 0.0f) == 0 && fabsf(s_x[0] - alone) < 0.01f && fabsf(s_x[MEDALS] - before_award) < 0.01f,
               "shut, the medals stand as they do alone and the awards are off the glass with nothing to press");
    for (int step = 1; step <= 10; step++) {
        (void)build_fold(&grid, GLASS_WIDE, 0.1f * (float)step);
        Test_Check(s_x[0] < before_medal && before_medal - s_x[0] < 2.0f, "the medals move left bit by bit");
        Test_Check(s_x[MEDALS] < before_award && before_award - s_x[MEDALS] < 10.0f, "and the awards come in");
        Test_Check(fabsf(s_x[5] - s_x[0] - 5.0f * 28.5f) < 0.01f, "the medals keep their distance");
        before_medal = s_x[0];
        before_award = s_x[MEDALS];
    }
    Test_Check(build_fold(&grid, GLASS_WIDE, 1.0f) == 4 && fabsf(alone - s_x[0] - 0.5f * 28.5f) < 0.01f &&
                   fabsf(s_x[MEDALS] - s_x[5] - 28.5f) < 0.01f,
               "open, the medals stand half a column to the left with the awards beside them");
}

/** A narrow glass has room for six columns, so the ring shifts by one: from the right when the cursor stays in view that way. Home,
 * the medals stand alone again. */
static void brings(void) {
    static BadgeGrid grid;
    for (int column = 0; column < AWARD_SLOTS_COLUMNS; column++) {
        AwardSlots_Fill(&grid, 4);
        grid.shift = grid_shift_rest();
        grid.column = column;
        grid.row = 0;
        BadgeGrid_Fit(&grid, BadgeGrid_Room(&k_page, GLASS_NARROW));
        Test_Check(BadgeGrid_Scrolls(&grid) && BadgeGrid_Bring(&grid, AWARD_SLOTS_COLUMNS, AWARD_FOLD_SECONDS), "the awards are called");
        Test_Check(grid.shift.to == (column == 0 ? -1.0f : 1.0f) && BadgeGrid_Under(&grid) == column, "and the cursor keeps its medal");
        (void)BadgeGrid_Step(&grid, 0.5 * AWARD_FOLD_SECONDS);
        Test_Check(BadgeGrid_Step(&grid, 0.0), "for as long as it takes");
        (void)BadgeGrid_Step(&grid, AWARD_FOLD_SECONDS);
        BadgeGrid_Fit(&grid, 6);
        Test_Check(BadgeGrid_WayTo(&grid, MEDALS) == 0 && BadgeGrid_WayTo(&grid, column) == 0, "both are in view");
        Test_Check(build_fold(&grid, GLASS_NARROW, 1.0f) == 4, "and all four awards take a press");
        BadgeGrid_Home(&grid, AWARD_SLOTS_COLUMNS, AWARD_FOLD_SECONDS);
        Test_Check(grid.shift.to == 0.0f, "home is one column back");
        (void)BadgeGrid_Step(&grid, AWARD_FOLD_SECONDS);
        BadgeGrid_Settle(&grid);
        AwardSlots_Fill(&grid, 0);
        BadgeGrid_Fit(&grid, 6);
        Test_Check(!BadgeGrid_Scrolls(&grid) && BadgeGrid_Under(&grid) == column, "with the medals alone");
    }
    /* Many columns: the way home is the shorter one, and the ring ends in its first round. */
    AwardSlots_Fill(&grid, 40);
    grid.shift = grid_shift_rest();
    grid.shift.from = grid.shift.to = 20.0f; /* the tenth of eleven columns */
    grid.column = 2;
    grid.shown = 6;
    BadgeGrid_Home(&grid, AWARD_SLOTS_COLUMNS, AWARD_FOLD_SECONDS);
    Test_Check(grid.shift.to == 22.0f, "two on and not nine back");
    BadgeGrid_Settle(&grid);
    Test_Check(grid.shift.to == 0.0f && grid_shift_at(&grid.shift) == 0.0f, "which is the first column");
}

/** Every column turns once and all the way, each a little after the one before it, and all stand still within a second. */
static void turns(void) {
    enum { COLUMNS = 7, FRAMES = 60 };
    float before[COLUMNS] = {0.0f};
    bool done[COLUMNS] = {false};
    Test_Check(fabs(award_turn_length(COLUMNS) - 0.88) < 1e-9 && award_turn_length(1) == AWARD_TURN_SECONDS, "seven columns take 0.88 seconds");
    for (int frame = 0; frame <= FRAMES; frame++) {
        const double at = (double)frame / FRAMES;
        for (int column = 0; column < COLUMNS; column++) {
            const float angle = award_turn_angle(at, column);
            Test_Check(angle >= 0.0f && angle < 360.0f && award_turns(at, column) == (angle > 0.0f), "a turn is one round");
            Test_Check(angle >= before[column] || !award_turns(at, column), "and goes one way");
            Test_Check(column == 0 || angle <= award_turn_angle(at, column - 1) || !award_turns(at, column - 1), "behind the column before it");
            done[column] = done[column] || angle > 350.0f;
            before[column] = angle;
        }
    }
    for (int column = 0; column < COLUMNS; column++) {
        Test_Check(done[column] && !award_turns(1.0, column), "every column goes round and then stands");
        Test_Check(!award_turns(AWARD_TURN_NONE, column) && !award_turns(0.0, column), "with no turn it is flat");
    }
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
    brings();
    turns();
    return 0;
}
