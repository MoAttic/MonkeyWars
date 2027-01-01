/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ring of badge columns, its cursor and its nodes. See badge_grid.h.
 */
#include "ui/screens/badge_grid.h"

#include <math.h>

#include "ui/ui_shade.h"

/** The most nodes of one item. */
enum { DRAW_MOST = 2 };

/* ---- the ring ------------------------------------------------------------------------------------------------------- */

/**
 * Takes a column into the ring.
 * @param grid The grid, which has a column.
 * @param column Any number.
 * @return 0 to one less than its columns.
 */
static int wrapped(const BadgeGrid *grid, int column) {
    const int rest = column % grid->columns;
    return rest < 0 ? rest + grid->columns : rest;
}

/**
 * Takes every item off the grid.
 * @param grid The grid.
 */
void BadgeGrid_Clear(BadgeGrid *grid) {
    for (int column = 0; column < BADGE_GRID_COLUMNS; column++) {
        for (int row = 0; row < BADGE_GRID_ROWS; row++) {
            grid->item[column][row] = (int16_t)BADGE_GRID_NONE;
        }
    }
    grid->columns = 0;
}

/**
 * Puts an item on a place.
 * @param grid The grid.
 * @param column The column.
 * @param row The row.
 * @param item The item.
 * @return False for a place past the last column or row.
 */
bool BadgeGrid_Put(BadgeGrid *grid, int column, int row, int item) {
    const bool across = column >= 0 && column < BADGE_GRID_COLUMNS, down = row >= 0 && row < BADGE_GRID_ROWS;
    if (!across || !down) {
        return false;
    }
    grid->item[column][row] = (int16_t)item;
    if (column >= grid->columns) {
        grid->columns = column + 1;
    }
    return true;
}

/**
 * Tells whether the glass is too narrow for the grid.
 * @param grid The grid.
 * @return True when it scrolls.
 */
bool BadgeGrid_Scrolls(const BadgeGrid *grid) {
    return grid->columns > grid->shown;
}

/**
 * Finds the item on a place.
 * @param grid The grid.
 * @param column The column, any number.
 * @param row The row.
 * @return The item, or BADGE_GRID_NONE.
 */
int BadgeGrid_At(const BadgeGrid *grid, int column, int row) {
    if (grid->columns < 1 || row < 0 || row >= BADGE_GRID_ROWS) {
        return BADGE_GRID_NONE;
    }
    return grid->item[wrapped(grid, column)][row];
}

/**
 * Finds the item under the cursor.
 * @param grid The grid.
 * @return The item, or BADGE_GRID_NONE.
 */
int BadgeGrid_Under(const BadgeGrid *grid) {
    return BadgeGrid_At(grid, grid->column, grid->row);
}

/**
 * Finds the row of a column that has an item and is nearest to a row, the upper one of two as near.
 * @param grid The grid.
 * @param column The column.
 * @param row The row.
 * @return The row, or BADGE_GRID_NONE for an empty column.
 */
static int near_row(const BadgeGrid *grid, int column, int row) {
    for (int off = 0; off < BADGE_GRID_ROWS; off++) {
        if (BadgeGrid_At(grid, column, row - off) != BADGE_GRID_NONE) {
            return row - off;
        }
        if (BadgeGrid_At(grid, column, row + off) != BADGE_GRID_NONE) {
            return row + off;
        }
    }
    return BADGE_GRID_NONE;
}

/**
 * Counts the columns the glass has to shift until it shows a column, by the shorter way.
 * @param grid The grid, which has a column.
 * @param column The column.
 * @return Below 0 for the left, above 0 for the right and 0 for a column in view.
 */
static int shift_to(const BadgeGrid *grid, int column) {
    if (!BadgeGrid_Scrolls(grid)) {
        return 0;
    }
    const int along = wrapped(grid, column - (int)lroundf(grid->shift.to));
    if (along < grid->shown) {
        return 0;
    }
    const int right = along - grid->shown + 1, left = grid->columns - along;
    return right <= left ? right : -left;
}

/**
 * Shifts a grid that scrolls until the glass shows the column of the cursor, by the shorter way.
 * @param grid The grid.
 */
static void reveal(BadgeGrid *grid) {
    if (!BadgeGrid_Scrolls(grid)) {
        grid->shift = grid_shift_rest();
        return;
    }
    grid_shift_move(&grid->shift, shift_to(grid, grid->column));
}

/**
 * Says how many columns the glass has room for and brings the cursor into it.
 * @param grid The grid.
 * @param shown The whole columns.
 */
