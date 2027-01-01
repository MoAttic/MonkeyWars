/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A map of places and the ways between them, for every page that has one: the mission tree and the climb of the Trials, and the
 * arenas of Create Match. A page lists its places and links as data, wherever it wants them, and gets the nodes of its picture.
 *
 * Everything is drawn from the pictures of the menu archive the mission tree of the cartridge has. Its ways are lines of wire_line.h. A line starts and ends at the edge of its places and
 * its corners meet, whatever the places are. The ways of a climb wind as roots do in place of that (vine_way.h). A map holds no state: a page that scrolls moves its places itself, by a MapGlide
 * (map_glide.h).
 */
#ifndef UI_SCREENS_MAP_GRAPH_H
#define UI_SCREENS_MAP_GRAPH_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/map_glide.h"
#include "ui/mwui_menu.h"
#include "ui/screens/vine_way.h"
#include "ui/screens/wire_line.h"

#ifdef __cplusplus
extern "C" {
#endif

/** A point of the map, which is where its lines run. */
typedef WirePoint MapPoint;

/** What a place looks like. */
typedef enum MapLook {
    MAP_LOOK_NONE,      /* no picture: a row the cursor steps to and nobody points at, or a point where lines meet */
    MAP_LOOK_RING,      /* the small ring */
    MAP_LOOK_WIDE_RING, /* the ring of two halves of a chain link */
    MAP_LOOK_PORTRAIT,  /* a picture in a frame */
    MAP_LOOK_SMALL_PORTRAIT,
    MAP_LOOK_ARCHES, /* the tall ring of two arches with a picture in it, which lights up as the places of a map with lights do */
    MAP_LOOK_COUNT
} MapLook;

/** A place. */
typedef struct MapPlace {
    const char *portrait; /* the picture of a portrait or in the arches, which outlives the nodes */
    const MwuiStep *step; /* where the directions lead from the row, nullptr for the nearest one */
    MapLook look;
    int alpha;   /* its light, 0 for a place that is not drawn */
    int row;     /* the row that takes the cursor there, 0 for none */
    MapPoint at; /* its middle */
    bool done;   /* it has the mark of a place that is finished */
} MapPlace;

/** The most corners of a link. */
enum { MAP_CORNERS = 3 };

/** A way between two places, straight or round some corners. */
typedef struct MapLink {
    int16_t from, to; /* the numbers of its places */
    int16_t corners;
    MapPoint corner[MAP_CORNERS];
} MapLink;

/** How a link winds. A straight link alone does. */
typedef struct MapVine {
    uint32_t seed; /* draws its bends */
    VineForm form;
    Vine grown;    /* room for what it grows into, which outlives the nodes */
} MapVine;

/** A map. A link is drawn between two places that are, as dim as the dimmer of them. One that winds goes from the light of the one to that
 * of the other. */
typedef struct MapGraph {
    const MapPlace *place;
    int places;
    const MapLink *link;
    MapVine *vine; /* one for each link of a map whose ways wind, nullptr for the lines of the cartridge */
    int links;
    float size;    /* how much larger than in the archive the places are, 0 for 1 */
    float line;    /* the width of a line in cells, 0 for that of the archive in this size */
    MwuiSoft pane; /* the pane the map scrolls behind, whose ends clear it, all zeros for a map that stands */
    bool lights;   /* the picture of a ring itself lights up under the cursor and the pointer and pulses, as the arenas of the cartridge
                      do, and a soft glow lies behind the chosen one, in place of the mark that draws a ring over it */
    bool wheels;   /* the wheel over a place answers ADJUST */
    bool marks;    /* the cursor is somewhere else and stays there: the pointer only marks a place, and the first press is one on it */
    bool hovers;   /* the pointer brings the cursor to a place by coming onto it, and a press is one on the place at once. In any other map
                      the pointer only marks a place and the first press moves the cursor */
    float left;    /* how far all of the map stands to the left of where its places say */
} MapGraph;

/** The pages of a map, in the order they are drawn: its links, its places, the rows that take the cursor and the marks over them. */
enum { MAP_PAGE_LINKS, MAP_PAGE_PLACES, MAP_PAGE_ROWS, MAP_PAGE_MARKS, MAP_PAGES };

/** The most nodes a place and a link take. */
enum { MAP_PLACE_NODES = 8, MAP_LINK_NODES = WIRE_WAY_NODES(MAP_CORNERS + 2) };

/**
 * Builds a map. What lies behind an end of the pane is left out, but its rows stay with no area, so the cursor can go there.
 * @param map The map.
 * @param nodes Room for the nodes, which are valid as long as it is.
 * @param room How many it holds. MAP_PLACE_NODES for each place and MAP_LINK_NODES for each link are always enough.
 * @param pages Receives the pages.
 * @return True for a map that fits, false for one with no room, with a link to a place it does not have or with a corner in a link that
 *         winds, which gets empty pages.
 */
bool MapGraph_Build(const MapGraph *map, MwuiNode *nodes, int room, MwuiNode pages[MAP_PAGES]);

/** The light of a place no way is open to, of one at rest on a map with lights, of one that is open and of one that is finished. */
enum { MAP_ALPHA_SHUT = 80, MAP_ALPHA_REST = 140, MAP_ALPHA_OPEN = 200, MAP_ALPHA_DONE = 230 };

#ifdef __cplusplus
}
#endif

#endif
