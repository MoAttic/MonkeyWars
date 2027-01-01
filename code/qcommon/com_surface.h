/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_surface.h
 * @brief The SurfaceTarget contract. Every seat renders into one SurfaceTarget: a sub viewport of a shared window
 * surface (split screen) or the whole of a dedicated surface of its own OS window. Render passes read the target of a
 * seat and never ask which of the two it is.
 */
#ifndef COM_SURFACE_H
#define COM_SURFACE_H
#include <stdbool.h>
#include <stddef.h>

#include "motech/viewport.h"

typedef enum {
    COM_SURFACE_OK = 0,
    COM_SURFACE_ERR_RANGE = -1,   /* a seat, surface or count outside its table */
    COM_SURFACE_ERR_KIND = -2,    /* a call that does not fit the kind of the surface */
    COM_SURFACE_ERR_BOUND = -3,   /* a seat that already has a target, or a dedicated surface already taken */
    COM_SURFACE_ERR_UNBOUND = -4, /* a seat with no target */
    COM_SURFACE_ERR_VIEWPORT = -5, /* the viewport division refused the request */
    COM_SURFACE_ERR_MEMORY = -6    /* the table of a map could not grow */
} Com_SurfaceStatus;

typedef enum {
    COM_SURFACE_SHARED = 0,   /* one surface that several seats divide */
    COM_SURFACE_DEDICATED = 1 /* one surface that belongs to one seat */
} Com_SurfaceKind;

/* Margins of a surface, or the edges of a view on it. */
typedef struct {
    float left, top, right, bottom;
} Com_SurfaceEdges;

typedef struct {
    float left, top, width, height;
    float aspect; /* width over height of this rectangle */
} Com_ViewRect;

/* How views divide a surface. */
typedef struct {
    float width, height;     /* the surface in its own units */
    Com_SurfaceEdges safe;   /* margins kept clear, applied whenever more than one view shares the surface */
    float ideal_cell_aspect; /* the cell shape the grid aims for, 4:3 for the cartridge */
    bool prefer_columns;     /* a tie between two grids goes to the one with more columns */
    MoTechViewportLastRow last_row; /* where a last row with fewer views than columns stands */
    int columns;             /* a fixed column count, 0 to choose the grid by the shape of the surface */
    int count;               /* views, 1 or more */
} Com_SurfaceDivision;

typedef struct {
    Com_SurfaceKind kind;
    float width, height;  /* in pixels of the surface */
    int window;           /* the OS window id of the surface, 0 while the surface has no window of its own */
    int seats;            /* seats routed to this surface */
} Com_Surface;

typedef struct {
    bool bound;
    int surface;        /* index into the map's surfaces */
    Com_SurfaceKind kind;
    Com_ViewRect rect;  /* in pixels of the surface, the whole surface for a dedicated one */
    float projection_aspect; /* aspect the seat's projection is built for */
} Com_SurfaceTarget;

/* A map starts zeroed, holds as many seats and surfaces as it is given and keeps its tables from one use to the next
 * until Com_SurfaceMapFree. A seat of a map is the place of one view. */
typedef struct {
    Com_Surface *surfaces;
    int surface_count, surface_room;
    Com_SurfaceTarget *targets;
    int seat_count, seat_room;
} Com_SurfaceMap;

/**
 * Divides a surface with the split screen grid of MoTech, in the units of the surface. The grid follows the shape of the
 * whole surface, so a margin moves the views and never their number of columns.
 * @param division The surface and the preferences.
 * @param grid Receives the grid, or NULL.
 * @param rects Receives the rectangle of every view, or NULL. It holds division->count rectangles.
 * @return COM_SURFACE_OK, or COM_SURFACE_ERR_VIEWPORT with nothing written when there is nothing to divide, nothing to
 * write or no grid fits.
 */
int Com_SurfaceDivide(const Com_SurfaceDivision *division, MoTechViewportGridLayout *grid, Com_ViewRect *rects);

/**
 * Gives the aspect a view renders with when the whole surface has the base aspect: base * rows / columns. It ignores the
 * margins, so a view keeps one projection as they change. Gives 0 for no grid or a base aspect that is not positive and
 * finite.
 */
float Com_SurfaceGridAspect(const MoTechViewportGridLayout *grid, float base_aspect);

/** Starts a zeroed or used map over for seat_count seats, 1 or more, with no surfaces. */
int Com_SurfaceMapInit(Com_SurfaceMap *map, int seat_count);

/**
 * Adds a surface and gives its index in *out. A size or aspect that is not positive and finite is
 * COM_SURFACE_ERR_RANGE, as is such a base aspect in Com_SurfaceMapSplit and Com_SurfaceMapDedicate.
 */
int Com_SurfaceMapAdd(Com_SurfaceMap *map, Com_SurfaceKind kind, float width, float height, int window, int *out);

/**
 * Divides a shared surface between seats first_seat to first_seat + division->count - 1. Its width and height are
 * replaced by the surface's, so the division always follows the surface.
 * @param base_aspect Aspect of the whole surface the projection is built for.
 */
int Com_SurfaceMapSplit(Com_SurfaceMap *map, int surface, int first_seat, const Com_SurfaceDivision *division,
                        float base_aspect);

/** Gives a seat the whole of a dedicated surface. */
int Com_SurfaceMapDedicate(Com_SurfaceMap *map, int seat, int surface, float base_aspect);

/** Gives the target of a seat, COM_SURFACE_ERR_UNBOUND when none was bound. */
int Com_SurfaceMapTarget(const Com_SurfaceMap *map, int seat, Com_SurfaceTarget *out);

/** Lists the seats routed to a surface in seat order and gives their number. out holds the seats of the map. */
int Com_SurfaceMapSeats(const Com_SurfaceMap *map, int surface, int *out);

/** Clears the targets of every seat on a surface so the surface can be divided again. */
int Com_SurfaceMapReset(Com_SurfaceMap *map, int surface);

/** Releases the tables of a map and leaves it zeroed. */
void Com_SurfaceMapFree(Com_SurfaceMap *map);
#endif