void BadgeGrid_Fit(BadgeGrid *grid, int shown) {
    grid->shown = shown > 1 ? shown : 1;
    if (grid->columns < 1) {
        return;
    }
    grid->column = wrapped(grid, grid->column);
    if (BadgeGrid_Under(grid) == BADGE_GRID_NONE) {
        const int row = near_row(grid, grid->column, grid->row);
        grid->row = row != BADGE_GRID_NONE ? row : grid->row;
    }
    reveal(grid);
    grid->shift.due = false; /* a glass of another width is no scroll of the player's */
}

/**
 * Finds the place of an item.
 * @param grid The grid.
 * @param item The item, or BADGE_GRID_NONE, which has no place.
 * @param column Receives its column.
 * @param row Receives its row.
 * @return False for an item the grid has not.
 */
static bool find_item(const BadgeGrid *grid, int item, int *column, int *row) {
    const int places = item != BADGE_GRID_NONE ? grid->columns * BADGE_GRID_ROWS : 0;
    for (int place = 0; place < places; place++) {
        if (grid->item[place / BADGE_GRID_ROWS][place % BADGE_GRID_ROWS] == item) {
            *column = place / BADGE_GRID_ROWS;
            *row = place % BADGE_GRID_ROWS;
            return true;
        }
    }
    return false;
}

/**
 * Tells which way leads to an item out of view.
 * @param grid The grid.
 * @param item The item.
 * @return -1 for left, 1 for right, 0 for an item in view or one the grid has not.
 */
int BadgeGrid_WayTo(const BadgeGrid *grid, int item) {
    int column = 0, row = 0;
    if (!find_item(grid, item, &column, &row)) {
        return 0;
    }
    const int by = shift_to(grid, column);
    return (by > 0) - (by < 0);
}

/**
 * Puts the cursor on an item and leaves the columns where they stand.
 * @param grid The grid.
 * @param item The item.
 * @return False for an item the grid has not.
 */
bool BadgeGrid_Point(BadgeGrid *grid, int item) {
    int column = 0, row = 0;
    if (!find_item(grid, item, &column, &row)) {
        return false;
    }
    grid->column = column;
    grid->row = row;
    return true;
}

/**
 * Puts the cursor on an item.
 * @param grid The grid.
 * @param item The item.
 * @return False for an item the grid has not.
 */
bool BadgeGrid_Select(BadgeGrid *grid, int item) {
    if (!BadgeGrid_Point(grid, item)) {
        return false;
    }
    reveal(grid);
    return true;
}

/**
 * Moves the cursor along its column.
 * @param grid The grid.
 * @param down -1 or 1.
 * @return Whether there was an item that way.
 */
static bool move_down(BadgeGrid *grid, int down) {
    for (int row = grid->row + down; row >= 0 && row < BADGE_GRID_ROWS; row += down) {
        if (BadgeGrid_At(grid, grid->column, row) != BADGE_GRID_NONE) {
            grid->row = row;
            return true;
        }
    }
    return false;
}

/**
 * Moves the cursor to the next item in a direction.
 * @param grid The grid.
 * @param across -1 for left, 1 for right, else 0.
 * @param down -1 for up, 1 for down, else 0.
 * @return Whether it moved.
 */
bool BadgeGrid_Move(BadgeGrid *grid, int across, int down) {
    if (down != 0) {
        return move_down(grid, down);
    }
    for (int i = 1; across != 0 && i < grid->columns; i++) {
        const int column = wrapped(grid, grid->column + across * i);
        const int row = near_row(grid, column, grid->row);
        if (row != BADGE_GRID_NONE) {
            grid->column = column;
            grid->row = row;
            reveal(grid);
            return true;
        }
    }
    return false;
}

/**
 * Shifts the grid by columns under the cursor.
 * @param grid The grid.
 * @param columns How many, below 0 for the previous page.
 * @return False for a grid the glass holds whole.
 */
bool BadgeGrid_Page(BadgeGrid *grid, int columns) {
    if (!BadgeGrid_Scrolls(grid) || columns == 0) {
        return false;
    }
    grid_shift_move(&grid->shift, columns);
    grid->column = wrapped(grid, grid->column + columns);
    const int row = near_row(grid, grid->column, grid->row);
    grid->row = row != BADGE_GRID_NONE ? row : grid->row;
    return true;
}

/**
 * Ends the shift where it goes, in the first round of the ring.
 * @param grid The grid.
 */
void BadgeGrid_Settle(BadgeGrid *grid) {
    const int first = grid->columns > 0 ? wrapped(grid, (int)lroundf(grid->shift.to)) : 0;
    grid->shift = grid_shift_rest();
    grid->shift.from = grid->shift.to = (float)first;
}

/**
 * Moves the shift of the grid by a time.
 * @param grid The grid.
 * @param seconds The time.
 * @return True while the picture changes.
 */
bool BadgeGrid_Step(BadgeGrid *grid, double seconds) {
    return grid_shift_step(&grid->shift, seconds);
}

