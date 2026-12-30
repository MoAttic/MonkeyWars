/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ring of badge columns, its cursor and its nodes. See badge_grid.h.
 */
#include "ui/screens/badge_grid.h"

#include <math.h>
#include <string.h>

/** The strokes of the cursor: two for each corner. */
enum { CURSOR_PARTS = 8, DRAW_MOST = 2 };
/** The alpha of a whole badge. */
static constexpr float ALPHA_WHOLE = 255.0f;

/* ---- the slide ------------------------------------------------------------------------------------------------------ */

/**
 * Finds the column at the left edge of the glass now. It starts fast and settles.
 * @param slide The slide.
 * @return The column, counted on past the end of the ring.
 */
float GridSlide_At(const GridSlide *slide) {
    const float t = (float)fmin(slide->at / GRID_SLIDE_SECONDS, 1.0), left = 1.0f - t;
    return slide->from + (slide->to - slide->from) * (1.0f - left * left * left);
}

/**
 * Sends the columns some further from where they stand.
 * @param slide The slide.
 * @param columns How many, below 0 to the left.
 */
void GridSlide_Shift(GridSlide *slide, int columns) {
    slide->from = GridSlide_At(slide);
    slide->to += (float)columns;
    slide->at = 0.0;
}

/**
 * Moves the slide by a time.
 * @param slide The slide.
 * @param seconds The time.
 * @return True while the picture changes.
 */
bool GridSlide_Step(GridSlide *slide, double seconds) {
    const bool moves = slide->at < GRID_SLIDE_SECONDS;
    slide->at += seconds;
    return moves;
}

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
    const int along = wrapped(grid, column - (int)lroundf(grid->slide.to));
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
        grid->slide = (GridSlide){.at = GRID_SLIDE_SECONDS};
        return;
    }
    const int shift = shift_to(grid, grid->column);
    if (shift != 0) {
        GridSlide_Shift(&grid->slide, shift);
    }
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
    const int shift = shift_to(grid, column);
    return (shift > 0) - (shift < 0);
}

/**
 * Puts the cursor on an item.
 * @param grid The grid.
 * @param item The item.
 * @return False for an item the grid has not.
 */
bool BadgeGrid_Select(BadgeGrid *grid, int item) {
    int column = 0, row = 0;
    if (!find_item(grid, item, &column, &row)) {
        return false;
    }
    grid->column = column;
    grid->row = row;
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
    GridSlide_Shift(&grid->slide, columns);
    grid->column = wrapped(grid, grid->column + columns);
    const int row = near_row(grid, grid->column, grid->row);
    grid->row = row != BADGE_GRID_NONE ? row : grid->row;
    return true;
}

/**
 * Moves the slide of the grid by a time.
 * @param grid The grid.
 * @param seconds The time.
 * @return True while the picture changes.
 */
bool BadgeGrid_Step(BadgeGrid *grid, double seconds) {
    return GridSlide_Step(&grid->slide, seconds);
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
    const int room = (int)floorf((width + gap) / look->pitch_x);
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

/**
 * Adds the four gold corners around a badge.
 * @param nodes The nodes.
 * @param at The box of the badge.
 * @param share How far it is on the glass, 0 to 1.
 */
static void add_cursor(GridNodes *nodes, MwuiCells at, float share) {
    static constexpr float LONG = 5.0f, THIN = 1.0f;
    const float x1 = at.x + at.w, y1 = at.y + at.h;
    const MwuiCells corners[CURSOR_PARTS] = {
        {at.x, at.y, THIN, LONG},         {at.x, at.y, LONG, THIN},       {x1 - THIN, at.y, THIN, LONG},
        {x1 - LONG, at.y, LONG, THIN},    {at.x, y1 - LONG, THIN, LONG},  {at.x, y1 - THIN, LONG, THIN},
        {x1 - THIN, y1 - LONG, THIN, LONG}, {x1 - LONG, y1 - THIN, LONG, THIN}};
    for (int i = 0; i < CURSOR_PARTS; i++) {
        add(nodes, (MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = (int)lroundf(ALPHA_WHOLE * share), .cells = corners[i]});
    }
}

/**
 * Tells how much of a column stands on the glass.
 * @param along Its place in columns from the left edge of the glass.
 * @param shown The whole columns of the glass.
 * @return 0 to 1.
 */
static float share_of(float along, int shown) {
    const float left = 1.0f + along, right = (float)shown - along;
    return fmaxf(fminf(fminf(left, right), 1.0f), 0.0f);
}

/**
 * Builds the nodes of the grid.
 * @param grid The grid.
 * @param look Its layout.
 * @param ids Its ids.
 * @param left The left end of the glass.
 * @param width The width of the glass.
 * @param draw Draws an item.
 * @param user Handed to draw.
 * @return A page, valid until the next build.
 */
MwuiNode BadgeGrid_Build(const BadgeGrid *grid, const BadgeGridLook *look, const BadgeGridIds *ids, float left, float width,
                         BadgeGridDraw draw, void *user) {
    static GridNodes nodes;
    const bool scrolls = BadgeGrid_Scrolls(grid);
    const int shown = scrolls ? grid->shown : grid->columns;
    const float from = scrolls ? GridSlide_At(&grid->slide) : 0.0f;
    const float whole = look->pitch_x * (float)shown - (look->pitch_x - look->side);
    const float x = left + 0.5f * (width - whole);
    const int first = (int)floorf(from), last = (int)ceilf(from + (float)shown);

    nodes.count = 0;
    nodes.step = (MwuiStep){.right = ids->right, .left = ids->left, .up = ids->up, .down = ids->down};
    for (int column = first; column < last && column - first < grid->columns; column++) {
        const float along = (float)column - from, share = share_of(along, shown);
        for (int row = 0; share > 0.0f && row < look->rows; row++) {
            const int item = BadgeGrid_At(grid, column, row);
            if (item == BADGE_GRID_NONE) {
                continue;
            }
            const MwuiCells at = {x + look->pitch_x * along, look->y + look->pitch_y * (float)row, look->side, look->side};
            MwuiNode drawn[DRAW_MOST];
            const int parts = draw(user, item, at, share, drawn);
            for (int i = 0; i < parts; i++) {
                add(&nodes, drawn[i]);
            }
            if (wrapped(grid, column) == grid->column && row == grid->row) {
                const float out = look->cursor;
                add_cursor(&nodes, (MwuiCells){at.x - out, at.y - out, at.w + 2.0f * out, at.h + 2.0f * out}, share);
            }
            add(&nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = ids->first + item, .bare = 1, .wheels = 1, .swipes = scrolls,
                                   .say = MWUI_SAY_STRAP, .step = &nodes.step, .cells = at});
        }
    }
    /* A direction moves the focus to a button with no area, so the page hears it and no pointer finds it. */
    const int ways[] = {ids->left, ids->right, ids->up, ids->down};
    for (size_t i = 0; grid->columns > 0 && i < sizeof ways / sizeof ways[0]; i++) {
        add(&nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = ways[i], .bare = 1, .cells = {x, look->y, 0.0f, 0.0f}});
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes.node, .child_count = nodes.count};
}
