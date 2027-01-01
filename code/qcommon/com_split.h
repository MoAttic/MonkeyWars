/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_split.h
 * @brief The pure decisions of the split screen camera: which controller port a seat holds, the layout of two views,
 * the placement of a short last row, the clamp of a view into the reference surface, the projection aspect, the routing of seats to surfaces and the
 * listener of a seat. The camera calls these so that every decision has a unit test.
 */
#ifndef COM_SPLIT_H
#define COM_SPLIT_H
#include <stdbool.h>

#include "qcommon/com_seat.h"
#include "qcommon/com_surface.h"

typedef enum {
    COM_SPLIT_OK = 0,
    COM_SPLIT_ERR_RANGE = -1,   /* a count, seat or size outside its range */
    COM_SPLIT_ERR_SURFACE = -2, /* the surface map refused the routing */
    COM_SPLIT_ERR_LAYOUT = -3,  /* a layout value that names no layout */
    COM_SPLIT_ERR_MEMORY = -4   /* the tables of a routing could not grow */
} Com_SplitStatus;

/** The values of the g_twoPlayerLayout cvar: side by side columns, or stacked rows. */
typedef enum { COM_SPLIT_LAYOUT_COLUMNS = 0, COM_SPLIT_LAYOUT_ROWS, COM_SPLIT_LAYOUT_COUNT } Com_SplitLayout;

/** The values of the g_threePlayerLayout cvar: where the third view of three stands in the lower half. */
typedef enum {
    COM_SPLIT_PLACE_LEFT = 0,
    COM_SPLIT_PLACE_CENTER,
    COM_SPLIT_PLACE_RIGHT,
    COM_SPLIT_PLACE_COUNT
} Com_SplitPlacement;

/** The surface a seat renders into: window 0 shares the reference surface, any other id is a surface of its own. */
typedef struct {
    int window;
    float width, height;
} Com_SplitSeatSurface;

/**
 * Writes the two player layout into the division of a surface. Two views always divide as the layout says, whatever the
 * shape of the surface. Any other count keeps the grid its shape asks for, and the layout only settles a tie.
 * @param layout g_twoPlayerLayout, 0 side by side or 1 stacked.
 * @param views Views that share the surface.
 * @param division The division, whose columns and prefer_columns are set.
 * @return COM_SPLIT_OK, or COM_SPLIT_ERR_LAYOUT for a missing division or a value that names no layout.
 */
int Com_SplitApplyLayout(int layout, int views, Com_SurfaceDivision *division);

/**
 * Places the views of a short last row, such as the third of three views, at the left, the centre or the right of
 * their row. A grid with no empty cell is the same for every placement.
 * @param placement g_threePlayerLayout, a Com_SplitPlacement.
 * @param division The division, whose last_row is set.
 * @return COM_SPLIT_OK, or COM_SPLIT_ERR_LAYOUT for a missing division or a value that names no placement.
 */
int Com_SplitApplyPlacement(int placement, Com_SurfaceDivision *division);

/**
 * Gives the controller port a seat holds. An owner whose own device is a port inside the seat range keeps it. An owner
 * with no such device takes the lowest port no other owner holds, in list order.
 * @param devices Controller port of each owner in list order, below zero or at or above seats for none.
 * @param count Owners in the list.
 * @param owner Index of the asking owner in the list.
 * @param seats Seats of the contract.
 * @return The seat number, or 0 when the list is outside the contract or no port is free.
 */
int Com_SplitPortOf(const int *devices, int count, int owner, int seats);

/**
 * Says whether a view may write the view state and the projection of its seat. An ownerless view, the rendering camera,
 * resolves to seat 0 whatever the seats are, so while a player camera is active it must leave seat 0 to that player.
 * @param has_owner True when a player owns the view.
 * @param active_views Player cameras active this frame.
 * @return True when the view may write its seat.
 */
static inline bool Com_SplitViewMayWriteSeat(bool has_owner, int active_views) {
    return has_owner || active_views <= 0;
}

/**
 * Gives the aspect of a surface as a float. The division never runs on whole numbers.
 * @param width Width of the surface.
 * @param height Height of the surface.
 * @return Width over height, or 0 for a surface with no area.
 */
float Com_SplitAspect(float width, float height);

/**
 * Clamps a view rectangle into the reference surface.
 * @param left Left edge of the view.
 * @param top Top edge of the view.
 * @param width Width of the view.
 * @param height Height of the view.
 * @param surface_width Width of the reference surface.
 * @param surface_height Height of the reference surface.
 * @param out Receives the clamped edges.
 * @return True when the clamped rectangle has an area.
 */
bool Com_SplitClamp(float left, float top, float width, float height, float surface_width, float surface_height,
                    Com_SurfaceEdges *out);

/**
 * Tells whether dividers lie between the views of a frame. A view on its own has no neighbour, and a sequence draws the first view alone.
 * A line along the edges of such a view divides nothing: it would stand as a black frame inside the bay of the menu that shows it.
 * @param views How many views there are.
 * @param sequence Whether a sequence is drawn.
 * @return True when more than one view is drawn.
 */
bool Com_SplitDivides(int views, bool sequence);

/** The routing of the views of a frame, as many as it is given. It starts zeroed and keeps its tables from one frame
 * to the next until Com_SplitRouteFree. */
typedef struct {
    Com_SurfaceMap map;
    int *seat_of; /* map seat of each view in list order */
    int room;     /* views seat_of holds */
    int views;
    int shared;   /* views that divide the reference surface */
} Com_SplitRoute;

/**
 * Routes every view to a surface target. A view whose seat holds a dedicated surface takes the whole of it. The other
 * views divide the reference surface by the division, in list order, and come first in the map.
 * @param route Zeroed or used before. Receives the map and the map seat of each view.
 * @param division How the shared views divide it. Its count is replaced by the number of shared views.
 * @param surfaces The surface of each seat of the contract.
 * @param ports Seat of each view in list order, below COM_SEAT_MAX. Views may share a seat.
 * @param views Views, 1 or more.
 * @param reference_width Width of the reference surface.
 * @param reference_height Height of the reference surface.
 * @param base_aspect Aspect the projection of the whole surface is built for.
 * @return COM_SPLIT_OK, COM_SPLIT_ERR_RANGE, COM_SPLIT_ERR_SURFACE or COM_SPLIT_ERR_MEMORY.
 */
int Com_SplitRouteViews(Com_SplitRoute *route, Com_SurfaceDivision division, const Com_SplitSeatSurface *surfaces,
                        const int *ports, int views, float reference_width, float reference_height, float base_aspect);

/** Releases the tables of a routing and leaves it zeroed. */
void Com_SplitRouteFree(Com_SplitRoute *route);

/**
 * Reads the target of a view from a routing.
 * @param route The routing.
 * @param view Index of the view in list order.
 * @param out Receives the target.
 * @return COM_SPLIT_OK or COM_SPLIT_ERR_RANGE.
 */
int Com_SplitTarget(const Com_SplitRoute *route, int view, Com_SurfaceTarget *out);

/**
 * Gives the listener forward of a camera from the third row of its world to view matrix, the direction the view looks.
 * @param world_to_view Sixteen floats.
 * @param forward Receives the unit forward.
 * @return False, with forward untouched, for a matrix whose third row has no direction.
 */
bool Com_SplitForward(const float world_to_view[16], float forward[3]);

#endif