/* ---- the nodes ------------------------------------------------------------------------------------------------------ */

/**
 * Counts the columns of a glass.
 * @param look The layout.
 * @param width The width of the glass in cells.
 * @return The whole columns, at least 1.
 */
int BadgeGrid_Room(const BadgeGridLook *look, float width) {
    const float gap = look->pitch_x - look->side;
    const int room = (int)(floorf((width + gap) / look->pitch_x));
    return room > 1 ? room : 1;
}

/** The nodes of a grid while it is built. */
typedef struct GridNodes {
    MwuiNode node[BADGE_GRID_NODES];
    MwuiStep step;
    int count;
} GridNodes;

/**
 * Adds a node while there is room.
 * @param nodes The nodes.
 * @param node The node.
 */
static void add(GridNodes *nodes, MwuiNode node) {
    if (nodes->count < BADGE_GRID_NODES) {
        nodes->node[nodes->count++] = node;
    }
}

/** The glass a grid is laid out on, in cells. */
typedef struct GridGlass {
    float left, right;
} GridGlass;

/** Everything that stays alike for all badges of a grid while it is built. */
typedef struct GridBuild {
    const BadgeGrid *grid;
    const BadgeGridLook *look;
    GridGlass glass;
    int first_id; /* of the button of item 0 */
    bool cut;     /* a picture may reach past the glass */
    BadgeGridDraw draw;
    void *user;
} GridBuild;

/** One badge of a grid while it is built. */
typedef struct GridSpot {
    int column, row; /* the column is counted on past the end of the ring */
    float x;
    bool stands; /* a part of it at least is on the glass, so it takes a press */
} GridSpot;

/**
 * Counts the columns of a grid the glass shows whole.
 * @param grid The grid.
 * @return All of them for a grid that fits.
 */
static int columns_shown(const BadgeGrid *grid) {
    return BadgeGrid_Scrolls(grid) ? grid->shown : grid->columns;
}

/**
 * Finds where the first column in view stands in a grid that is in the middle of the glass.
 * @param grid The grid.
 * @param look Its layout.
 * @param glass The glass.
 * @return The left edge of that column.
 */
static float middle_of(const BadgeGrid *grid, const BadgeGridLook *look, GridGlass glass) {
    const int shown = columns_shown(grid);
    const float whole = look->pitch_x * (float)shown - (look->pitch_x - look->side);
    return glass.left + 0.5f * (glass.right - glass.left - whole);
}

/**
 * Tells whether a badge has a part on the glass.
 * @param build The grid.
 * @param x The left edge of its box.
 * @return True for one that is seen.
 */
static bool on_glass(const GridBuild *build, float x) {
    return x < build->glass.right && x + build->look->side > build->glass.left;
}

/**
 * Adds a badge, the light behind the one under the cursor and its button.
 * @param nodes The nodes.
 * @param build The grid.
 * @param at The badge. A place with no item adds nothing.
 */
static void add_badge(GridNodes *nodes, const GridBuild *build, GridSpot at) {
    const BadgeGrid *grid = build->grid;
    const BadgeGridLook *look = build->look;
    const int item = BadgeGrid_At(grid, at.column, at.row);
    if (item == BADGE_GRID_NONE) {
        return;
    }
    const bool under = wrapped(grid, at.column) == grid->column && at.row == grid->row;
    const MwuiCells box = {at.x, look->y + look->pitch_y * (float)at.row, look->side, look->side};
    if (at.stands && under) {
        const float past = 0.5f * (look->glow - look->side);
        add(nodes, (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_SHADE_GLOW_ROUND, .fit = MWUI_FIT_STRETCH, .lights = MWUI_LIGHTS_ALWAYS,
                              .cut = build->cut, .cells = {box.x - past, box.y - past, look->glow, look->glow}});
    }
    MwuiNode drawn[DRAW_MOST];
    const int parts = build->draw(build->user, item, box, drawn);
    for (int i = 0; i < parts; i++) {
        drawn[i].cut = build->cut;
        add(nodes, drawn[i]);
    }
    if (at.stands) {
        add(nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = build->first_id + item, .bare = 1, .wheels = 1, .swipes = BadgeGrid_Scrolls(grid),
                              .say = MWUI_SAY_STRAP, .step = &nodes->step, .cells = box});
    }
}

/**
 * Adds the badges of a grid that is in its place, which may shift.
 * @param nodes The nodes.
 * @param build The grid.
 * @param x Where its first column in view stands.
 */
