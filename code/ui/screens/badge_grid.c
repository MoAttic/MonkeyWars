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

float GridSlide_At(const GridSlide *slide) {
    const float t = (float)fmin(slide->at / GRID_SLIDE_SECONDS, 1.0), left = 1.0f - t;
    return slide->from + (slide->to - slide->from) * (1.0f - left * left * left);
}

void GridSlide_Shift(GridSlide *slide, int columns) {
    slide->from = GridSlide_At(slide);
    slide->to += (float)columns;
    slide->at = 0.0;
}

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

void BadgeGrid_Clear(BadgeGrid *grid) {
    for (int column = 0; column < BADGE_GRID_COLUMNS; column++) {
        for (int row = 0; row < BADGE_GRID_ROWS; row++) {
            grid->item[column][row] = (int16_t)BADGE_GRID_NONE;
        }
    }
    grid->columns = 0;
}

bool BadgeGrid_Put(BadgeGrid *grid, int column, int row, int item) {
    if (column < 0 || column >= BADGE_GRID_COLUMNS || row < 0 || row >= BADGE_GRID_ROWS) {
        return false;
    }
    grid->item[column][row] = (int16_t)item;
    if (column >= grid->columns) {
        grid->columns = column + 1;
    }
    return true;
}

bool BadgeGrid_Scrolls(const BadgeGrid *grid) {
    return grid->columns > grid->shown;
}

int BadgeGrid_At(const BadgeGrid *grid, int column, int row) {
    if (grid->columns < 1 || row < 0 || row >= BADGE_GRID_ROWS) {
        return BADGE_GRID_NONE;
    }
    return grid->item[wrapped(grid, column)][row];
}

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

/** Shifts a grid that scrolls until the glass shows the column of the cursor, by the shorter way. */
static void reveal(BadgeGrid *grid) {
    if (!BadgeGrid_Scrolls(grid)) {
        grid->slide = (GridSlide){.at = GRID_SLIDE_SECONDS};
        return;
    }
    const int along = wrapped(grid, grid->column - (int)lroundf(grid->slide.to));
    if (along < grid->shown) {
        return;
    }
    const int right = along - grid->shown + 1, left = grid->columns - along;
    GridSlide_Shift(&grid->slide, right <= left ? right : -left);
}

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

bool BadgeGrid_Select(BadgeGrid *grid, int item) {
    for (int column = 0; item != BADGE_GRID_NONE && column < grid->columns; column++) {
        for (int row = 0; row < BADGE_GRID_ROWS; row++) {
            if (grid->item[column][row] == item) {
                grid->column = column;
                grid->row = row;
                reveal(grid);
                return true;
            }
        }
    }
    return false;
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

bool BadgeGrid_Step(BadgeGrid *grid, double seconds) {
    return GridSlide_Step(&grid->slide, seconds);
}

/* ---- the nodes ------------------------------------------------------------------------------------------------------ */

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
                add_cursor(&nodes, at, share);
            }
            add(&nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = ids->first + item, .bare = 1, .wheels = 1, .swipes = scrolls,
                                   .say = MWUI_SAY_STRAP, .step = &nodes.step, .cells = at});
        }
    }
    /* A direction moves the focus to a button with no area, so the page hears it and no pointer finds it. */
    const int ways[] = {ids->left, ids->right, ids->up, ids->down};
    for (size_t i = 0; i < sizeof ways / sizeof ways[0]; i++) {
        add(&nodes, (MwuiNode){.kind = MWUI_BUTTON, .id = ways[i], .bare = 1, .cells = {x, look->y, 0.0f, 0.0f}});
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes.node, .child_count = nodes.count};
}
