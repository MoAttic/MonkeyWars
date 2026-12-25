/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_surface.h
 * @brief The SurfaceTarget contract. Every seat renders into one SurfaceTarget: a sub viewport of a shared window
 * surface (split screen) or the whole of a dedicated surface of its own OS window. Render passes read the target of a
 * seat and never ask which of the two it is.
 */
#ifndef COM_SURFACE_H
#define COM_SURFACE_H
#include "qcommon/com_seat.h"
#include "qcommon/com_viewport.h"

enum { COM_SURFACE_MAX = COM_SEAT_MAX };

typedef enum {
    COM_SURFACE_OK = 0,
    COM_SURFACE_ERR_RANGE = -1,   /* a seat, surface or count outside its table */
    COM_SURFACE_ERR_KIND = -2,    /* a call that does not fit the kind of the surface */
    COM_SURFACE_ERR_BOUND = -3,   /* a seat that already has a target, or a dedicated surface already taken */
    COM_SURFACE_ERR_UNBOUND = -4, /* a seat with no target */
    COM_SURFACE_ERR_VIEWPORT = -5 /* the viewport division refused the request */
} Com_SurfaceStatus;

typedef enum {
    COM_SURFACE_SHARED = 0,   /* one surface that several seats divide */
    COM_SURFACE_DEDICATED = 1 /* one surface that belongs to one seat */
} Com_SurfaceKind;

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

typedef struct {
    Com_Surface surfaces[COM_SURFACE_MAX];
    int surface_count;
    Com_SurfaceTarget targets[COM_SEAT_MAX];
    int seat_count;
} Com_SurfaceMap;

/** Starts a map for seat_count seats with no surfaces. */
int Com_SurfaceMapInit(Com_SurfaceMap *map, int seat_count);

/**
 * Adds a surface and gives its index in *out. A size or aspect that is not positive and finite is
 * COM_SURFACE_ERR_RANGE, as is such a base aspect in Com_SurfaceMapSplit and Com_SurfaceMapDedicate.
 */
int Com_SurfaceMapAdd(Com_SurfaceMap *map, Com_SurfaceKind kind, float width, float height, int window, int *out);

/**
 * Divides a shared surface between seats first_seat to first_seat + spec->count - 1. The spec's width and height are
 * replaced by the surface's, so the division always follows the surface.
 * @param base_aspect Aspect of the whole surface the projection is built for.
 */
int Com_SurfaceMapSplit(Com_SurfaceMap *map, int surface, int first_seat, const Com_ViewportSpec *spec,
                        float base_aspect);

/** Gives a seat the whole of a dedicated surface. */
int Com_SurfaceMapDedicate(Com_SurfaceMap *map, int seat, int surface, float base_aspect);

/** Gives the target of a seat, COM_SURFACE_ERR_UNBOUND when none was bound. */
int Com_SurfaceMapTarget(const Com_SurfaceMap *map, int seat, Com_SurfaceTarget *out);

/** Lists the seats routed to a surface in seat order and gives their number. out holds COM_SEAT_MAX seats. */
int Com_SurfaceMapSeats(const Com_SurfaceMap *map, int surface, int *out);

/** Clears the targets of every seat on a surface so the surface can be divided again. */
int Com_SurfaceMapReset(Com_SurfaceMap *map, int surface);
#endif