static void add_standing(GridNodes *nodes, const GridBuild *build, float x) {
    const BadgeGrid *grid = build->grid;
    const bool scrolls = BadgeGrid_Scrolls(grid);
    const int past = scrolls ? 1 : 0; /* the columns that run on behind the steel of each side */
    const int shown = columns_shown(grid);
    const float from = scrolls ? grid_shift_at(&grid->shift) : 0.0f;
    const int first = (int)(floorf(from)) - past, last = (int)(ceilf(from + (float)shown)) + past;
    for (int column = first; column < last; column++) {
        const float along = (float)column - from, column_x = x + build->look->pitch_x * along;
        const bool stands = along > -1.0f && along < (float)shown && on_glass(build, column_x);
        for (int row = 0; row < build->look->rows; row++) {
            add_badge(nodes, build, (GridSpot){column, row, column_x, stands});
        }
    }
}

/**
 * Finds the first column that holds an item another grid has not.
 * @param grid The grid.
 * @param alone The other grid.
 * @return The column, or the number of columns when there is none.
 */
static int first_added(const BadgeGrid *grid, const BadgeGrid *alone) {
    for (int column = 0; column < grid->columns; column++) {
        for (int row = 0; row < BADGE_GRID_ROWS; row++) {
            int own_column = 0, own_row = 0;
            const int item = BadgeGrid_At(grid, column, row);
            if (item != BADGE_GRID_NONE && !find_item(alone, item, &own_column, &own_row)) {
                return column;
            }
        }
    }
    return grid->columns;
}

/**
 * Adds the badges of a grid that folds. Each item that is always there moves between its two places. All others on the glass are
 * one sheet, which stands past the right steel when the fold is shut. So is a second picture of an item, which a ring shows behind
 * its last column, and it takes no press.
 * @param nodes The nodes.
 * @param build The grid, which has no shift under way.
 * @param fold How far its later items have come out.
 */
static void add_folding(GridNodes *nodes, const GridBuild *build, const BadgeGridFold *fold) {
    const BadgeGrid *grid = build->grid, *alone = fold->alone;
    const BadgeGridLook *look = build->look;
    const float open = fold->open, shut = 1.0f - open;
    const int first = (int)lroundf(grid->shift.to);
    const int last = BadgeGrid_Scrolls(grid) ? first + grid->shown + 1 : grid->columns;
    const int added = first_added(grid, alone), lead = added > first ? added - first : 0; /* the left end of the sheet */
    const float alone_x = middle_of(alone, look, build->glass) - look->pitch_x * grid_shift_at(&alone->shift);
    const float away = build->glass.right + look->side - (build->glass.left + look->pitch_x * (float)lead);
    for (int column = 0; column < (last > grid->columns ? last : grid->columns); column++) {
        const float place = build->glass.left + look->pitch_x * (float)(column - first);
        const bool once = column < grid->columns, in_view = column >= first && column < last;
        for (int row = 0; row < look->rows; row++) {
            int own_column = 0, own_row = 0;
            const bool stays = once && find_item(alone, BadgeGrid_At(grid, column, row), &own_column, &own_row);
            if (!stays && !in_view) {
                continue;
            }
            const float from = stays ? alone_x + look->pitch_x * (float)own_column : place + away;
            const float x = open * place + shut * from;
            add_badge(nodes, build, (GridSpot){column, row, x, once && on_glass(build, x)});
        }
    }
}

/**
 * Builds the nodes of the grid.
 * @param grid The grid.
 * @param look Its layout.
 * @param ids Its ids.
 * @param left The left end of the glass.
 * @param width The width of the glass.
 * @param fold How far its later items have come out, or nullptr.
 * @param draw Draws an item.
 * @param user Handed to draw.
 * @return A page, valid until the next build.
 */
MwuiNode BadgeGrid_Build(const BadgeGrid *grid, const BadgeGridLook *look, const BadgeGridIds *ids, float left, float width,
                         const BadgeGridFold *fold, BadgeGridDraw draw, void *user) {
    static GridNodes nodes;
    const bool folds = fold != nullptr && fold->open < 1.0f;
    const GridGlass glass = {left, left + width};
    const GridBuild build = {.grid = grid, .look = look, .glass = glass, .first_id = ids->first,
                             .cut = BadgeGrid_Scrolls(grid) || folds, .draw = draw, .user = user};
    const float x = fold != nullptr ? left : middle_of(grid, look, glass);

    nodes.count = 0;
    nodes.step = (MwuiStep){.right = ids->right, .left = ids->left, .up = ids->up, .down = ids->down};
    if (folds) {
        add_folding(&nodes, &build, fold);
    } else {
        add_standing(&nodes, &build, x);
    }
    /* A direction moves the focus to a button with no area, so the page hears it and no pointer finds it. */
    const int ways[] = {ids->left, ids->right, ids->up, ids->down};
    for (size_t i = 0; grid->columns > 0 && i < sizeof ways / sizeof ways[0]; i++) {
        add(&nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = ways[i], .bare = 1, .cells = {x, look->y, 0.0f, 0.0f}});
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes.node, .child_count = nodes.count};
}
