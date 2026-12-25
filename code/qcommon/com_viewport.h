/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_viewport.h
 * @brief Generic N way viewport division. A surface of any size and aspect is cut into rows and columns of equal
 * cells for any view count from 1 to COM_VIEWPORT_MAX_CELLS. The grid is the one whose cell aspect lies nearest the
 * ideal cell aspect, so a wide surface cuts into columns and a tall one into rows with no per count branch.
 */
#ifndef COM_VIEWPORT_H
#define COM_VIEWPORT_H
#include <stdbool.h>

enum { COM_VIEWPORT_MAX_CELLS = 16 };

typedef enum {
    COM_VIEWPORT_OK = 0,
    COM_VIEWPORT_ERR_RANGE = -1,   /* a count or cell outside 1 to COM_VIEWPORT_MAX_CELLS */
    COM_VIEWPORT_ERR_SURFACE = -2, /* a size or aspect that is not positive and finite, or a safe zone that leaves no
                                      area */
    COM_VIEWPORT_ERR_CELLS = -3    /* a cell map that repeats a cell or names one outside the grid */
} Com_ViewportStatus;

typedef struct {
    float left, top, right, bottom;
} Com_ViewportSafe;

typedef struct {
    float left, top, width, height;
    float aspect; /* width over height of this rectangle */
} Com_ViewRect;

typedef struct {
    float width, height;       /* the surface in its own units */
    Com_ViewportSafe safe;     /* margins kept clear, applied whenever more than one view shares the surface */
    float ideal_cell_aspect;   /* the cell shape the grid aims for, 4:3 for the cartridge */
    bool prefer_columns;       /* a tie between two grids goes to the one with more columns */
    bool centre_last_row;      /* a last row with fewer views than columns is centred */
    int columns;               /* a fixed column count, 0 to choose the grid by aspect */
    int count;                 /* views */
    int cell_count;            /* cells the grid is cut for, 0 for count */
    const unsigned char *cells; /* the cell of each view, NULL for the view's own number */
} Com_ViewportSpec;

typedef struct {
    int columns, rows;
    int cell_count;
    int views;
    float width, height;             /* the area inside the safe zone */
    float left, top;                 /* its corner */
    float cell_width, cell_height;
    bool centre_last_row;
    const unsigned char *cells;
} Com_ViewportGrid;

/**
 * Cuts a surface into a grid for the spec's views.
 * @param spec The surface and the preferences.
 * @param grid Receives the grid.
 * @return COM_VIEWPORT_OK or a negative Com_ViewportStatus.
 */
int Com_ViewportPlan(const Com_ViewportSpec *spec, Com_ViewportGrid *grid);

/**
 * Gives the rectangle of one view.
 * @param grid A grid from Com_ViewportPlan.
 * @param view The view, 0 to views - 1.
 * @param out Receives the rectangle in the surface's units.
 * @return COM_VIEWPORT_OK or COM_VIEWPORT_ERR_RANGE.
 */
int Com_ViewportRect(const Com_ViewportGrid *grid, int view, Com_ViewRect *out);

/**
 * Gives the aspect a view renders with when the whole surface has the base aspect, the cell shape the projection
 * is built for: base * rows / columns. It ignores the safe zone so a view keeps one projection as the margin changes.
 * Gives 0 for no grid or a base aspect that is not positive and finite.
 */
float Com_ViewportProjectionAspect(const Com_ViewportGrid *grid, float base_aspect);

/** Cuts the surface and gives every view's rectangle at once. out holds spec->count rectangles. */
int Com_ViewportDivide(const Com_ViewportSpec *spec, Com_ViewRect *out);
#endif
